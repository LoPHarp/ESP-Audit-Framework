#include "NetScanner.hpp"

#include <esp_wifi.h>
#include <esp_wifi_default.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_log.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "lwip/sockets.h"

#include <cstring>
#include <cstdio>
#include <fcntl.h>
#include <errno.h>

namespace
{
    constexpr const char* kTag = "netscan";

    // Порты по умолчанию для port scan одного хоста (популярные сервисы).
    const uint16_t kDefaultPorts[] = {
        21, 22, 23, 25, 53, 80, 110, 135, 139, 143, 443, 445,
        554, 587, 993, 995, 1723, 3306, 3389, 5432, 5900, 8080, 8443
    };
    constexpr size_t kDefaultPortsCount = sizeof(kDefaultPorts) / sizeof(kDefaultPorts[0]);

    // Для host discovery пробуем эти порты на каждый адрес (жив ли хост).
    const uint16_t kDiscoveryPorts[] = { 80, 443 };
    constexpr size_t kDiscoveryPortsCount = sizeof(kDiscoveryPorts) / sizeof(kDiscoveryPorts[0]);

    std::string Ip4ToString(uint32_t addr)
    {
        // addr в "сетевом" порядке esp_ip4_addr_t: младший байт - первый октет.
        char buf[16];
        snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
                 (unsigned)(addr & 0xFF),
                 (unsigned)((addr >> 8) & 0xFF),
                 (unsigned)((addr >> 16) & 0xFF),
                 (unsigned)((addr >> 24) & 0xFF));
        return std::string(buf);
    }

    void WifiEventHandler(void*, esp_event_base_t base, int32_t id, void* data)
    {
        if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        {
            auto* event = static_cast<ip_event_got_ip_t*>(data);
            NetScanner::GetInstance().OnGotIp(event->ip_info.ip.addr,
                                              event->ip_info.gw.addr,
                                              event->ip_info.netmask.addr);
        }
        else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        {
            NetScanner::GetInstance().OnDisconnected();
        }
    }
}

NetScanner& NetScanner::GetInstance()
{
    static NetScanner instance;
    return instance;
}

void NetScanner::EnsureNetif()
{
    if (netifReady_) return;

    // STA-netif в core_application не создаётся (там чистый сниффинг без IP).
    // Создаём лениво здесь: он привязывается к уже поднятому WIFI_IF_STA.
    esp_netif_create_default_wifi_sta();

    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                        &WifiEventHandler, nullptr, nullptr);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                        &WifiEventHandler, nullptr, nullptr);
    netifReady_ = true;
}

void NetScanner::Connect(const std::string& ssid, const std::string& password)
{
    StopScan();
    EnsureNetif();

    {
        std::lock_guard<std::mutex> lk(mtx_);
        ssid_ = ssid;
        ip_ = gw_ = mask_ = 0;
        hostsUp_.clear();
        openPorts_.clear();
        portTarget_.clear();
    }

    wifi_config_t wc = {};
    strncpy(reinterpret_cast<char*>(wc.sta.ssid), ssid.c_str(), sizeof(wc.sta.ssid) - 1);
    strncpy(reinterpret_cast<char*>(wc.sta.password), password.c_str(), sizeof(wc.sta.password) - 1);
    // Разрешаем и открытые сети: без порога по authmode пустой пароль = open.
    wc.sta.threshold.authmode = WIFI_AUTH_OPEN;

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wc);

    state_.store(NetState::Connecting);
    esp_wifi_disconnect();
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK)
    {
        ESP_LOGE(kTag, "connect err=%d", (int)err);
        state_.store(NetState::Failed);
    }
}

void NetScanner::Disconnect()
{
    StopScan();
    esp_wifi_disconnect();
    state_.store(NetState::Idle);
    std::lock_guard<std::mutex> lk(mtx_);
    ip_ = gw_ = mask_ = 0;
}

void NetScanner::OnGotIp(uint32_t ip, uint32_t gw, uint32_t mask)
{
    {
        std::lock_guard<std::mutex> lk(mtx_);
        ip_ = ip;
        gw_ = gw;
        mask_ = mask;
    }
    state_.store(NetState::Connected);
    ESP_LOGI(kTag, "got ip %s", Ip4ToString(ip).c_str());
}

void NetScanner::OnDisconnected()
{
    // Если мы сами ещё "подключены"/"подключаемся" - значит сеть отвалилась
    // или пароль неверный. Idle не трогаем (это штатный Disconnect).
    NetState s = state_.load();
    if (s == NetState::Connecting || s == NetState::Connected)
    {
        state_.store(NetState::Failed);
    }
}

NetScanner::ConnInfo NetScanner::GetConnInfo() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    ConnInfo info;
    info.ssid = ssid_;
    info.ip = ip_ ? Ip4ToString(ip_) : std::string();
    info.gateway = gw_ ? Ip4ToString(gw_) : std::string();
    info.netmask = mask_ ? Ip4ToString(mask_) : std::string();
    return info;
}

void NetScanner::GetScanProgress(uint32_t& done, uint32_t& total) const
{
    done = scanDone_.load();
    total = scanTotal_.load();
}

std::vector<NetHost> NetScanner::GetHostsUp() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return hostsUp_;
}

std::string NetScanner::GetPortScanTarget() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return portTarget_;
}

std::vector<uint16_t> NetScanner::GetOpenPorts() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return openPorts_;
}

