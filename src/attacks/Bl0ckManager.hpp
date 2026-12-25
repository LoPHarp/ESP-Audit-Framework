#pragma once

#include "../sniffer/sniffer.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>

// Bl0ck (CVE-2022-32666): паралич 802.11-соединений через поддельные
// control-кадры Block Ack Request / Block Ack. Эти кадры не входят в
// область действия 802.11w (PMF) и WPA3, поэтому атака работает даже
// по целям, на которые не действует deauth/beacon-spam из-за PMF.
//
// ОТКЛЮЧЕНО: проверено на реальном железе (2026-11-20) - закрытый
// Wi-Fi-драйвер ESP32 отклоняет control-кадры в esp_wifi_80211_tx
// ("unsupport frame type: 490", см. лог watchdog/pio device monitor).
// Это ограничение чипа/SDK, а не баг прошивки - esp_wifi_80211_tx
// поддерживает только management-кадры. Код оставлен как
// задокументированная попытка; команды bl0ck_start/bl0ck_stop
// в SerialProtocol скомпилированы под этим флагом и выключены.
#define BL0CK_ATTACK_ENABLED 0

enum class Bl0ckMode
{
    None,
    SingleTarget,     // Bl0ck I: точечный сбой окна переупорядочивания у одной цели (AP или клиент)
    GlobalParalysis    // Bl0ck II: BA-кадры со случайного MAC на адрес AP - паралич всех его клиентов сразу
};

class Bl0ckManager
{
public:
    static Bl0ckManager& GetInstance();

    // Отправляет один поддельный BAR (Block Ack Request) кадр с произвольным SSN.
    void SendBarFrame(const MacAddress& dest, const MacAddress& src);
    // Отправляет один поддельный BA (Block Ack) кадр: FN=4, случайный SSN, случайный 64-битный битмап.
    void SendBaFrame(const MacAddress& dest, const MacAddress& src);

    void Start(Bl0ckMode mode, const MacAddress& targetMac, uint8_t channel = 1);
    void Stop();
    bool IsActive() const { return isAttacking_.load(); }

    uint32_t GetPacketsSent() const { return packetsSent_.load(); }
    Bl0ckMode GetCurrentMode() const { return currentMode_; }
    uint8_t GetTargetChannel() const { return targetChannel_; }

private:
    Bl0ckManager() = default;
    ~Bl0ckManager() = default;

    Bl0ckManager(const Bl0ckManager&) = delete;
    Bl0ckManager& operator=(const Bl0ckManager&) = delete;

    static void AttackTask(void* arg);
    static MacAddress RandomMac();

    std::atomic<bool> isAttacking_{false};
    Bl0ckMode currentMode_{Bl0ckMode::None};
    MacAddress targetMac_;
    uint8_t targetChannel_{1};
    TaskHandle_t attackTaskHandle_{nullptr};

    std::atomic<uint32_t> packetsSent_{0};
    bool firstFrameLogged_{false}; // один раз после Start() логируем esp_err_t первого кадра
};
