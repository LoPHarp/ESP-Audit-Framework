#include "wifi_sniffer.hpp"
#include "../storage/AccessPointManager.hpp"
#include "../attacks/DeauthManager.hpp"
#include "../attacks/HandshakeCatcher.hpp"
#include "../attacks/BeaconSpamManager.hpp"
#include "../attacks/PmkidManager.hpp"
#include "../attacks/PmfBypassManager.hpp"
#include "../attacks/IgtkReplayManager.hpp"

#include <iostream>
#include <cstring>

using namespace std;

WifiSniffer& WifiSniffer::GetInstance()
{
    static WifiSniffer instance;
    return instance;
}

void WifiSniffer::Start()
{
    if (isRunning_) return;
    isRunning_ = true;

    ResetAirStats();
    ClearProbes();

    wifi_promiscuous_filter_t filter = {};
    filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&filter);

    esp_wifi_set_promiscuous_rx_cb(promiscuous_rx_cb);
    esp_wifi_set_promiscuous(true);

    xTaskCreate(HopperTask, "HopperTask", 2048, this, 1, &hopperTaskHandle_);
}

void WifiSniffer::Stop()
{
    if (!isRunning_) return;
    isRunning_ = false;

    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);

    if (hopperTaskHandle_ != nullptr)
    {
        vTaskDelete(hopperTaskHandle_);
        hopperTaskHandle_ = nullptr;
    }
}

void WifiSniffer::promiscuous_rx_cb(void* buf, wifi_promiscuous_pkt_type_t type)
{
    if(type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA)
        return;

//#ifdef __ZAGLUSHKA__
    auto* pkt = reinterpret_cast<wifi_promiscuous_pkt_t*>(buf);
    span<const uint8_t> payload(pkt->payload, pkt->rx_ctrl.sig_len);

    // --- Счётчики эфира (для «Анализа эфира» в GUI) ---
    {
        WifiSniffer& self = GetInstance();
        self.airTotal_.fetch_add(1, std::memory_order_relaxed);
        if (type == WIFI_PKT_MGMT)
        {
            self.airMgmt_.fetch_add(1, std::memory_order_relaxed);
            if (payload.size() >= 1)
            {
                uint8_t st = (payload[0] >> 4) & 0x0F;
                if (st == 8)       self.airBeacon_.fetch_add(1, std::memory_order_relaxed);
                else if (st == 4)  self.airProbeReq_.fetch_add(1, std::memory_order_relaxed);
                else if (st == 12) self.airDeauth_.fetch_add(1, std::memory_order_relaxed);
                else if (st == 10) self.airDisassoc_.fetch_add(1, std::memory_order_relaxed);
            }
        }
        else if (type == WIFI_PKT_DATA)
        {
            self.airData_.fetch_add(1, std::memory_order_relaxed);
        }
    }

    if (type == WIFI_PKT_MGMT)
    {
        // Отдельно от обычного разбора (Beacon/Probe/Data) - ищем защищённые
        // broadcast-кадры деаутентификации/disassociation для IGTK replay.
        IgtkReplayManager::GetInstance().ProcessManagementFrame(payload);
    }

    auto result = FrameParser::Parse(payload, pkt->rx_ctrl.rssi);
    
    if(result)
    {
        auto& frameVariant = result.value();
        
        if (auto* beacon = std::get_if<BeaconFrame>(&frameVariant))
        {
            if (beacon->ssid[0] != '\0') 
            {
                AccessPointManager::GetInstance().AddOrUpdateAP(beacon->base.bssid, beacon->ssid, beacon->base.rssi, beacon->channel, beacon->security);
            }
        }
        else if (auto* data = std::get_if<DataFrame>(&frameVariant))
        {
            AccessPointManager::GetInstance().AddOrUpdateStation(data->base.source, data->base.bssid, data->base.rssi);

            if (data->hasEapol)
            {
                HandshakeCatcher::GetInstance().ProcessEapolPacket(payload);
            }
        }
        else if (auto* probe = std::get_if<ProbeRequestFrame>(&frameVariant))
        {
            // Направленный probe-request с именем сети = устройство ищет известную
            // ему сеть. Собираем в харвест (PNL-разведка / вардрайвинг).
            if (probe->ssid[0] != '\0')
                GetInstance().AddProbe(probe->base.source, probe->ssid, probe->base.rssi);
        }
    }
//#endif
}