NetScanner::Probe NetScanner::ProbePort(uint32_t ipBE, uint16_t port, int timeoutMs)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return Probe::Timeout;

    // Неблокирующий connect + select: только так можно задать короткий таймаут,
    // а не ждать системные ~75 c на закрытый порт.
    int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = lwip_htons(port);
    addr.sin_addr.s_addr = ipBE;

    int r = connect(s, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr));
    if (r == 0)
    {
        close(s);
        return Probe::Open; // мгновенно подключились
    }
    if (errno != EINPROGRESS)
    {
        // Чаще всего ECONNREFUSED - порт закрыт, но ХОСТ ЖИВ.
        Probe p = (errno == ECONNREFUSED) ? Probe::Closed : Probe::Timeout;
        close(s);
        return p;
    }

    fd_set wset;
    FD_ZERO(&wset);
    FD_SET(s, &wset);
    struct timeval tv;
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;

    r = select(s + 1, nullptr, &wset, nullptr, &tv);
    if (r <= 0)
    {
        close(s);
        return Probe::Timeout; // не ответил вовремя
    }

    int soErr = 0;
    socklen_t len = sizeof(soErr);
    getsockopt(s, SOL_SOCKET, SO_ERROR, &soErr, &len);
    close(s);

    if (soErr == 0) return Probe::Open;
    if (soErr == ECONNREFUSED) return Probe::Closed;
    return Probe::Timeout;
}

void NetScanner::ScanHosts()
{
    if (state_.load() != NetState::Connected) return;
    if (scanning_.exchange(true)) return; // уже идёт скан

    stopReq_.store(false);
    scanDone_.store(0);
    scanTotal_.store(254);
    {
        std::lock_guard<std::mutex> lk(mtx_);
        hostsUp_.clear();
    }
    xTaskCreate(HostScanTask, "net_hostscan", 4096, this, 4, nullptr);
}

void NetScanner::HostScanTask(void* arg)
{
    auto* self = static_cast<NetScanner*>(arg);

    uint32_t ip, mask;
    {
        std::lock_guard<std::mutex> lk(self->mtx_);
        ip = self->ip_;
        mask = self->mask_;
    }

    // Работаем по /24 вокруг нашего адреса: сеть = наш адрес с обнулённым
    // последним октетом, перебираем хосты .1 .. .254 (кроме себя).
    uint32_t netBase = ip & 0x00FFFFFF; // младшие 3 октета (сеть для /24)
    uint8_t selfOctet = static_cast<uint8_t>((ip >> 24) & 0xFF);
    (void)mask;

    for (uint32_t host = 1; host <= 254 && !self->stopReq_.load(); ++host)
    {
        self->scanDone_.store(host);
        if (static_cast<uint8_t>(host) == selfOctet) continue;

        uint32_t target = netBase | (host << 24);
        bool up = false;
        for (size_t i = 0; i < kDiscoveryPortsCount && !up; ++i)
        {
            Probe p = ProbePort(target, kDiscoveryPorts[i], 110);
            if (p == Probe::Open || p == Probe::Closed) up = true;
        }

        if (up)
        {
            std::lock_guard<std::mutex> lk(self->mtx_);
            self->hostsUp_.push_back(NetHost{ Ip4ToString(target) });
        }
    }

    self->scanDone_.store(self->scanTotal_.load());
    self->scanning_.store(false);
    vTaskDelete(nullptr);
}

void NetScanner::ScanPorts(const std::string& ip, const std::vector<uint16_t>& ports)
{
    if (state_.load() != NetState::Connected) return;
    if (scanning_.exchange(true)) return;

    stopReq_.store(false);
    {
        std::lock_guard<std::mutex> lk(mtx_);
        portTarget_ = ip;
        openPorts_.clear();
        pendingPorts_.clear();
        if (ports.empty())
            pendingPorts_.assign(kDefaultPorts, kDefaultPorts + kDefaultPortsCount);
        else
            pendingPorts_ = ports;
    }
    scanDone_.store(0);
    scanTotal_.store(static_cast<uint32_t>(ports.empty() ? kDefaultPortsCount : ports.size()));
    xTaskCreate(PortScanTask, "net_portscan", 4096, this, 4, nullptr);
}

void NetScanner::PortScanTask(void* arg)
{
    auto* self = static_cast<NetScanner*>(arg);

    std::string target;
    std::vector<uint16_t> ports;
    {
        std::lock_guard<std::mutex> lk(self->mtx_);
        target = self->portTarget_;
        ports = self->pendingPorts_;
    }

    uint32_t ipBE = 0;
    ipBE = inet_addr(target.c_str()); // "a.b.c.d" -> сетевой u32 (как s_addr)
    if (ipBE == INADDR_NONE)
    {
        self->scanning_.store(false);
        vTaskDelete(nullptr);
        return;
    }

    for (size_t i = 0; i < ports.size() && !self->stopReq_.load(); ++i)
    {
        self->scanDone_.store(static_cast<uint32_t>(i + 1));
        Probe p = ProbePort(ipBE, ports[i], 280);
        if (p == Probe::Open)
        {
            std::lock_guard<std::mutex> lk(self->mtx_);
            self->openPorts_.push_back(ports[i]);
        }
    }

    self->scanning_.store(false);
    vTaskDelete(nullptr);
}

void NetScanner::StopScan()
{
    stopReq_.store(true);
    // Ждём, пока задача увидит флаг и выйдет (она короткая, пробы по ~0.1-0.3 c).
    for (int i = 0; i < 60 && scanning_.load(); ++i)
        vTaskDelay(pdMS_TO_TICKS(50));
    stopReq_.store(false);
}
