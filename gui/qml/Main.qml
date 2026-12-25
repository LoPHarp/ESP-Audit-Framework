import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 1200
    height: 780
    minimumWidth: 980
    minimumHeight: 640
    visible: true
    color: Theme.bg
    title: "ESP Audit — Controller"

    // Своя рамка окна: прячем системную (крестик/заголовок рисуем сами).
    flags: Qt.Window | Qt.FramelessWindowHint

    // --- Перетаскивание / изменение размера безрамочного окна ---
    // На Wayland нужен системный жест (startSystemMove/Resize); на X11 он тоже
    // есть. Если вдруг метода нет — откатываемся на ручной расчёт по дельте.
    function sysMove() {
        if (typeof window.startSystemMove === "function") { window.startSystemMove(); return true }
        return false
    }
    function sysResize(edges) {
        if (typeof window.startSystemResize === "function") { window.startSystemResize(edges); return true }
        return false
    }
    function applyManualResize(edges, dx, dy) {
        if (edges & Qt.RightEdge)  window.width  = Math.max(window.minimumWidth,  window.width + dx)
        if (edges & Qt.BottomEdge) window.height = Math.max(window.minimumHeight, window.height + dy)
        if (edges & Qt.LeftEdge) {
            var nw = Math.max(window.minimumWidth, window.width - dx)
            window.x += (window.width - nw); window.width = nw
        }
        if (edges & Qt.TopEdge) {
            var nh = Math.max(window.minimumHeight, window.height - dy)
            window.y += (window.height - nh); window.height = nh
        }
    }
    function toggleMaximize() {
        window.visibility = (window.visibility === Window.Maximized) ? Window.Windowed : Window.Maximized
    }

    // Кнопка управления окном (свернуть / развернуть / закрыть).
    component WinBtn: Item {
        id: wb
        property string glyph
        property color hoverColor: Theme.cyan
        signal activated()
        implicitWidth: 36
        implicitHeight: 26
        Rectangle {
            anchors.fill: parent
            color: wbMa.containsMouse ? Qt.rgba(wb.hoverColor.r, wb.hoverColor.g, wb.hoverColor.b, 0.18) : "transparent"
        }
        Label {
            anchors.centerIn: parent
            text: wb.glyph
            color: wbMa.containsMouse ? wb.hoverColor : Theme.muted
            font.pixelSize: 13
            font.family: Theme.mono
        }
        MouseArea { id: wbMa; anchors.fill: parent; hoverEnabled: true; onClicked: wb.activated() }
    }

    // Кнопка левой панели разделов (Wi-Fi / Bluetooth): иконка + подпись,
    // акцентная полоса слева у активного раздела.
    component NavButton: Rectangle {
        id: nb
        property string icon: ""
        property string label: ""
        property color accent: Theme.cyan
        property bool active: false
        signal activated()
        implicitWidth: 60
        implicitHeight: 56
        color: nb.active ? Theme.alpha(nb.accent, 0.16) : (nbMa.containsMouse ? Theme.alpha(nb.accent, 0.08) : "transparent")
        Rectangle { // акцентная полоса слева
            width: 3; height: parent.height
            color: nb.active ? nb.accent : "transparent"
        }
        ColumnLayout {
            anchors.centerIn: parent
            spacing: 4
            Icon {
                Layout.alignment: Qt.AlignHCenter
                name: nb.icon
                size: 20
                color: nb.active ? nb.accent : Theme.muted
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 54
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: nb.label
                color: nb.active ? nb.accent : Theme.muted
                font.pixelSize: 8
                font.bold: nb.active
                font.letterSpacing: 0.5
                font.capitalization: Font.AllUppercase
            }
        }
        MouseArea { id: nbMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: nb.activated() }
    }

    // ---- Состояние (сохранено из исходной версии) ----
    property var selectedAp: null
    property var expandedBssids: ({})
    property bool scanActive: false
    property bool autoStopOnCapture: false
    property string selectedClientMac: ""
    property int quietDurationSeconds: 67
    property string beaconSsidTemplate: "ERROR_0x8007045A"
    property bool beaconAppendCounter: true
    // Генератор имён SSID: применённый список (прошивка вещает его по кругу) и
    // флаг, что beacon spam использует список вместо шаблона со счётчиком.
    property var beaconSsidList: []
    property bool beaconUseList: false
    readonly property bool targetHasPmf: window.selectedAp && window.selectedAp.pmf !== "none"
    property string activeAttackKey: "none"
    property string bleKey: "none" // "none" | "scan" | "spam"
    property int scanChannelMask: 8191
    property bool beaconSettingsExpanded: false
    property bool pmfSettingsExpanded: false

    // ---- Зум всего интерфейса (Ctrl +/-/0, Ctrl+колесо) ----
    property real uiScale: 1.0
    function setUiScale(v) { window.uiScale = Math.max(0.75, Math.min(1.6, Math.round(v * 100) / 100)) }

    // ---- Раздел слева: "wifi" или "bt" — Wi-Fi и Bluetooth больше не свалены в одну кучу ----
    property string navSection: "wifi"

    // ---- Данные для графиков (анализ эфира) ----
    property var ppsHist: []
    property real _ppsLastVal: 0
    property double _ppsLastMs: 0
    // Принятые кадры/сек и темп деаутентификации (анализатор эфира + детектор).
    property var rxHist: []
    property real _airTotalLast: 0
    property real _airDeauthLast: 0
    property double _airLastMs: 0
    property real deauthRate: 0

    // ---- Новое состояние (поиск/сортировка) ----
    property string apFilter: ""
    property int apSort: 0 // 0=сигнал, 1=канал, 2=клиенты, 3=имя

    // ---- Логика из исходной версии (без изменений) ----
    function syncActiveAttackFromTelemetry() {
        var t = serialLink.telemetry
        var attack = t.attack || "none"

        // Bluetooth и Wi-Fi-атаки взаимоисключающи (устройство глушит одно радио
        // перед запуском другого), поэтому держим две метки согласованными.
        if (attack === "ble_scan") window.bleKey = "scan"
        else if (attack === "ble_spam") window.bleKey = "spam"
        else if (serialLink.bleSupported) window.bleKey = "none"
        // Если прошивка без BLE (bleSupported=false) — оставляем метку как есть,
        // а панель отдельно показывает, что нужно пересобрать прошивку.

        if (attack === "none" || attack === "ble_scan" || attack === "ble_spam") {
            window.activeAttackKey = "none"
            return
        }
        if (window.activeAttackKey !== "none") return

        if (attack === "deauth") window.activeAttackKey = (t.mode === "global") ? "deauth_global" : "deauth_spam"
        else if (attack === "beacon_spam") window.activeAttackKey = "beacon_channel"
        else if (attack === "pmkid") window.activeAttackKey = "pmkid"
        else if (attack === "pmf_bypass") window.activeAttackKey = "pmf_bypass"
    }

    function stopBleToggle() {
        window.bleKey = "none"
        serialLink.stopBle()
    }

    function stopAttackToggle() {
        window.activeAttackKey = "none"
        serialLink.stopAllAttacks()
    }

    // Счётчики для графика «точки по каналам» (2.4 ГГц, каналы 1..13).
    function channelCounts(aps) {
        var c = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
        if (!aps) return c
        for (var i = 0; i < aps.length; i++) {
            var ch = aps[i].channel
            if (ch >= 1 && ch <= 13) c[ch - 1]++
        }
        return c
    }

    // Распределение точек по уровню сигнала: [сильный, средний, слабый].
    function signalBuckets(aps) {
        var b = [0, 0, 0]
        if (!aps) return b
        for (var i = 0; i < aps.length; i++) {
            var r = aps[i].rssi
            if (r >= -60) b[0]++
            else if (r >= -75) b[1]++
            else b[2]++
        }
        return b
    }

    // Сэмпл скорости трафика атаки (пакетов/сек) в кольцевой буфер ppsHist.
    function samplePps() {
        var t = serialLink.telemetry
        var active = (t.attack === "deauth" || t.attack === "beacon_spam" || t.attack === "pmf_bypass")
        var now = Date.now()
        var cur = active ? (t.packets_sent || 0) : 0
        var rate = 0
        if (active && window._ppsLastMs > 0) {
            var dt = (now - window._ppsLastMs) / 1000
            if (dt > 0.05) rate = Math.max(0, (cur - window._ppsLastVal) / dt)
        }
        window._ppsLastVal = cur
        window._ppsLastMs = now
        var h = window.ppsHist.slice()
        h.push(rate)
        if (h.length > 48) h.shift()
        window.ppsHist = h
    }

    // Сэмпл принятых кадров/сек и темпа деаутентификации (анализатор + детектор).
    function sampleAir() {
        var t = serialLink.telemetry
        var now = Date.now()
        var total = t.air_total || 0
        var deauth = (t.air_deauth || 0) + (t.air_disassoc || 0)
        if (window._airLastMs > 0) {
            var dt = (now - window._airLastMs) / 1000
            if (dt > 0.05) {
                var rr = Math.max(0, (total - window._airTotalLast) / dt)
                window.deauthRate = Math.max(0, (deauth - window._airDeauthLast) / dt)
                var h = window.rxHist.slice()
                h.push(rr)
                if (h.length > 48) h.shift()
                window.rxHist = h
            }
        }
        window._airTotalLast = total
        window._airDeauthLast = deauth
        window._airLastMs = now
    }

    // Группы точек с одинаковым SSID, но разными BSSID — подозрение на Evil-Twin.
    function rogueGroups(aps) {
        var byName = ({})
        if (!aps) return []
        for (var i = 0; i < aps.length; i++) {
            var s = aps[i].ssid
            if (!s || s.length === 0) continue
            if (!byName[s]) byName[s] = ({})
            byName[s][aps[i].bssid] = true
        }
        var out = []
        for (var name in byName) {
            var n = Object.keys(byName[name]).length
            if (n >= 2) out.push({ ssid: name, count: n })
        }
        return out
    }

    // ---- Генератор имён SSID ----
    function genRandomSsids(count, minL, maxL, useUpper, useLower, useDigits, useSym, prefix) {
        var chars = ""
        if (useUpper) chars += "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        if (useLower) chars += "abcdefghijklmnopqrstuvwxyz"
        if (useDigits) chars += "0123456789"
        if (useSym) chars += "-_. !#@"
        if (chars.length === 0) chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        var pre = (prefix || "").substring(0, 24)
        var out = []
        for (var i = 0; i < count; i++) {
            var span = maxL - minL + 1
            if (span < 1) span = 1
            var L = minL + Math.floor(Math.random() * span)
            var s = pre
            for (var j = 0; j < L; j++)
                s += chars.charAt(Math.floor(Math.random() * chars.length))
            out.push(s.substring(0, 32))
        }
        return out
    }

    function splitLines(text) {
        var raw = (text || "").split("\n")
        var out = []
        for (var i = 0; i < raw.length; i++) {
            var s = raw[i].replace(/\r/g, "").replace(/^\s+|\s+$/g, "")
            if (s.length > 0) out.push(s.substring(0, 32))
        }
        return out
    }

    function countLines(text) {
        return window.splitLines(text).length
    }

    function loadSsidFile(fileUrl) {
        var xhr = new XMLHttpRequest()
        xhr.onreadystatechange = function() {
            if (xhr.readyState === XMLHttpRequest.DONE && (xhr.status === 200 || xhr.status === 0))
                ssidPreview.text = xhr.responseText
        }
        try {
            xhr.open("GET", fileUrl)
            xhr.send()
        } catch (e) {
            serialLink.lastInfo // no-op; ошибку чтения просто игнорируем
        }
    }

    function toggleExpanded(bssid) {
        var copy = Object.assign({}, expandedBssids)
        copy[bssid] = !copy[bssid]
        expandedBssids = copy
    }

    function stationsForAp(bssid) {
        var result = []
        var all = serialLink.stations
        for (var i = 0; i < all.length; i++) {
            if (all[i].bssid === bssid)
                result.push(all[i])
        }
        return result
    }

    function anyPmfApNearby() {
        var aps = serialLink.accessPoints
        for (var i = 0; i < aps.length; i++) {
            if (aps[i].pmf !== "none") return true
        }
        return false
    }

    function vendorSuffix(mac) {
        var v = serialLink.vendorForMac(mac)
        return v.length > 0 ? ("  ·  " + v) : ""
    }

    function lockScanToChannel(channel) {
        var newMask = 1 << (channel - 1)
        window.scanChannelMask = newMask
        serialLink.setScanChannelMask(newMask)
    }

    // ---- Новое: фильтрация + сортировка списка точек ----
    function filteredSortedAps() {
        var aps = serialLink.accessPoints.slice()
        var f = window.apFilter.toLowerCase()
        if (f.length > 0) {
            aps = aps.filter(function (ap) {
                return (ap.ssid && ap.ssid.toLowerCase().indexOf(f) >= 0)
                    || (ap.bssid && ap.bssid.toLowerCase().indexOf(f) >= 0)
            })
        }
        var s = window.apSort
        aps.sort(function (a, b) {
            if (s === 1) return a.channel - b.channel
            if (s === 2) return b.clients - a.clients
            if (s === 3) return (a.ssid || "").localeCompare(b.ssid || "")
            return b.rssi - a.rssi // сигнал (по умолчанию)
        })
        return aps
    }

    function rssiColor(rssi) {
        if (rssi >= -60) return Theme.green
        if (rssi >= -75) return Theme.cyan
        if (rssi >= -85) return Theme.warn
        return Theme.danger
    }

    Connections {
        target: serialLink
        function onTelemetryChanged() {
            window.syncActiveAttackFromTelemetry()
            window.samplePps()
            window.sampleAir()

            if (!window.autoStopOnCapture) return
            var t = serialLink.telemetry
            var captured = (t.attack === "pmkid" && t.caught)
                           || ((t.attack === "deauth" || t.attack === "beacon_spam") && (t.eapol_count || 0) > 0)
            if (captured) window.stopAttackToggle()
        }
    }

    // ===================== ФОН + ОВЕРЛЕИ =====================
    Backdrop {
        anchors.fill: parent
        z: -1
    }

    // ===================== КАСТОМНАЯ ВЕРХНЯЯ ПАНЕЛЬ ОКНА =====================
    Rectangle {
        id: titleBar
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: 34
        z: 50
        color: Qt.rgba(Theme.panel.r, Theme.panel.g, Theme.panel.b, 0.94)

        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }

        // Перетаскивание окна за пустые места шапки + двойной клик = развернуть.
        MouseArea {
            anchors.fill: parent
            property point cp: Qt.point(0, 0)
            property bool man: false
            onPressed: (m) => { if (!window.sysMove()) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) { window.x += m.x - cp.x; window.y += m.y - cp.y } }
            onDoubleClicked: window.toggleMaximize()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 4
            spacing: 9

            Image {
                source: "qrc:/icons/appicon.png"
                sourceSize.width: 20
                sourceSize.height: 20
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                smooth: true
            }
            // Пер-буквенный глитч: каждая буква сама по себе изредка на 0.4с
            // становится случайным символом и подсвечивается — глитчит только
            // изменённая буква, не всё слово.
            GlitchWord {
                text: "LoPHarp"
                color: Theme.green
                glitchColor: Theme.cyan
                font.pixelSize: 13
                font.bold: true
                font.letterSpacing: 2
            }
            Label {
                text: "// ESP AUDIT"
                color: Theme.muted
                font.pixelSize: 11
                font.family: Theme.mono
                font.letterSpacing: 1
            }

            Item { Layout.fillWidth: true }

            // Переключатель языка RU/EN
            Row {
                spacing: 0
                Layout.alignment: Qt.AlignVCenter
                Repeater {
                    model: ["RU", "EN"]
                    delegate: Rectangle {
                        required property string modelData
                        readonly property string code: modelData.toLowerCase()
                        width: 30; height: 22
                        color: I18n.lang === code ? Theme.alpha(Theme.cyan, 0.22) : "transparent"
                        Label {
                            anchors.centerIn: parent
                            text: modelData
                            color: I18n.lang === code ? Theme.cyan : Theme.muted
                            font.pixelSize: 11
                            font.bold: I18n.lang === code
                            font.family: Theme.mono
                        }
                        MouseArea { anchors.fill: parent; hoverEnabled: true; onClicked: I18n.lang = code }
                    }
                }
            }
            WinBtn { glyph: "—"; onActivated: window.showMinimized() }
            WinBtn { glyph: window.visibility === Window.Maximized ? "❐" : "▢"; onActivated: window.toggleMaximize() }
            WinBtn { glyph: "✕"; hoverColor: Theme.danger; onActivated: window.close() }
        }
    }

    // Зум всего интерфейса: Ctrl + / Ctrl - / Ctrl 0 (плюс Ctrl+колесо — см. bodyFlick ниже).
    Shortcut { sequence: StandardKey.ZoomIn; onActivated: window.setUiScale(window.uiScale + 0.1) }
    Shortcut { sequence: "Ctrl+="; onActivated: window.setUiScale(window.uiScale + 0.1) }
    Shortcut { sequence: StandardKey.ZoomOut; onActivated: window.setUiScale(window.uiScale - 0.1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: window.uiScale = 1.0 }

    // Тонкая рамка вокруг всего окна (системной рамки больше нет).
    Rectangle {
        anchors.fill: parent
        z: 40
        color: "transparent"
        border.color: Theme.border
        border.width: 1
    }

    // ===================== ГРИПСЫ ИЗМЕНЕНИЯ РАЗМЕРА =====================
    // Тонкие полоски по краям/углам. z выше контента, но они лишь по кромке.
    Item {
        anchors.fill: parent
        z: 60
        visible: window.visibility !== Window.Maximized

        // края
        MouseArea {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 5; cursorShape: Qt.SizeVerCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.TopEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.TopEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 5; cursorShape: Qt.SizeVerCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.BottomEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.BottomEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
            width: 5; cursorShape: Qt.SizeHorCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.LeftEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.LeftEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
            width: 5; cursorShape: Qt.SizeHorCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.RightEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.RightEdge, m.x - cp.x, m.y - cp.y) }
        }

        // углы
        MouseArea {
            anchors { left: parent.left; top: parent.top }
            width: 12; height: 12; cursorShape: Qt.SizeFDiagCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.LeftEdge | Qt.TopEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.LeftEdge | Qt.TopEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { right: parent.right; top: parent.top }
            width: 12; height: 12; cursorShape: Qt.SizeBDiagCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.RightEdge | Qt.TopEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.RightEdge | Qt.TopEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { left: parent.left; bottom: parent.bottom }
            width: 12; height: 12; cursorShape: Qt.SizeBDiagCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.LeftEdge | Qt.BottomEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.LeftEdge | Qt.BottomEdge, m.x - cp.x, m.y - cp.y) }
        }
        MouseArea {
            anchors { right: parent.right; bottom: parent.bottom }
            width: 12; height: 12; cursorShape: Qt.SizeFDiagCursor
            property point cp; property bool man: false
            onPressed: (m) => { if (!window.sysResize(Qt.RightEdge | Qt.BottomEdge)) { man = true; cp = Qt.point(m.x, m.y) } }
            onReleased: man = false
            onPositionChanged: (m) => { if (man) window.applyManualResize(Qt.RightEdge | Qt.BottomEdge, m.x - cp.x, m.y - cp.y) }
        }
    }

    // ===================== ДИАЛОГИ =====================
    FolderDialog {
        id: pcapFolderDialog
        title: I18n.t("dlg_pcap")
        onAccepted: serialLink.pcapFolder = selectedFolder
    }
    FolderDialog {
        id: scanLogFolderDialog
        title: I18n.t("dlg_scanlog")
        onAccepted: serialLink.scanLogFolder = selectedFolder
    }
    FolderDialog {
        id: igtkJsonFolderDialog
        title: I18n.t("dlg_json")
        onAccepted: serialLink.igtkJsonLogFolder = selectedFolder
    }
    FolderDialog {
        id: hashcatFolderDialog
        title: I18n.t("dlg_hashcat")
        onAccepted: serialLink.exportHashcatPmkid(selectedFolder)
    }

    Popup {
        id: settingsPopup
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        width: 460
        padding: 18
        background: Rectangle {
            color: Theme.panel
            border.color: Theme.cyan
            border.width: 1
            radius: 0
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            GlitchText { text: I18n.t("set_title"); color: Theme.cyan; font.pixelSize: 15; font.bold: true; font.letterSpacing: 1.5 }

            NeonCheck {
                text: I18n.t("set_pcap")
                checked: serialLink.pcapEnabled
                onToggled: serialLink.pcapEnabled = checked
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    color: Theme.muted
                    font.pixelSize: 11
                    text: serialLink.pcapFolder.length > 0 ? serialLink.pcapFolder : I18n.t("no_folder")
                }
                NeonButton { text: I18n.t("folder_btn"); onClicked: pcapFolderDialog.open() }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            NeonCheck {
                text: I18n.t("set_scanlog")
                checked: serialLink.scanLogEnabled
                onToggled: serialLink.scanLogEnabled = checked
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    color: Theme.muted
                    font.pixelSize: 11
                    text: serialLink.scanLogFolder.length > 0 ? serialLink.scanLogFolder : I18n.t("no_folder")
                }
                NeonButton { text: I18n.t("folder_btn"); onClicked: scanLogFolderDialog.open() }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            NeonCheck {
                text: I18n.t("set_autostop")
                checked: window.autoStopOnCapture
                onToggled: window.autoStopOnCapture = checked
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            NeonCheck {
                text: I18n.t("set_json")
                checked: serialLink.igtkJsonLogEnabled
                onToggled: serialLink.igtkJsonLogEnabled = checked
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    color: Theme.muted
                    font.pixelSize: 11
                    text: serialLink.igtkJsonLogFolder.length > 0 ? serialLink.igtkJsonLogFolder : I18n.t("no_folder")
                }
                NeonButton { text: I18n.t("folder_btn"); onClicked: igtkJsonFolderDialog.open() }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            NeonCheck {
                text: I18n.t("set_glitch")
                checked: Fx.animationsActive
                onToggled: Fx.animationsActive = checked
            }

            NeonButton {
                text: I18n.t("close_btn")
                accent: Theme.cyan
                Layout.alignment: Qt.AlignRight
                onClicked: settingsPopup.close()
            }
        }
    }

    Popup {
        id: channelsPopup
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 18
        background: Rectangle {
            color: Theme.panel
            border.color: Theme.cyan
            border.width: 1
            radius: 0
        }

        ColumnLayout {
            spacing: 8

            GlitchText { text: I18n.t("ch_title"); color: Theme.cyan; font.pixelSize: 14; font.bold: true; font.letterSpacing: 1.3 }
            Label { color: Theme.muted; font.pixelSize: 11; text: I18n.t("ch_hint") }

            GridLayout {
                columns: 7
                columnSpacing: 4
                rowSpacing: 4

                Repeater {
                    model: 13
                    delegate: NeonCheck {
                        required property int index
                        text: (index + 1).toString()
                        checked: (window.scanChannelMask & (1 << index)) !== 0
                        onToggled: {
                            var newMask = checked
                                ? (window.scanChannelMask | (1 << index))
                                : (window.scanChannelMask & ~(1 << index))
                            window.scanChannelMask = newMask
                            serialLink.setScanChannelMask(newMask)
                        }
                    }
                }
            }

            RowLayout {
                spacing: 8
                NeonButton {
                    text: I18n.t("ch_all")
                    onClicked: {
                        window.scanChannelMask = 8191
                        serialLink.setScanChannelMask(8191)
                    }
                }
                NeonButton { text: I18n.t("close_btn"); accent: Theme.cyan; onClicked: channelsPopup.close() }
            }
        }
    }

    // ===================== ГЕНЕРАТОР ИМЁН SSID (BEACON SPAM) =====================
    FileDialog {
        id: ssidFileDialog
        title: I18n.t("gen_file_title")
        nameFilters: ["Text files (*.txt)", "All files (*)"]
        onAccepted: window.loadSsidFile(selectedFile)
    }

    Popup {
        id: ssidGenPopup
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 18
        width: 520

        background: Rectangle {
            color: Theme.panel
            border.color: Theme.purple
            border.width: 1
            radius: 0
        }

        // Локальное состояние генератора
        property int genMode: 0  // 0 = случайные, 1 = из файла
        property int genCount: 20
        property int genMinLen: 6
        property int genMaxLen: 14
        property bool useUpper: true
        property bool useLower: true
        property bool useDigits: true
        property bool useSym: false

        ColumnLayout {
            width: ssidGenPopup.availableWidth
            spacing: 10

            GlitchText { text: I18n.t("gen_title"); color: Theme.purple; font.pixelSize: 14; font.bold: true; font.letterSpacing: 1.3 }
            Label { color: Theme.muted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true; text: I18n.t("gen_hint") }

            // Режим: случайные / из файла
            RowLayout {
                spacing: 6
                Repeater {
                    model: [{ key: "gen_mode_rand", v: 0 }, { key: "gen_mode_file", v: 1 }]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool sel: ssidGenPopup.genMode === modelData.v
                        implicitWidth: mlbl.implicitWidth + 24
                        implicitHeight: 28
                        color: sel ? Theme.alpha(Theme.purple, 0.22) : Theme.bg
                        border.color: sel ? Theme.purple : Theme.border
                        border.width: 1
                        Label {
                            id: mlbl
                            anchors.centerIn: parent
                            text: I18n.t(modelData.key)
                            color: sel ? Theme.text : Theme.muted
                            font.pixelSize: 12; font.family: Theme.mono
                        }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: ssidGenPopup.genMode = modelData.v }
                    }
                }
            }

            // --- Случайные ---
            ColumnLayout {
                visible: ssidGenPopup.genMode === 0
                Layout.fillWidth: true
                spacing: 8

                GridLayout {
                    columns: 4
                    columnSpacing: 10
                    rowSpacing: 6
                    Label { text: I18n.t("gen_count"); color: Theme.muted; font.pixelSize: 11 }
                    NeonSpinBox { from: 1; to: 64; value: ssidGenPopup.genCount; onValueModified: ssidGenPopup.genCount = value; Layout.preferredWidth: 96 }
                    Label { text: I18n.t("gen_len"); color: Theme.muted; font.pixelSize: 11 }
                    RowLayout {
                        spacing: 4
                        NeonSpinBox { id: spMin; from: 3; to: 32; value: ssidGenPopup.genMinLen; onValueModified: ssidGenPopup.genMinLen = value; Layout.preferredWidth: 84 }
                        Label { text: "–"; color: Theme.muted }
                        NeonSpinBox { id: spMax; from: 3; to: 32; value: ssidGenPopup.genMaxLen; onValueModified: ssidGenPopup.genMaxLen = value; Layout.preferredWidth: 84 }
                    }
                }
                RowLayout {
                    spacing: 12
                    NeonCheck { text: "A–Z"; checked: ssidGenPopup.useUpper; onToggled: ssidGenPopup.useUpper = checked }
                    NeonCheck { text: "a–z"; checked: ssidGenPopup.useLower; onToggled: ssidGenPopup.useLower = checked }
                    NeonCheck { text: "0–9"; checked: ssidGenPopup.useDigits; onToggled: ssidGenPopup.useDigits = checked }
                    NeonCheck { text: I18n.t("gen_sym"); checked: ssidGenPopup.useSym; onToggled: ssidGenPopup.useSym = checked }
                }
                RowLayout {
                    spacing: 8
                    Label { text: I18n.t("gen_prefix"); color: Theme.muted; font.pixelSize: 11 }
                    NeonField { id: genPrefix; Layout.preferredWidth: 160; placeholderText: "WiFi-" }
                }
                NeonButton {
                    text: I18n.t("gen_generate")
                    accent: Theme.purple
                    onClicked: {
                        var lo = Math.min(ssidGenPopup.genMinLen, ssidGenPopup.genMaxLen)
                        var hi = Math.max(ssidGenPopup.genMinLen, ssidGenPopup.genMaxLen)
                        var list = window.genRandomSsids(ssidGenPopup.genCount, lo, hi,
                                                         ssidGenPopup.useUpper, ssidGenPopup.useLower,
                                                         ssidGenPopup.useDigits, ssidGenPopup.useSym,
                                                         genPrefix.text)
                        ssidPreview.text = list.join("\n")
                    }
                }
            }

            // --- Из файла ---
            ColumnLayout {
                visible: ssidGenPopup.genMode === 1
                Layout.fillWidth: true
                spacing: 6
                Label { text: I18n.t("gen_file_hint"); color: Theme.muted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                NeonButton { text: I18n.t("gen_file_pick"); accent: Theme.cyan; onClicked: ssidFileDialog.open() }
            }

            // --- Предпросмотр (редактируемый) ---
            RowLayout {
                Layout.fillWidth: true
                Label { text: I18n.t("gen_preview"); color: Theme.muted; font.pixelSize: 11; Layout.fillWidth: true }
                Label {
                    text: window.countLines(ssidPreview.text) + " " + I18n.t("gen_names")
                    color: Theme.cyan; font.pixelSize: 11; font.family: Theme.mono
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                color: Theme.bg
                border.color: Theme.border
                border.width: 1
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 1
                    clip: true
                    TextArea {
                        id: ssidPreview
                        color: Theme.text
                        font.pixelSize: 12
                        font.family: Theme.mono
                        selectionColor: Theme.purple
                        selectedTextColor: "white"
                        selectByMouse: true
                        wrapMode: TextArea.NoWrap
                        placeholderText: I18n.t("gen_preview_ph")
                        background: null
                    }
                }
            }

            // --- Кнопки ---
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                NeonButton {
                    text: I18n.t("gen_apply")
                    accent: Theme.green
                    onClicked: {
                        var list = window.splitLines(ssidPreview.text)
                        if (list.length === 0) return
                        window.beaconSsidList = list
                        window.beaconUseList = true
                        serialLink.setBeaconSsidList(list)
                        ssidGenPopup.close()
                    }
                }
                NeonButton {
                    text: I18n.t("gen_reset")
                    onClicked: {
                        window.beaconSsidList = []
                        window.beaconUseList = false
                        serialLink.clearBeaconSsidList()
                    }
                }
                Item { Layout.fillWidth: true }
                NeonButton { text: I18n.t("close_btn"); accent: Theme.cyan; onClicked: ssidGenPopup.close() }
            }
        }
    }

    // ===================== КОМПОНОВКА =====================
    // Зум: appContent масштабируется как единое целое (scale: uiScale), а
    // bodyFlick даёт прокрутку, когда увеличенный контент не помещается в окно.
    Flickable {
        id: bodyFlick
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        anchors.margins: 14
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: appContent.width * window.uiScale
        contentHeight: appContent.height * window.uiScale

        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

        // Ctrl+колесо — зум; обычное колесо проходит дальше, на прокрутку Flickable.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            propagateComposedEvents: true
            onWheel: (wheel) => {
                if (wheel.modifiers & Qt.ControlModifier) {
                    window.setUiScale(window.uiScale + (wheel.angleDelta.y > 0 ? 0.1 : -0.1))
                    wheel.accepted = true
                } else {
                    wheel.accepted = false
                }
            }
        }

    ColumnLayout {
        id: appContent
        width: bodyFlick.width
        height: bodyFlick.height
        scale: window.uiScale
        transformOrigin: Item.TopLeft
        spacing: 10

        // ---------- HUD-шапка ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 54
            color: Qt.rgba(Theme.panel.r, Theme.panel.g, Theme.panel.b, 0.78)
            border.color: Theme.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 14

                Rectangle { width: 10; height: 10; radius: 5; color: serialLink.connected ? Theme.green : Theme.danger
                    SequentialAnimation on opacity {
                        running: Fx.animationsActive
                        loops: Animation.Infinite
                        NumberAnimation { from: 1; to: 0.35; duration: 900 }
                        NumberAnimation { from: 0.35; to: 1; duration: 900 }
                    }
                }
                GlitchText {
                    text: "ESPAUDIT // CONTROLLER"
                    color: Theme.text
                    font.pixelSize: 18
                    font.bold: true
                    font.letterSpacing: 2.5
                    intensity: 1.4
                }
                Label {
                    color: serialLink.connected ? Theme.green : Theme.muted
                    font.pixelSize: 12
                    font.family: Theme.mono
                    text: serialLink.connected ? "LINK UP" : "LINK DOWN"
                }

                Item { Layout.fillWidth: true }

                // Зум интерфейса: Ctrl +/-/0 или кнопки здесь.
                RowLayout {
                    spacing: 2
                    WinBtn { glyph: "−"; hoverColor: Theme.cyan; onActivated: window.setUiScale(window.uiScale - 0.1) }
                    Label {
                        text: Math.round(window.uiScale * 100) + "%"
                        color: Theme.muted
                        font.pixelSize: 11
                        font.family: Theme.mono
                        Layout.preferredWidth: 34
                        horizontalAlignment: Text.AlignHCenter
                        MouseArea { anchors.fill: parent; onClicked: window.uiScale = 1.0; cursorShape: Qt.PointingHandCursor }
                    }
                    WinBtn { glyph: "+"; hoverColor: Theme.cyan; onActivated: window.setUiScale(window.uiScale + 0.1) }
                }

                // мини-статистика
                Repeater {
                    model: [
                        { k: "AP", v: serialLink.accessPoints.length, c: Theme.cyan },
                        { k: "STA", v: serialLink.stations.length, c: Theme.purple },
                        { k: "EAPOL", v: (serialLink.telemetry.session_eapol || 0), c: Theme.green }
                    ]
                    delegate: ColumnLayout {
                        required property var modelData
                        spacing: 0
                        Label { text: modelData.k; color: Theme.muted; font.pixelSize: 9; font.letterSpacing: 1; Layout.alignment: Qt.AlignHCenter }
                        Label { text: modelData.v; color: modelData.c; font.pixelSize: 18; font.bold: true; font.family: Theme.mono; Layout.alignment: Qt.AlignHCenter }
                    }
                }
            }
        }

        // ---------- Командная панель ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 48
            color: Qt.rgba(Theme.panel.r, Theme.panel.g, Theme.panel.b, 0.6)
            border.color: Theme.border
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 8

                NeonComboBox {
                    id: portsCombo
                    model: serialLink.availablePorts
                    Layout.preferredWidth: 150
                    Component.onCompleted: {
                        var sug = serialLink.suggestedPort()
                        if (sug.length > 0) {
                            var i = serialLink.availablePorts.indexOf(sug)
                            if (i >= 0) currentIndex = i
                        }
                    }
                }
                NeonButton {
                    text: "↻"
                    onClicked: serialLink.refreshPorts()
                }
                NeonButton {
                    text: serialLink.connected ? I18n.t("disconnect") : I18n.t("connect")
                    accent: serialLink.connected ? Theme.danger : Theme.green
                    filled: !serialLink.connected && portsCombo.currentText.length > 0
                    onClicked: serialLink.connected
                               ? serialLink.disconnectPort()
                               : serialLink.connectToPort(portsCombo.currentText)
                }
                Label {
                    visible: !serialLink.connected && serialLink.suggestedPort().length > 0
                    color: Theme.green
                    font.pixelSize: 11
                    text: I18n.t("board_found") + serialLink.suggestedPort()
                }

                Item { Layout.fillWidth: true }

                NeonSwitch {
                    text: I18n.t("scan")
                    accent: Theme.cyan
                    checked: window.scanActive
                    onToggled: {
                        window.scanActive = checked
                        if (checked) serialLink.startScan()
                        else serialLink.stopScan()
                    }
                }
                NeonCheck {
                    text: I18n.t("passive_eapol")
                    onToggled: serialLink.setPassiveEapol(checked)
                }
                NeonCheck {
                    text: I18n.t("passive_igtk")
                    onToggled: serialLink.setPassiveIgtk(checked)
                }
                NeonButton { text: I18n.t("channels_menu"); onClicked: channelsPopup.open() }
                NeonButton { text: I18n.t("settings"); accent: Theme.purple; onClicked: settingsPopup.open() }
            }
        }

        // ---------- Тело ----------
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            // ===== Левая панель: разделы (Wi-Fi / Bluetooth разведены) =====
            Rectangle {
                Layout.preferredWidth: 60
                Layout.fillHeight: true
                color: Qt.rgba(Theme.panel.r, Theme.panel.g, Theme.panel.b, 0.5)
                border.color: Theme.border
                border.width: 1

                ColumnLayout {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.topMargin: 10
                    spacing: 4
                    NavButton {
                        Layout.alignment: Qt.AlignHCenter
                        icon: "wifi"
                        label: "WI-FI"
                        accent: Theme.cyan
                        active: window.navSection === "wifi"
                        onActivated: window.navSection = "wifi"
                    }
                    NavButton {
                        Layout.alignment: Qt.AlignHCenter
                        icon: "bluetooth"
                        label: "BLUETOOTH"
                        accent: Theme.blue
                        active: window.navSection === "bt"
                        onActivated: window.navSection = "bt"
                    }
                }
            }

            // ===== Левая колонка: эфир =====
            NeonPanel {
                visible: window.navSection === "wifi"
                Layout.preferredWidth: 440
                Layout.fillHeight: true
                title: I18n.t("ap_panel") + serialLink.accessPoints.length + ")"
                accent: Theme.cyan
                icon: "wifi"

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        NeonField {
                            id: apSearch
                            Layout.fillWidth: true
                            placeholderText: I18n.t("ap_search")
                            onTextChanged: window.apFilter = text
                        }
                        NeonComboBox {
                            Layout.preferredWidth: 130
                            model: [I18n.t("sort_signal"), I18n.t("sort_channel"), I18n.t("sort_clients"), I18n.t("sort_name")]
                            onActivated: window.apSort = currentIndex
                        }
                    }

                    // Пустые состояния
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: serialLink.accessPoints.length === 0
                        spacing: 4
                        Item { Layout.preferredHeight: 28 }
                        GlitchText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: !serialLink.connected ? I18n.t("no_link")
                                                        : (window.scanActive ? I18n.t("scanning") : I18n.t("scan_off"))
                            color: Theme.muted
                            font.pixelSize: 14
                            font.letterSpacing: 1.5
                        }
                        Label {
                            Layout.fillWidth: true
                            color: Theme.muted
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            text: !serialLink.connected ? I18n.t("hint_connect")
                                                        : (window.scanActive ? I18n.t("hint_beacons") : I18n.t("hint_scan"))
                        }
                    }

                    ListView {
                        id: apList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: window.filteredSortedAps()
                        ScrollIndicator.vertical: ScrollIndicator {}

                        delegate: Rectangle {
                            id: apDelegate
                            required property var modelData
                            width: apList.width
                            readonly property bool isSel: window.selectedAp && window.selectedAp.bssid === modelData.bssid
                            readonly property bool expanded: !!window.expandedBssids[modelData.bssid]
                            readonly property var clientStations: expanded ? window.stationsForAp(modelData.bssid) : []
                            implicitHeight: apCol.implicitHeight + 12
                            color: isSel ? Qt.rgba(Theme.cyan.r, Theme.cyan.g, Theme.cyan.b, 0.12) : "transparent"
                            border.width: isSel ? 1 : 0
                            border.color: Theme.cyan

                            MouseArea {
                                anchors.fill: parent
                                onClicked: window.selectedAp = modelData
                            }

                            ColumnLayout {
                                id: apCol
                                x: 8; y: 6
                                width: parent.width - 16
                                spacing: 2

                                RowLayout {
                                    Layout.fillWidth: true
                                    // сигнал-бары
                                    Row {
                                        spacing: 2
                                        Repeater {
                                            model: 4
                                            delegate: Rectangle {
                                                required property int index
                                                width: 4
                                                height: 6 + index * 3
                                                anchors.bottom: parent.bottom
                                                color: (modelData.rssi >= (-90 + index * 12)) ? window.rssiColor(modelData.rssi) : Theme.border
                                            }
                                        }
                                    }
                                    Label {
                                        text: modelData.ssid.length > 0 ? modelData.ssid : I18n.t("hidden")
                                        color: Theme.text
                                        font.bold: true
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Tag { visible: modelData.wpa3; text: "WPA3"; accent: Theme.purple }
                                    Tag { visible: modelData.pmf !== "none"; text: "PMF"; accent: Theme.warn }
                                    Label {
                                        text: modelData.rssi + "dBm"
                                        color: window.rssiColor(modelData.rssi)
                                        font.pixelSize: 11
                                        font.family: Theme.mono
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        font.pixelSize: 10
                                        color: Theme.muted
                                        text: modelData.bssid + I18n.t("ap_ch") + modelData.channel + I18n.t("ap_cl") + modelData.clients + window.vendorSuffix(modelData.bssid)
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        font.pixelSize: 10
                                        color: Theme.link
                                        text: "📡"
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: window.lockScanToChannel(modelData.channel) }
                                    }
                                    Label {
                                        visible: modelData.clients > 0
                                        font.pixelSize: 10
                                        color: Theme.link
                                        text: apDelegate.expanded ? "▾" : I18n.t("clients_exp")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: window.toggleExpanded(modelData.bssid) }
                                    }
                                }

                                // клиенты
                                ColumnLayout {
                                    visible: apDelegate.expanded
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 10
                                    spacing: 1
                                    Label {
                                        visible: apDelegate.clientStations.length === 0
                                        font.pixelSize: 10
                                        color: Theme.muted
                                        text: I18n.t("no_client_pkts")
                                    }
                                    Repeater {
                                        model: apDelegate.clientStations
                                        delegate: RowLayout {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Label {
                                                font.pixelSize: 10
                                                color: Theme.text
                                                text: "• " + modelData.mac + "  " + modelData.rssi + "dBm" + window.vendorSuffix(modelData.mac)
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                            Label {
                                                font.pixelSize: 10
                                                color: Theme.danger
                                                text: "deauth"
                                                MouseArea {
                                                    anchors.fill: parent; anchors.margins: -4
                                                    onClicked: serialLink.startDeauth("single", apDelegate.modelData.bssid, modelData.mac, apDelegate.modelData.channel)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ===== Правая колонка =====
            ColumnLayout {
                visible: window.navSection === "wifi"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                // Цель
                NeonPanel {
                    Layout.fillWidth: true
                    accent: window.selectedAp ? Theme.green : Theme.border
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 2
                        Label { text: I18n.t("target_lbl"); color: Theme.muted; font.pixelSize: 10; font.letterSpacing: 2 }
                        GlitchText {
                            width: parent.width
                            text: window.selectedAp
                                  ? (window.selectedAp.ssid.length > 0 ? window.selectedAp.ssid : I18n.t("hidden"))
                                  : I18n.t("no_target")
                            color: window.selectedAp ? Theme.green : Theme.muted
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Label {
                            visible: window.selectedAp
                            color: Theme.muted
                            font.pixelSize: 11
                            font.family: Theme.mono
                            text: window.selectedAp ? (window.selectedAp.bssid + I18n.t("tg_channel") + window.selectedAp.channel + " · PMF: " + window.selectedAp.pmf) : ""
                        }
                    }
                }

                // Атаки + трофеи в прокрутке
                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: parent.width
                        spacing: 10

                        // ---- Без PMF ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("atk_title")
                            accent: Theme.green
                            icon: "target"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 10

                                // ===================== ДЕАУТ =====================
                                Label { text: I18n.t("grp_deauth"); color: Theme.danger; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }

                                // По выбранной цели (нужна точка из списка слева)
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    enabled: window.selectedAp !== null
                                    opacity: window.selectedAp !== null ? 1.0 : 0.45

                                    NeonButton {
                                        text: I18n.t("deauth_burst")
                                        Layout.fillWidth: true
                                        accent: Theme.danger
                                        opacity: window.targetHasPmf ? 0.5 : 1.0
                                        onClicked: serialLink.startDeauth("broadcast_ap", window.selectedAp.bssid, "", window.selectedAp.channel)
                                    }
                                    NeonSwitch {
                                        text: I18n.t("deauth_cont")
                                        accent: Theme.danger
                                        Layout.fillWidth: true
                                        opacity: window.targetHasPmf ? 0.5 : 1.0
                                        checked: window.activeAttackKey === "deauth_spam"
                                        onToggled: {
                                            if (checked) { window.activeAttackKey = "deauth_spam"; serialLink.startDeauth("spam_ap", window.selectedAp.bssid, "", window.selectedAp.channel) }
                                            else window.stopAttackToggle()
                                        }
                                    }
                                }
                                // Глобально — цель НЕ нужна, прыгает по всем каналам.
                                NeonSwitch {
                                    text: I18n.t("deauth_all")
                                    accent: Theme.danger
                                    Layout.fillWidth: true
                                    checked: window.activeAttackKey === "deauth_global"
                                    onToggled: {
                                        if (checked) { window.activeAttackKey = "deauth_global"; serialLink.startDeauth("global", "", "", 1) }
                                        else window.stopAttackToggle()
                                    }
                                }

                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

                                // ===================== BEACON SPAM =====================
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Label { text: "BEACON SPAM"; color: Theme.purple; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
                                    Label { text: I18n.t("fake_nets"); color: Theme.muted; font.pixelSize: 10 }
                                    Item { Layout.fillWidth: true }
                                    Label {
                                        font.pixelSize: 11; color: Theme.purple
                                        text: I18n.t("gen_open")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; cursorShape: Qt.PointingHandCursor; onClicked: ssidGenPopup.open() }
                                    }
                                    Label {
                                        font.pixelSize: 11; color: Theme.link
                                        text: window.beaconSettingsExpanded ? I18n.t("name_exp_open") : I18n.t("name_exp")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: window.beaconSettingsExpanded = !window.beaconSettingsExpanded }
                                    }
                                }
                                RowLayout {
                                    visible: window.beaconSettingsExpanded && !window.beaconUseList
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 10
                                    spacing: 8
                                    Label { text: "SSID:"; color: Theme.muted; font.pixelSize: 11 }
                                    NeonField {
                                        Layout.preferredWidth: 200
                                        text: window.beaconSsidTemplate
                                        onTextChanged: window.beaconSsidTemplate = text
                                        placeholderText: "ERROR_0x8007045A"
                                    }
                                    NeonCheck {
                                        text: I18n.t("counter")
                                        checked: window.beaconAppendCounter
                                        onToggled: window.beaconAppendCounter = checked
                                    }
                                }
                                RowLayout {
                                    visible: window.beaconSettingsExpanded && window.beaconUseList
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 10
                                    spacing: 8
                                    Label {
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        color: Theme.green; font.pixelSize: 11; font.family: Theme.mono
                                        text: I18n.t("gen_active") + " " + window.beaconSsidList.length + " " + I18n.t("gen_names")
                                    }
                                    Label {
                                        font.pixelSize: 11; color: Theme.link
                                        text: I18n.t("gen_edit")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; cursorShape: Qt.PointingHandCursor; onClicked: ssidGenPopup.open() }
                                    }
                                    Label {
                                        font.pixelSize: 11; color: Theme.danger
                                        text: I18n.t("gen_reset_short")
                                        MouseArea {
                                            anchors.fill: parent; anchors.margins: -4; cursorShape: Qt.PointingHandCursor
                                            onClicked: { window.beaconSsidList = []; window.beaconUseList = false; serialLink.clearBeaconSsidList() }
                                        }
                                    }
                                }
                                NeonSwitch {
                                    text: I18n.t("beacon_ch")
                                    accent: Theme.purple
                                    Layout.fillWidth: true
                                    enabled: window.selectedAp !== null
                                    opacity: window.selectedAp !== null ? 1.0 : 0.45
                                    checked: window.activeAttackKey === "beacon_channel"
                                    onToggled: {
                                        if (checked) { window.activeAttackKey = "beacon_channel"; serialLink.startBeaconSpam(window.selectedAp.channel, window.beaconSsidTemplate, window.beaconAppendCounter) }
                                        else window.stopAttackToggle()
                                    }
                                }
                                NeonSwitch {
                                    text: I18n.t("beacon_all")
                                    accent: Theme.purple
                                    Layout.fillWidth: true
                                    checked: window.activeAttackKey === "beacon_all"
                                    onToggled: {
                                        if (checked) { window.activeAttackKey = "beacon_all"; serialLink.startBeaconSpam(0, window.beaconSsidTemplate, window.beaconAppendCounter) }
                                        else window.stopAttackToggle()
                                    }
                                }

                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

                                // ===================== PMKID =====================
                                Label { text: "PMKID"; color: Theme.green; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5 }
                                NeonSwitch {
                                    text: I18n.t("pmkid_atk")
                                    accent: Theme.green
                                    Layout.fillWidth: true
                                    enabled: window.selectedAp !== null
                                    opacity: window.selectedAp !== null ? 1.0 : 0.45
                                    checked: window.activeAttackKey === "pmkid"
                                    onToggled: {
                                        if (checked) { window.activeAttackKey = "pmkid"; serialLink.startPmkid(window.selectedAp.bssid, window.selectedAp.ssid, window.selectedAp.channel) }
                                        else window.stopAttackToggle()
                                    }
                                }

                                // Пояснение: кнопка vs тумблеры, и что такое broadcast.
                                Label {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 2
                                    wrapMode: Text.WordWrap
                                    color: Theme.muted
                                    font.pixelSize: 10
                                    text: I18n.t("atk_hint")
                                }
                            }
                        }

                        // ---- Обход PMF ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("pmf_title")
                            accent: Theme.warn
                            icon: "shield"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 6
                                enabled: window.selectedAp !== null

                                RowLayout {
                                    spacing: 6
                                    NeonSwitch {
                                        text: "SA-Query + Quiet"
                                        accent: Theme.warn
                                        enabled: window.selectedClientMac.length > 0
                                        opacity: window.targetHasPmf ? 1.0 : 0.5
                                        checked: window.activeAttackKey === "pmf_bypass"
                                        onToggled: {
                                            if (checked) { window.activeAttackKey = "pmf_bypass"; serialLink.startPmfBypass(window.selectedAp.bssid, window.selectedAp.ssid, window.selectedClientMac, window.selectedAp.channel, window.quietDurationSeconds) }
                                            else window.stopAttackToggle()
                                        }
                                    }
                                    Label {
                                        font.pixelSize: 11; color: Theme.link
                                        text: window.pmfSettingsExpanded ? I18n.t("pmf_set_open") : I18n.t("pmf_set")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: window.pmfSettingsExpanded = !window.pmfSettingsExpanded }
                                    }
                                }
                                RowLayout {
                                    visible: window.pmfSettingsExpanded
                                    Layout.leftMargin: 10
                                    spacing: 8
                                    Label { text: I18n.t("client_lbl"); color: Theme.muted; font.pixelSize: 11 }
                                    NeonComboBox {
                                        Layout.preferredWidth: 180
                                        model: window.selectedAp ? window.stationsForAp(window.selectedAp.bssid).map(function (s) { return s.mac }) : []
                                        onActivated: window.selectedClientMac = currentText
                                    }
                                    Label { text: I18n.t("quiet_lbl"); color: Theme.muted; font.pixelSize: 11 }
                                    NeonSpinBox {
                                        from: 1; to: 67
                                        value: window.quietDurationSeconds
                                        onValueModified: window.quietDurationSeconds = value
                                    }
                                }
                                RowLayout {
                                    spacing: 8
                                    Label { text: "IGTK:"; color: Theme.muted; font.pixelSize: 11 }
                                    NeonButton {
                                        text: I18n.t("replay_frame")
                                        enabled: !!serialLink.telemetry.igtk_captured
                                        onClicked: serialLink.igtkReplay()
                                    }
                                    NeonButton {
                                        text: I18n.t("forget")
                                        accent: Theme.danger
                                        enabled: !!serialLink.telemetry.igtk_captured
                                        onClicked: serialLink.igtkClear()
                                    }
                                    Label {
                                        font.pixelSize: 10; color: Theme.muted
                                        text: serialLink.telemetry.igtk_captured
                                              ? (I18n.t("captured_from") + serialLink.telemetry.igtk_bssid + I18n.t("replays") + (serialLink.telemetry.igtk_replays || 0))
                                              : I18n.t("nothing_captured")
                                    }
                                }
                            }
                        }

                        // ---- Трофеи ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("trophies") + serialLink.captures.length + ")"
                            accent: Theme.green
                            icon: "trophy"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 6

                                Label {
                                    visible: serialLink.captures.length === 0
                                    color: Theme.muted
                                    font.pixelSize: 11
                                    text: I18n.t("trophies_hint")
                                }

                                Repeater {
                                    model: serialLink.captures
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Label {
                                            Layout.fillWidth: true
                                            color: Theme.text
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            text: (modelData.ssid && modelData.ssid.length > 0 ? modelData.ssid : I18n.t("hidden")) + "  " + modelData.bssid
                                        }
                                        Tag { text: "EAPOL×" + modelData.eapol; accent: Theme.cyan; on: modelData.eapol > 0 }
                                        Tag { text: "PMKID"; accent: Theme.green; on: modelData.pmkid }
                                        Tag { text: "IGTK"; accent: Theme.purple; on: modelData.igtk }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    NeonButton {
                                        text: I18n.t("export_pmkid")
                                        accent: Theme.green
                                        onClicked: hashcatFolderDialog.open()
                                    }
                                    Label {
                                        visible: serialLink.lastInfo.length > 0
                                        Layout.fillWidth: true
                                        color: Theme.green
                                        font.pixelSize: 10
                                        elide: Text.ElideMiddle
                                        text: serialLink.lastInfo
                                    }
                                }
                            }
                        }

                        // ---- Телеметрия ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("telemetry")
                            accent: Theme.cyan
                            icon: "gauge"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 3
                                Label {
                                    color: (serialLink.telemetry.attack && serialLink.telemetry.attack !== "none") ? Theme.danger : Theme.muted
                                    font.pixelSize: 13; font.bold: true; font.family: Theme.mono
                                    text: I18n.t("tm_attack") + (serialLink.telemetry.attack || "none").toUpperCase()
                                }
                                Label {
                                    color: Theme.text; font.pixelSize: 12; font.family: Theme.mono
                                    visible: serialLink.telemetry.attack === "deauth" || serialLink.telemetry.attack === "beacon_spam"
                                    text: I18n.t("tm_packets") + (serialLink.telemetry.packets_sent || 0) + "   EAPOL: " + (serialLink.telemetry.eapol_count || 0)
                                }
                                Label {
                                    color: Theme.text; font.pixelSize: 12; font.family: Theme.mono
                                    visible: serialLink.telemetry.attack === "pmkid"
                                    text: "auth: " + (serialLink.telemetry.auth_sent || 0) + "  assoc: " + (serialLink.telemetry.assoc_sent || 0) + "  PMKID: " + (serialLink.telemetry.caught ? I18n.t("yes") : I18n.t("no"))
                                }
                                Label {
                                    color: Theme.text; font.pixelSize: 12; font.family: Theme.mono
                                    visible: serialLink.telemetry.attack === "pmf_bypass"
                                    text: I18n.t("tm_target") + (serialLink.telemetry.target_ap || "") + I18n.t("tm_packets2") + (serialLink.telemetry.packets_sent || 0)
                                }
                                Label {
                                    color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                    text: I18n.t("tm_session") + (serialLink.telemetry.session_eapol || 0)
                                }
                            }
                        }

                        // ---- Анализ эфира: графики (каналы / сигнал / трафик) ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("air_title")
                            accent: Theme.blue
                            icon: "wave"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 8

                                // Точки доступа по каналам
                                Label {
                                    text: I18n.t("air_channels")
                                    color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                }
                                BarChart {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 92
                                    visible: serialLink.accessPoints.length > 0
                                    values: window.channelCounts(serialLink.accessPoints)
                                    labels: ["1","2","3","4","5","6","7","8","9","10","11","12","13"]
                                    barColor: Theme.cyan
                                }
                                Label {
                                    visible: serialLink.accessPoints.length === 0
                                    text: I18n.t("air_empty")
                                    color: Theme.alpha(Theme.muted, 0.7); font.pixelSize: 11; font.family: Theme.mono
                                    Layout.topMargin: 4; Layout.bottomMargin: 4
                                }

                                Divider { Layout.fillWidth: true; visible: serialLink.accessPoints.length > 0 }

                                // Уровень сигнала точек
                                RowLayout {
                                    Layout.fillWidth: true
                                    visible: serialLink.accessPoints.length > 0
                                    spacing: 10
                                    Label {
                                        text: I18n.t("air_signal")
                                        color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: serialLink.accessPoints.length + " " + I18n.t("air_aps")
                                        color: Theme.cyan; font.pixelSize: 11; font.family: Theme.mono
                                    }
                                }
                                BarChart {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 66
                                    visible: serialLink.accessPoints.length > 0
                                    values: window.signalBuckets(serialLink.accessPoints)
                                    labels: [I18n.t("air_strong"), I18n.t("air_mid"), I18n.t("air_weak")]
                                    colors: [Theme.green, Theme.warn, Theme.danger]
                                    labelSize: 10
                                }

                                Divider { Layout.fillWidth: true }

                                // Трафик атаки, пакетов/сек
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Label {
                                        text: I18n.t("air_pps")
                                        color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: window.ppsHist.length ? Math.round(window.ppsHist[window.ppsHist.length - 1]) + "" : "0"
                                        color: Theme.green; font.pixelSize: 12; font.bold: true; font.family: Theme.mono
                                    }
                                }
                                Spark {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 52
                                    samples: window.ppsHist
                                    lineColor: (serialLink.telemetry.attack
                                                && serialLink.telemetry.attack !== "none"
                                                && serialLink.telemetry.attack.indexOf("ble") !== 0)
                                               ? Theme.danger : Theme.green
                                }
                                Label {
                                    visible: !(serialLink.telemetry.attack === "deauth"
                                               || serialLink.telemetry.attack === "beacon_spam"
                                               || serialLink.telemetry.attack === "pmf_bypass")
                                    text: I18n.t("air_idle")
                                    color: Theme.alpha(Theme.muted, 0.6); font.pixelSize: 10; font.family: Theme.mono
                                }

                                Divider { Layout.fillWidth: true }

                                // Принятые кадры (живой анализатор эфира)
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Label { text: I18n.t("air_rx"); color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono; Layout.fillWidth: true }
                                    Label {
                                        text: (window.rxHist.length ? Math.round(window.rxHist[window.rxHist.length - 1]) : 0) + " /s"
                                        color: Theme.cyan; font.pixelSize: 12; font.bold: true; font.family: Theme.mono
                                    }
                                }
                                Spark {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 44
                                    samples: window.rxHist
                                    lineColor: Theme.cyan
                                }
                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 4
                                    columnSpacing: 8
                                    Label { text: "Beacon " + (serialLink.telemetry.air_beacon || 0); color: Theme.green; font.pixelSize: 10; font.family: Theme.mono }
                                    Label { text: "Probe " + (serialLink.telemetry.air_probe || 0); color: Theme.cyan; font.pixelSize: 10; font.family: Theme.mono }
                                    Label { text: "Deauth " + (serialLink.telemetry.air_deauth || 0); color: Theme.danger; font.pixelSize: 10; font.family: Theme.mono }
                                    Label { text: "Data " + (serialLink.telemetry.air_data || 0); color: Theme.muted; font.pixelSize: 10; font.family: Theme.mono }
                                }
                            }
                        }

                        // ---- Детектор атак (защитная сторона) ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("det_title")
                            accent: Theme.danger
                            icon: "alert"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 6

                                // Деаут-флуд рядом
                                RowLayout {
                                    id: floodRow
                                    Layout.fillWidth: true
                                    spacing: 8
                                    readonly property bool flood: window.deauthRate >= 15
                                    Rectangle {
                                        Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4
                                        color: floodRow.flood ? Theme.danger : Theme.green
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        color: floodRow.flood ? Theme.danger : Theme.muted
                                        font.pixelSize: 11; font.family: Theme.mono
                                        text: floodRow.flood
                                              ? (I18n.t("det_flood") + " (" + Math.round(window.deauthRate) + "/s)")
                                              : (I18n.t("det_calm") + " · deauth " + Math.round(window.deauthRate) + "/s")
                                    }
                                }

                                // Двойники сетей (rogue AP / Evil-Twin)
                                Repeater {
                                    model: window.rogueGroups(serialLink.accessPoints)
                                    delegate: Label {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        color: Theme.warn
                                        font.pixelSize: 11; font.family: Theme.mono
                                        text: "⚠ " + I18n.t("det_rogue") + " «" + modelData.ssid + "» (" + modelData.count + ")"
                                    }
                                }
                                Label {
                                    visible: window.rogueGroups(serialLink.accessPoints).length === 0
                                    color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                    text: I18n.t("det_no_rogue")
                                }
                                Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    color: Theme.alpha(Theme.muted, 0.7); font.pixelSize: 10
                                    text: I18n.t("det_hint")
                                }
                            }
                        }

                        // ---- Probe-запросы (харвест) ----
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("probe_title")
                            accent: Theme.cyan
                            icon: "probe"

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        Layout.fillWidth: true
                                        color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                        text: serialLink.probes.length + " " + I18n.t("probe_count")
                                    }
                                    Label {
                                        visible: serialLink.probes.length > 0
                                        color: Theme.link; font.pixelSize: 11
                                        text: I18n.t("probe_clear")
                                        MouseArea { anchors.fill: parent; anchors.margins: -4; cursorShape: Qt.PointingHandCursor; onClicked: serialLink.clearProbes() }
                                    }
                                }
                                Label {
                                    visible: serialLink.probes.length === 0
                                    color: Theme.alpha(Theme.muted, 0.7); font.pixelSize: 11; font.family: Theme.mono
                                    text: I18n.t("probe_empty")
                                }
                                Repeater {
                                    model: serialLink.probes
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        spacing: 8
                                        Label {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            color: Theme.text; font.pixelSize: 11; font.family: Theme.mono
                                            text: modelData.ssid
                                        }
                                        Label { color: Theme.muted; font.pixelSize: 10; font.family: Theme.mono; text: modelData.mac }
                                        Label { color: Theme.cyan; font.pixelSize: 10; font.family: Theme.mono; text: "×" + modelData.count }
                                    }
                                }
                            }
                        }

                        // ---------- Скан сети (зайти в Wi-Fi + host/port) ----------
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("net_title")
                            accent: Theme.green
                            icon: "globe"

                            ColumnLayout {
                                id: netCol
                                anchors.fill: parent
                                spacing: 6
                                readonly property var ns: serialLink.netStatus
                                readonly property string nstate: ns && ns.state ? ns.state : "idle"

                                Label {
                                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                                    color: Theme.muted; font.pixelSize: 11
                                    text: I18n.t("net_hint")
                                }

                                Label {
                                    Layout.fillWidth: true
                                    font.pixelSize: 12; font.family: Theme.mono
                                    color: netCol.nstate === "connected" ? Theme.green
                                         : netCol.nstate === "connecting" ? Theme.blue
                                         : netCol.nstate === "failed" ? Theme.danger : Theme.muted
                                    text: netCol.nstate === "connected" ? (I18n.t("net_connected") + "  " + (netCol.ns.ip || ""))
                                        : netCol.nstate === "connecting" ? I18n.t("net_connecting")
                                        : netCol.nstate === "failed" ? I18n.t("net_failed")
                                        : I18n.t("net_idle")
                                }

                                // Подключение (пока не подключены)
                                RowLayout {
                                    Layout.fillWidth: true
                                    visible: netCol.nstate !== "connected"
                                    spacing: 6
                                    NeonField { id: netSsid; Layout.fillWidth: true; placeholderText: I18n.t("net_ssid_ph") }
                                    NeonField { id: netPass; Layout.preferredWidth: 120; echoMode: TextInput.Password; placeholderText: I18n.t("net_pass_ph") }
                                    NeonButton { text: I18n.t("net_connect_btn"); accent: Theme.green; enabled: netSsid.text.length > 0; onClicked: serialLink.netConnect(netSsid.text, netPass.text) }
                                }

                                // Подключены: инфо + скан
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    visible: netCol.nstate === "connected"
                                    spacing: 6

                                    Label {
                                        color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                        text: "SSID " + (netCol.ns.ssid || "") + "   GW " + (netCol.ns.gw || "")
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true; spacing: 6
                                        NeonButton {
                                            text: netCol.ns.scanning ? I18n.t("net_scanning") : I18n.t("net_scan_hosts")
                                            accent: Theme.cyan
                                            enabled: !netCol.ns.scanning
                                            onClicked: serialLink.netScanHosts()
                                        }
                                        NeonButton {
                                            visible: netCol.ns.scanning === true
                                            text: I18n.t("net_stop"); accent: Theme.danger
                                            onClicked: serialLink.netScanStop()
                                        }
                                        NeonButton { text: I18n.t("net_disconnect"); accent: Theme.muted; onClicked: serialLink.netDisconnect() }
                                    }

                                    Label {
                                        visible: netCol.ns.scanning === true
                                        color: Theme.blue; font.pixelSize: 10; font.family: Theme.mono
                                        text: (netCol.ns.scan_done || 0) + " / " + (netCol.ns.scan_total || 0)
                                    }

                                    Label {
                                        visible: serialLink.netHosts.length > 0
                                        color: Theme.muted; font.pixelSize: 11
                                        text: serialLink.netHosts.length + " " + I18n.t("net_hosts_found")
                                    }
                                    Flow {
                                        Layout.fillWidth: true; spacing: 6
                                        Repeater {
                                            model: serialLink.netHosts
                                            delegate: Rectangle {
                                                required property var modelData
                                                color: netPortIp.text === modelData.ip ? Theme.alpha(Theme.cyan, 0.18) : Theme.panelAlt
                                                border.width: 1; border.color: Theme.border
                                                implicitWidth: hostLbl.implicitWidth + 14; implicitHeight: 22
                                                Label { id: hostLbl; anchors.centerIn: parent; color: Theme.text; font.pixelSize: 10; font.family: Theme.mono; text: modelData.ip }
                                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: netPortIp.text = modelData.ip }
                                            }
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true; spacing: 6
                                        NeonField { id: netPortIp; Layout.fillWidth: true; placeholderText: I18n.t("net_ip_ph") }
                                        NeonButton {
                                            text: I18n.t("net_scan_ports"); accent: Theme.purple
                                            enabled: netPortIp.text.length > 0 && !netCol.ns.scanning
                                            onClicked: serialLink.netScanPorts(netPortIp.text, "")
                                        }
                                    }
                                    Label {
                                        visible: serialLink.netPorts.ip !== undefined
                                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                                        color: Theme.text; font.pixelSize: 11; font.family: Theme.mono
                                        text: {
                                            var p = serialLink.netPorts
                                            if (!p || !p.ip) return ""
                                            var ports = p.ports || []
                                            return p.ip + ": " + (ports.length ? ports.join(", ") : I18n.t("net_no_ports"))
                                        }
                                    }
                                }
                            }
                        }

                        // ---------- Evil-Twin (двойник сети + captive-портал) ----------
                        NeonPanel {
                            Layout.fillWidth: true
                            title: I18n.t("et_title")
                            accent: Theme.danger
                            icon: "twin"

                            ColumnLayout {
                                id: etCol
                                anchors.fill: parent
                                spacing: 6
                                readonly property var et: serialLink.evilTwin
                                readonly property bool etActive: et && et.active === true

                                Label {
                                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                                    color: Theme.muted; font.pixelSize: 11
                                    text: I18n.t("et_hint")
                                }

                                RowLayout {
                                    Layout.fillWidth: true; visible: !etCol.etActive; spacing: 6
                                    NeonField { id: etSsid; Layout.fillWidth: true; placeholderText: I18n.t("et_ssid_ph") }
                                    NeonField { id: etChan; Layout.preferredWidth: 52; text: "1"; placeholderText: "ch" }
                                    NeonButton {
                                        text: I18n.t("et_start"); accent: Theme.danger
                                        enabled: etSsid.text.length > 0
                                        onClicked: serialLink.evilTwinStart(etSsid.text, parseInt(etChan.text || "1"))
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true; visible: etCol.etActive; spacing: 6
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Label {
                                            Layout.fillWidth: true; color: Theme.danger; font.pixelSize: 12; font.family: Theme.mono
                                            text: "⚡ " + (etCol.et.ssid || "") + "  ch" + (etCol.et.channel || 0)
                                        }
                                        NeonButton { text: I18n.t("et_stop"); accent: Theme.muted; onClicked: serialLink.evilTwinStop() }
                                    }
                                    Label {
                                        color: Theme.muted; font.pixelSize: 11; font.family: Theme.mono
                                        text: I18n.t("et_clients") + " " + (etCol.et.clients || 0) + "    " + I18n.t("et_captured") + " " + (etCol.et.cred_count || 0)
                                    }
                                }

                                Label {
                                    visible: serialLink.portalCreds.length > 0
                                    color: Theme.green; font.pixelSize: 11
                                    text: serialLink.portalCreds.length + " " + I18n.t("et_creds")
                                }
                                Repeater {
                                    model: serialLink.portalCreds
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true; spacing: 8
                                        Label { color: Theme.text; font.pixelSize: 11; font.family: Theme.mono; text: (modelData.user && modelData.user.length) ? modelData.user : "—" }
                                        Label { Layout.fillWidth: true; color: Theme.cyan; font.pixelSize: 11; font.family: Theme.mono; text: modelData.pass || "" }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ===== Раздел Bluetooth (отдельно от Wi-Fi) =====
            RowLayout {
                visible: window.navSection === "bt"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                NeonPanel {
                    Layout.preferredWidth: 440
                    Layout.fillHeight: true
                    title: I18n.t("ble_title")
                    accent: Theme.blue
                    icon: "bluetooth"

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            NeonSwitch {
                                text: I18n.t("ble_recon")
                                accent: Theme.blue
                                checked: window.bleKey === "scan"
                                onToggled: {
                                    if (checked) { window.bleKey = "scan"; serialLink.startBleScan(true) }
                                    else window.stopBleToggle()
                                }
                            }
                            NeonSwitch {
                                text: I18n.t("ble_spam")
                                accent: Theme.purple
                                checked: window.bleKey === "spam"
                                onToggled: {
                                    if (checked) { window.bleKey = "spam"; serialLink.startBleSpam(40) }
                                    else window.stopBleToggle()
                                }
                            }
                            Item { Layout.fillWidth: true }
                            Tag {
                                text: I18n.t("devices_cnt") + serialLink.bleDevices.length
                                accent: Theme.cyan
                                on: serialLink.bleDevices.length > 0
                            }
                        }

                        // Прошивка без BLE — объясняем, как включить.
                        Label {
                            visible: !serialLink.bleSupported
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.warn
                            font.pixelSize: 11
                            text: I18n.t("ble_disabled")
                        }

                        Label {
                            visible: serialLink.bleSupported && serialLink.bleDevices.length === 0
                            color: Theme.muted
                            font.pixelSize: 11
                            text: window.bleKey === "scan" ? I18n.t("ble_scanning") : I18n.t("ble_hint")
                        }

                        ListView {
                            visible: serialLink.bleDevices.length > 0
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: serialLink.bleDevices
                            ScrollIndicator.vertical: ScrollIndicator {}
                            delegate: RowLayout {
                                required property var modelData
                                width: ListView.view.width
                                spacing: 6
                                Label {
                                    Layout.fillWidth: true
                                    color: Theme.text
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    text: (modelData.name && modelData.name.length > 0 ? modelData.name : I18n.t("no_name"))
                                          + "  " + modelData.address
                                }
                                Tag { visible: modelData.random_addr; text: "rnd"; accent: Theme.muted }
                                Label {
                                    color: window.rssiColor(modelData.rssi)
                                    font.pixelSize: 11
                                    font.family: Theme.mono
                                    text: modelData.rssi + "dBm"
                                }
                            }
                        }

                        Item { Layout.fillHeight: true; visible: serialLink.bleDevices.length === 0 }
                    }
                }

                // ---- Classic BT · GATT · A2DP: своя панель, не зажато внизу общего списка ----
                NeonPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: I18n.t("bt_classic_title")
                    accent: Theme.purple
                    icon: "twin"

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8
                        visible: !serialLink.bleSupported

                        Item { Layout.preferredHeight: 20 }
                        GlitchText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: I18n.t("bt_classic_title")
                            color: Theme.muted
                            font.pixelSize: 14
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            color: Theme.muted
                            font.pixelSize: 11
                            text: I18n.t("ble_disabled")
                        }
                    }

                    ScrollView {
                        anchors.fill: parent
                        visible: serialLink.bleSupported
                        clip: true
                        contentWidth: availableWidth

                        ColumnLayout {
                            id: btCol
                            width: parent.width
                            spacing: 8
                            property string btTarget: ""

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                NeonSwitch {
                                    text: I18n.t("bt_classic")
                                    accent: Theme.blue
                                    checked: serialLink.btClassic.discovering === true
                                    onToggled: { if (checked) serialLink.btClassicScan(); else serialLink.btClassicScanStop() }
                                }
                                Item { Layout.fillWidth: true }
                                Tag {
                                    text: I18n.t("devices_cnt") + (serialLink.btClassic.devices ? serialLink.btClassic.devices.length : 0)
                                    accent: Theme.blue
                                    on: (serialLink.btClassic.devices ? serialLink.btClassic.devices.length : 0) > 0
                                }
                            }

                            Repeater {
                                model: serialLink.btClassic.devices || []
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Label {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        color: btCol.btTarget === modelData.address ? Theme.cyan : Theme.text
                                        font.pixelSize: 11
                                        text: (modelData.name && modelData.name.length ? modelData.name : I18n.t("no_name")) + "  " + modelData.address
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: btCol.btTarget = modelData.address }
                                    }
                                    Label {
                                        color: window.rssiColor(modelData.rssi)
                                        font.pixelSize: 10; font.family: Theme.mono
                                        text: modelData.rssi + "dBm"
                                    }
                                }
                            }

                            Divider { Layout.fillWidth: true }

                            NeonField {
                                id: btTargetField
                                Layout.fillWidth: true
                                placeholderText: I18n.t("bt_target_ph")
                                text: btCol.btTarget
                                onTextChanged: if (text !== btCol.btTarget) btCol.btTarget = text
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                NeonButton {
                                    text: serialLink.gattInfo.connected ? I18n.t("gatt_disconnect") : I18n.t("gatt_connect")
                                    accent: Theme.cyan
                                    enabled: btTargetField.text.length > 0
                                    onClicked: {
                                        if (serialLink.gattInfo.connected) serialLink.bleGattDisconnect()
                                        else serialLink.bleGattConnect(btTargetField.text, true)
                                    }
                                }
                                NeonButton {
                                    text: serialLink.a2dpStatus.connected ? I18n.t("a2dp_stop") : I18n.t("a2dp_play")
                                    accent: Theme.purple
                                    enabled: btTargetField.text.length > 0
                                    onClicked: {
                                        if (serialLink.a2dpStatus.connected) serialLink.a2dpStop()
                                        else serialLink.a2dpConnect(btTargetField.text)
                                    }
                                }
                            }

                            Label {
                                visible: serialLink.gattInfo.entries && serialLink.gattInfo.entries.length > 0
                                color: Theme.muted; font.pixelSize: 11
                                text: I18n.t("gatt_services") + " " + (serialLink.gattInfo.entries ? serialLink.gattInfo.entries.length : 0)
                            }
                            Repeater {
                                model: serialLink.gattInfo.entries || []
                                delegate: Label {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    color: modelData.t === "svc" ? Theme.cyan : Theme.muted
                                    font.pixelSize: 10; font.family: Theme.mono
                                    text: (modelData.t === "svc" ? "▸ " : "     ") + modelData.uuid + (modelData.props && modelData.props.length ? ("  [" + modelData.props + "]") : "")
                                }
                            }

                            Label {
                                visible: serialLink.a2dpStatus.connected === true
                                color: Theme.green; font.pixelSize: 11
                                text: I18n.t("a2dp_on") + " " + (serialLink.a2dpStatus.target || "")
                            }
                        }
                    }
                }
            }
        }

        // ---------- Футер ----------
        Rectangle {
            Layout.fillWidth: true
            visible: serialLink.lastError.length > 0
            implicitHeight: 26
            color: Qt.rgba(Theme.danger.r, Theme.danger.g, Theme.danger.b, 0.15)
            border.color: Theme.danger
            border.width: 1
            Label {
                anchors.fill: parent
                anchors.leftMargin: 8
                verticalAlignment: Text.AlignVCenter
                color: Theme.danger
                font.pixelSize: 11
                text: serialLink.lastError
                elide: Text.ElideRight
            }
        }
    }
    }
}
