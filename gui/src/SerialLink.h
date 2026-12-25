#pragma once

#include <QObject>
#include <QSerialPort>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QByteArray>
#include <QFile>
#include <QMap>

// Один USB-serial канал до ESP32: шлёт JSON-команды, принимает построчный JSON
// (ap_list / station_list / telemetry / ack). Формат описан в
// src/comm/SerialProtocol.{hpp,cpp} прошивки — протокол надо менять синхронно
// в обоих местах.
class SerialLink : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(QStringList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    Q_PROPERTY(QVariantList accessPoints READ accessPoints NOTIFY accessPointsChanged)
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    // Сводка захватов для панели "Трофеи": по одной записи на сеть
    // {bssid, ssid, eapol(кол-во), pmkid(bool), igtk(bool)}. Строится из
    // captureLog_, обновляется тем же сигналом, что и сам лог захватов.
    Q_PROPERTY(QVariantList captures READ captures NOTIFY capturesChanged)
    // Найденные BLE-устройства (из ble_device_list). Пусто, пока прошивка
    // собрана без BLE (ESP_BT_FEATURES_ENABLED=0) - тогда команды ble_* вернут
    // ack:false "unknown command", и панель покажет это как отключённую.
    Q_PROPERTY(QVariantList bleDevices READ bleDevices NOTIFY bleDevicesChanged)
    Q_PROPERTY(bool bleSupported READ bleSupported NOTIFY bleSupportedChanged)
    // Probe-request харвест: имена сетей, которые ищут окружающие устройства
    // {mac, ssid, rssi, count}. Приходит из прошивки сообщением probe_list.
    Q_PROPERTY(QVariantList probes READ probes NOTIFY probesChanged)
    // Скан сети изнутри: статус подключения {state,ssid,ip,gw,mask,scanning,
    // scan_done,scan_total}, список живых хостов [{ip}], результат port scan
    // {ip,ports:[...]}. Приходят сообщениями net_status / net_hosts / net_ports.
    Q_PROPERTY(QVariantMap netStatus READ netStatus NOTIFY netStatusChanged)
    Q_PROPERTY(QVariantList netHosts READ netHosts NOTIFY netHostsChanged)
    Q_PROPERTY(QVariantMap netPorts READ netPorts NOTIFY netPortsChanged)
    // Evil-Twin портал: {active,ssid,channel,clients,cred_count} и список
    // перехваченных вводов [{user,pass}].
    Q_PROPERTY(QVariantMap evilTwin READ evilTwin NOTIFY evilTwinChanged)
    Q_PROPERTY(QVariantList portalCreds READ portalCreds NOTIFY portalCredsChanged)
    // Bluetooth (только если прошивка собрана с BT): GATT-перечисление
    // {connected,target,entries:[{t,uuid,props}]}, classic-поиск
    // {discovering,devices:[{address,name,rssi,cod}]}, A2DP {connected,target}.
    Q_PROPERTY(QVariantMap gattInfo READ gattInfo NOTIFY gattInfoChanged)
    Q_PROPERTY(QVariantMap btClassic READ btClassic NOTIFY btClassicChanged)
    Q_PROPERTY(QVariantMap a2dpStatus READ a2dpStatus NOTIFY a2dpStatusChanged)
    Q_PROPERTY(QVariantMap telemetry READ telemetry NOTIFY telemetryChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastInfo READ lastInfo NOTIFY lastInfoChanged)
    Q_PROPERTY(bool pcapEnabled READ pcapEnabled WRITE setPcapEnabled NOTIFY pcapEnabledChanged)
    Q_PROPERTY(QString pcapFolder READ pcapFolder WRITE setPcapFolder NOTIFY pcapFolderChanged)
    Q_PROPERTY(bool scanLogEnabled READ scanLogEnabled WRITE setScanLogEnabled NOTIFY scanLogEnabledChanged)
    Q_PROPERTY(QString scanLogFolder READ scanLogFolder WRITE setScanLogFolder NOTIFY scanLogFolderChanged)
    Q_PROPERTY(bool igtkJsonLogEnabled READ igtkJsonLogEnabled WRITE setIgtkJsonLogEnabled NOTIFY igtkJsonLogEnabledChanged)
    Q_PROPERTY(QString igtkJsonLogFolder READ igtkJsonLogFolder WRITE setIgtkJsonLogFolder NOTIFY igtkJsonLogFolderChanged)

public:
    explicit SerialLink(QObject* parent = nullptr);

    bool isConnected() const;
    QStringList availablePorts() const;
    QVariantList accessPoints() const { return accessPoints_; }
    QVariantList stations() const { return stations_; }
    QVariantList captures() const;
    QVariantList bleDevices() const { return bleDevices_; }
    QVariantList probes() const { return probes_; }
    QVariantMap netStatus() const { return netStatus_; }
    QVariantList netHosts() const { return netHosts_; }
    QVariantMap netPorts() const { return netPorts_; }
    QVariantMap evilTwin() const { return evilTwin_; }
    QVariantList portalCreds() const { return portalCreds_; }
    QVariantMap gattInfo() const { return gattInfo_; }
    QVariantMap btClassic() const { return btClassic_; }
    QVariantMap a2dpStatus() const { return a2dpStatus_; }
    bool bleSupported() const { return bleSupported_; }
    QVariantMap telemetry() const { return telemetry_; }
    QString lastError() const { return lastError_; }
    QString lastInfo() const { return lastInfo_; }

    // Определение производителя устройства по первым 3 байтам MAC (OUI) -
    // приблизительная таблица распространённых вендоров, не полный реестр IEEE.
    // Вызывается из QML: serialLink.vendorForMac(modelData.mac)
    Q_INVOKABLE QString vendorForMac(const QString& mac) const;

    // Пытается угадать, к какому COM/tty-порту подключена плата: ищет среди
    // доступных портов тот, чей USB-мост типичен для ESP32-девкитов (CP210x /
    // CH340 / Silicon Labs / WCH / Espressif) по описанию, производителю и VID.
    // Пусто, если уверенного совпадения нет. Вызывается из QML.
    Q_INVOKABLE QString suggestedPort() const;

    bool pcapEnabled() const { return pcapEnabled_; }
    QString pcapFolder() const { return pcapFolder_; }
    bool scanLogEnabled() const { return scanLogEnabled_; }
    QString scanLogFolder() const { return scanLogFolder_; }
    bool igtkJsonLogEnabled() const { return igtkJsonLogEnabled_; }
    QString igtkJsonLogFolder() const { return igtkJsonLogFolder_; }

public slots:
    void refreshPorts();
    void connectToPort(const QString& portName);
    void disconnectPort();

    void setPcapEnabled(bool enabled);
    void setPcapFolder(const QString& folder);
    void setScanLogEnabled(bool enabled);
    void setScanLogFolder(const QString& folder);
    void setIgtkJsonLogEnabled(bool enabled);
    void setIgtkJsonLogFolder(const QString& folder);

    void requestState();
    void startScan();
    void stopScan();
    void clearProbes();
    // mask - битовая маска каналов 1..13 (бит N-1 = канал N); 0 = все каналы.
    void setScanChannelMask(int mask);
    // mode: "single" | "broadcast_ap" | "spam_target" | "spam_ap" | "global"
    void startDeauth(const QString& mode, const QString& bssid, const QString& client, int channel);
    void stopDeauth();
    // channel 0 = перебор всех каналов; ssid пустой = прошивка возьмёт свой дефолт (ERROR_0x8007045A)
    void startBeaconSpam(int channel, const QString& ssid = QString(), bool appendCounter = true);
    void stopBeaconSpam();
    // Генератор имён для Beacon Spam: заранее загружает в прошивку список SSID,
    // который beacon spam будет вещать по кругу (вместо шаблона со счётчиком).
    // Шлётся как beacon_ssid_clear + серия beacon_ssid_add (по одному имени в
    // строке, чтобы не упираться в буфер строки UART). Пустой список = сброс.
    void setBeaconSsidList(const QStringList& ssids);
    void clearBeaconSsidList();
    void startPmkid(const QString& bssid, const QString& ssid, int channel);
    void stopPmkid();
    // mode: "single" (точечно по AP/клиенту) | "global" (паралич всех клиентов AP)
    void startBl0ck(const QString& mode, const QString& target, int channel);
    void stopBl0ck();
    // SA-Query + Quiet DoS (обход PMF/802.11w): bssid/ssid - целевая AP,
    // client - MAC уже подключённого клиента, от чьего имени шлём reassoc.
    // quietSeconds - длительность элемента Quiet в секундах (переводится в TU
    // внутри sendCommand); максимум поля ~67.1 с, по умолчанию берётся он.
    void startPmfBypass(const QString& bssid, const QString& ssid, const QString& client, int channel,
                         double quietSeconds = 67.0);
    void stopPmfBypass();
    void stopAllAttacks();
    void setPassiveEapol(bool enabled);
    // IGTK replay (CVE-2023-21061): пассивный перехват защищённого
    // broadcast-деаутентификации + повтор перехваченного кадра по команде.
    void setPassiveIgtk(bool enabled);
    void igtkReplay();
    void igtkClear();
    // Bluetooth LE (работает только если прошивка собрана с ESP_BT_FEATURES_ENABLED=1).
    void startBleScan(bool active = true);
    void startBleSpam(int intervalMs = 40);
    void stopBle();
    void requestBleDevices();
    // BT: GATT-перечисление BLE-устройства, classic-поиск, A2DP на колонку.
    void bleGattConnect(const QString& address, bool random);
    void bleGattDisconnect();
    void btClassicScan();
    void btClassicScanStop();
    void a2dpConnect(const QString& address);
    void a2dpStop();
    // Скан сети изнутри: подключиться к Wi-Fi (STA), найти живые хосты по своей
    // /24 подсети и открытые порты у выбранного IP. Радио переходит из режима
    // сниффера в режим клиента - несовместимо с атаками (прошивка сама гасит их).
    void netConnect(const QString& ssid, const QString& password);
    void netDisconnect();
    void netScanHosts();
    // ports - необязательная строка "22,80,443"; пусто = список портов по умолчанию.
    void netScanPorts(const QString& ip, const QString& ports = QString());
    void netScanStop();
    // Evil-Twin: открытая точка-двойник с заданным SSID + captive-портал,
    // который ловит введённые логин/пароль. Радио переходит в режим AP.
    void evilTwinStart(const QString& ssid, int channel);
    void evilTwinStop();
    // Пишет собранные PMKID (bssid+client_mac+ssid из captureLog_) в текстовый
    // файл формата hashcat mode 16800 ("PMKID*MAC_AP*MAC_STA*ESSID", по строке
    // на сеть). folder выбирается в QML через FolderDialog.
    void exportHashcatPmkid(const QString& folder);

signals:
    void connectedChanged();
    void availablePortsChanged();
    void accessPointsChanged();
    void stationsChanged();
    void capturesChanged();
    void bleDevicesChanged();
    void probesChanged();
    void netStatusChanged();
    void netHostsChanged();
    void netPortsChanged();
    void evilTwinChanged();
    void portalCredsChanged();
    void gattInfoChanged();
    void btClassicChanged();
    void a2dpStatusChanged();
    void bleSupportedChanged();
    void telemetryChanged();
    void lastErrorChanged();
    void lastInfoChanged();
    void commandAcked(const QString& cmd, bool ok, const QString& error);
    void pcapEnabledChanged();
    void pcapFolderChanged();
    void scanLogEnabledChanged();
    void scanLogFolderChanged();
    void igtkJsonLogEnabledChanged();
    void igtkJsonLogFolderChanged();

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    void sendCommand(const QVariantMap& command);
    void handleLine(const QByteArray& line);
    void setLastError(const QString& text);
    void setLastInfo(const QString& text);
    // Ищет KDE-блок PMKID (OUI 00:0F:AC тип 4) в сыром EAPOL-кадре; пусто, если не найдено.
    static QByteArray extractPmkid(const QByteArray& frame);
    void writePcapFrame(const QByteArray& frame);
    void logScanSnapshot();
    // kind: "eapol" | "igtk" - копит кадры по bssid в памяти и перезаписывает
    // JSON-файл целиком (см. комментарий у реализации про формат).
    void logCaptureJson(const QString& bssid, const QString& kind, const QString& hex);

    QSerialPort port_;
    QByteArray rxBuffer_;
    QVariantList accessPoints_;
    QVariantList stations_;
    QVariantList bleDevices_;
    QVariantList probes_;
    QVariantMap netStatus_;
    QVariantList netHosts_;
    QVariantMap netPorts_;
    QVariantMap evilTwin_;
    QVariantList portalCreds_;
    QVariantMap gattInfo_;
    QVariantMap btClassic_;
    QVariantMap a2dpStatus_;
    bool bleSupported_{false};
    QVariantMap telemetry_;
    QString lastError_;
    QString lastInfo_;

    bool pcapEnabled_{false};
    QString pcapFolder_;
    QFile pcapFile_;
    bool pcapHeaderWritten_{false};

    bool scanLogEnabled_{false};
    QString scanLogFolder_;
    QString scanLogFilePath_;

    bool igtkJsonLogEnabled_{false};
    QString igtkJsonLogFolder_;
    QString igtkJsonLogFilePath_;
    // bssid -> {"ssid": ..., "eapol": [hex, ...], "igtk": hex, "pmkid": hex,
    // "pmkid_client_mac": ...}; перезаписываем файл целиком при каждом новом
    // кадре (данных мало, это разовые захваты).
    QMap<QString, QVariantMap> captureLog_;
    // bssid цели -> MAC, под которым мы представлялись ей в последней PMKID-
    // атаке; обновляется из телеметрии, нужен для сборки хэша для hashcat.
    QMap<QString, QString> pmkidClientMacByBssid_;
};