void WifiSniffer::SetChannelMask(uint16_t mask)
{
    channelMask_.store(mask == 0 ? kAllChannelsMask : mask);
}

WifiSniffer::AirStats WifiSniffer::GetAirStats() const
{
    AirStats s;
    s.total    = airTotal_.load(std::memory_order_relaxed);
    s.mgmt     = airMgmt_.load(std::memory_order_relaxed);
    s.data     = airData_.load(std::memory_order_relaxed);
    s.beacon   = airBeacon_.load(std::memory_order_relaxed);
    s.probeReq = airProbeReq_.load(std::memory_order_relaxed);
    s.deauth   = airDeauth_.load(std::memory_order_relaxed);
    s.disassoc = airDisassoc_.load(std::memory_order_relaxed);
    return s;
}

void WifiSniffer::ResetAirStats()
{
    airTotal_.store(0, std::memory_order_relaxed);
    airMgmt_.store(0, std::memory_order_relaxed);
    airData_.store(0, std::memory_order_relaxed);
    airBeacon_.store(0, std::memory_order_relaxed);
    airProbeReq_.store(0, std::memory_order_relaxed);
    airDeauth_.store(0, std::memory_order_relaxed);
    airDisassoc_.store(0, std::memory_order_relaxed);
}

void WifiSniffer::AddProbe(const MacAddress& mac, const char* ssid, int8_t rssi)
{
    if (ssid == nullptr || ssid[0] == '\0') return;

    std::lock_guard<std::mutex> lock(probesMutex_);
    for (auto& e : probes_)
    {
        if (e.mac == mac && std::strncmp(e.ssid, ssid, sizeof(e.ssid)) == 0)
        {
            e.rssi = rssi;
            e.count++;
            return;
        }
    }
    if (probes_.size() >= kMaxProbes) return; // не растём бесконечно

    ProbeEntry entry{};
    entry.mac = mac;
    std::strncpy(entry.ssid, ssid, sizeof(entry.ssid) - 1);
    entry.ssid[sizeof(entry.ssid) - 1] = '\0';
    entry.rssi = rssi;
    entry.count = 1;
    probes_.push_back(entry);
}

std::vector<WifiSniffer::ProbeEntry> WifiSniffer::GetProbes() const
{
    std::lock_guard<std::mutex> lock(probesMutex_);
    return probes_;
}

void WifiSniffer::ClearProbes()
{
    std::lock_guard<std::mutex> lock(probesMutex_);
    probes_.clear();
}

// Возвращает ближайший включённый в маске канал после afterChannel (с circular
// переходом через 13->1). Если в маске вообще нет включённых битов (не должно
// происходить - SetChannelMask подменяет 0 на kAllChannelsMask), возвращает 1.
uint8_t WifiSniffer::NextEnabledChannel(uint8_t afterChannel, uint16_t mask)
{
    for (uint8_t i = 1; i <= 13; ++i)
    {
        uint8_t candidate = afterChannel + i;
        if (candidate > 13) candidate -= 13;
        if (mask & (1u << (candidate - 1))) return candidate;
    }
    return 1;
}

void WifiSniffer::HopperTask(void* arg)
{
    WifiSniffer* self = static_cast<WifiSniffer*>(arg);
    uint8_t channel = 1;
    while (true)
    {
        bool lockChannel = false;

        auto deauthMode = DeauthManager::GetInstance().GetCurrentMode();
        if (DeauthManager::GetInstance().IsActive() && deauthMode != AttackMode::GlobalSpam)
            lockChannel = true;

        if (BeaconSpamManager::GetInstance().IsActive() && BeaconSpamManager::GetInstance().GetTargetChannel() != BEACON_SPAM_HOPPING)
            lockChannel = true;

        if (PmkidManager::GetInstance().IsActive())
            lockChannel = true;

        if (PmfBypassManager::GetInstance().IsActive())
            lockChannel = true;

        if (!lockChannel)
        {
            channel = NextEnabledChannel(channel, self->channelMask_.load());
            esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
        }

        vTaskDelay(pdMS_TO_TICKS(150));
    }
}