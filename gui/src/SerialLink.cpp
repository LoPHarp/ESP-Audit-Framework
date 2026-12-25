#include "SerialLink.h"

#include <QSerialPortInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QDir>
#include <QDate>
#include <QDateTime>
#include <QTextStream>
#include <QDataStream>
#include <QUrl>
#include <QHash>

#include <algorithm>

// Приблизительная таблица OUI (первые 3 байта MAC) -> вендор. Это не полный
// реестр IEEE (там десятки тысяч записей) - только самые частые у роутеров,
// телефонов и IoT-устройств, которых реально можно встретить при аудите.
namespace
{
QHash<QString, QString> BuildOuiTable()
{
    QHash<QString, QString> t;
    auto add = [&t](const char* oui, const char* vendor) { t.insert(QString::fromLatin1(oui), QString::fromUtf8(vendor)); };

    // Apple
    for (const char* oui : {"001451","0016CB","0017F2","001EC2","0023DF","002608","0025BC",
                             "28CFE9","3C0754","40A6D9","4C3275","5855CA","6076FF","68967B",
                             "7CC3A1","8863DF","90B0ED","A45E60","AC87A3","BC926B","D0E140",
                             "E0ACCB","F0DBE2","F86FC1"})
        add(oui, "Apple");
    // Samsung
    for (const char* oui : {"0000F0","001632","0024E9","002454","0C1420","1C232C","2C44FD",
                             "34BE00","3C5A37","5C0A5B","6CF373","78259C","88329B","A0CBFD",
                             "B0C559","C86C87","D0176A","E8508B","F008F1"})
        add(oui, "Samsung");
    // Xiaomi
    for (const char* oui : {"00EC0A","0C1DAF","3482A4","28E31F","509F27","64B473","7867F1",
                             "8CBEBE","9C99A0","AC9E17","F0B4D2","F48CEB"})
        add(oui, "Xiaomi");
    // Huawei
    for (const char* oui : {"0022A1","00259E","086361","107B44","2039F3","3CF808","48435A",
                             "5C7D5E","70722C","88B4A6","A4C64F","C8D15E","F83DFF"})
        add(oui, "Huawei");
    // TP-Link
    for (const char* oui : {"001D0F","0023CD","003192","14CC20","1C3BF3","3460F9","50C7BF",
                             "6466B3","A0F3C1","B0487A","C46E1F","D80D17","EC888F"})
        add(oui, "TP-Link");
    // Mercusys (суббренд TP-Link - актуально, это один из роутеров автора)
    for (const char* oui : {"50D4F7","6C5AB0","B4B024"})
        add(oui, "Mercusys (TP-Link)");
    // ASUS
    for (const char* oui : {"001FC6","002215","04421A","08606E","10BF48","1C872C","2C56DC",
                             "3C7C3F","50465D","704D7B","9C5C8E","AC220B","D017C2","F832E4"})
        add(oui, "ASUS");
    // Netgear
    for (const char* oui : {"00146C","0024B2","204E7F","2C3033","44949C","6CB0CE","841B5E",
                             "A040A0","C03F0E","E091F5"})
        add(oui, "Netgear");
    // D-Link
    for (const char* oui : {"001195","00265A","14D64D","1C7EE5","3C1E04","5CD998","842813",
                             "B8A386","C8D3A3","F0B4D2"})
        add(oui, "D-Link");
    // Ubiquiti
    for (const char* oui : {"0418D6","04ADB4","244BFE","44D9E7","68D79A","74ACB9","78452C",
                             "802AA8","B4FBE4","DC9FDB","FCECDA"})
        add(oui, "Ubiquiti");
    // Cisco
    for (const char* oui : {"000142","0007EB","001217","0019E7","00210A","0023EA","002608",
                             "A0CF5B","C47195"})
        add(oui, "Cisco");
    // Espressif (ESP32/ESP8266 - другие устройства на том же чипе, что и наш)
    for (const char* oui : {"240AC4","2462AB","3030F9","3C71BF","4C11AE","5CCF7F","7C9EBD",
                             "7CDFA1","84CCA8","8CAAB5","9097D5","A020A6","AC67B2","B4E62D",
                             "CC50E3","DC4F22","EC94CB","F4CFA2"})
        add(oui, "Espressif (ESP32/ESP8266)");
    // Raspberry Pi
    for (const char* oui : {"B827EB","DCA632","E45F01","28CDC1"})
        add(oui, "Raspberry Pi");
    // Google
    for (const char* oui : {"3C5AB4","54605F","94EB2C","F4F5D8","F4F5E8"})
        add(oui, "Google");
    // Amazon
    for (const char* oui : {"0C47C9","34D270","44650D","68372F","A002DC","F0272D"})
        add(oui, "Amazon");
    // Intel (ноутбучные Wi-Fi адаптеры)
    for (const char* oui : {"001517","0013E8","001B77","0024D6","3C970E","4C80CA","685D43",
                             "7085C2","8086F2","A0A8CD","B499BA","C86000","F8E079"})
        add(oui, "Intel");
    // Sonos
    for (const char* oui : {"5CAAFD","949F3E","B8E937"})
        add(oui, "Sonos");
    // Dell / HP / Lenovo (ноутбуки)
    for (const char* oui : {"001AA0","0024E8","B8CA3A","D4BED9"}) add(oui, "Dell");
    for (const char* oui : {"001A4B","3C4A92","D4C9EF"}) add(oui, "HP");
    for (const char* oui : {"00216A","549F35","E86FF2"}) add(oui, "Lenovo");

    return t;
}

const QHash<QString, QString>& OuiTable()
{
    static const QHash<QString, QString> table = BuildOuiTable();
    return table;
}
}

