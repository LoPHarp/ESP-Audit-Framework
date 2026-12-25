#include "BleManager.hpp"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

#include <cstdio>
#include <cstring>

BleManager& BleManager::GetInstance()
{
    static BleManager instance;
    return instance;
}

#if ESP_BT_FEATURES_ENABLED

// Реальная реализация на Bluedroid. Компилируется и линкуется только когда BT
// включён в sdkconfig (иначе esp_bt_*/esp_ble_* не слинкуются) - поэтому весь
// этот блок под #if, а "выключенная" ветка ниже даёт пустые заглушки.

#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_gattc_api.h>
#include <esp_gatt_common_api.h>
#include <esp_random.h>
#include <esp_log.h>

namespace
{
    constexpr const char* kTag = "ble";
    constexpr size_t kMaxDevices = 80;
    constexpr size_t kMaxGattEntries = 200;

    SemaphoreHandle_t g_lock = nullptr;
    std::vector<BleDevice> g_devices;
    TaskHandle_t g_spamTask = nullptr;
    volatile bool g_spamRun = false;
    uint32_t g_spamIntervalMs = 40;

    // GATT-клиент.
    esp_gatt_if_t g_gattcIf = ESP_GATT_IF_NONE;
    uint16_t g_connId = 0;
    bool g_connIdValid = false;
    std::string g_gattTarget;
    esp_bd_addr_t g_pendingBda = {0};
    esp_ble_addr_type_t g_pendingAddrType = BLE_ADDR_TYPE_PUBLIC;
    bool g_openPending = false;
    struct SvcRange { uint16_t start; uint16_t end; };
    std::vector<SvcRange> g_svcRanges;
    std::vector<GattEntry> g_gattEntries;

    esp_ble_scan_params_t g_scanParams = {
        .scan_type          = BLE_SCAN_TYPE_ACTIVE,
        .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
        .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
        .scan_interval      = 0x50,
        .scan_window        = 0x30,
        .scan_duplicate     = BLE_SCAN_DUPLICATE_DISABLE,
    };

    esp_ble_adv_params_t g_advParams = {
        .adv_int_min       = 0x20,
        .adv_int_max       = 0x40,
        .adv_type          = ADV_TYPE_IND,
        .own_addr_type     = BLE_ADDR_TYPE_RANDOM,
        .peer_addr         = {0},
        .peer_addr_type    = BLE_ADDR_TYPE_PUBLIC,
        .channel_map       = ADV_CHNL_ALL,
        .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
    };

