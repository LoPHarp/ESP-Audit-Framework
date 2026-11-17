#include "SerialProtocol.hpp"

#include "../sniffer/sniffer.hpp"
#include "../sniffer/wifi_sniffer.hpp"
#include "../storage/AccessPointManager.hpp"
#include "../attacks/DeauthManager.hpp"
#include "../attacks/BeaconSpamManager.hpp"
#include "../attacks/PmkidManager.hpp"
#include "../attacks/HandshakeCatcher.hpp"

#include <cJSON.h>
#include <cstdio>
#include <cstring>
#include <string>

using namespace std;

namespace
{
    // Отправляет точно одну строку JSON в stdout и освобождает объект.
    constexpr size_t kRxLineBufSize = 512;

    AttackMode ParseAttackMode(const char* mode)
    {
        if (strcmp(mode, "single") == 0) return AttackMode::SingleTarget;
        if (strcmp(mode, "broadcast_ap") == 0) return AttackMode::BroadcastAP;
        if (strcmp(mode, "spam_target") == 0) return AttackMode::SpamTarget;
        if (strcmp(mode, "spam_ap") == 0) return AttackMode::SpamAP;
        if (strcmp(mode, "global") == 0) return AttackMode::GlobalSpam;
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
}

SerialProtocol& SerialProtocol::GetInstance()
{
    static SerialProtocol instance;
    return instance;
}

void SerialProtocol::Initialize()
{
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

void SerialProtocol::SendLine(cJSON* root)
{
    char* text = cJSON_PrintUnformatted(root);
    if (text != nullptr)
    {
        fputs(text, stdout);
        fputc('\n', stdout);
        fflush(stdout);
        cJSON_free(text);
    }
    cJSON_Delete(root);
}

void SerialProtocol::HandleLine(const char* line)
{
    cJSON* root = cJSON_Parse(line);
    if (root == nullptr) return; // не JSON (например, системный лог вперемешку с UART) — молча пропускаем

    cJSON* cmdItem = cJSON_GetObjectItem(root, "cmd");
    if (!cJSON_IsString(cmdItem))
    {
        cJSON_Delete(root);
        return;
    }
    string cmd = cmdItem->valuestring;

    if (cmd == "get_state")
    {
        SendApList();
        SendStationList();
        SendTelemetry();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "scan_start")
    {
        WifiSniffer::GetInstance().Start();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "scan_stop")
    {
        WifiSniffer::GetInstance().Stop();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "deauth_start")
    {
        HandleDeauthStart(root);
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "deauth_stop")
    {
        DeauthManager::GetInstance().StopAttack();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "beacon_spam_start")
    {
        HandleBeaconSpamStart(root);
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "beacon_spam_stop")
    {
        BeaconSpamManager::GetInstance().StopAttack();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "pmkid_start")
    {
        HandlePmkidStart(root);
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "pmkid_stop")
    {
        PmkidManager::GetInstance().StopAttack();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "stop_all_attacks")
    {
        DeauthManager::GetInstance().StopAttack();
        BeaconSpamManager::GetInstance().StopAttack();
        PmkidManager::GetInstance().StopAttack();
        SendAck(cmd.c_str(), true);
    }
    else if (cmd == "set_passive_eapol")
    {
        HandleSetPassiveEapol(root);
        SendAck(cmd.c_str(), true);
    }
    else
    {
        SendAck(cmd.c_str(), false, "unknown command");
    }

    cJSON_Delete(root);
}

void SerialProtocol::HandleDeauthStart(cJSON* root)
{
    cJSON* modeItem = cJSON_GetObjectItem(root, "mode");
    cJSON* bssidItem = cJSON_GetObjectItem(root, "bssid");
    cJSON* clientItem = cJSON_GetObjectItem(root, "client");
    cJSON* channelItem = cJSON_GetObjectItem(root, "channel");

    AttackMode mode = cJSON_IsString(modeItem) ? ParseAttackMode(modeItem->valuestring) : AttackMode::None;
    MacAddress bssid = cJSON_IsString(bssidItem) ? MacAddress::FromString(bssidItem->valuestring) : MacAddress{};
    MacAddress client = cJSON_IsString(clientItem)
        ? MacAddress::FromString(clientItem->valuestring)
        : MacAddress{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t channel = cJSON_IsNumber(channelItem) ? static_cast<uint8_t>(channelItem->valueint) : 1;

    DeauthManager::GetInstance().StartAttack(mode, bssid, channel, client);
}

void SerialProtocol::HandleBeaconSpamStart(cJSON* root)
{
    cJSON* channelItem = cJSON_GetObjectItem(root, "channel");
    uint8_t channel = cJSON_IsNumber(channelItem) ? static_cast<uint8_t>(channelItem->valueint) : BEACON_SPAM_HOPPING;
    BeaconSpamManager::GetInstance().StartAttack(channel);
}

void SerialProtocol::HandlePmkidStart(cJSON* root)
{
    cJSON* bssidItem = cJSON_GetObjectItem(root, "bssid");
    cJSON* ssidItem = cJSON_GetObjectItem(root, "ssid");
    cJSON* channelItem = cJSON_GetObjectItem(root, "channel");

    MacAddress bssid = cJSON_IsString(bssidItem) ? MacAddress::FromString(bssidItem->valuestring) : MacAddress{};
    string ssid = cJSON_IsString(ssidItem) ? ssidItem->valuestring : "";
    uint8_t channel = cJSON_IsNumber(channelItem) ? static_cast<uint8_t>(channelItem->valueint) : 1;

    PmkidManager::GetInstance().StartAttack(bssid, ssid, channel);
}

void SerialProtocol::HandleSetPassiveEapol(cJSON* root)
{
    cJSON* enabledItem = cJSON_GetObjectItem(root, "enabled");
    bool enabled = cJSON_IsBool(enabledItem) ? cJSON_IsTrue(enabledItem) : false;
    HandshakeCatcher::GetInstance().SetPassiveCollection(enabled);
}

void SerialProtocol::SendAck(const char* cmd, bool ok, const char* error)
{
    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "ack");
    cJSON_AddStringToObject(root, "cmd", cmd);
    cJSON_AddBoolToObject(root, "ok", ok);
    if (error != nullptr) cJSON_AddStringToObject(root, "error", error);
    SendLine(root);
}

void SerialProtocol::SendApList()
{
    auto aps = AccessPointManager::GetInstance().GetAccessPoints();
    auto stations = AccessPointManager::GetInstance().GetAllStations();

    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "ap_list");
    cJSON* arr = cJSON_CreateArray();
    cJSON_AddItemToObject(root, "aps", arr);

    for (const auto& ap : aps)
    {
        size_t clientCount = 0;
        for (const auto& st : stations)
        {
            if (st.bssid == ap.bssid) clientCount++;
        }

        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "bssid", ap.bssid.ToString().c_str());
        cJSON_AddStringToObject(item, "ssid", ap.ssid);
        cJSON_AddNumberToObject(item, "rssi", ap.rssi);
        cJSON_AddNumberToObject(item, "channel", ap.channel);
        cJSON_AddNumberToObject(item, "clients", static_cast<double>(clientCount));
        cJSON_AddBoolToObject(item, "wpa3", ap.security.isWPA3);
        cJSON_AddStringToObject(item, "pmf",
            ap.security.isPMFRequired ? "required" : (ap.security.isPMFCapable ? "capable" : "none"));
        cJSON_AddItemToArray(arr, item);
    }

