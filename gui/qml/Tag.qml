import QtQuick
import QtQuick.Layouts

// Маленький неоновый бейдж статуса (WPA3, PMF, трофеи и т.п.). Улучшения —
// только оформление: ведущая точка-индикатор и мягкое свечение рамки в
// активном состоянии. Публичный API без изменений:
//   property string text, property color accent, property bool on.
Rectangle {
    id: root
    property string text: ""
    property color accent: Theme.green
    property bool on: true

    implicitWidth: row.implicitWidth + 12
    implicitHeight: 18
    Layout.minimumWidth: implicitWidth
    clip: true
    radius: 0
    color: on ? Theme.alpha(accent, 0.14) : "transparent"
    border.width: 1
    border.color: on ? accent : Theme.border
    Behavior on border.color { ColorAnimation { duration: 140 } }
    Behavior on color { ColorAnimation { duration: 140 } }

    // Свечение рамки активного бейджа.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        color: "transparent"
        border.width: 1
        border.color: Theme.alpha(root.accent, 0.4)
        opacity: root.on ? 1 : 0
        visible: Fx.animationsActive
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5

        Rectangle {
            width: 4; height: 4
            anchors.verticalCenter: parent.verticalCenter
            color: root.on ? root.accent : Theme.muted
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.on ? root.accent : Theme.muted
            font.pixelSize: 10
            font.bold: true
            font.letterSpacing: 0.8
        }
    }
}
