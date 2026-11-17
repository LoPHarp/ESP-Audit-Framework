#pragma once

#include <QObject>
#include <QSerialPort>
#include <QVariantList>
#include <QVariantMap>
#include <QStringList>
#include <QByteArray>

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
    Q_PROPERTY(QVariantMap telemetry READ telemetry NOTIFY telemetryChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit SerialLink(QObject* parent = nullptr);

    bool isConnected() const;
    QStringList availablePorts() const;
    QVariantList accessPoints() const { return accessPoints_; }
    QVariantList stations() const { return stations_; }
    QVariantMap telemetry() const { return telemetry_; }
    QString lastError() const { return lastError_; }

public slots:
    void refreshPorts();
    void connectToPort(const QString& portName);
    void disconnectPort();

    void requestState();
    void startScan();
    void stopScan();
    // mode: "single" | "broadcast_ap" | "spam_target" | "spam_ap" | "global"
    void startDeauth(const QString& mode, const QString& bssid, const QString& client, int channel);
    void stopDeauth();
    void startBeaconSpam(int channel); // channel 0 = перебор всех каналов
    void stopBeaconSpam();
    void startPmkid(const QString& bssid, const QString& ssid, int channel);
    void stopPmkid();
    void stopAllAttacks();
    void setPassiveEapol(bool enabled);

signals:
    void connectedChanged();
    void availablePortsChanged();
    void accessPointsChanged();
    void stationsChanged();
    void telemetryChanged();
    void lastErrorChanged();
    void commandAcked(const QString& cmd, bool ok, const QString& error);

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

private:
    void sendCommand(const QVariantMap& command);
    void handleLine(const QByteArray& line);
    void setLastError(const QString& text);

    QSerialPort port_;
    QByteArray rxBuffer_;
    QVariantList accessPoints_;
    QVariantList stations_;
    QVariantMap telemetry_;
    QString lastError_;
};
