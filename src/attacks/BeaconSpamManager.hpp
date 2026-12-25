#pragma once

#include "../sniffer/sniffer.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <string>
#include <string_view>
#include <vector>

constexpr uint8_t BEACON_SPAM_HOPPING = 0;

// SSID по умолчанию, если хост не прислал свой - выглядит как диагностическое
// сообщение самой точки доступа, а не как обычная сеть.
constexpr const char* kDefaultBeaconSsid = "ERROR_0x8007045A";

class BeaconSpamManager
{
public:
    static BeaconSpamManager& GetInstance();

    // ssidTemplate - имя сети; пустая строка = использовать kDefaultBeaconSsid.
    // appendCounter - добавлять ли "_N" в конец имени для каждого нового кадра
    // (чтобы выглядело как много разных поддельных точек, как раньше).
    void Start(uint8_t channel = BEACON_SPAM_HOPPING, std::string_view ssidTemplate = "", bool appendCounter = true);
    void Stop();

    bool IsActive() const;
    uint32_t GetPacketsSent() const;
    uint8_t GetTargetChannel() const;

    // Готовый список имён от хоста (генератор SSID в GUI). Если список непустой,
    // следующий Start() вещает имена из него по кругу (без счётчика _N); если
    // пустой - прежнее поведение (ssidTemplate + опциональный счётчик).
    // Список набирается по одному имени (ограничение буфера строки UART) и
    // применяется снимком в момент Start(), поэтому менять его во время активного
    // вещания безопасно - изменения подхватятся при следующем запуске.
    void ClearSsidList();
    void AddSsid(std::string_view ssid);
    size_t GetSsidListSize() const;

private:
    BeaconSpamManager() = default;
    ~BeaconSpamManager() = default;

    BeaconSpamManager(const BeaconSpamManager&) = delete;
    BeaconSpamManager& operator=(const BeaconSpamManager&) = delete;

    static void SpamTask(void* arg);
    void SendFakeBeacon(std::string_view ssid, const MacAddress& bssid, uint8_t channel);

    std::atomic<bool> isActive_{false};
    std::atomic<uint32_t> packetsSent_{0};
    uint8_t targetChannel_{BEACON_SPAM_HOPPING};
    uint8_t currentHoppingChannel_{1}; // Для отслеживания текущего канала в режиме Hopping
    TaskHandle_t spamTaskHandle_{nullptr};
    std::string ssidTemplate_{kDefaultBeaconSsid};
    bool appendCounter_{true};
    std::vector<std::string> ssidListPending_; // набирается по serial (clear/add)
    std::vector<std::string> activeSsidList_;  // снимок, который читает SpamTask
};