    SendLine(root);
}

void SerialProtocol::SendStationList()
{
    auto stations = AccessPointManager::GetInstance().GetAllStations();
    auto aps = AccessPointManager::GetInstance().GetAccessPoints();

    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "station_list");
    cJSON* arr = cJSON_CreateArray();
    cJSON_AddItemToObject(root, "stations", arr);

    for (const auto& st : stations)
    {
        string apSsid = "";
        for (const auto& ap : aps)
        {
            if (ap.bssid == st.bssid) { apSsid = ap.ssid; break; }
        }

        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "mac", st.mac.ToString().c_str());
        cJSON_AddStringToObject(item, "bssid", st.bssid.ToString().c_str());
        cJSON_AddNumberToObject(item, "rssi", st.rssi);
        cJSON_AddStringToObject(item, "ap_ssid", apSsid.c_str());
        cJSON_AddItemToArray(arr, item);
    }

    SendLine(root);
}

void SerialProtocol::SendTelemetry()
{
    auto& deauth = DeauthManager::GetInstance();
    auto& beaconSpam = BeaconSpamManager::GetInstance();
    auto& pmkid = PmkidManager::GetInstance();
    auto& handshake = HandshakeCatcher::GetInstance();

    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "telemetry");
    cJSON_AddNumberToObject(root, "session_eapol", handshake.GetSessionEapolCount());
    cJSON_AddBoolToObject(root, "passive_eapol", handshake.IsPassiveCollectionEnabled());

    if (beaconSpam.IsAttacking())
    {
        cJSON_AddStringToObject(root, "attack", "beacon_spam");
        cJSON_AddNumberToObject(root, "channel", beaconSpam.GetTargetChannel());
        cJSON_AddNumberToObject(root, "packets_sent", beaconSpam.GetPacketsSent());
        cJSON_AddNumberToObject(root, "eapol_count", handshake.GetPacketsInQueue());
    }
    else if (pmkid.IsAttacking())
    {
        cJSON_AddStringToObject(root, "attack", "pmkid");
        cJSON_AddStringToObject(root, "target_ap", pmkid.GetTargetAp().ToString().c_str());
        cJSON_AddNumberToObject(root, "auth_sent", pmkid.GetAuthSent());
        cJSON_AddNumberToObject(root, "assoc_sent", pmkid.GetAssocSent());
        cJSON_AddBoolToObject(root, "caught", pmkid.IsHandshakeCaught());
    }
    else if (deauth.IsAttacking())
    {
        cJSON_AddStringToObject(root, "attack", "deauth");
        cJSON_AddStringToObject(root, "mode", AttackModeToString(deauth.GetCurrentMode()));
        cJSON_AddNumberToObject(root, "channel", deauth.GetTargetChannel());
        cJSON_AddNumberToObject(root, "packets_sent", deauth.GetPacketsSent());
        cJSON_AddNumberToObject(root, "eapol_count",
            deauth.GetCurrentMode() == AttackMode::GlobalSpam ? handshake.GetPacketsInQueue() : handshake.GetTargetEapolCount());
    }
    else
    {
        cJSON_AddStringToObject(root, "attack", "none");
    }

    SendLine(root);
}

void SerialProtocol::PublishState()
{
    uint32_t currentTick = xTaskGetTickCount();
    uint32_t currentApVersion = AccessPointManager::GetInstance().GetDataVersion();

    bool anyAttackActive = DeauthManager::GetInstance().IsAttacking()
        || BeaconSpamManager::GetInstance().IsAttacking()
        || PmkidManager::GetInstance().IsAttacking();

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

    if (anyAttackActive)
    {
        SendTelemetry();
    }
}