    std::string FormatAddr(const uint8_t* bda)
    {
        char buf[18];
        snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
                 bda[0], bda[1], bda[2], bda[3], bda[4], bda[5]);
        return std::string(buf);
    }

    bool ParseBda(const std::string& s, esp_bd_addr_t out)
    {
        unsigned v[6];
        if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x",
                   &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
        for (int i = 0; i < 6; ++i) out[i] = static_cast<uint8_t>(v[i]);
        return true;
    }

    std::string UuidToString(const esp_bt_uuid_t& u)
    {
        char buf[40];
        if (u.len == ESP_UUID_LEN_16)
            snprintf(buf, sizeof(buf), "0x%04X", u.uuid.uuid16);
        else if (u.len == ESP_UUID_LEN_32)
            snprintf(buf, sizeof(buf), "0x%08lX", static_cast<unsigned long>(u.uuid.uuid32));
        else
        {
            const uint8_t* p = u.uuid.uuid128; // little-endian
            snprintf(buf, sizeof(buf),
                "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
                p[15], p[14], p[13], p[12], p[11], p[10], p[9], p[8],
                p[7], p[6], p[5], p[4], p[3], p[2], p[1], p[0]);
        }
        return std::string(buf);
    }

    std::string PropsToString(esp_gatt_char_prop_t pr)
    {
        std::string s;
        if (pr & ESP_GATT_CHAR_PROP_BIT_READ) s += "R";
        if (pr & (ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR)) s += "W";
        if (pr & ESP_GATT_CHAR_PROP_BIT_NOTIFY) s += "N";
        if (pr & ESP_GATT_CHAR_PROP_BIT_INDICATE) s += "I";
        return s;
    }

    void UpsertDevice(const BleDevice& dev)
    {
        if (g_lock == nullptr) return;
        xSemaphoreTake(g_lock, portMAX_DELAY);
        for (auto& d : g_devices)
        {
            if (d.address == dev.address)
            {
                d.rssi = dev.rssi;
                d.lastSeenTick = dev.lastSeenTick;
                if (!dev.name.empty()) d.name = dev.name;
                xSemaphoreGive(g_lock);
                return;
            }
        }
        if (g_devices.size() < kMaxDevices)
            g_devices.push_back(dev);
        xSemaphoreGive(g_lock);
    }

    void AddGattEntry(const GattEntry& e)
    {
        if (g_lock == nullptr) return;
        xSemaphoreTake(g_lock, portMAX_DELAY);
        if (g_gattEntries.size() < kMaxGattEntries) g_gattEntries.push_back(e);
        xSemaphoreGive(g_lock);
    }

    // Перечисляет характеристики в диапазоне хэндлов сервиса и складывает их в
    // общий список (вызывается из колбэка после обхода сервисов).
    void EnumerateChars(uint16_t start, uint16_t end)
    {
        if (!g_connIdValid) return;
        uint16_t count = 0;
        if (esp_ble_gattc_get_attr_count(g_gattcIf, g_connId, ESP_GATT_DB_CHARACTERISTIC,
                                         start, end, 0, &count) != ESP_GATT_OK)
            return;
        if (count == 0) return;
        if (count > 20) count = 20;

        esp_gattc_char_elem_t elems[20];
        uint16_t got = count;
        if (esp_ble_gattc_get_all_char(g_gattcIf, g_connId, start, end,
                                       elems, &got, 0) != ESP_GATT_OK)
            return;

        for (uint16_t i = 0; i < got; ++i)
        {
            GattEntry e;
            e.type = "chr";
            e.uuid = UuidToString(elems[i].uuid);
            e.props = PropsToString(elems[i].properties);
            AddGattEntry(e);
        }
    }

    void GattcCallback(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                       esp_ble_gattc_cb_param_t* param)
    {
        switch (event)
        {
            case ESP_GATTC_REG_EVT:
                g_gattcIf = gattc_if;
                // Если подключение уже запрошено до регистрации - откроем сейчас.
                if (g_openPending)
                {
                    g_openPending = false;
                    esp_ble_gattc_open(g_gattcIf, g_pendingBda, g_pendingAddrType, true);
                }
                break;

            case ESP_GATTC_OPEN_EVT:
                if (param->open.status == ESP_GATT_OK)
                {
                    g_connId = param->open.conn_id;
                    g_connIdValid = true;
                    BleManager::GetInstance_SetGattConnected(true);
                    esp_ble_gattc_search_service(gattc_if, g_connId, nullptr);
                }
                else
                {
                    BleManager::GetInstance_SetGattConnected(false);
                }
                break;

            case ESP_GATTC_DISCONNECT_EVT:
            case ESP_GATTC_CLOSE_EVT:
                g_connIdValid = false;
                BleManager::GetInstance_SetGattConnected(false);
                break;

            case ESP_GATTC_SEARCH_RES_EVT:
            {
                GattEntry e;
                e.type = "svc";
                e.uuid = UuidToString(param->search_res.srvc_id.uuid);
                AddGattEntry(e);
                if (g_svcRanges.size() < 40)
                    g_svcRanges.push_back({param->search_res.start_handle,
                                           param->search_res.end_handle});
                break;
            }

            case ESP_GATTC_SEARCH_CMPL_EVT:
            {
                // Сервисы собраны - теперь по каждому вытащим характеристики.
                std::vector<SvcRange> ranges = g_svcRanges;
                for (const auto& r : ranges)
                    EnumerateChars(r.start, r.end);
                break;
            }

            default:
                break;
        }
    }

    void GapCallback(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param)
    {
        switch (event)
        {
            case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT:
                esp_ble_gap_start_scanning(0);
                break;

            case ESP_GAP_BLE_SCAN_RESULT_EVT:
            {
                auto* r = &param->scan_rst;
                if (r->search_evt != ESP_GAP_SEARCH_INQ_RES_EVT) break;

                BleDevice dev;
                dev.address = FormatAddr(r->bda);
                dev.rssi = r->rssi;
                dev.isRandomAddr = (r->ble_addr_type != BLE_ADDR_TYPE_PUBLIC);
                dev.lastSeenTick = xTaskGetTickCount();

                uint8_t nameLen = 0;
                uint8_t* name = esp_ble_resolve_adv_data(
                    r->ble_adv, ESP_BLE_AD_TYPE_NAME_CMPL, &nameLen);
                if (name == nullptr || nameLen == 0)
                    name = esp_ble_resolve_adv_data(
                        r->ble_adv, ESP_BLE_AD_TYPE_NAME_SHORT, &nameLen);
                if (name != nullptr && nameLen > 0)
                    dev.name.assign(reinterpret_cast<char*>(name), nameLen);

                UpsertDevice(dev);
                break;
            }

            case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
                esp_ble_gap_start_advertising(&g_advParams);
                break;

            default:
                break;
        }
    }

    const char* kSpamNames[] = {
        "AirPods", "AirPods Pro", "AirPods Max", "Beats Studio",
        "JBL Flip 6", "Galaxy Buds", "Mi Band 8", "TV Remote",
        "Keyboard K380", "Mouse MX", "Tile Tracker", "Smart Scale"
    };
    constexpr size_t kSpamNamesCount = sizeof(kSpamNames) / sizeof(kSpamNames[0]);

    void SetRandomAddress()
    {
        esp_bd_addr_t rnd;
        for (int i = 0; i < 6; ++i) rnd[i] = static_cast<uint8_t>(esp_random() & 0xFF);
        rnd[0] |= 0xC0;
        esp_ble_gap_set_rand_addr(rnd);
    }

    size_t BuildAdvRaw(uint8_t* out, const char* name)
    {
        size_t pos = 0;
        out[pos++] = 0x02; out[pos++] = 0x01; out[pos++] = 0x06;
        size_t nameLen = strlen(name);
        if (nameLen > 26) nameLen = 26;
        out[pos++] = static_cast<uint8_t>(nameLen + 1);
        out[pos++] = 0x09;
        memcpy(out + pos, name, nameLen);
        pos += nameLen;
        return pos;
    }

    void SpamTask(void*)
    {
        size_t idx = 0;
        while (g_spamRun)
        {
            esp_ble_gap_stop_advertising();
            SetRandomAddress();

            uint8_t raw[31];
            size_t len = BuildAdvRaw(raw, kSpamNames[idx % kSpamNamesCount]);
            idx++;
            esp_ble_gap_config_adv_data_raw(raw, len);
            BleManager::GetInstance().IncAdvPacketsSent();
            vTaskDelay(pdMS_TO_TICKS(g_spamIntervalMs));
        }
        esp_ble_gap_stop_advertising();
        g_spamTask = nullptr;
        vTaskDelete(nullptr);
    }
}