SerialLink::SerialLink(QObject* parent)
    : QObject(parent)
{
    connect(&port_, &QSerialPort::readyRead, this, &SerialLink::onReadyRead);
    connect(&port_, &QSerialPort::errorOccurred, this, &SerialLink::onErrorOccurred);
}

bool SerialLink::isConnected() const
{
    return port_.isOpen();
}

QStringList SerialLink::availablePorts() const
{
    QStringList names;
    for (const auto& info : QSerialPortInfo::availablePorts())
        names << info.portName();
    return names;
}

void SerialLink::refreshPorts()
{
    emit availablePortsChanged();
}

void SerialLink::connectToPort(const QString& portName)
{
    if (port_.isOpen())
        port_.close();

    port_.setPortName(portName);
    port_.setBaudRate(115200);
    port_.setDataBits(QSerialPort::Data8);
    port_.setParity(QSerialPort::NoParity);
    port_.setStopBits(QSerialPort::OneStop);
    port_.setFlowControl(QSerialPort::NoFlowControl);

    if (!port_.open(QIODevice::ReadWrite))
    {
        setLastError(tr("Не удалось открыть %1: %2").arg(portName, port_.errorString()));
        emit connectedChanged();
        return;
    }

    rxBuffer_.clear();
    emit connectedChanged();
    requestState();
}

void SerialLink::disconnectPort()
{
    if (port_.isOpen())
        port_.close();
    emit connectedChanged();
}

void SerialLink::sendCommand(const QVariantMap& command)
{
    if (!port_.isOpen())
    {
        setLastError(tr("Нет соединения с устройством"));
        return;
    }

    QJsonObject obj = QJsonObject::fromVariantMap(command);
    QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    line.append('\n');
    port_.write(line);
}

void SerialLink::requestState() { sendCommand({{"cmd", "get_state"}}); }
void SerialLink::startScan() { sendCommand({{"cmd", "scan_start"}}); }
void SerialLink::stopScan() { sendCommand({{"cmd", "scan_stop"}}); }

void SerialLink::clearProbes()
{
    sendCommand({{"cmd", "probe_clear"}});
    probes_.clear();
    emit probesChanged();
}

