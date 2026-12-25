#include "BtClassic.hpp"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

#include <cstdio>
#include <cstring>

BtClassic& BtClassic::GetInstance()
{
    static BtClassic instance;
    return instance;
}

#if ESP_BT_FEATURES_ENABLED

#include <esp_gap_bt_api.h>
#include <esp_a2dp_api.h>
#include <esp_bt_device.h>
#include <esp_log.h>

#include <cmath>

namespace
{
    constexpr const char* kTag = "btclassic";
    constexpr size_t kMaxDevices = 60;

    SemaphoreHandle_t g_lock = nullptr;
    std::vector<BtClassicDevice> g_devices;

    esp_bd_addr_t g_a2dPeer = {0};
    std::string g_a2dTarget;

    // Генерация тона для A2DP-данных: 44.1 кГц, стерео, 16 бит.
    int32_t g_sampleIndex = 0;
    constexpr double kToneHz = 441.0;
    constexpr double kPi = 3.14159265358979323846;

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

    void UpsertDevice(const BtClassicDevice& dev)
    {
        if (g_lock == nullptr) return;
        xSemaphoreTake(g_lock, portMAX_DELAY);
        for (auto& d : g_devices)
        {
            if (d.address == dev.address)
            {
                if (dev.rssi != 0) d.rssi = dev.rssi;
                if (!dev.name.empty()) d.name = dev.name;
                if (dev.cod != 0) d.cod = dev.cod;
                xSemaphoreGive(g_lock);
                return;
            }
        }
        if (g_devices.size() < kMaxDevices)
            g_devices.push_back(dev);
        xSemaphoreGive(g_lock);
    }

    void BtGapCallback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param)
    {
        switch (event)
        {
            case ESP_BT_GAP_DISC_RES_EVT:
            {
                BtClassicDevice dev;
                dev.address = FormatAddr(param->disc_res.bda);

                for (int i = 0; i < param->disc_res.num_prop; ++i)
                {
                    esp_bt_gap_dev_prop_t& p = param->disc_res.prop[i];
                    if (p.type == ESP_BT_GAP_DEV_PROP_RSSI)
                        dev.rssi = *reinterpret_cast<int8_t*>(p.val);
                    else if (p.type == ESP_BT_GAP_DEV_PROP_COD)
                        dev.cod = *reinterpret_cast<uint32_t*>(p.val);
                    else if (p.type == ESP_BT_GAP_DEV_PROP_BDNAME)
                        dev.name.assign(reinterpret_cast<char*>(p.val), p.len);
                    else if (p.type == ESP_BT_GAP_DEV_PROP_EIR && dev.name.empty())
                    {
                        uint8_t len = 0;
                        uint8_t* n = esp_bt_gap_resolve_eir_data(
                            reinterpret_cast<uint8_t*>(p.val),
                            ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
                        if (n == nullptr || len == 0)
                            n = esp_bt_gap_resolve_eir_data(
                                reinterpret_cast<uint8_t*>(p.val),
                                ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
                        if (n != nullptr && len > 0)
                            dev.name.assign(reinterpret_cast<char*>(n), len);
                    }
                }
                UpsertDevice(dev);
                break;
            }

            case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
                BtClassic::SetDiscovering(
                    param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STARTED);
                break;

            default:
                break;
        }
    }

    // A2DP-данные: заполняем буфер синусоидой. len - байты, кадр = 4 байта
    // (стерео 16 бит). Возвращаем сколько реально записали.
    int32_t A2dDataCallback(uint8_t* data, int32_t len)
    {
        if (data == nullptr || len <= 0) return 0;
        int32_t frames = len / 4;
        int16_t* out = reinterpret_cast<int16_t*>(data);
        for (int32_t i = 0; i < frames; ++i)
        {
            double t = static_cast<double>(g_sampleIndex) / 44100.0;
            int16_t v = static_cast<int16_t>(sin(2.0 * kPi * kToneHz * t) * 8000.0);
            out[2 * i] = v;
            out[2 * i + 1] = v;
            g_sampleIndex++;
        }
        return frames * 4;
    }

    void A2dCallback(esp_a2d_cb_event_t event, esp_a2d_cb_param_t* param)
    {
        switch (event)
        {
            case ESP_A2D_CONNECTION_STATE_EVT:
                if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED)
                {
                    BtClassic::SetA2dpConnected(true);
                    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
                }
                else if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
                {
                    BtClassic::SetA2dpConnected(false);
                }
                break;

            case ESP_A2D_MEDIA_CTRL_ACK_EVT:
                if (param->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY
                    && param->media_ctrl_stat.status == ESP_A2D_MEDIA_CTRL_ACK_SUCCESS)
                {
                    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
                }
                break;

            default:
                break;
        }
    }
}

void BtClassic::EnsureInit()
{
    if (initialized_) return;

    // Общий стек (контроллер BTDM + Bluedroid) поднимает BleManager.
    BleManager::GetInstance().Initialize();

    if (g_lock == nullptr) g_lock = xSemaphoreCreateMutex();

    esp_bt_gap_set_device_name("ESP-AUDIT");
    esp_bt_gap_register_callback(BtGapCallback);

    // A2DP-источник.
    esp_a2d_register_callback(A2dCallback);
    esp_a2d_source_register_data_callback(A2dDataCallback);
    esp_a2d_source_init();

    initialized_ = true;
}

void BtClassic::StartDiscovery()
{
    EnsureInit();
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        g_devices.clear();
        xSemaphoreGive(g_lock);
    }
    // Общий инквайри, окно ~10.24 с (0x08 * 1.28 с), без лимита числа ответов.
    esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 8, 0);
}

void BtClassic::StopDiscovery()
{
    if (initialized_) esp_bt_gap_cancel_discovery();
    discovering_ = false;
}

void BtClassic::A2dpConnect(const std::string& address)
{
    EnsureInit();
    esp_bd_addr_t bda;
    if (!ParseBda(address, bda)) return;
    memcpy(g_a2dPeer, bda, sizeof(esp_bd_addr_t));
    g_a2dTarget = address;
    g_sampleIndex = 0;
    esp_a2d_source_connect(g_a2dPeer);
}

void BtClassic::A2dpStop()
{
    if (!initialized_) return;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
    esp_a2d_source_disconnect(g_a2dPeer);
    a2dpConnected_ = false;
    g_a2dTarget.clear();
}

std::vector<BtClassicDevice> BtClassic::GetDevices() const
{
    std::vector<BtClassicDevice> copy;
    if (g_lock)
    {
        xSemaphoreTake(g_lock, portMAX_DELAY);
        copy = g_devices;
        xSemaphoreGive(g_lock);
    }
    return copy;
}

size_t BtClassic::GetDeviceCount() const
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

std::string BtClassic::GetA2dpTarget() const
{
    return g_a2dTarget;
}

#else // ESP_BT_FEATURES_ENABLED == 0 -> заглушки

void BtClassic::EnsureInit() {}
void BtClassic::StartDiscovery() {}
void BtClassic::StopDiscovery() {}
void BtClassic::A2dpConnect(const std::string&) {}
void BtClassic::A2dpStop() {}
std::vector<BtClassicDevice> BtClassic::GetDevices() const { return {}; }
size_t BtClassic::GetDeviceCount() const { return 0; }
std::string BtClassic::GetA2dpTarget() const { return {}; }

#endif // ESP_BT_FEATURES_ENABLED
