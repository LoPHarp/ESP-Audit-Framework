# Включение Bluetooth в прошивке

Все Bluetooth-функции написаны, но по умолчанию ВЫКЛЮЧЕНЫ флагом компиляции
`ESP_BT_FEATURES_ENABLED` в `src/attacks/BleManager.hpp` (так же, как Bl0ck).
Пока флаг = 0, прошивка собирается и ведёт себя точно как раньше: ни одного
Bluetooth-символа не линкуется, Wi-Fi не затронут.

ПРОВЕРЕНО СБОРКОЙ (dual-mode, 2026-12-25): с рецептом ниже прошивка
компилируется и линкуется начисто. RAM 26.8%, Flash 64.5% (2.03 МБ из 3.15 МБ
раздела huge_app) — запас ещё ~35%.

## Что умеет BT
- BLE: разведка (scan), спам рекламой (adv spam), GATT-клиент (подключение к
  BLE-устройству и перечисление сервисов/характеристик).
- Classic BR/EDR: поиск устройств (GAP inquiry: адрес, имя, RSSI, класс).
- A2DP-source: подключение к ОТКРЫТОЙ BT-колонке/наушникам и проигрывание
  тестового тона 441 Гц (44.1 кГц, стерео, 16 бит).
Файлы: src/attacks/BleManager.{hpp,cpp}, src/attacks/BtClassic.{hpp,cpp},
команды/сообщения в src/comm/SerialProtocol.cpp (всё под #if ESP_BT_FEATURES_ENABLED).
GUI (панель BLUETOOTH LE) уже показывает classic-поиск, GATT и A2DP и сам
определяет, собрана ли прошивка с BT.

## Как включить (рецепт проверен сборкой)
1. В src/attacks/BleManager.hpp: #define ESP_BT_FEATURES_ENABLED 1
2. В sdkconfig.defaults добавить:
   CONFIG_BT_ENABLED=y
   CONFIG_BTDM_CTRL_MODE_BTDM=y
   CONFIG_BT_BLUEDROID_ENABLED=y
   CONFIG_BT_CLASSIC_ENABLED=y
   CONFIG_BT_A2DP_ENABLE=y
   CONFIG_BT_GATTC_ENABLE=y
   CONFIG_ESP_WIFI_IRAM_OPT=n
   CONFIG_ESP_WIFI_RX_IRAM_OPT=n
3. Полная пересборка: pio run -t fullclean && pio run

Про IRAM: на ESP32 IRAM ~128 КБ, BT-контроллер её забивает; без двух строк
CONFIG_ESP_WIFI_*_IRAM_OPT=n линковка падает (iram0_0_seg overflowed ~660 Б).
Эти флаги переносят часть Wi-Fi-кода во flash (освобождают ~16 КБ IRAM, Wi-Fi
чуть медленнее на приём — для аудита неважно).

Если classic/A2DP не нужен — только BLE (меньше образ), набор:
   CONFIG_BT_ENABLED=y
   CONFIG_BT_BLUEDROID_ENABLED=y
   CONFIG_BTDM_CTRL_MODE_BLE_ONLY=y
   CONFIG_BT_BLE_42_FEATURES_SUPPORTED=y
   CONFIG_BT_GATTC_ENABLE=y
(в этом режиме classic/A2DP код BtClassic не собирать).

## Что проверить на железе (с тобой)
- Wi-Fi-атаки работают, пока BT не запущен (одна антенна; stop_all_attacks глушит и BT).
- ble_scan_start → устройства рядом; ble_spam_start → телефон видит "AirPods" и т.п.
- ble_gatt_connect на BLE-устройство → список сервисов/характеристик.
- bt_classic_scan_start → список classic-устройств (колонки, гарнитуры).
- a2dp_connect на ОТКРЫТУЮ колонку → из неё тон; a2dp_stop → тишина
  (колонка с PIN/подтверждением так не подключится — это нормально).

Ответственность за законность — на владельце (свои устройства / с согласия).
Это не широкополосная глушилка: обычная BLE/BT-реклама, приём, GAP-инквайри и A2DP.