void SerialLink::setScanChannelMask(int mask)
{
    sendCommand({{"cmd", "set_scan_channels"}, {"mask", mask}});
}

void SerialLink::startDeauth(const QString& mode, const QString& bssid, const QString& client, int channel)
{
    QVariantMap cmd{{"cmd", "deauth_start"}, {"mode", mode}, {"bssid", bssid}, {"channel", channel}};
    if (!client.isEmpty())
        cmd["client"] = client;
    sendCommand(cmd);
}

void SerialLink::stopDeauth() { sendCommand({{"cmd", "deauth_stop"}}); }

void SerialLink::startBeaconSpam(int channel, const QString& ssid, bool appendCounter)
{
    QVariantMap cmd{{"cmd", "beacon_spam_start"}, {"channel", channel}, {"append_counter", appendCounter}};
    if (!ssid.isEmpty())
        cmd["ssid"] = ssid;
    sendCommand(cmd);
}

void SerialLink::stopBeaconSpam() { sendCommand({{"cmd", "beacon_spam_stop"}}); }

void SerialLink::setBeaconSsidList(const QStringList& ssids)
{
    sendCommand({{"cmd", "beacon_ssid_clear"}});
    for (const QString& raw : ssids)
    {
        QString name = raw.trimmed();
        if (name.isEmpty()) continue;
        if (name.size() > 32) name = name.left(32);
        sendCommand({{"cmd", "beacon_ssid_add"}, {"ssid", name}});
    }
}

void SerialLink::clearBeaconSsidList() { sendCommand({{"cmd", "beacon_ssid_clear"}}); }

void SerialLink::startPmkid(const QString& bssid, const QString& ssid, int channel)
{
    sendCommand({{"cmd", "pmkid_start"}, {"bssid", bssid}, {"ssid", ssid}, {"channel", channel}});
}

void SerialLink::stopPmkid() { sendCommand({{"cmd", "pmkid_stop"}}); }

void SerialLink::startBl0ck(const QString& mode, const QString& target, int channel)
{
    sendCommand({{"cmd", "bl0ck_start"}, {"mode", mode}, {"target", target}, {"channel", channel}});
}

void SerialLink::stopBl0ck() { sendCommand({{"cmd", "bl0ck_stop"}}); }

void SerialLink::startPmfBypass(const QString& bssid, const QString& ssid, const QString& client, int channel,
                                 double quietSeconds)
{
    // 1 TU = 1024 мкс (802.11). Ограничиваем диапазоном поля Quiet Duration (1..65535).
    int quietTu = static_cast<int>(quietSeconds * 1000000.0 / 1024.0 + 0.5);
    if (quietTu < 1) quietTu = 1;
    if (quietTu > 0xFFFF) quietTu = 0xFFFF;

    QVariantMap cmd{{"cmd", "pmf_bypass_start"}, {"bssid", bssid}, {"ssid", ssid}, {"channel", channel},
                    {"quiet_duration_tu", quietTu}};
    if (!client.isEmpty())
        cmd["client"] = client;
    sendCommand(cmd);
}

void SerialLink::stopPmfBypass() { sendCommand({{"cmd", "pmf_bypass_stop"}}); }

void SerialLink::stopAllAttacks() { sendCommand({{"cmd", "stop_all_attacks"}}); }

void SerialLink::setPassiveEapol(bool enabled)
{
    sendCommand({{"cmd", "set_passive_eapol"}, {"enabled", enabled}});
}

void SerialLink::setPassiveIgtk(bool enabled)
{
    sendCommand({{"cmd", "set_passive_igtk"}, {"enabled", enabled}});
}

void SerialLink::igtkReplay() { sendCommand({{"cmd", "igtk_replay"}}); }
void SerialLink::igtkClear() { sendCommand({{"cmd", "igtk_clear"}}); }

void SerialLink::startBleScan(bool active)
{
    sendCommand({{"cmd", "ble_scan_start"}, {"active", active}});
}

void SerialLink::startBleSpam(int intervalMs)
{
    sendCommand({{"cmd", "ble_spam_start"}, {"interval_ms", intervalMs}});
}

