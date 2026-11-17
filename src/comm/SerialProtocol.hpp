#pragma once

#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

struct cJSON;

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

    void HandleDeauthStart(cJSON* root);
    void HandleBeaconSpamStart(cJSON* root);
    void HandlePmkidStart(cJSON* root);
    void HandleSetPassiveEapol(cJSON* root);

    void SendApList();
    void SendStationList();
    void SendTelemetry();
    void SendAck(const char* cmd, bool ok, const char* error = nullptr);
    static void SendLine(cJSON* root);

    TaskHandle_t rxTaskHandle_{nullptr};
    uint32_t lastApDataVersion_{0xFFFFFFFF};
    uint32_t lastPublishTick_{0};
};
