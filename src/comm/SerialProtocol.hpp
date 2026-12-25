#pragma once

#include <cstdint>
#include <string>
#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Поля одной плоской JSON-команды от хоста, вида {"cmd":"...","bssid":"...","channel":6}.
// Вложенные объекты и массивы в командах не нужны, поэтому полноценная библиотека
// JSON (cJSON и т.п.) здесь не используется - свой маленький разбор проще и не тянет
// внешних зависимостей, которые могут отсутствовать в конкретной сборке ESP-IDF.
struct JsonFields
{
    std::map<std::string, std::string> values;

    bool Has(const std::string& key) const;
    std::string GetString(const std::string& key, const std::string& def = "") const;
    long GetInt(const std::string& key, long def = 0) const;
    bool GetBool(const std::string& key, bool def = false) const;
};

// Заменяет старый стек "экран+кнопки": принимает команды от хоста (Qt-приложение)
// по UART0 в виде JSON-строк и периодически отдаёт назад состояние устройства
// (точки доступа, станции, телеметрия атаки) тоже строками JSON.
class SerialProtocol
{
public:
    static SerialProtocol& GetInstance();

    void Initialize();

    // Вызывается из главного цикла. Сама решает, когда реально нужно отправить снапшот.
    void PublishState();

private:
    SerialProtocol() = default;
    ~SerialProtocol() = default;

    SerialProtocol(const SerialProtocol&) = delete;
    SerialProtocol& operator=(const SerialProtocol&) = delete;

    static void RxTask(void* arg);
    void HandleLine(const char* line);

    // Останавливает ВСЕ атаки (включая ту, что сейчас может быть активна) -
    // вызывается перед запуском любой новой, чтобы не получить два таска,
    // одновременно лезущих в Wi-Fi-радио (меняющих канал/шлющих кадры) -
    // именно так один раз подвис Deauth, запущенный поверх ещё активной
    // SA-Query+Quiet.
    void StopAllAttacks();

    void HandleDeauthStart(const JsonFields& fields);
    void HandleBeaconSpamStart(const JsonFields& fields);
    void HandlePmkidStart(const JsonFields& fields);
    void HandleBl0ckStart(const JsonFields& fields);
    void HandleSetPassiveEapol(const JsonFields& fields);
    void HandlePmfBypassStart(const JsonFields& fields);
    void HandleSetPassiveIgtk(const JsonFields& fields);
    void HandleBleScanStart(const JsonFields& fields);
    void HandleBleSpamStart(const JsonFields& fields);
    void SendBleDeviceList();
    // Bluetooth: GATT-перечисление, classic-поиск, A2DP-источник.
    void HandleBleGattConnect(const JsonFields& fields);
    void HandleA2dpConnect(const JsonFields& fields);
    void SendGattList();
    void SendBtClassicList();
    void SendA2dpStatus();

    // Скан сети изнутри (join Wi-Fi + host/port discovery) и Evil-Twin портал.
    void HandleNetConnect(const JsonFields& fields);
    void HandleNetScanPorts(const JsonFields& fields);
    void HandleEvilTwinStart(const JsonFields& fields);
    void SendNetStatus();
    void SendNetHosts();
    void SendNetPorts();
    void SendEvilTwinStatus();
    void SendPortalCreds();

    void SendApList();
    void SendStationList();
    void SendProbeList();
    void SendTelemetry();
    void SendCapturedFrames();
    void SendAck(const std::string& cmd, bool ok, const std::string& error = "");
    static void SendLine(const std::string& json);

    TaskHandle_t rxTaskHandle_{nullptr};
    uint32_t lastApDataVersion_{0xFFFFFFFF};
    uint32_t lastPublishTick_{0};
};