void SerialLink::stopBle()
{
    // Одна команда останавливает и скан, и спам (на устройстве это один радиорежим).
    sendCommand({{"cmd", "ble_scan_stop"}});
}

void SerialLink::requestBleDevices()
{
    sendCommand({{"cmd", "ble_get_devices"}});
}

void SerialLink::netConnect(const QString& ssid, const QString& password)
{
    sendCommand({{"cmd", "net_connect"}, {"ssid", ssid}, {"password", password}});
}

void SerialLink::netDisconnect() { sendCommand({{"cmd", "net_disconnect"}}); }

void SerialLink::netScanHosts() { sendCommand({{"cmd", "net_scan_hosts"}}); }

void SerialLink::netScanPorts(const QString& ip, const QString& ports)
{
    QVariantMap cmd{{"cmd", "net_scan_ports"}, {"ip", ip}};
    if (!ports.trimmed().isEmpty())
        cmd["ports"] = ports.trimmed();
    sendCommand(cmd);
}

void SerialLink::netScanStop() { sendCommand({{"cmd", "net_scan_stop"}}); }

void SerialLink::evilTwinStart(const QString& ssid, int channel)
{
    sendCommand({{"cmd", "eviltwin_start"}, {"ssid", ssid}, {"channel", channel}});
}

void SerialLink::evilTwinStop() { sendCommand({{"cmd", "eviltwin_stop"}}); }

void SerialLink::bleGattConnect(const QString& address, bool random)
{
    sendCommand({{"cmd", "ble_gatt_connect"}, {"address", address}, {"random", random}});
}

void SerialLink::bleGattDisconnect() { sendCommand({{"cmd", "ble_gatt_disconnect"}}); }

void SerialLink::btClassicScan() { sendCommand({{"cmd", "bt_classic_scan_start"}}); }

void SerialLink::btClassicScanStop() { sendCommand({{"cmd", "bt_classic_scan_stop"}}); }

void SerialLink::a2dpConnect(const QString& address)
{
    sendCommand({{"cmd", "a2dp_connect"}, {"address", address}});
}

void SerialLink::a2dpStop() { sendCommand({{"cmd", "a2dp_stop"}}); }

void SerialLink::setPcapEnabled(bool enabled)
{
    if (pcapEnabled_ == enabled) return;
    pcapEnabled_ = enabled;
    if (!enabled && pcapFile_.isOpen())
    {
        pcapFile_.close();
        pcapHeaderWritten_ = false;
    }
    emit pcapEnabledChanged();
}

void SerialLink::setPcapFolder(const QString& folder)
{
    QString path = folder.startsWith("file://") ? QUrl(folder).toLocalFile() : folder;
    if (pcapFolder_ == path) return;
    if (pcapFile_.isOpen())
    {
        pcapFile_.close();
        pcapHeaderWritten_ = false;
    }
    pcapFolder_ = path;
    emit pcapFolderChanged();
}

void SerialLink::setScanLogEnabled(bool enabled)
{
    if (scanLogEnabled_ == enabled) return;
    scanLogEnabled_ = enabled;
    emit scanLogEnabledChanged();
}

void SerialLink::setScanLogFolder(const QString& folder)
{
    QString path = folder.startsWith("file://") ? QUrl(folder).toLocalFile() : folder;
    if (scanLogFolder_ == path) return;
    scanLogFolder_ = path;
    scanLogFilePath_.clear();
    emit scanLogFolderChanged();
}

void SerialLink::setIgtkJsonLogEnabled(bool enabled)
{
    if (igtkJsonLogEnabled_ == enabled) return;
    igtkJsonLogEnabled_ = enabled;
    emit igtkJsonLogEnabledChanged();
}

void SerialLink::setIgtkJsonLogFolder(const QString& path)
{
    if (igtkJsonLogFolder_ == path) return;
    igtkJsonLogFolder_ = path;
    igtkJsonLogFilePath_.clear();
    emit igtkJsonLogFolderChanged();
}

