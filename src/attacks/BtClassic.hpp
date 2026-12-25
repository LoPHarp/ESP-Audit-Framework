#pragma once

// ---------------------------------------------------------------------------
// Classic Bluetooth (BR/EDR): поиск устройств (inquiry) + A2DP-источник
// (подключиться к открытой колонке/наушникам и играть на них звук - тон).
// Делит контроллер/Bluedroid с BleManager (режим BTDM); сам стек поднимает
// BleManager::Initialize(). Всё под тем же флагом ESP_BT_FEATURES_ENABLED -
// пока 0, ни одного BT-символа не линкуется.
//
// A2DP-источник - стандартный профиль: телефон/ПК так же шлёт музыку на
// колонку. Здесь плата играет синусоидальный тон как доказательство соединения
// (на диплом - "подключение к открытому BT-устройству и передача аудио").
// ---------------------------------------------------------------------------

#include "BleManager.hpp" // ради ESP_BT_FEATURES_ENABLED и общего Initialize()

#include <cstdint>
#include <string>
#include <vector>

// Одно найденное classic-устройство.
struct BtClassicDevice
{
    std::string address;  // "AA:BB:CC:DD:EE:FF"
    std::string name;     // имя из EIR/BDNAME, если было
    int rssi{0};
    uint32_t cod{0};      // Class of Device
};

class BtClassic
{
public:
    static BtClassic& GetInstance();

    // Поиск classic-устройств (BR/EDR inquiry). Результаты копятся, читаются
    // через GetDevices().
    void StartDiscovery();
    void StopDiscovery();
    bool IsDiscovering() const { return discovering_; }

    std::vector<BtClassicDevice> GetDevices() const;
    size_t GetDeviceCount() const;

    // A2DP-источник: подключиться к устройству и играть тон; стоп - отключиться.
    void A2dpConnect(const std::string& address);
    void A2dpStop();
    bool IsA2dpConnected() const { return a2dpConnected_; }
    std::string GetA2dpTarget() const;

    // Мостики для колбэков (реализация в .cpp, анонимный namespace).
    static void SetDiscovering(bool v) { GetInstance().discovering_ = v; }
    static void SetA2dpConnected(bool v) { GetInstance().a2dpConnected_ = v; }

private:
    BtClassic() = default;
    ~BtClassic() = default;
    BtClassic(const BtClassic&) = delete;
    BtClassic& operator=(const BtClassic&) = delete;

    void EnsureInit();

    bool initialized_{false};
    bool discovering_{false};
    bool a2dpConnected_{false};
};
