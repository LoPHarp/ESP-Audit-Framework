#include "core_application.hpp"
#include "../comm/SerialProtocol.hpp"
#include "../storage/AccessPointManager.hpp"
#include "../attacks/HandshakeCatcher.hpp"
#include "../attacks/IgtkReplayManager.hpp"
#include "../attacks/BleManager.hpp"

#include <nvs_flash.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

using namespace std;

void CoreApplication::Initialize() 
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) 
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    AccessPointManager::GetInstance().Initialize();
    HandshakeCatcher::GetInstance().Initialize();
    IgtkReplayManager::GetInstance().Initialize();
#if ESP_BT_FEATURES_ENABLED
    // BLE поднимается лениво при первом ble_*-старте, но контроллер можно
    // инициализировать и заранее. Под флагом - по умолчанию выключено.
    BleManager::GetInstance().Initialize();
#endif
    SerialProtocol::GetInstance().Initialize();
}

namespace
{
    void PublishLoopTask(void*)
    {
        while (true)
        {
            SerialProtocol::GetInstance().PublishState();
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

void CoreApplication::Run()
{
    // Приём команд от хоста идёт в отдельной задаче (SerialProtocol::RxTask).
    // Сборка телеметрии (SendTelemetry) строит JSON через цепочки std::string
    // operator+, что на ветке PMKID (лишнее поле target_ap через ToString())
    // переполняло маленький стек системной задачи "main" и вызывало
    // "stack overflow in task main" с перезагрузкой платы. Выносим цикл
    // публикации состояния в отдельную задачу с заведомо большим стеком.
    xTaskCreate(PublishLoopTask, "publish_state", 8192, nullptr, 4, nullptr);

    // Сама задача main больше не нужна для прикладной логики - просто спим.
    while (true)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}