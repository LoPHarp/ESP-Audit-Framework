#pragma once

// ---------------------------------------------------------------------------
// EvilTwin: поднимает открытую точку доступа с ЧУЖИМ (указанным) именем сети +
// captive-портал. Классический аудит-сценарий "rogue AP": проверка, уведут ли
// пользователи в сеть-двойник и введут ли там свои данные. Применять ТОЛЬКО к
// своим сетям / с согласия владельца - как и все остальные функции устройства.
//
// Состав:
//   - SoftAP (открытая сеть, заданный SSID и канал), адрес шлюза 192.168.4.1;
//   - DNS-перехват: UDP:53 отвечает на ЛЮБОЙ запрос адресом нашего шлюза, чтобы
//     телефон/ноутбук сам открыл окно портала (captive-portal detection);
//   - HTTP-портал (esp_http_server): страница "входа", данные формы (логин/
//     пароль) сохраняются и отдаются на хост сообщением portal_cred.
//
// Режим взаимоисключающий со сниффером/атаками (там STA+promiscuous, тут AP),
// поэтому хост-команда перед стартом гасит их. После Stop радио возвращается
// в STA.
// ---------------------------------------------------------------------------

#include <cstdint>
#include <string>
#include <vector>
#include <mutex>
#include <atomic>

// Один перехваченный ввод с портала.
struct PortalCred
{
    std::string user;
    std::string pass;
    std::string raw;   // сырое тело формы (на случай нестандартных полей)
};

class EvilTwin
{
public:
    static EvilTwin& GetInstance();

    // Поднять двойник: ssid - имя сети, channel 1..13.
    void Start(const std::string& ssid, uint8_t channel);

    // Опустить портал/AP и вернуть радио в STA.
    void Stop();

    bool IsActive() const { return active_.load(); }
    std::string GetSsid() const;
    uint8_t GetChannel() const { return channel_; }

    // Сколько клиентов сейчас ассоциировано с нашим AP.
    int GetClientCount() const;

    // Снимок перехваченных вводов.
    std::vector<PortalCred> GetCreds() const;
    size_t GetCredCount() const;

    // Внутреннее: вызывается из HTTP-обработчика при приёме формы.
    void AddCred(const PortalCred& c);

private:
    EvilTwin() = default;
    ~EvilTwin() = default;
    EvilTwin(const EvilTwin&) = delete;
    EvilTwin& operator=(const EvilTwin&) = delete;

    void EnsureNetif();
    void StartHttp();
    void StopHttp();
    static void DnsTask(void* arg);

    std::atomic<bool> active_{false};
    bool netifReady_{false};
    uint8_t channel_{1};

    mutable std::mutex mtx_;
    std::string ssid_;
    std::vector<PortalCred> creds_;

    void* httpHandle_{nullptr};
    std::atomic<bool> dnsRun_{false};
    void* dnsTaskHandle_{nullptr};
};