// Небольшой мостик, чтобы колбэк (в анонимном namespace) мог менять приватное
// поле менеджера, не делая его публичным API.
void BleManager::GetInstance_SetGattConnected(bool v)
{
    GetInstance().gattConnected_ = v;
}

void BleManager::Initialize()
{
    if (initialized_) return;

    if (g_lock == nullptr) g_lock = xSemaphoreCreateMutex();

    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    if (esp_bt_controller_init(&cfg) != ESP_OK) { ESP_LOGE(kTag, "ctrl init"); return; }
    // BTDM: и BLE, и classic (нужно для classic-поиска и A2DP в BtClassic).
    if (esp_bt_controller_enable(ESP_BT_MODE_BTDM) != ESP_OK) { ESP_LOGE(kTag, "ctrl enable"); return; }
    if (esp_bluedroid_init() != ESP_OK) { ESP_LOGE(kTag, "bluedroid init"); return; }
    if (esp_bluedroid_enable() != ESP_OK) { ESP_LOGE(kTag, "bluedroid enable"); return; }

    esp_ble_gap_register_callback(GapCallback);
    esp_ble_gattc_register_callback(GattcCallback);
    esp_ble_gattc_app_register(0);

    initialized_ = true;
}

void BleManager::StartScan(bool active)
{
    Stop();
    Initialize();
    if (!initialized_) return;

    g_scanParams.scan_type = active ? BLE_SCAN_TYPE_ACTIVE : BLE_SCAN_TYPE_PASSIVE;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        g_devices.clear();
        xSemaphoreGive(g_lock);
    }
    esp_ble_gap_set_scan_params(&g_scanParams);
    mode_ = BleMode::Scan;
}

