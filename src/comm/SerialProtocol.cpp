#include "SerialProtocol.hpp"

#include "../sniffer/sniffer.hpp"
#include "../sniffer/wifi_sniffer.hpp"
#include "../storage/AccessPointManager.hpp"
#include "../attacks/DeauthManager.hpp"
#include "../attacks/BeaconSpamManager.hpp"
#include "../attacks/PmkidManager.hpp"
#include "../attacks/Bl0ckManager.hpp"
#include "../attacks/HandshakeCatcher.hpp"
#include "../attacks/PmfBypassManager.hpp"
#include "../attacks/IgtkReplayManager.hpp"
#include "../attacks/BleManager.hpp"
#include "../attacks/BtClassic.hpp"
#include "../net/NetScanner.hpp"
#include "../net/EvilTwin.hpp"

#include <driver/uart.h>
#include <driver/uart_vfs.h>

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <string>

using namespace std;

// ---------------------------------------------------------------------------
// JsonFields: доступ к уже разобранным полям команды
// ---------------------------------------------------------------------------

bool JsonFields::Has(const string& key) const
{
    return values.count(key) != 0;
}

string JsonFields::GetString(const string& key, const string& def) const
{
    auto it = values.find(key);
    return it != values.end() ? it->second : def;
}

long JsonFields::GetInt(const string& key, long def) const
{
    auto it = values.find(key);
    if (it == values.end()) return def;
    return strtol(it->second.c_str(), nullptr, 10);
}

bool JsonFields::GetBool(const string& key, bool def) const
{
    auto it = values.find(key);
    if (it == values.end()) return def;
    return it->second == "true";
}

namespace
{
    constexpr size_t kRxLineBufSize = 512;

    AttackMode ParseAttackMode(const string& mode)
    {
        if (mode == "single") return AttackMode::SingleTarget;
        if (mode == "broadcast_ap") return AttackMode::BroadcastAP;
        if (mode == "spam_target") return AttackMode::SpamTarget;
        if (mode == "spam_ap") return AttackMode::SpamAP;
        if (mode == "global") return AttackMode::GlobalSpam;
        return AttackMode::None;
    }

    const char* AttackModeToString(AttackMode mode)
    {
        switch (mode)
        {
            case AttackMode::SingleTarget: return "single";
            case AttackMode::BroadcastAP:  return "broadcast_ap";
            case AttackMode::SpamTarget:   return "spam_target";
            case AttackMode::SpamAP:       return "spam_ap";
            case AttackMode::GlobalSpam:   return "global";
            default:                       return "none";
        }
    }

#if BL0CK_ATTACK_ENABLED
    Bl0ckMode ParseBl0ckMode(const string& mode)
    {
        if (mode == "single") return Bl0ckMode::SingleTarget;
        if (mode == "global") return Bl0ckMode::GlobalParalysis;
        return Bl0ckMode::None;
    }

    const char* Bl0ckModeToString(Bl0ckMode mode)
    {
        switch (mode)
        {
            case Bl0ckMode::SingleTarget:    return "single";
            case Bl0ckMode::GlobalParalysis: return "global";
            default:                         return "none";
        }
    }
#endif

    // Разбирает ОДИН плоский JSON-объект вида {"a":"x","b":5,"c":true}.
    // Вложенные объекты/массивы не поддерживаются - в командах хоста их нет.
    bool ParseJsonObject(const string& text, JsonFields& out)
    {
        size_t pos = text.find('{');
        size_t end = text.rfind('}');
        if (pos == string::npos || end == string::npos || end <= pos) return false;
        pos++;

        while (pos < end)
        {
            while (pos < end && (isspace((unsigned char)text[pos]) || text[pos] == ',')) pos++;
            if (pos >= end) break;

            if (text[pos] != '"') return false; // ключ всегда строка в кавычках
            pos++;
            string key;
            while (pos < end && text[pos] != '"')
            {
                if (text[pos] == '\\' && pos + 1 < end) { pos++; key += text[pos]; }
                else key += text[pos];
                pos++;
            }
            pos++; // закрывающая кавычка ключа

            while (pos < end && (isspace((unsigned char)text[pos]) || text[pos] == ':')) pos++;

            string value;
            if (pos < end && text[pos] == '"')
            {
                pos++;
                while (pos < end && text[pos] != '"')
                {
                    if (text[pos] == '\\' && pos + 1 < end)
                    {
                        pos++;
                        switch (text[pos])
                        {
                            case 'n': value += '\n'; break;
                            case 't': value += '\t'; break;
                            case 'r': value += '\r'; break;
                            case '"': value += '"'; break;
                            case '\\': value += '\\'; break;
                            case '/': value += '/'; break;
                            default: value += text[pos]; break; // \u.... нам тут не нужны
                        }
                    }
                    else value += text[pos];
                    pos++;
                }
                pos++; // закрывающая кавычка значения
            }
            else
            {
                // число, true, false или null - читаем до разделителя
                while (pos < end && text[pos] != ',' && !isspace((unsigned char)text[pos]))
                {
                    value += text[pos];
                    pos++;
                }
            }

            out.values[key] = value;
        }

        return true;
    }

