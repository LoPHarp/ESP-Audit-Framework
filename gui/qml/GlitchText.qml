import QtQuick

// Глитч-текст. Два режима сбоя, но за один «удар» срабатывает только ОДИН:
//   1) «scramble» — на доли секунды 1–2 случайные буквы подменяются случайным
//      символом (как в менеджере паролей), с лёгким хроматическим расслоением;
//   2) «blink» — читаемый текст коротко мигает прозрачностью.
// Режим выбирается случайно. Частоту задаёт общий пульс Fx.beat (раз в ~4 сек):
// на каждый удар элемент дёргается лишь с вероятностью Fx.glitchChance, так что
// одновременно сбоит примерно одна надпись, а не весь экран.
// Публичный API сохранён: text, color, font, horizontalAlignment, elide,
// hovered, autoGlitch, intensity, active, shown, jitter, split.
Item {
    id: root

    property string text
    property color color: Theme.text
    property font font
    property int horizontalAlignment: Text.AlignLeft
    property int elide: Text.ElideNone
    property bool hovered: false
    property bool autoGlitch: true
    property bool scrambleOnly: false   // true = всегда подмена символов (для ника)
    property real intensity: 1
    readonly property bool active: Fx.animationsActive && visible

    // Что реально показываем: обычно = text, в момент scramble — искажённая копия.
    property string _display: text
    readonly property string shown: _display
    property real jitter: 0            // оставлено для совместимости API
    property real split: 0             // величина хроматического сдвига
    property real textOpacity: 1       // для режима «blink»

    // Пока не идёт подмена — держим _display синхронным с text (на случай
    // привязок вроде имени цели, которое меняется извне).
    onTextChanged: if (!scrambleTimer.running) _display = text

    implicitWidth: measure.implicitWidth
    implicitHeight: measure.implicitHeight

    readonly property string _glyphs: "ABCDEFGHJKLMNPQRSTUVWXYZ0123456789#%&@*/\\<>=+?!()[]{}|;:¤§Σ░▒▓"

    function _scrambleOnce() {
        var s = root.text
        if (s.length === 0) return
        var arr = s.split("")
        var n = 1 + Math.floor(Math.random() * 2) // 1..2 символа
        for (var i = 0; i < n; i++) {
            var p = Math.floor(Math.random() * arr.length)
            if (arr[p] === " ") continue
            arr[p] = root._glyphs.charAt(Math.floor(Math.random() * root._glyphs.length))
        }
        root._display = arr.join("")
    }

    // --- Режим 1: подмена символов ---
    property int _scrambleStep: 0
    Timer {
        id: scrambleTimer
        interval: 55
        repeat: true
        onTriggered: {
            root._scrambleStep++
            if (root._scrambleStep >= 5) {
                stop()
                root._display = root.text
                root.split = 0
            } else {
                root._scrambleOnce()
                root.split *= 0.78
            }
        }
    }
    function burstScramble() {
        split = 1.8 * intensity
        _scrambleStep = 0
        _scrambleOnce()
        scrambleTimer.restart()
    }

    // --- Режим 2: мигание читаемого текста ---
    SequentialAnimation {
        id: blinkAnim
        NumberAnimation { target: root; property: "textOpacity"; from: 1; to: 0.22; duration: 80 }
        NumberAnimation { target: root; property: "textOpacity"; to: 1;    duration: 110 }
        NumberAnimation { target: root; property: "textOpacity"; to: 0.4;  duration: 70 }
        NumberAnimation { target: root; property: "textOpacity"; to: 1;    duration: 140 }
    }

    function burst() {
        if (!active) return
        if (scrambleOnly || Math.random() < 0.5) burstScramble()
        else blinkAnim.restart()
    }

    // Общий пульс: на каждый удар дёргаем элемент лишь по вероятности.
    Connections {
        target: Fx
        function onBeatChanged() {
            if (root.active && root.autoGlitch && Math.random() < Fx.glitchChance)
                root.burst()
        }
    }

    onHoveredChanged: if (hovered) burst()
    onActiveChanged: if (!active) {
        scrambleTimer.stop(); blinkAnim.stop()
        _display = text; split = 0; textOpacity = 1
    }

    Text {
        id: measure
        visible: false
        text: root.text
        font: root.font
    }

    // Хроматическая тень — бирюза (видна только в миг scramble).
    Text {
        visible: root.split > 0.05
        x: -root.split
        y: -root.split * 0.35
        width: root.width
        height: root.height
        text: root._display
        font: root.font
        color: "#2de2e6"
        opacity: 0.7
        horizontalAlignment: root.horizontalAlignment
        verticalAlignment: Text.AlignVCenter
        elide: root.elide
    }

    // Хроматическая тень — малиновый.
    Text {
        visible: root.split > 0.05
        x: root.split
        y: root.split * 0.35
        width: root.width
        height: root.height
        text: root._display
        font: root.font
        color: "#ff3d8b"
        opacity: 0.7
        horizontalAlignment: root.horizontalAlignment
        verticalAlignment: Text.AlignVCenter
        elide: root.elide
    }

    // Основной слой — чёткий; в режиме «blink» мигает прозрачностью.
    Text {
        width: root.width
        height: root.height
        text: root._display
        font: root.font
        color: root.color
        opacity: root.textOpacity
        horizontalAlignment: root.horizontalAlignment
        verticalAlignment: Text.AlignVCenter
        elide: root.elide
    }
}