void BleManager::StartAdvSpam(uint32_t intervalMs)
{
    Stop();
    Initialize();
    if (!initialized_) return;

    advPacketsSent_ = 0;
    g_spamIntervalMs = intervalMs < 20 ? 20 : intervalMs;
    g_spamRun = true;
    mode_ = BleMode::AdvSpam;
    xTaskCreate(SpamTask, "ble_spam", 4096, nullptr, 4, &g_spamTask);
}

void BleManager::StartGattConnect(const std::string& address, bool randomAddr)
{
    Stop();
    Initialize();
    if (!initialized_) return;

    esp_bd_addr_t bda;
    if (!ParseBda(address, bda)) return;

    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        g_gattEntries.clear();
        g_svcRanges.clear();
        g_gattTarget = address;
        xSemaphoreGive(g_lock);
    }
    gattConnected_ = false;
    g_connIdValid = false;

    memcpy(g_pendingBda, bda, sizeof(esp_bd_addr_t));
    g_pendingAddrType = randomAddr ? BLE_ADDR_TYPE_RANDOM : BLE_ADDR_TYPE_PUBLIC;

    mode_ = BleMode::Gatt;
    if (g_gattcIf != ESP_GATT_IF_NONE)
        esp_ble_gattc_open(g_gattcIf, g_pendingBda, g_pendingAddrType, true);
    else
        g_openPending = true; // откроем в ESP_GATTC_REG_EVT
}

void BleManager::GattDisconnect()
{
    if (g_connIdValid && g_gattcIf != ESP_GATT_IF_NONE)
        esp_ble_gattc_close(g_gattcIf, g_connId);
    g_connIdValid = false;
    gattConnected_ = false;
    if (mode_ == BleMode::Gatt) mode_ = BleMode::None;
}

void BleManager::Stop()
{
    if (mode_ == BleMode::Scan)
    {
        esp_ble_gap_stop_scanning();
    }
    else if (mode_ == BleMode::AdvSpam)
    {
        g_spamRun = false;
        for (int i = 0; i < 50 && g_spamTask != nullptr; ++i)
            vTaskDelay(pdMS_TO_TICKS(10));
    }
    else if (mode_ == BleMode::Gatt)
    {
        if (g_connIdValid && g_gattcIf != ESP_GATT_IF_NONE)
            esp_ble_gattc_close(g_gattcIf, g_connId);
        g_connIdValid = false;
        gattConnected_ = false;
    }
    mode_ = BleMode::None;
}

std::vector<BleDevice> BleManager::GetDevices() const
{
    std::vector<BleDevice> copy;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        copy = g_devices;
        xSemaphoreGive(g_lock);
    }
    return copy;
}

size_t BleManager::GetDeviceCount() const
{
    size_t n = 0;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        n = g_devices.size();
        xSemaphoreGive(g_lock);
    }
    return n;
}

std::vector<GattEntry> BleManager::GetGattEntries() const
{
    std::vector<GattEntry> copy;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        copy = g_gattEntries;
        xSemaphoreGive(g_lock);
    }
    return copy;
}

std::string BleManager::GetGattTarget() const
{
    std::string s;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        s = g_gattTarget;
        xSemaphoreGive(g_lock);
    }
    return s;
}

#else // ESP_BT_FEATURES_ENABLED == 0  -> заглушки, BT-символы не линкуются

void BleManager::GetInstance_SetGattConnected(bool) {}
void BleManager::Initialize() {}
void BleManager::StartScan(bool) {}
void BleManager::StartAdvSpam(uint32_t) {}
void BleManager::StartGattConnect(const std::string&, bool) {}
void BleManager::GattDisconnect() {}
void BleManager::Stop() {}
std::vector<BleDevice> BleManager::GetDevices() const { return {}; }
size_t BleManager::GetDeviceCount() const { return 0; }
std::vector<GattEntry> BleManager::GetGattEntries() const { return {}; }
std::string BleManager::GetGattTarget() const { return {}; }

#endif // ESP_BT_FEATURES_ENABLED
