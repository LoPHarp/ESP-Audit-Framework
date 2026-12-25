#pragma once

// ---------------------------------------------------------------------------
// Bluetooth на ESP32 (одна 2.4-ГГц антенна с Wi-Fi, поэтому ВКЛЮЧАЕТСЯ ОТДЕЛЬНО
// и по умолчанию ВЫКЛЮЧЕН флагом ниже). Этот модуль - единственная точка
// инициализации BT-контроллера и Bluedroid (в режиме BTDM: и BLE, и classic),
// чтобы classic-поиск/A2DP (модуль BtClassic) и BLE (здесь) делили один стек.
//
// BLE-часть умеет: разведку (scan/recon), спам рекламы (advertising flood) и
// перечисление GATT (подключиться к BLE-устройству и вытащить его сервисы и
// характеристики - стандартный аудит BLE).
//
// Чтобы включить ВЕСЬ Bluetooth (BLE + classic + A2DP):
//   1) ESP_BT_FEATURES_ENABLED = 1 (ниже);
//   2) в sdkconfig.defaults (см. BLUETOOTH_SETUP.md):
//        CONFIG_BT_ENABLED=y
//        CONFIG_BTDM_CTRL_MODE_BTDM=y
//        CONFIG_BT_BLUEDROID_ENABLED=y
//        CONFIG_BT_CLASSIC_ENABLED=y
//        CONFIG_BT_A2DP_ENABLE=y
//        CONFIG_BT_GATTC_ENABLE=y
//      и один раз idf.py fullclean (меняется конфиг);
//   3) убедиться, что раздел huge_app вмещает образ (classic+A2DP заметно больше
//      BLE-only).
// Пока флаг 0 - ни одного BT-символа не линкуется, Wi-Fi-функционал не трогается.
#define ESP_BT_FEATURES_ENABLED 0

#include <cstdint>
#include <string>
#include <vector>

// Что сейчас делает BLE-радио.
enum class BleMode
{
    None,
    Scan,       // пассивно/активно собираем видимые BLE-устройства
    AdvSpam,    // флуд рекламных пакетов с меняющимся именем/адресом
    Gatt        // подключены к устройству и перечисляем GATT
};

// Одно обнаруженное BLE-устройство (то, что реально пригодится в интерфейсе).
struct BleDevice
{
    std::string address;    // "AA:BB:CC:DD:EE:FF"
    std::string name;       // Complete/Short Local Name, если было в рекламе
    int rssi{0};
    bool isRandomAddr{false};
    uint32_t lastSeenTick{0};
};

// Один элемент перечисления GATT: сервис или характеристика (плоский список,
// type = "svc" | "chr").
struct GattEntry
{
    std::string type;   // "svc" или "chr"
    std::string uuid;
    std::string props;  // для "chr": буквы R W N I (read/write/notify/indicate)
};

class BleManager
{
public:
    static BleManager& GetInstance();

    // Поднимает контроллер BT + Bluedroid один раз (лениво, при первом Start*),
    // в режиме BTDM. Безопасно вызывать повторно. Без флага - пустышка.
    void Initialize();

    // mode: active=true включает активное сканирование (шлём SCAN_REQ, чтобы
    // чаще получать имена устройств); false - только слушаем рекламу.
    void StartScan(bool active = true);

    // Спам BLE-рекламы: каждые intervalMs подменяем имя/адрес из набора.
    void StartAdvSpam(uint32_t intervalMs = 40);

    // GATT: подключиться к BLE-устройству по адресу и перечислить сервисы и
    // характеристики. randomAddr - тип адреса (как видели в рекламе).
    void StartGattConnect(const std::string& address, bool randomAddr);
    void GattDisconnect();

    void Stop();

    bool IsActive() const { return mode_ != BleMode::None; }
    BleMode GetMode() const { return mode_; }

    // Снапшот найденных устройств (для ble_device_list в протоколе).
    std::vector<BleDevice> GetDevices() const;
    size_t GetDeviceCount() const;
    uint32_t GetAdvPacketsSent() const { return advPacketsSent_; }

    // GATT: результат перечисления и состояние подключения.
    std::vector<GattEntry> GetGattEntries() const;
    bool IsGattConnected() const { return gattConnected_; }
    std::string GetGattTarget() const;

    // Служебное: задача спама инкрементирует счётчик отправленных реклам.
    void IncAdvPacketsSent() { ++advPacketsSent_; }

    // Мостик для GATT-колбэка (в .cpp, анонимный namespace): выставить флаг
    // подключения, не открывая приватное поле наружу.
    static void GetInstance_SetGattConnected(bool v);

private:
    BleManager() = default;
    ~BleManager() = default;
    BleManager(const BleManager&) = delete;
    BleManager& operator=(const BleManager&) = delete;

    BleMode mode_{BleMode::None};
    bool initialized_{false};
    uint32_t advPacketsSent_{0};
    bool gattConnected_{false};
};