    string JsonEscape(const string& s)
    {
        string out;
        out.reserve(s.size() + 2);
        for (unsigned char c : s)
        {
            switch (c)
            {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20)
                    {
                        char buf[8];
                        snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    }
                    else out += static_cast<char>(c);
            }
        }
        return out;
    }

    string JsonString(const string& key, const string& value)
    {
        return "\"" + key + "\":\"" + JsonEscape(value) + "\"";
    }

    string JsonNumber(const string& key, long value)
    {
        return "\"" + key + "\":" + to_string(value);
    }

    string JsonBool(const string& key, bool value)
    {
        return "\"" + key + "\":" + (value ? "true" : "false");
    }

    string HexEncode(const uint8_t* data, size_t len)
    {
        static const char* hexChars = "0123456789abcdef";
        string out;
        out.reserve(len * 2);
        for (size_t i = 0; i < len; i++)
        {
            out += hexChars[(data[i] >> 4) & 0xF];
            out += hexChars[data[i] & 0xF];
        }
        return out;
    }
}

SerialProtocol& SerialProtocol::GetInstance()
{
    static SerialProtocol instance;
    return instance;
}

void SerialProtocol::Initialize()
{
    // По умолчанию stdin на UART читается через busy-poll без единого yield,
    // из-за чего задача чтения монопольно занимает CPU и валит task watchdog
    // (IDLE0 не успевает выполниться). Устанавливаем драйвер UART и привязываем
    // его к VFS, чтобы fgets() реально блокировался через FreeRTOS.
    const uart_port_t uartNum = UART_NUM_0;
    if (!uart_is_driver_installed(uartNum))
    {
        uart_driver_install(uartNum, 1024, 0, 0, nullptr, 0);
    }
    uart_vfs_dev_use_driver(uartNum);

    xTaskCreate(RxTask, "serial_rx", 4096, this, 5, &rxTaskHandle_);
}

void SerialProtocol::RxTask(void* arg)
{
    auto* self = static_cast<SerialProtocol*>(arg);
    char line[kRxLineBufSize];

    while (true)
    {
        if (fgets(line, sizeof(line), stdin) != nullptr)
        {
            self->HandleLine(line);
        }
    }
}

void SerialProtocol::SendLine(const string& json)
{
    fputs(json.c_str(), stdout);
    fputc('\n', stdout);
    fflush(stdout);
}

