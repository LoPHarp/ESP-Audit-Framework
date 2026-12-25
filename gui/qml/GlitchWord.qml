import QtQuick

// Пер-буквенный глитч для короткого слова (ник «LoPHarp»). Каждая буква по
// своему случайному таймеру на ~0.4с превращается в случайный символ и
// подсвечивается (с хроматическим расслоением), затем возвращается. Глитчит
// ТОЛЬКО изменённая буква, не всё слово. Ширина буквы фиксируется по оригиналу,
// поэтому подмена не «прыгает».
Row {
    id: root

    property string text: ""
    property color color: Theme.text
    property color glitchColor: Theme.cyan
    property font font
    readonly property bool running: Fx.animationsActive && visible
    spacing: 0

    readonly property string _glyphs: "#%&@*/\\<>=+?!()[]{}|;:§Σ"
    function _rand() { return _glyphs.charAt(Math.floor(Math.random() * _glyphs.length)) }

    Repeater {
        model: root.text.length
        delegate: Item {
            id: cell
            required property int index
            readonly property string base: root.text.charAt(index)
            property bool glitching: false

            implicitWidth: meas.implicitWidth
            implicitHeight: meas.implicitHeight

            // невидимый эталон ширины/высоты по исходной букве
            Text { id: meas; visible: false; text: cell.base; font: root.font }

            // хроматическая тень только этой буквы (видна в миг глича)
            Text {
                visible: cell.glitching
                anchors.centerIn: parent
                x: 1.6; y: 0.7
                text: main.text
                font: root.font
                color: "#ff3d8b"
                opacity: 0.6
            }
            // основной символ буквы
            Text {
                id: main
                anchors.centerIn: parent
                text: cell.glitching ? root._rand() : cell.base
                font: root.font
                color: cell.glitching ? root.glitchColor : root.color
            }

            Timer {
                id: tick
                interval: 3200 + Math.floor(Math.random() * 4800)
                running: root.running && cell.base !== " "
                repeat: true
                onTriggered: {
                    cell.glitching = true
                    hold.restart()
                    interval = 3200 + Math.floor(Math.random() * 4800)
                }
            }
            Timer { id: hold; interval: 400; onTriggered: cell.glitching = false }

            onGlitchingChanged: if (!root.running) glitching = false
        }
    }
}
