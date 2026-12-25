#pragma once

// ---------------------------------------------------------------------------
// NetScanner: "зайти в Wi-Fi и просканировать сеть изнутри".
//
// Это противоположная сторона всего остального в прошивке: обычно плата сидит
// в promiscuous и слушает эфир (никуда не подключаясь). Здесь же она реально
// АССОЦИИРУЕТСЯ с указанной сетью (как обычный клиент, STA + DHCP), получает IP,
// и дальше изнутри сети делает:
//   - host discovery: перебор /24 подсети TCP-пробами (кто отвечает - тот жив);
//   - port scan: по выбранному IP перебор списка портов (open / closed).
//
// Поэтому режимы взаимоисключающие: перед Connect() хост-команда гасит все
// атаки и сниффер (promiscuous несовместим с нормальной работой стека IP).
// Снова включить скан эфира можно после Disconnect() командой scan_start.
//
// Сетевой интерфейс STA (esp_netif_create_default_wifi_sta) в core_application
// не создаётся (он там не нужен для чистого сниффинга), поэтому создаём его
// лениво здесь при первом Connect и больше не удаляем.
// ---------------------------------------------------------------------------

#include <cstdint>
#include <string>
#include <vector>
#include <mutex>
#include <atomic>

enum class NetState
{
    Idle,        // не подключены
    Connecting,  // идёт ассоциация/DHCP
    Connected,   // есть IP
    Failed       // не удалось подключиться (неверный пароль/нет сети)
};

// Один живой хост, найденный при host discovery.
struct NetHost
{
    std::string ip;
};

class NetScanner
{
public:
    static NetScanner& GetInstance();

    // Подключиться к сети как обычный клиент. Асинхронно: состояние меняется
    // в обработчике событий Wi-Fi (Connecting -> Connected/Failed).
    void Connect(const std::string& ssid, const std::string& password);

    // Отключиться от сети и перейти в Idle. Радио остаётся в STA, но без
    // ассоциации - можно заново запускать сниффер.
    void Disconnect();

    // Host discovery по своей /24 подсети (TCP-проба discoveryPort на каждый
    // адрес). Запускает фоновую задачу; результаты копятся в hostsUp_.
    void ScanHosts();

    // Port scan одного хоста. ports пустой -> встроенный список популярных портов.
    void ScanPorts(const std::string& ip, const std::vector<uint16_t>& ports);

    // Прервать текущий скан (host или port).
    void StopScan();

    NetState GetState() const { return state_.load(); }
    bool IsScanning() const { return scanning_.load(); }

    // Снимок состояния подключения (строки адресов).
    struct ConnInfo
    {
        std::string ssid;
        std::string ip;
        std::string gateway;
        std::string netmask;
    };
    ConnInfo GetConnInfo() const;

    // Прогресс текущего скана (сколько адресов/портов проверено из скольких).
    void GetScanProgress(uint32_t& done, uint32_t& total) const;

    // Снимок найденных живых хостов.
    std::vector<NetHost> GetHostsUp() const;

    // Результат последнего port scan: IP цели + открытые порты.
    std::string GetPortScanTarget() const;
    std::vector<uint16_t> GetOpenPorts() const;

    // Вызывается из обработчика событий (внутреннее).
    void OnGotIp(uint32_t ip, uint32_t gw, uint32_t mask);
    void OnDisconnected();

private:
    NetScanner() = default;
    ~NetScanner() = default;
    NetScanner(const NetScanner&) = delete;
    NetScanner& operator=(const NetScanner&) = delete;

    void EnsureNetif();
    static void HostScanTask(void* arg);
    static void PortScanTask(void* arg);

    // TCP-проба одного порта. timeoutMs - сколько ждать ответа.
    enum class Probe { Open, Closed, Timeout };
    static Probe ProbePort(uint32_t ipBE, uint16_t port, int timeoutMs);

    std::atomic<NetState> state_{NetState::Idle};
    std::atomic<bool> scanning_{false};
    std::atomic<bool> stopReq_{false};

    bool netifReady_{false};

    mutable std::mutex mtx_;
    std::string ssid_;
    uint32_t ip_{0};
    uint32_t gw_{0};
    uint32_t mask_{0};

    std::vector<NetHost> hostsUp_;
    std::string portTarget_;
    std::vector<uint16_t> openPorts_;
    std::vector<uint16_t> pendingPorts_; // список портов для ближайшего port scan

    std::atomic<uint32_t> scanDone_{0};
    std::atomic<uint32_t> scanTotal_{0};

    void* taskHandle_{nullptr};
};