void SerialLink::writePcapFrame(const QByteArray& frame)
{
    if (!pcapEnabled_ || pcapFolder_.isEmpty()) return;

    if (!pcapFile_.isOpen())
    {
        QDir().mkpath(pcapFolder_);
        QString name = "capture_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".pcap";
        pcapFile_.setFileName(QDir(pcapFolder_).filePath(name));
        if (!pcapFile_.open(QIODevice::WriteOnly))
        {
            setLastError(tr("Не удалось создать PCAP-файл: %1").arg(pcapFile_.errorString()));
            return;
        }
        pcapHeaderWritten_ = false;
    }

    QDataStream out(&pcapFile_);
    out.setByteOrder(QDataStream::LittleEndian);

    if (!pcapHeaderWritten_)
    {
        out << quint32(0xa1b2c3d4); // magic
        out << quint16(2) << quint16(4); // version
        out << qint32(0); // thiszone
        out << quint32(0); // sigfigs
        out << quint32(65535); // snaplen
        out << quint32(105); // network = DLT_IEEE802_11
        pcapHeaderWritten_ = true;
    }

    qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    out << quint32(nowMs / 1000);
    out << quint32((nowMs % 1000) * 1000);
    out << quint32(frame.size());
    out << quint32(frame.size());
    pcapFile_.write(frame);
    pcapFile_.flush();
}

void SerialLink::logScanSnapshot()
{
    if (!scanLogEnabled_ || scanLogFolder_.isEmpty()) return;

    if (scanLogFilePath_.isEmpty())
    {
        QDir().mkpath(scanLogFolder_);
        QString name = "scan_log_" + QDate::currentDate().toString("yyyyMMdd") + ".csv";
        scanLogFilePath_ = QDir(scanLogFolder_).filePath(name);
    }

    bool writeHeader = !QFile::exists(scanLogFilePath_);
    QFile file(scanLogFilePath_);
    if (!file.open(QIODevice::Append | QIODevice::Text))
    {
        setLastError(tr("Не удалось записать лог сканирования: %1").arg(file.errorString()));
        return;
    }

    QTextStream stream(&file);
    if (writeHeader)
        stream << "timestamp,bssid,ssid,rssi,channel,clients,wpa3,pmf\n";

    QString timestamp = QDateTime::currentDateTime().toString(Qt::ISODate);
    for (const auto& apVariant : accessPoints_)
    {
        QVariantMap ap = apVariant.toMap();
        stream << timestamp << ","
               << ap.value("bssid").toString() << ","
               << "\"" << ap.value("ssid").toString().replace("\"", "\"\"") << "\","
               << ap.value("rssi").toInt() << ","
               << ap.value("channel").toInt() << ","
               << ap.value("clients").toInt() << ","
               << (ap.value("wpa3").toBool() ? "1" : "0") << ","
               << ap.value("pmf").toString() << "\n";
    }
}

