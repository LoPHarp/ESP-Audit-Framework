import QtQuick
import QtQuick.Controls.Basic

// Неоновый числовой спиннер. Улучшения — только оформление: свечение при
// фокусе, подсветка кнопок +/− при наведении и нажатии. Публичный API
// (свойства SpinBox) сохранён.
SpinBox {
    id: control

    font.pixelSize: 12
    implicitHeight: 32
    editable: true

    background: Rectangle {
        radius: 0
        color: Theme.bg
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.cyan : Theme.border
        Behavior on border.color { ColorAnimation { duration: 120 } }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(Theme.cyan, 0.4)
            opacity: control.activeFocus ? 1 : 0
            visible: Fx.animationsActive
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
    }

    contentItem: TextInput {
        text: control.displayText
        font: control.font
        color: Theme.text
        selectionColor: Theme.purple
        selectedTextColor: "white"
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }

    up.indicator: Rectangle {
        x: control.width - width
        height: control.height / 2
        width: 26
        color: control.up.pressed ? Theme.panelAlt : control.up.hovered ? Qt.tint(Theme.panel, Theme.alpha(Theme.green, 0.18)) : Theme.panel
        border.color: control.up.hovered ? Theme.green : Theme.border
        border.width: 1
        Behavior on border.color { ColorAnimation { duration: 100 } }
        Text { anchors.centerIn: parent; text: "+"; color: Theme.green; font.pixelSize: 14 }
    }

    down.indicator: Rectangle {
        x: control.width - width
        y: control.height / 2
        height: control.height / 2
        width: 26
        color: control.down.pressed ? Theme.panelAlt : control.down.hovered ? Qt.tint(Theme.panel, Theme.alpha(Theme.green, 0.18)) : Theme.panel
        border.color: control.down.hovered ? Theme.green : Theme.border
        border.width: 1
        Behavior on border.color { ColorAnimation { duration: 100 } }
        Text { anchors.centerIn: parent; text: "\u2212"; color: Theme.green; font.pixelSize: 14 }
    }
}
