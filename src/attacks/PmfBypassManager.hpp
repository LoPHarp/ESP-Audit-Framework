#pragma once

#include "../sniffer/sniffer.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <string>

// Обход PMF (802.11w) через связку SA-Query + Quiet DoS.
//
// Идея: шлём точке доступа поддельный (неподписанный) Reassociation Request
// от имени MAC-адреса уже подключённого клиента. У AP с PMF на такой запрос
// нет оснований сразу поверить - корректная реализация должна запустить
// процедуру SA Query (переспросить у настоящего клиента, жив ли он, по
// защищённому каналу) и не рвать существующую сессию, пока не получит ответ
// или не истечёт таймаут. Параллельно мы заливаем эфир поддельными beacon-
// кадрами, выдающими себя за эту же точку доступа, с элементом Quiet
// (максимальная длительность) - цель в том, чтобы настоящий клиент решил,
// что эфир "затихает" по команде AP, и не ответил на SA Query в срок. Если
// это получается, AP по таймауту считает клиента недоступным и сбрасывает
// его сессию - то есть DoS, несмотря на PMF.
//
// Поведение зависит от конкретной реализации AP: часть точек доступа вообще
// игнорирует неподписанный reassoc от уже ассоциированного клиента, часть
// запускает SA Query как положено. Код даёт ESP32 всё, что в его силах
// (оба кадра - Management, уже проверенного типа), дальше - вопрос к
// конкретному железу AP.
class PmfBypassManager
{
public:
    static PmfBypassManager& GetInstance();

    // quietDurationTu - длительность элемента Quiet в TU (1 TU = 1024 мкс).
    // Максимум поля - 0xFFFF (65535 TU, ~67.1 сек); по умолчанию используется
    // именно максимум, но хост может задать любое меньшее значение.
    void Start(const MacAddress& apMac, std::string_view ssid, const MacAddress& clientMac, uint8_t channel,
               uint16_t quietDurationTu = 0xFFFF);
    void Stop();
    bool IsActive() const { return isActive_.load(); }

    uint32_t GetPacketsSent() const { return packetsSent_.load(); }
    uint8_t GetTargetChannel() const { return targetChannel_; }
    const MacAddress& GetTargetAp() const { return targetAp_; }
    uint16_t GetQuietDurationTu() const { return quietDurationTu_; }

private:
    PmfBypassManager() = default;
    ~PmfBypassManager() = default;

    PmfBypassManager(const PmfBypassManager&) = delete;
    PmfBypassManager& operator=(const PmfBypassManager&) = delete;

    static void AttackTask(void* arg);
    void SendSpoofedReassocRequest(const MacAddress& apMac, const MacAddress& clientMac);
    void SendQuietBeacon(const MacAddress& apMac, std::string_view ssid, uint8_t channel);

    std::atomic<bool> isActive_{false};
    MacAddress targetAp_;
    MacAddress targetClient_;
    std::string targetSsid_;
    uint8_t targetChannel_{1};
    uint16_t quietDurationTu_{0xFFFF};
    TaskHandle_t attackTaskHandle_{nullptr};

    std::atomic<uint32_t> packetsSent_{0};
};