// Формат JSON-лога захватов: объект, ключи которого - BSSID сети, а значение -
// {"ssid": ..., "eapol": ["<hex>", ...], "igtk": "<hex>"}. Группировка по
// точке доступа (а не три пронумерованных "блока") позволяет сразу видеть,
// какой сети принадлежит каждый кадр, и один файл может копить находки сразу
// по нескольким AP за сессию.
void SerialLink::logCaptureJson(const QString& bssid, const QString& kind, const QString& hex)
{
    if (bssid.isEmpty()) return;

    // Захваты копим в памяти (captureLog_) всегда - они нужны и для hashcat-
    // экспорта PMKID независимо от этой галочки; на диск пишем, только если
    // включено явно.
    QVariantMap entry = captureLog_.value(bssid);
    if (!entry.contains("ssid"))
    {
        for (const auto& apVariant : accessPoints_)
        {
            QVariantMap ap = apVariant.toMap();
            if (ap.value("bssid").toString() == bssid)
            {
                entry["ssid"] = ap.value("ssid");
                break;
            }
        }
    }

    if (kind == "eapol")
    {
        QVariantList eapolList = entry.value("eapol").toList();
        eapolList.append(hex);
        entry["eapol"] = eapolList;
    }
    else if (kind == "igtk")
    {
        entry["igtk"] = hex;
    }
    else if (kind == "pmkid")
    {
        entry["pmkid"] = hex;
        QString clientMac = pmkidClientMacByBssid_.value(bssid);
        if (!clientMac.isEmpty())
            entry["pmkid_client_mac"] = clientMac;
    }

    captureLog_[bssid] = entry;
    emit capturesChanged();

    if (!igtkJsonLogEnabled_ || igtkJsonLogFolder_.isEmpty()) return;

    if (igtkJsonLogFilePath_.isEmpty())
    {
        QDir().mkpath(igtkJsonLogFolder_);
        QString name = "captures_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".json";
        igtkJsonLogFilePath_ = QDir(igtkJsonLogFolder_).filePath(name);
    }

    QJsonObject root;
    for (auto it = captureLog_.constBegin(); it != captureLog_.constEnd(); ++it)
        root.insert(it.key(), QJsonObject::fromVariantMap(it.value()));

    QFile file(igtkJsonLogFilePath_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        setLastError(tr("Не удалось записать JSON-лог захватов: %1").arg(file.errorString()));
        return;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

// Ищет KDE-блок PMKID в Key Data поле EAPOL-кадра: Element ID 0xDD (221,
// vendor-specific), за которым следует OUI 00:0F:AC и тип 0x04, затем сам
// PMKID (16 байт). Полный разбор EAPOL-ключа не нужен - этот байтовый паттерн
// у PMKID уникален и встречается только в EAPOL-кадре с PMKID KDE.
QByteArray SerialLink::extractPmkid(const QByteArray& frame)
{
    static const QByteArray marker = QByteArray::fromHex("000fac04");
    int idx = frame.indexOf(marker);
    if (idx < 0) return {};
    int pmkidStart = idx + marker.size();
    if (pmkidStart + 16 > frame.size()) return {};
    return frame.mid(pmkidStart, 16);
}

void SerialLink::exportHashcatPmkid(const QString& folder)
{
    if (folder.isEmpty()) return;

    int count = 0;
    QStringList lines;
    for (auto it = captureLog_.constBegin(); it != captureLog_.constEnd(); ++it)
    {
        const QVariantMap& entry = it.value();
        QString pmkidHex = entry.value("pmkid").toString();
        QString clientMac = entry.value("pmkid_client_mac").toString();
        QString ssid = entry.value("ssid").toString();
        if (pmkidHex.isEmpty() || clientMac.isEmpty()) continue;

        QString apHex = it.key();
        apHex.remove(':');
        QString staHex = clientMac;
        staHex.remove(':');
        QString ssidHex = QString::fromLatin1(ssid.toUtf8().toHex());

        lines << QStringLiteral("%1*%2*%3*%4").arg(pmkidHex.toLower(), apHex.toLower(), staHex.toLower(), ssidHex);
        count++;
    }

    if (count == 0)
    {
        setLastInfo(tr("Нет ни одного захваченного PMKID для экспорта"));
        return;
    }

    QDir().mkpath(folder);
    QString path = QDir(folder).filePath("pmkid_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".hc16800");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        setLastError(tr("Не удалось записать файл для hashcat: %1").arg(file.errorString()));
        return;
    }
    QTextStream stream(&file);
    for (const auto& line : lines)
        stream << line << "\n";

    setLastInfo(tr("Экспортировано PMKID: %1 -> %2 (hashcat -m 16800)").arg(count).arg(path));
}

void SerialLink::onReadyRead()
{
    rxBuffer_.append(port_.readAll());

    int newlineIndex;
    while ((newlineIndex = rxBuffer_.indexOf('\n')) >= 0)
    {
        QByteArray line = rxBuffer_.left(newlineIndex).trimmed();
        rxBuffer_.remove(0, newlineIndex + 1);
        if (!line.isEmpty())
            handleLine(line);
    }
}

void SerialLink::handleLine(const QByteArray& line)
{
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return; // не JSON - скорее всего лог ESP-IDF, попавший в тот же UART; игнорируем

    QJsonObject obj = doc.object();
    const QString type = obj.value("type").toString();

    if (type == "ap_list")
    {
        accessPoints_ = obj.value("aps").toArray().toVariantList();
        emit accessPointsChanged();
        logScanSnapshot();
    }
    else if (type == "station_list")
    {
        stations_ = obj.value("stations").toArray().toVariantList();
        emit stationsChanged();
    }
    else if (type == "probe_list")
    {
        probes_ = obj.value("probes").toArray().toVariantList();
        emit probesChanged();
    }
    else if (type == "telemetry")
    {
        telemetry_ = obj.toVariantMap();
        emit telemetryChanged();

        if (telemetry_.value("attack").toString() == "pmkid")
        {
            QString targetAp = telemetry_.value("target_ap").toString();
            QString clientMac = telemetry_.value("client_mac").toString();
            if (!targetAp.isEmpty() && !clientMac.isEmpty())
                pmkidClientMacByBssid_[targetAp] = clientMac;
        }
    }
    else if (type == "eapol_frame")
    {
        QString hex = obj.value("hex").toString();
        QByteArray frame = QByteArray::fromHex(hex.toLatin1());
        writePcapFrame(frame);
        QString bssid = obj.value("bssid").toString();
        logCaptureJson(bssid, "eapol", hex);

        QByteArray pmkid = extractPmkid(frame);
        if (!pmkid.isEmpty())
            logCaptureJson(bssid, "pmkid", QString::fromLatin1(pmkid.toHex()));
    }
    else if (type == "igtk_frame")
    {
        logCaptureJson(obj.value("bssid").toString(), "igtk", obj.value("hex").toString());
    }
    else if (type == "ble_device_list")
    {
        bleDevices_ = obj.value("devices").toArray().toVariantList();
        emit bleDevicesChanged();
        if (!bleSupported_) { bleSupported_ = true; emit bleSupportedChanged(); }
    }
    else if (type == "net_status")
    {
        netStatus_ = obj.toVariantMap();
        emit netStatusChanged();
    }
    else if (type == "net_hosts")
    {
        netHosts_ = obj.value("hosts").toArray().toVariantList();
        emit netHostsChanged();
    }
    else if (type == "net_ports")
    {
        netPorts_ = obj.toVariantMap();
        emit netPortsChanged();
    }
    else if (type == "eviltwin_status")
    {
        evilTwin_ = obj.toVariantMap();
        emit evilTwinChanged();
    }
    else if (type == "portal_cred")
    {
        portalCreds_ = obj.value("creds").toArray().toVariantList();
        emit portalCredsChanged();
    }
    else if (type == "gatt_list")
    {
        gattInfo_ = obj.toVariantMap();
        emit gattInfoChanged();
        if (!bleSupported_) { bleSupported_ = true; emit bleSupportedChanged(); }
    }
    else if (type == "bt_classic_list")
    {
        btClassic_ = obj.toVariantMap();
        emit btClassicChanged();
        if (!bleSupported_) { bleSupported_ = true; emit bleSupportedChanged(); }
    }
    else if (type == "a2dp_status")
    {
        a2dpStatus_ = obj.toVariantMap();
        emit a2dpStatusChanged();
    }
    else if (type == "ack")
    {
        bool ok = obj.value("ok").toBool();
        QString cmd = obj.value("cmd").toString();
        QString error = obj.value("error").toString();
        if (!ok)
            setLastError(tr("Команда %1 отклонена устройством: %2").arg(cmd, error));

        // Узнаём, собрана ли прошивка с поддержкой BLE: ответ на любую ble_*
        // команду. ok -> поддержка есть; "unknown command" -> прошивка без BLE.
        if (cmd.startsWith("ble_"))
        {
            bool supported = ok || !error.contains("unknown", Qt::CaseInsensitive);
            if (supported != bleSupported_) { bleSupported_ = supported; emit bleSupportedChanged(); }
        }

        emit commandAcked(cmd, ok, error);
    }
}

void SerialLink::onErrorOccurred(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError)
        return;

    setLastError(port_.errorString());

    if (error == QSerialPort::ResourceError && port_.isOpen())
    {
        port_.close();
        emit connectedChanged();
    }
}

void SerialLink::setLastError(const QString& text)
{
    lastError_ = text;
    emit lastErrorChanged();
}

void SerialLink::setLastInfo(const QString& text)
{
    lastInfo_ = text;
    emit lastInfoChanged();
}

QString SerialLink::vendorForMac(const QString& mac) const
{
    QString clean = mac;
    clean.remove(':').remove('-');
    if (clean.length() < 6) return QString();

    // Второй бит первого байта = "locally administered" - такой MAC случайно
    // сгенерирован (рандомизация MAC в телефонах, наши же спуфленные атаки
    // и т.п.), а не выдан вендором по OUI - искать его в таблице бессмысленно.
    bool ok = false;
    uint firstByte = clean.left(2).toUInt(&ok, 16);
    if (ok && (firstByte & 0x02))
        return tr("случайный MAC");

    return OuiTable().value(clean.left(6).toUpper());
}

// Сводка захватов для QML-панели "Трофеи". Сортируем так, чтобы сети с PMKID
// (готовый материал для hashcat) и с большим числом EAPOL были сверху.
QVariantList SerialLink::captures() const
{
    QVariantList result;
    for (auto it = captureLog_.constBegin(); it != captureLog_.constEnd(); ++it)
    {
        const QVariantMap& entry = it.value();
        QVariantMap row;
        row["bssid"] = it.key();
        row["ssid"] = entry.value("ssid");
        row["eapol"] = entry.value("eapol").toList().size();
        row["pmkid"] = !entry.value("pmkid").toString().isEmpty();
        row["igtk"] = !entry.value("igtk").toString().isEmpty();
        result.append(row);
    }

    std::sort(result.begin(), result.end(), [](const QVariant& a, const QVariant& b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        int sa = (ma.value("pmkid").toBool() ? 100 : 0) + ma.value("eapol").toInt()
                 + (ma.value("igtk").toBool() ? 1 : 0);
        int sb = (mb.value("pmkid").toBool() ? 100 : 0) + mb.value("eapol").toInt()
                 + (mb.value("igtk").toBool() ? 1 : 0);
        return sa > sb;
    });
    return result;
}

QString SerialLink::suggestedPort() const
{
    // USB-VID мостов, которыми обычно оснащены ESP32-платы.
    static const QList<quint16> kEspVids = {
        0x10C4, // Silicon Labs (CP210x) - самый частый на WROVER/DevKit
        0x1A86, // WCH (CH340/CH9102)
        0x0403, // FTDI
        0x303A, // Espressif (нативный USB-JTAG/Serial на S2/S3/C3)
    };
    static const QStringList kKeywords = {
        "cp210", "silicon labs", "ch340", "ch910", "wch", "wchusb",
        "espressif", "esp32", "usb-serial", "usb serial", "ftdi", "jtag"
    };

    QString vidMatch;
    for (const auto& info : QSerialPortInfo::availablePorts())
    {
        const QString haystack = (info.description() + ' ' + info.manufacturer()).toLower();
        for (const QString& kw : kKeywords)
        {
            if (haystack.contains(kw))
                return info.portName(); // описание - самое надёжное совпадение
        }
        if (vidMatch.isEmpty() && info.hasVendorIdentifier()
            && kEspVids.contains(static_cast<quint16>(info.vendorIdentifier())))
        {
            vidMatch = info.portName();
        }
    }
    return vidMatch; // по VID, если по описанию не нашли; иначе пусто
}
