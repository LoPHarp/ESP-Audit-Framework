pragma Singleton
import QtQuick

// Словарь RU/EN. t(key) возвращает строку текущего языка; смена I18n.lang
// пересобирает все привязки text: I18n.t(...). Абревиатуры (AP, STA, PMKID,
// WPA3, PMF, IGTK, BLE, SA-Query) не переводятся — они одинаковы в обоих языках.
QtObject {
    id: root
    property string lang: "ru"

    function t(k) {
        var e = _d[k]
        if (e === undefined) return k
        var v = e[root.lang]
        return v !== undefined ? v : (e.ru !== undefined ? e.ru : k)
    }

    readonly property var _d: ({
    "air_title": { "ru": "АНАЛИЗ ЭФИРА", "en": "AIR ANALYSIS" },
    "air_channels": { "ru": "Точки доступа по каналам (2.4 ГГц)", "en": "Access points per channel (2.4 GHz)" },
    "air_signal": { "ru": "Уровень сигнала точек", "en": "AP signal level" },
    "air_pps": { "ru": "Трафик атаки, пакетов/сек", "en": "Attack traffic, packets/sec" },
    "air_strong": { "ru": "сильный", "en": "strong" },
    "air_mid": { "ru": "средний", "en": "medium" },
    "air_weak": { "ru": "слабый", "en": "weak" },
    "air_empty": { "ru": "Нет данных — запусти скан эфира", "en": "No data — start an air scan" },
    "air_idle": { "ru": "Атака не запущена", "en": "No attack running" },
    "air_aps": { "ru": "точек", "en": "APs" },
    "gen_open": { "ru": "⚙ генератор", "en": "⚙ generator" },
    "gen_title": { "ru": "ГЕНЕРАТОР ИМЁН SSID", "en": "SSID NAME GENERATOR" },
    "gen_hint": { "ru": "Собери список поддельных имён сетей для Beacon Spam: случайно с настройками или из файла (по имени в строке). Плата вещает их по кругу.", "en": "Build a list of fake network names for Beacon Spam: randomly with options, or from a file (one name per line). The board broadcasts them in a loop." },
    "gen_mode_rand": { "ru": "Случайные", "en": "Random" },
    "gen_mode_file": { "ru": "Из файла", "en": "From file" },
    "gen_count": { "ru": "Количество", "en": "Count" },
    "gen_len": { "ru": "Длина", "en": "Length" },
    "gen_sym": { "ru": "символы", "en": "symbols" },
    "gen_prefix": { "ru": "Префикс", "en": "Prefix" },
    "gen_generate": { "ru": "Сгенерировать", "en": "Generate" },
    "gen_file_hint": { "ru": "Текстовый файл: одно имя сети в строке (до 32 символов).", "en": "Text file: one network name per line (up to 32 chars)." },
    "gen_file_pick": { "ru": "Выбрать файл .txt", "en": "Choose .txt file" },
    "gen_file_title": { "ru": "Файл со списком SSID", "en": "SSID list file" },
    "gen_preview": { "ru": "Список (можно править)", "en": "List (editable)" },
    "gen_preview_ph": { "ru": "Имена появятся здесь…", "en": "Names will appear here…" },
    "gen_names": { "ru": "имён", "en": "names" },
    "gen_apply": { "ru": "Применить к плате", "en": "Apply to board" },
    "gen_reset": { "ru": "Сброс (шаблон)", "en": "Reset (template)" },
    "gen_reset_short": { "ru": "сбросить", "en": "reset" },
    "gen_edit": { "ru": "изменить", "en": "edit" },
    "gen_active": { "ru": "Вещается список:", "en": "Broadcasting list:" },
    "air_rx": { "ru": "Принято кадров/сек", "en": "Frames received/sec" },
    "det_title": { "ru": "ДЕТЕКТОР АТАК", "en": "ATTACK DETECTOR" },
    "det_flood": { "ru": "DEAUTH-ФЛУД!", "en": "DEAUTH FLOOD!" },
    "det_calm": { "ru": "Спокойно", "en": "Calm" },
    "det_rogue": { "ru": "Двойник сети", "en": "Twin network" },
    "det_no_rogue": { "ru": "Дубликатов сетей не видно", "en": "No duplicate networks" },
    "det_hint": { "ru": "Пассивный мониторинг: всплеск деаутентификации = атака рядом; одно имя на нескольких BSSID = возможный Evil-Twin.", "en": "Passive monitoring: a deauth spike = an attack nearby; one name on several BSSIDs = a possible Evil-Twin." },
    "probe_title": { "ru": "PROBE-ЗАПРОСЫ", "en": "PROBE REQUESTS" },
    "probe_count": { "ru": "запросов", "en": "requests" },
    "probe_clear": { "ru": "очистить", "en": "clear" },
    "probe_empty": { "ru": "Пусто — устройства рядом не ищут сети (или скан выключен)", "en": "Empty — no devices probing nearby (or scan is off)" },
    "net_title": { "ru": "СКАН СЕТИ", "en": "NETWORK SCAN" },
    "net_hint": { "ru": "Плата заходит в сеть как обычный клиент и изнутри ищет живые хосты и открытые порты. Это отдельный режим — сниффер и атаки на время выключаются.", "en": "The board joins the network as a normal client and scans it from inside for live hosts and open ports. Separate mode — the sniffer and attacks pause while it runs." },
    "net_idle": { "ru": "Не подключено", "en": "Not connected" },
    "net_connecting": { "ru": "Подключаюсь…", "en": "Connecting…" },
    "net_connected": { "ru": "Подключено ·", "en": "Connected ·" },
    "net_failed": { "ru": "Не удалось подключиться (сеть/пароль)", "en": "Connection failed (network/password)" },
    "net_ssid_ph": { "ru": "Имя сети (SSID)", "en": "Network name (SSID)" },
    "net_pass_ph": { "ru": "Пароль", "en": "Password" },
    "net_connect_btn": { "ru": "Зайти", "en": "Join" },
    "net_scan_hosts": { "ru": "Найти хосты", "en": "Find hosts" },
    "net_scanning": { "ru": "Сканирую…", "en": "Scanning…" },
    "net_stop": { "ru": "Стоп", "en": "Stop" },
    "net_disconnect": { "ru": "Выйти", "en": "Leave" },
    "net_hosts_found": { "ru": "живых хостов", "en": "live hosts" },
    "net_ip_ph": { "ru": "IP для скана портов", "en": "IP to scan ports" },
    "net_scan_ports": { "ru": "Порты", "en": "Ports" },
    "net_no_ports": { "ru": "открытых портов не найдено", "en": "no open ports found" },
    "et_title": { "ru": "EVIL-TWIN · ДВОЙНИК", "en": "EVIL-TWIN · ROGUE AP" },
    "et_hint": { "ru": "Открытая точка-двойник с заданным именем + captive-портал. Проверка, уведёт ли клиент в сеть-двойник и введёт ли там данные. Только для своих сетей.", "en": "Open rogue AP with a given name + captive portal. Tests whether clients join the twin network and submit data there. For your own networks only." },
    "et_ssid_ph": { "ru": "Имя сети-двойника", "en": "Rogue network name" },
    "et_start": { "ru": "Поднять", "en": "Raise" },
    "et_stop": { "ru": "Опустить", "en": "Drop" },
    "et_clients": { "ru": "клиентов:", "en": "clients:" },
    "et_captured": { "ru": "перехвачено:", "en": "captured:" },
    "et_creds": { "ru": "перехваченных вводов", "en": "captured entries" },
    "bt_classic": { "ru": "Classic-поиск (BR/EDR)", "en": "Classic scan (BR/EDR)" },
    "bt_target_ph": { "ru": "MAC устройства (AA:BB:CC:DD:EE:FF)", "en": "Device MAC (AA:BB:CC:DD:EE:FF)" },
    "gatt_connect": { "ru": "GATT: подключиться", "en": "GATT: connect" },
    "gatt_disconnect": { "ru": "GATT: отключиться", "en": "GATT: disconnect" },
    "gatt_services": { "ru": "Сервисы/характеристики:", "en": "Services/characteristics:" },
    "a2dp_play": { "ru": "A2DP: играть звук", "en": "A2DP: play tone" },
    "a2dp_stop": { "ru": "A2DP: стоп", "en": "A2DP: stop" },
    "a2dp_on": { "ru": "Звук идёт на", "en": "Streaming to" },
    "bt_classic_title": { "ru": "CLASSIC · GATT · A2DP", "en": "CLASSIC · GATT · A2DP" },
    "dlg_pcap": {
        "ru": "Папка для PCAP-файлов",
        "en": "PCAP files folder"
    },
    "dlg_scanlog": {
        "ru": "Папка для лога сканирования",
        "en": "Scan log folder"
    },
    "dlg_json": {
        "ru": "Папка для JSON-лога EAPOL/IGTK",
        "en": "EAPOL/IGTK JSON log folder"
    },
    "dlg_hashcat": {
        "ru": "Папка для файла hashcat",
        "en": "Hashcat file folder"
    },
    "set_title": {
        "ru": "// НАСТРОЙКИ",
        "en": "// SETTINGS"
    },
    "set_pcap": {
        "ru": "Записывать перехваченные пакеты (PCAP)",
        "en": "Save captured packets (PCAP)"
    },
    "no_folder": {
        "ru": "папка не выбрана",
        "en": "no folder selected"
    },
    "folder_btn": {
        "ru": "Папка…",
        "en": "Folder…"
    },
    "set_scanlog": {
        "ru": "Вести историю сканирования (CSV)",
        "en": "Keep scan history (CSV)"
    },
    "set_autostop": {
        "ru": "Стоп после перехвата",
        "en": "Stop after capture"
    },
    "set_json": {
        "ru": "Записывать EAPOL/IGTK в JSON",
        "en": "Log EAPOL/IGTK to JSON"
    },
    "set_glitch": {
        "ru": "Глитч-анимации",
        "en": "Glitch animations"
    },
    "close_btn": {
        "ru": "Закрыть",
        "en": "Close"
    },
    "ch_title": {
        "ru": "// КАНАЛЫ СКАНИРОВАНИЯ",
        "en": "// SCAN CHANNELS"
    },
    "ch_hint": {
        "ru": "Хоппер перебирает только отмеченные каналы",
        "en": "The hopper cycles only the checked channels"
    },
    "ch_all": {
        "ru": "Все каналы",
        "en": "All channels"
    },
    "disconnect": {
        "ru": "Отключиться",
        "en": "Disconnect"
    },
    "connect": {
        "ru": "Подключиться",
        "en": "Connect"
    },
    "board_found": {
        "ru": "✓ плата найдена: ",
        "en": "✓ board found: "
    },
    "scan": {
        "ru": "Скан",
        "en": "Scan"
    },
    "passive_eapol": {
        "ru": "Пассив EAPOL",
        "en": "Passive EAPOL"
    },
    "passive_igtk": {
        "ru": "Пассив IGTK",
        "en": "Passive IGTK"
    },
    "channels_menu": {
        "ru": "Каналы ▾",
        "en": "Channels ▾"
    },
    "settings": {
        "ru": "Настройки",
        "en": "Settings"
    },
    "ap_panel": {
        "ru": "ЭФИР · ТОЧКИ ДОСТУПА (",
        "en": "AIR · ACCESS POINTS ("
    },
    "ap_search": {
        "ru": "поиск: SSID или BSSID…",
        "en": "search: SSID or BSSID…"
    },
    "sort_signal": {
        "ru": "сигнал",
        "en": "signal"
    },
    "sort_channel": {
        "ru": "канал",
        "en": "channel"
    },
    "sort_clients": {
        "ru": "клиенты",
        "en": "clients"
    },
    "sort_name": {
        "ru": "имя",
        "en": "name"
    },
    "no_link": {
        "ru": "НЕТ СВЯЗИ С ПЛАТОЙ",
        "en": "NO LINK TO BOARD"
    },
    "scanning": {
        "ru": "СКАНИРУЮ ЭФИР…",
        "en": "SCANNING AIR…"
    },
    "scan_off": {
        "ru": "СКАН ВЫКЛЮЧЕН",
        "en": "SCAN OFF"
    },
    "hint_connect": {
        "ru": "Выбери порт и нажми «Подключиться» вверху",
        "en": "Pick a port and press «Connect» above"
    },
    "hint_beacons": {
        "ru": "Жду первые маяки от точек доступа…",
        "en": "Waiting for the first beacons from APs…"
    },
    "hint_scan": {
        "ru": "Включи тумблер «Скан» вверху",
        "en": "Turn on the «Scan» switch above"
    },
    "hidden": {
        "ru": "‹скрыта›",
        "en": "‹hidden›"
    },
    "ap_ch": {
        "ru": " · к",
        "en": " · ch"
    },
    "ap_cl": {
        "ru": " · кл:",
        "en": " · cl:"
    },
    "clients_exp": {
        "ru": "▸ клиенты",
        "en": "▸ clients"
    },
    "no_client_pkts": {
        "ru": "пакетов от клиентов ещё не видно",
        "en": "no client packets seen yet"
    },
    "target_lbl": {
        "ru": "ЦЕЛЬ",
        "en": "TARGET"
    },
    "no_target": {
        "ru": "цель не выбрана",
        "en": "no target selected"
    },
    "tg_channel": {
        "ru": " · канал ",
        "en": " · channel "
    },
    "atk_title": {
        "ru": "АТАКИ · БЕЗ PMF",
        "en": "ATTACKS · NON-PMF"
    },
    "grp_deauth": {
        "ru": "ДЕАУТ",
        "en": "DEAUTH"
    },
    "deauth_burst": {
        "ru": "Деаут цели — залп (вырубить всех клиентов)",
        "en": "Deauth target — burst (kick all clients)"
    },
    "deauth_cont": {
        "ru": "Деаут цели — непрерывно",
        "en": "Deauth target — continuous"
    },
    "deauth_all": {
        "ru": "Деаут: ВСЕ каналы (хоппинг, без цели)",
        "en": "Deauth: ALL channels (hopping, no target)"
    },
    "fake_nets": {
        "ru": "фейковые сети",
        "en": "fake networks"
    },
    "name_exp_open": {
        "ru": "▾ имя сети",
        "en": "▾ network name"
    },
    "name_exp": {
        "ru": "▸ имя сети",
        "en": "▸ network name"
    },
    "counter": {
        "ru": "счётчик",
        "en": "counter"
    },
    "beacon_ch": {
        "ru": "Beacon: канал цели",
        "en": "Beacon: target channel"
    },
    "beacon_all": {
        "ru": "Beacon: ВСЕ каналы (без цели)",
        "en": "Beacon: ALL channels (no target)"
    },
    "pmkid_atk": {
        "ru": "PMKID-атака (без клиентов)",
        "en": "PMKID attack (clientless)"
    },
    "atk_hint": {
        "ru": "«Залп» — кнопка: один раз рассылает деаут сразу всем клиентам точки (широковещательно). Тумблеры держат атаку включённой, пока не выключишь. Пункты «ВСЕ каналы» работают без выбранной цели — прыгают по всему эфиру.",
        "en": "«Burst» is a button: it sends one broadcast deauth to all clients of the target at once. The switches keep an attack running until you turn it off. The «ALL channels» items work without a selected target — they hop across the whole air."
    },
    "pmf_title": {
        "ru": "ОБХОД PMF · 802.11w",
        "en": "PMF BYPASS · 802.11w"
    },
    "pmf_set_open": {
        "ru": "▾ настройки",
        "en": "▾ settings"
    },
    "pmf_set": {
        "ru": "▸ настройки",
        "en": "▸ settings"
    },
    "client_lbl": {
        "ru": "Клиент:",
        "en": "Client:"
    },
    "quiet_lbl": {
        "ru": "Quiet, с:",
        "en": "Quiet, s:"
    },
    "replay_frame": {
        "ru": "Повторить кадр",
        "en": "Replay frame"
    },
    "forget": {
        "ru": "Забыть",
        "en": "Forget"
    },
    "captured_from": {
        "ru": "перехвачен от ",
        "en": "captured from "
    },
    "replays": {
        "ru": ", повторов: ",
        "en": ", replays: "
    },
    "nothing_captured": {
        "ru": "ничего не перехвачено",
        "en": "nothing captured"
    },
    "ble_title": {
        "ru": "BLUETOOTH LE · 2.4 ГГц",
        "en": "BLUETOOTH LE · 2.4 GHz"
    },
    "ble_recon": {
        "ru": "BLE-разведка",
        "en": "BLE recon"
    },
    "ble_spam": {
        "ru": "BLE-спам рекламой",
        "en": "BLE advertising spam"
    },
    "devices_cnt": {
        "ru": "устройств: ",
        "en": "devices: "
    },
    "ble_disabled": {
        "ru": "Прошивка собрана без BLE. Чтобы включить: ESP_BT_FEATURES_ENABLED=1 в BleManager.hpp + строки CONFIG_BT_* в sdkconfig, затем пересборка (см. BLUETOOTH_SETUP.md).",
        "en": "Firmware built without BLE. To enable: ESP_BT_FEATURES_ENABLED=1 in BleManager.hpp + CONFIG_BT_* lines in sdkconfig, then rebuild (see BLUETOOTH_SETUP.md)."
    },
    "ble_scanning": {
        "ru": "Сканирую эфир BLE…",
        "en": "Scanning BLE air…"
    },
    "ble_hint": {
        "ru": "Включи «BLE-разведка», чтобы увидеть устройства рядом.",
        "en": "Turn on «BLE recon» to see nearby devices."
    },
    "no_name": {
        "ru": "‹без имени›",
        "en": "‹no name›"
    },
    "trophies": {
        "ru": "ТРОФЕИ · ЗАХВАТЫ (",
        "en": "TROPHIES · CAPTURES ("
    },
    "trophies_hint": {
        "ru": "Пока ничего не поймано. Включи «Пассив EAPOL» или запусти атаку.",
        "en": "Nothing captured yet. Turn on «Passive EAPOL» or start an attack."
    },
    "export_pmkid": {
        "ru": "Экспорт PMKID (hashcat)",
        "en": "Export PMKID (hashcat)"
    },
    "telemetry": {
        "ru": "ТЕЛЕМЕТРИЯ",
        "en": "TELEMETRY"
    },
    "tm_attack": {
        "ru": "АТАКА: ",
        "en": "ATTACK: "
    },
    "tm_packets": {
        "ru": "пакетов: ",
        "en": "packets: "
    },
    "yes": {
        "ru": "ДА",
        "en": "YES"
    },
    "no": {
        "ru": "нет",
        "en": "no"
    },
    "tm_target": {
        "ru": "цель: ",
        "en": "target: "
    },
    "tm_packets2": {
        "ru": "  пакетов: ",
        "en": "  packets: "
    },
    "tm_session": {
        "ru": "сессия EAPOL всего: ",
        "en": "session EAPOL total: "
    }
})
}
