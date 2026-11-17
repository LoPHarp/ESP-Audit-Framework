#include "SerialLink.h"

#include <QSerialPortInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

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

void SerialLink::startDeauth(const QString& mode, const QString& bssid, const QString& client, int channel)
{
    QVariantMap cmd{{"cmd", "deauth_start"}, {"mode", mode}, {"bssid", bssid}, {"channel", channel}};
    if (!client.isEmpty())
        cmd["client"] = client;
    sendCommand(cmd);
}

void SerialLink::stopDeauth() { sendCommand({{"cmd", "deauth_stop"}}); }

void SerialLink::startBeaconSpam(int channel)
{
    sendCommand({{"cmd", "beacon_spam_start"}, {"channel", channel}});
}

void SerialLink::stopBeaconSpam() { sendCommand({{"cmd", "beacon_spam_stop"}}); }

void SerialLink::startPmkid(const QString& bssid, const QString& ssid, int channel)
{
    sendCommand({{"cmd", "pmkid_start"}, {"bssid", bssid}, {"ssid", ssid}, {"channel", channel}});
}

void SerialLink::stopPmkid() { sendCommand({{"cmd", "pmkid_stop"}}); }
void SerialLink::stopAllAttacks() { sendCommand({{"cmd", "stop_all_attacks"}}); }

void SerialLink::setPassiveEapol(bool enabled)
{
    sendCommand({{"cmd", "set_passive_eapol"}, {"enabled", enabled}});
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
    }
    else if (type == "station_list")
    {
        stations_ = obj.value("stations").toArray().toVariantList();
        emit stationsChanged();
    }
    else if (type == "telemetry")
    {
        telemetry_ = obj.toVariantMap();
        emit telemetryChanged();
    }
    else if (type == "ack")
    {
        bool ok = obj.value("ok").toBool();
        QString cmd = obj.value("cmd").toString();
        QString error = obj.value("error").toString();
        if (!ok)
            setLastError(tr("Команда %1 отклонена устройством: %2").arg(cmd, error));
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