void SerialProtocol::HandleLine(const char* line)
{
    JsonFields fields;
    if (!ParseJsonObject(line, fields)) return; // не JSON (лог ESP-IDF в том же UART) - молча пропускаем
    if (!fields.Has("cmd")) return;

    string cmd = fields.GetString("cmd");

    if (cmd == "get_state")
    {
        SendApList();
        SendStationList();
        SendProbeList();
        SendNetStatus();
        SendNetHosts();
        SendNetPorts();
        SendEvilTwinStatus();
        SendPortalCreds();
#if ESP_BT_FEATURES_ENABLED
        SendBleDeviceList();
        SendGattList();
        SendBtClassicList();
        SendA2dpStatus();
#endif
        SendTelemetry();
        SendAck(cmd, true);
    }
    else if (cmd == "scan_start")
    {
        // Скан эфира (promiscuous) несовместим с IP-режимами - гасим их.
        if (EvilTwin::GetInstance().IsActive()) EvilTwin::GetInstance().Stop();
        if (NetScanner::GetInstance().GetState() != NetState::Idle)
            NetScanner::GetInstance().Disconnect();
        WifiSniffer::GetInstance().Start();
        SendAck(cmd, true);
    }
    else if (cmd == "scan_stop")
    {
        WifiSniffer::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "probe_clear")
    {
        WifiSniffer::GetInstance().ClearProbes();
        SendAck(cmd, true);
    }
    else if (cmd == "set_scan_channels")
    {
        // mask - битовая маска каналов 1..13 (бит N-1 = канал N); 0 = все каналы.
        WifiSniffer::GetInstance().SetChannelMask(static_cast<uint16_t>(fields.GetInt("mask", 0)));
        SendAck(cmd, true);
    }
    else if (cmd == "deauth_start")
    {
        HandleDeauthStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "deauth_stop")
    {
        DeauthManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "beacon_spam_start")
    {
        HandleBeaconSpamStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "beacon_spam_stop")
    {
        BeaconSpamManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "beacon_ssid_clear")
    {
        BeaconSpamManager::GetInstance().ClearSsidList();
        SendAck(cmd, true);
    }
    else if (cmd == "beacon_ssid_add")
    {
        BeaconSpamManager::GetInstance().AddSsid(fields.GetString("ssid"));
        SendAck(cmd, true);
    }
    else if (cmd == "pmkid_start")
    {
        HandlePmkidStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "pmkid_stop")
    {
        PmkidManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "pmf_bypass_start")
    {
        HandlePmfBypassStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "pmf_bypass_stop")
    {
        PmfBypassManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "set_passive_igtk")
    {
        HandleSetPassiveIgtk(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "igtk_replay")
    {
        IgtkReplayManager::GetInstance().Replay();
        SendAck(cmd, true);
    }
    else if (cmd == "igtk_clear")
    {
        IgtkReplayManager::GetInstance().ClearCapture();
        SendAck(cmd, true);
    }
#if BL0CK_ATTACK_ENABLED
    else if (cmd == "bl0ck_start")
    {
        HandleBl0ckStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "bl0ck_stop")
    {
        Bl0ckManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
#endif
#if ESP_BT_FEATURES_ENABLED
    else if (cmd == "ble_scan_start")
    {
        HandleBleScanStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "ble_scan_stop")
    {
        BleManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "ble_spam_start")
    {
        HandleBleSpamStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "ble_spam_stop")
    {
        BleManager::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else if (cmd == "ble_get_devices")
    {
        SendBleDeviceList();
        SendAck(cmd, true);
    }
    else if (cmd == "ble_gatt_connect")
    {
        HandleBleGattConnect(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "ble_gatt_disconnect")
    {
        BleManager::GetInstance().GattDisconnect();
        SendAck(cmd, true);
    }
    else if (cmd == "bt_classic_scan_start")
    {
        BleManager::GetInstance().Stop();
        BtClassic::GetInstance().StartDiscovery();
        SendAck(cmd, true);
    }
    else if (cmd == "bt_classic_scan_stop")
    {
        BtClassic::GetInstance().StopDiscovery();
        SendAck(cmd, true);
    }
    else if (cmd == "a2dp_connect")
    {
        HandleA2dpConnect(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "a2dp_stop")
    {
        BtClassic::GetInstance().A2dpStop();
        SendAck(cmd, true);
    }
#endif
    else if (cmd == "stop_all_attacks")
    {
        StopAllAttacks();
        SendAck(cmd, true);
    }
    else if (cmd == "set_passive_eapol")
    {
        HandleSetPassiveEapol(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "net_connect")
    {
        HandleNetConnect(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "net_disconnect")
    {
        NetScanner::GetInstance().Disconnect();
        SendAck(cmd, true);
    }
    else if (cmd == "net_scan_hosts")
    {
        NetScanner::GetInstance().ScanHosts();
        SendAck(cmd, true);
    }
    else if (cmd == "net_scan_ports")
    {
        HandleNetScanPorts(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "net_scan_stop")
    {
        NetScanner::GetInstance().StopScan();
        SendAck(cmd, true);
    }
    else if (cmd == "eviltwin_start")
    {
        HandleEvilTwinStart(fields);
        SendAck(cmd, true);
    }
    else if (cmd == "eviltwin_stop")
    {
        EvilTwin::GetInstance().Stop();
        SendAck(cmd, true);
    }
    else
    {
        SendAck(cmd, false, "unknown command");
    }
}

void SerialProtocol::StopAllAttacks()
{
    DeauthManager::GetInstance().Stop();
    BeaconSpamManager::GetInstance().Stop();
    PmkidManager::GetInstance().Stop();
    PmfBypassManager::GetInstance().Stop();
#if BL0CK_ATTACK_ENABLED
    Bl0ckManager::GetInstance().Stop();
#endif
#if ESP_BT_FEATURES_ENABLED
    BleManager::GetInstance().Stop();
    BtClassic::GetInstance().StopDiscovery();
    BtClassic::GetInstance().A2dpStop();
#endif
}

void SerialProtocol::HandleDeauthStart(const JsonFields& fields)
{
    StopAllAttacks();

    AttackMode mode = ParseAttackMode(fields.GetString("mode"));
    MacAddress bssid = fields.Has("bssid") ? MacAddress::FromString(fields.GetString("bssid")) : MacAddress{};
    MacAddress client = fields.Has("client")
        ? MacAddress::FromString(fields.GetString("client"))
        : MacAddress{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", 1));

    DeauthManager::GetInstance().Start(mode, bssid, channel, client);
}

void SerialProtocol::HandleBeaconSpamStart(const JsonFields& fields)
{
    StopAllAttacks();

    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", BEACON_SPAM_HOPPING));
    string ssid = fields.GetString("ssid", "");
    bool appendCounter = fields.GetBool("append_counter", true);
    BeaconSpamManager::GetInstance().Start(channel, ssid, appendCounter);
}

void SerialProtocol::HandlePmkidStart(const JsonFields& fields)
{
    StopAllAttacks();

    MacAddress bssid = fields.Has("bssid") ? MacAddress::FromString(fields.GetString("bssid")) : MacAddress{};
    string ssid = fields.GetString("ssid");
    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", 1));

    PmkidManager::GetInstance().Start(bssid, ssid, channel);
}

#if BL0CK_ATTACK_ENABLED
void SerialProtocol::HandleBl0ckStart(const JsonFields& fields)
{
    StopAllAttacks();

    Bl0ckMode mode = ParseBl0ckMode(fields.GetString("mode"));
    // Для single - MAC цели (AP или конкретного клиента, которого выбрали в списке);
    // для global - MAC самой точки доступа, на чей адрес шлются BA-кадры.
    MacAddress target = fields.Has("target") ? MacAddress::FromString(fields.GetString("target")) : MacAddress{};
    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", 1));

    Bl0ckManager::GetInstance().Start(mode, target, channel);
}
#endif

void SerialProtocol::HandleSetPassiveEapol(const JsonFields& fields)
{
    HandshakeCatcher::GetInstance().SetPassiveCollection(fields.GetBool("enabled"));
}

void SerialProtocol::HandlePmfBypassStart(const JsonFields& fields)
{
    StopAllAttacks();

    MacAddress bssid = fields.Has("bssid") ? MacAddress::FromString(fields.GetString("bssid")) : MacAddress{};
    string ssid = fields.GetString("ssid");
    MacAddress client = fields.Has("client")
        ? MacAddress::FromString(fields.GetString("client"))
        : MacAddress{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", 1));

    // quiet_duration_tu задаётся хостом в TU (1 TU = 1024 мкс); по умолчанию - максимум поля.
    long quietDurationTu = fields.GetInt("quiet_duration_tu", 0xFFFF);
    if (quietDurationTu < 1) quietDurationTu = 1;
    if (quietDurationTu > 0xFFFF) quietDurationTu = 0xFFFF;

    PmfBypassManager::GetInstance().Start(bssid, ssid, client, channel, static_cast<uint16_t>(quietDurationTu));
}

void SerialProtocol::HandleSetPassiveIgtk(const JsonFields& fields)
{
    IgtkReplayManager::GetInstance().SetPassiveCapture(fields.GetBool("enabled"));
}

void SerialProtocol::SendAck(const string& cmd, bool ok, const string& error)
{
    string line = "{" + JsonString("type", "ack") + "," + JsonString("cmd", cmd) + "," + JsonBool("ok", ok);
    if (!error.empty()) line += "," + JsonString("error", error);
    line += "}";
    SendLine(line);
}

void SerialProtocol::SendApList()
{
    auto aps = AccessPointManager::GetInstance().GetAccessPoints();
    auto stations = AccessPointManager::GetInstance().GetAllStations();

    string arr = "[";
    for (size_t i = 0; i < aps.size(); ++i)
    {
        const auto& ap = aps[i];
        size_t clientCount = 0;
        for (const auto& st : stations)
        {
            if (st.bssid == ap.bssid) clientCount++;
        }

        string pmf = ap.security.isPMFRequired ? "required" : (ap.security.isPMFCapable ? "capable" : "none");

        if (i > 0) arr += ",";
        arr += "{" + JsonString("bssid", ap.bssid.ToString())
             + "," + JsonString("ssid", ap.ssid)
             + "," + JsonNumber("rssi", ap.rssi)
             + "," + JsonNumber("channel", ap.channel)
             + "," + JsonNumber("clients", static_cast<long>(clientCount))
             + "," + JsonBool("wpa3", ap.security.isWPA3)
             + "," + JsonString("pmf", pmf)
             + "}";
    }
    arr += "]";

    SendLine("{" + JsonString("type", "ap_list") + ",\"aps\":" + arr + "}");
}

void SerialProtocol::SendStationList()
{
    auto stations = AccessPointManager::GetInstance().GetAllStations();
    auto aps = AccessPointManager::GetInstance().GetAccessPoints();

    string arr = "[";
    for (size_t i = 0; i < stations.size(); ++i)
    {
        const auto& st = stations[i];
        string apSsid;
        for (const auto& ap : aps)
        {
            if (ap.bssid == st.bssid) { apSsid = ap.ssid; break; }
        }

        if (i > 0) arr += ",";
        arr += "{" + JsonString("mac", st.mac.ToString())
             + "," + JsonString("bssid", st.bssid.ToString())
             + "," + JsonNumber("rssi", st.rssi)
             + "," + JsonString("ap_ssid", apSsid)
             + "}";
    }
    arr += "]";

    SendLine("{" + JsonString("type", "station_list") + ",\"stations\":" + arr + "}");
}

void SerialProtocol::SendProbeList()
{
    auto probes = WifiSniffer::GetInstance().GetProbes();

    string arr = "[";
    for (size_t i = 0; i < probes.size(); ++i)
    {
        const auto& p = probes[i];
        if (i > 0) arr += ",";
        arr += "{" + JsonString("mac", p.mac.ToString())
             + "," + JsonString("ssid", string(p.ssid))
             + "," + JsonNumber("rssi", p.rssi)
             + "," + JsonNumber("count", static_cast<long>(p.count))
             + "}";
    }
    arr += "]";

    SendLine("{" + JsonString("type", "probe_list") + ",\"probes\":" + arr + "}");
}

void SerialProtocol::SendTelemetry()
{
    auto& deauth = DeauthManager::GetInstance();
    auto& beaconSpam = BeaconSpamManager::GetInstance();
    auto& pmkid = PmkidManager::GetInstance();
    auto& pmfBypass = PmfBypassManager::GetInstance();
#if BL0CK_ATTACK_ENABLED
    auto& bl0ck = Bl0ckManager::GetInstance();
#endif
    auto& handshake = HandshakeCatcher::GetInstance();
    auto& igtk = IgtkReplayManager::GetInstance();

    string line = "{" + JsonString("type", "telemetry")
        + "," + JsonNumber("session_eapol", static_cast<long>(handshake.GetSessionEapolCount()))
        + "," + JsonBool("passive_eapol", handshake.IsPassiveCollectionEnabled())
        + "," + JsonBool("passive_igtk", igtk.IsPassiveCaptureEnabled())
        + "," + JsonBool("igtk_captured", igtk.IsCaptured())
        + "," + JsonNumber("igtk_replays", static_cast<long>(igtk.GetReplayCount()))
        + "," + JsonNumber("scan_channel_mask", static_cast<long>(WifiSniffer::GetInstance().GetChannelMask()));

    // Анализ эфира: счётчики принятых кадров по типам (хост сам считает кадры/сек).
    auto airStats = WifiSniffer::GetInstance().GetAirStats();
    line += "," + JsonNumber("air_total", static_cast<long>(airStats.total))
          + "," + JsonNumber("air_mgmt", static_cast<long>(airStats.mgmt))
          + "," + JsonNumber("air_data", static_cast<long>(airStats.data))
          + "," + JsonNumber("air_beacon", static_cast<long>(airStats.beacon))
          + "," + JsonNumber("air_probe", static_cast<long>(airStats.probeReq))
          + "," + JsonNumber("air_deauth", static_cast<long>(airStats.deauth))
          + "," + JsonNumber("air_disassoc", static_cast<long>(airStats.disassoc));

    if (igtk.IsCaptured())
    {
        line += "," + JsonString("igtk_bssid", igtk.GetCapturedBssid().ToString());
    }

    if (beaconSpam.IsActive())
    {
        line += "," + JsonString("attack", "beacon_spam")
              + "," + JsonNumber("channel", beaconSpam.GetTargetChannel())
              + "," + JsonNumber("packets_sent", static_cast<long>(beaconSpam.GetPacketsSent()))
              + "," + JsonNumber("eapol_count", static_cast<long>(handshake.GetPacketsInQueue()));
    }
    else if (pmkid.IsActive())
    {
        line += "," + JsonString("attack", "pmkid")
              + "," + JsonString("target_ap", pmkid.GetTargetAp().ToString())
              + "," + JsonString("client_mac", pmkid.GetSpoofedMac().ToString())
              + "," + JsonNumber("auth_sent", static_cast<long>(pmkid.GetAuthSent()))
              + "," + JsonNumber("assoc_sent", static_cast<long>(pmkid.GetAssocSent()))
              + "," + JsonBool("caught", pmkid.IsHandshakeCaught());
    }
    else if (deauth.IsActive())
    {
        long eapolCount = deauth.GetCurrentMode() == AttackMode::GlobalSpam
            ? static_cast<long>(handshake.GetPacketsInQueue())
            : static_cast<long>(handshake.GetTargetEapolCount());

        line += "," + JsonString("attack", "deauth")
              + "," + JsonString("mode", AttackModeToString(deauth.GetCurrentMode()))
              + "," + JsonNumber("channel", deauth.GetTargetChannel())
              + "," + JsonNumber("packets_sent", static_cast<long>(deauth.GetPacketsSent()))
              + "," + JsonNumber("eapol_count", eapolCount);
    }
    else if (pmfBypass.IsActive())
    {
        line += "," + JsonString("attack", "pmf_bypass")
              + "," + JsonString("target_ap", pmfBypass.GetTargetAp().ToString())
              + "," + JsonNumber("channel", pmfBypass.GetTargetChannel())
              + "," + JsonNumber("quiet_duration_tu", pmfBypass.GetQuietDurationTu())
              + "," + JsonNumber("packets_sent", static_cast<long>(pmfBypass.GetPacketsSent()));
    }
#if BL0CK_ATTACK_ENABLED
    else if (bl0ck.IsActive())
    {
        line += "," + JsonString("attack", "bl0ck")
              + "," + JsonString("mode", Bl0ckModeToString(bl0ck.GetCurrentMode()))
              + "," + JsonNumber("channel", bl0ck.GetTargetChannel())
              + "," + JsonNumber("packets_sent", static_cast<long>(bl0ck.GetPacketsSent()));
    }
#endif
#if ESP_BT_FEATURES_ENABLED
    else if (BleManager::GetInstance().IsActive())
    {
        auto& ble = BleManager::GetInstance();
        const char* bleMode = ble.GetMode() == BleMode::Scan ? "ble_scan"
                            : ble.GetMode() == BleMode::AdvSpam ? "ble_spam" : "none";
        line += "," + JsonString("attack", bleMode)
              + "," + JsonNumber("ble_devices", static_cast<long>(ble.GetDeviceCount()))
              + "," + JsonNumber("ble_adv_sent", static_cast<long>(ble.GetAdvPacketsSent()));
    }
#endif
    else
    {
        line += "," + JsonString("attack", "none");
    }

    line += "}";
    SendLine(line);
}

#if ESP_BT_FEATURES_ENABLED
void SerialProtocol::HandleBleScanStart(const JsonFields& fields)
{
    StopAllAttacks();
    bool active = fields.GetBool("active", true);
    BleManager::GetInstance().StartScan(active);
}

void SerialProtocol::HandleBleSpamStart(const JsonFields& fields)
{
    StopAllAttacks();
    uint32_t intervalMs = static_cast<uint32_t>(fields.GetInt("interval_ms", 40));
    BleManager::GetInstance().StartAdvSpam(intervalMs);
}

void SerialProtocol::SendBleDeviceList()
{
    auto devices = BleManager::GetInstance().GetDevices();
    string arr = "[";
    for (size_t i = 0; i < devices.size(); ++i)
    {
        const auto& d = devices[i];
        if (i > 0) arr += ",";
        arr += "{" + JsonString("address", d.address)
             + "," + JsonString("name", d.name)
             + "," + JsonNumber("rssi", d.rssi)
             + "," + JsonBool("random_addr", d.isRandomAddr)
             + "}";
    }
    arr += "]";
    SendLine("{" + JsonString("type", "ble_device_list") + ",\"devices\":" + arr + "}");
}

void SerialProtocol::HandleBleGattConnect(const JsonFields& fields)
{
    BleManager::GetInstance().StartGattConnect(fields.GetString("address"),
                                               fields.GetBool("random", false));
}

void SerialProtocol::HandleA2dpConnect(const JsonFields& fields)
{
    BtClassic::GetInstance().A2dpConnect(fields.GetString("address"));
}

void SerialProtocol::SendGattList()
{
    auto& ble = BleManager::GetInstance();
    auto entries = ble.GetGattEntries();
    string arr = "[";
    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (i > 0) arr += ",";
        arr += "{" + JsonString("t", entries[i].type)
             + "," + JsonString("uuid", entries[i].uuid)
             + "," + JsonString("props", entries[i].props) + "}";
    }
    arr += "]";
    SendLine("{" + JsonString("type", "gatt_list")
             + "," + JsonBool("connected", ble.IsGattConnected())
             + "," + JsonString("target", ble.GetGattTarget())
             + ",\"entries\":" + arr + "}");
}

void SerialProtocol::SendBtClassicList()
{
    auto& bt = BtClassic::GetInstance();
    auto devs = bt.GetDevices();
    string arr = "[";
    for (size_t i = 0; i < devs.size(); ++i)
    {
        if (i > 0) arr += ",";
        arr += "{" + JsonString("address", devs[i].address)
             + "," + JsonString("name", devs[i].name)
             + "," + JsonNumber("rssi", devs[i].rssi)
             + "," + JsonNumber("cod", static_cast<long>(devs[i].cod)) + "}";
    }
    arr += "]";
    SendLine("{" + JsonString("type", "bt_classic_list")
             + "," + JsonBool("discovering", bt.IsDiscovering())
             + ",\"devices\":" + arr + "}");
}

void SerialProtocol::SendA2dpStatus()
{
    auto& bt = BtClassic::GetInstance();
    SendLine("{" + JsonString("type", "a2dp_status")
             + "," + JsonBool("connected", bt.IsA2dpConnected())
             + "," + JsonString("target", bt.GetA2dpTarget()) + "}");
}
#endif

// --------------------------------------------------------------------------
// Скан сети изнутри (NetScanner) и Evil-Twin портал
// --------------------------------------------------------------------------

void SerialProtocol::HandleNetConnect(const JsonFields& fields)
{
    // IP-режим несовместим с атаками/сниффером (promiscuous) и Evil-Twin (AP).
    StopAllAttacks();
    WifiSniffer::GetInstance().Stop();
    EvilTwin::GetInstance().Stop();

    NetScanner::GetInstance().Connect(fields.GetString("ssid"), fields.GetString("password"));
}

void SerialProtocol::HandleNetScanPorts(const JsonFields& fields)
{
    string ip = fields.GetString("ip");

    // ports - необязательная строка "22,80,443" (плоский парсер команд не умеет
    // массивы). Пусто -> NetScanner возьмёт встроенный список популярных портов.
    vector<uint16_t> ports;
    string list = fields.GetString("ports");
    size_t start = 0;
    while (start < list.size())
    {
        size_t comma = list.find(',', start);
        if (comma == string::npos) comma = list.size();
        long p = strtol(list.substr(start, comma - start).c_str(), nullptr, 10);
        if (p > 0 && p <= 65535) ports.push_back(static_cast<uint16_t>(p));
        start = comma + 1;
    }

    NetScanner::GetInstance().ScanPorts(ip, ports);
}

void SerialProtocol::HandleEvilTwinStart(const JsonFields& fields)
{
    StopAllAttacks();
    WifiSniffer::GetInstance().Stop();
    NetScanner::GetInstance().Disconnect();

    string ssid = fields.GetString("ssid");
    uint8_t channel = static_cast<uint8_t>(fields.GetInt("channel", 1));
    EvilTwin::GetInstance().Start(ssid, channel);
}

void SerialProtocol::SendNetStatus()
{
    auto& ns = NetScanner::GetInstance();
    auto info = ns.GetConnInfo();

    const char* st = "idle";
    switch (ns.GetState())
    {
        case NetState::Connecting: st = "connecting"; break;
        case NetState::Connected:  st = "connected";  break;
        case NetState::Failed:     st = "failed";     break;
        default:                   st = "idle";       break;
    }

    uint32_t done = 0, total = 0;
    ns.GetScanProgress(done, total);

    string line = "{" + JsonString("type", "net_status")
        + "," + JsonString("state", st)
        + "," + JsonString("ssid", info.ssid)
        + "," + JsonString("ip", info.ip)
        + "," + JsonString("gw", info.gateway)
        + "," + JsonString("mask", info.netmask)
        + "," + JsonBool("scanning", ns.IsScanning())
        + "," + JsonNumber("scan_done", static_cast<long>(done))
        + "," + JsonNumber("scan_total", static_cast<long>(total))
        + "}";
    SendLine(line);
}

void SerialProtocol::SendNetHosts()
{
    auto hosts = NetScanner::GetInstance().GetHostsUp();
    string arr = "[";
    for (size_t i = 0; i < hosts.size(); ++i)
    {
        if (i > 0) arr += ",";
        arr += "{" + JsonString("ip", hosts[i].ip) + "}";
    }
    arr += "]";
    SendLine("{" + JsonString("type", "net_hosts") + ",\"hosts\":" + arr + "}");
}

void SerialProtocol::SendNetPorts()
{
    auto& ns = NetScanner::GetInstance();
    string target = ns.GetPortScanTarget();
    if (target.empty()) return;

    auto ports = ns.GetOpenPorts();
    string arr = "[";
    for (size_t i = 0; i < ports.size(); ++i)
    {
        if (i > 0) arr += ",";
        arr += to_string(ports[i]);
    }
    arr += "]";
    SendLine("{" + JsonString("type", "net_ports")
             + "," + JsonString("ip", target) + ",\"ports\":" + arr + "}");
}

void SerialProtocol::SendEvilTwinStatus()
{
    auto& et = EvilTwin::GetInstance();
    string line = "{" + JsonString("type", "eviltwin_status")
        + "," + JsonBool("active", et.IsActive())
        + "," + JsonString("ssid", et.GetSsid())
        + "," + JsonNumber("channel", et.GetChannel())
        + "," + JsonNumber("clients", static_cast<long>(et.GetClientCount()))
        + "," + JsonNumber("cred_count", static_cast<long>(et.GetCredCount()))
        + "}";
    SendLine(line);
}

void SerialProtocol::SendPortalCreds()
{
    auto creds = EvilTwin::GetInstance().GetCreds();
    string arr = "[";
    for (size_t i = 0; i < creds.size(); ++i)
    {
        if (i > 0) arr += ",";
        arr += "{" + JsonString("user", creds[i].user)
             + "," + JsonString("pass", creds[i].pass) + "}";
    }
    arr += "]";
    SendLine("{" + JsonString("type", "portal_cred") + ",\"creds\":" + arr + "}");
}

void SerialProtocol::SendCapturedFrames()
{
    // Сырые перехваченные кадры (EAPOL/PMKID) копятся в HandshakeCatcher
    // независимо от этой функции; здесь мы их просто забираем и отдаём
    // хосту как есть (hex, + bssid сети), чтобы Qt-клиент мог сложить их
    // в .pcap и/или в JSON-лог захватов (сгруппированный по точке доступа).
    auto captures = HandshakeCatcher::GetInstance().GetAndClearBuffer();
    for (const auto& capture : captures)
    {
        string hex = HexEncode(capture.frame.data(), capture.frame.size());
        SendLine("{" + JsonString("type", "eapol_frame")
                + "," + JsonString("bssid", capture.bssid.ToString())
                + "," + JsonString("hex", hex) + "}");
    }

    // IGTK - не очередь, а один слот с последним перехваченным кадром;
    // отдаём его на хост один раз (пока не очистят или не перехватят новый).
    auto& igtk = IgtkReplayManager::GetInstance();
    if (igtk.IsCaptured() && !igtk.IsReported())
    {
        auto frame = igtk.GetCapturedFrameBytes();
        if (!frame.empty())
        {
            string hex = HexEncode(frame.data(), frame.size());
            SendLine("{" + JsonString("type", "igtk_frame")
                    + "," + JsonString("bssid", igtk.GetCapturedBssid().ToString())
                    + "," + JsonString("hex", hex) + "}");
            igtk.MarkReported();
        }
    }
}

void SerialProtocol::PublishState()
{
    SendCapturedFrames();

    uint32_t currentTick = xTaskGetTickCount();
    uint32_t currentApVersion = AccessPointManager::GetInstance().GetDataVersion();

    bool anyAttackActive = DeauthManager::GetInstance().IsActive()
        || BeaconSpamManager::GetInstance().IsActive()
        || PmkidManager::GetInstance().IsActive()
        || PmfBypassManager::GetInstance().IsActive();

    // Во время активной атаки телеметрия обновляется чаще, чем список точек доступа.
    uint32_t telemetryPeriod = anyAttackActive ? pdMS_TO_TICKS(300) : pdMS_TO_TICKS(1000);

    if ((currentTick - lastPublishTick_) < telemetryPeriod) return;
    lastPublishTick_ = currentTick;

    if (currentApVersion != lastApDataVersion_)
    {
        SendApList();
        SendStationList();
        lastApDataVersion_ = currentApVersion;
    }

    // Телеметрию шлём всегда (просто реже, когда ничего не активно) - иначе
    // после остановки атаки на хосте навсегда зависает последнее значение
    // ("attack":"deauth" и т.п.), т.к. новое "attack":"none" никогда не придёт.
    SendTelemetry();

    // Probe-харвест: пока идёт скан, отдаём имена сетей, которые ищут окружающие
    // устройства (их список предпочитаемых сетей).
    if (WifiSniffer::GetInstance().IsRunning())
        SendProbeList();

    // Скан сети изнутри: пока подключены/идёт скан - отдаём статус, хосты, порты.
    if (NetScanner::GetInstance().GetState() != NetState::Idle
        || NetScanner::GetInstance().IsScanning())
    {
        SendNetStatus();
        SendNetHosts();
        SendNetPorts();
    }

    // Evil-Twin: пока портал поднят - статус (клиенты) и перехваченные вводы.
    if (EvilTwin::GetInstance().IsActive())
    {
        SendEvilTwinStatus();
        SendPortalCreds();
    }

#if ESP_BT_FEATURES_ENABLED
    // Во время BLE-сканирования периодически отдаём найденные устройства.
    if (BleManager::GetInstance().GetMode() == BleMode::Scan)
        SendBleDeviceList();
    if (BleManager::GetInstance().GetMode() == BleMode::Gatt)
        SendGattList();
    if (BtClassic::GetInstance().IsDiscovering() || BtClassic::GetInstance().GetDeviceCount() > 0)
        SendBtClassicList();
    if (BtClassic::GetInstance().IsA2dpConnected())
        SendA2dpStatus();
#endif
}
