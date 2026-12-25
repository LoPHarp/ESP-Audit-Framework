#pragma once
#include "frame_parser.hpp"

#include "esp_wifi.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <cstdint>
#include <vector>
#include <mutex>

// Бит (N-1) соответствует каналу N (каналы 1..13). Значение по умолчанию -
// все биты 1..13 включены, то есть прежнее поведение (перебор всех каналов).
constexpr uint16_t kAllChannelsMask = 0x1FFF;

class WifiSniffer
{
public:
    static WifiSniffer& GetInstance();

    void Start();
    void Stop();

    // Ограничивает перебор каналов хоппером подмножеством 1..13 (например,
    // только каналом конкретной цели). Пустая маска (0) трактуется как "все".
    void SetChannelMask(uint16_t mask);
    uint16_t GetChannelMask() const { return channelMask_.load(); }
    bool IsRunning() const { return isRunning_; }

    // Счётчики принятых кадров по типам - для «Анализа эфира» в GUI. Растут,
    // пока включён promiscuous (идёт скан). Хост берёт их из телеметрии и сам
    // считает кадры/сек, диффая air_total между снимками. Сбрасываются на Start().
    struct AirStats
    {
        uint32_t total;
        uint32_t mgmt;
        uint32_t data;
        uint32_t beacon;
        uint32_t probeReq;
        uint32_t deauth;
        uint32_t disassoc;
    };
    AirStats GetAirStats() const;
    void ResetAirStats();

    // Probe-request харвест: имена сетей, которые ищут окружающие устройства
    // (их список предпочитаемых сетей, PNL). Накапливается, пока идёт скан.
    struct ProbeEntry
    {
        MacAddress mac;
        char ssid[33];
        int8_t rssi;
        uint32_t count;
    };
    void AddProbe(const MacAddress& mac, const char* ssid, int8_t rssi);
    std::vector<ProbeEntry> GetProbes() const;
    void ClearProbes();

private:
    WifiSniffer() = default;
    ~WifiSniffer() = default;

    WifiSniffer(const WifiSniffer&) = delete;
    WifiSniffer& operator=(const WifiSniffer&) = delete;

    static void promiscuous_rx_cb(void* buf, wifi_promiscuous_pkt_type_t type);
    static void HopperTask(void* arg);
    static uint8_t NextEnabledChannel(uint8_t afterChannel, uint16_t mask);

    TaskHandle_t hopperTaskHandle_ = nullptr;
    bool isRunning_ = false;
    std::atomic<uint16_t> channelMask_{kAllChannelsMask};

    // Счётчики эфира (атомарны - пишутся из callback promiscuous, читаются из
    // задачи телеметрии).
    std::atomic<uint32_t> airTotal_{0};
    std::atomic<uint32_t> airMgmt_{0};
    std::atomic<uint32_t> airData_{0};
    std::atomic<uint32_t> airBeacon_{0};
    std::atomic<uint32_t> airProbeReq_{0};
    std::atomic<uint32_t> airDeauth_{0};
    std::atomic<uint32_t> airDisassoc_{0};

    // Харвест probe-запросов (пишется из callback, читается из задачи телеметрии).
    mutable std::mutex probesMutex_;
    std::vector<ProbeEntry> probes_;
    static constexpr size_t kMaxProbes = 128;
};