import QtQuick
import QtQuick.Controls.Basic

// Неоновое текстовое поле. Улучшения — только оформление: свечение при фокусе
// и бегущая акцентная подчёркивающая линия, растущая из центра. Публичный API
// (свойства TextField) без изменений.
TextField {
    id: control

    color: Theme.text
    placeholderTextColor: Theme.muted
    selectionColor: Theme.purple
    selectedTextColor: "white"
    font.pixelSize: 13
    padding: 8
    hoverEnabled: true
    selectByMouse: true

    background: Rectangle {
        radius: 0
        color: Theme.bg
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.cyan : control.hovered ? Theme.green : Theme.border
        Behavior on border.color { ColorAnimation { duration: 120 } }

        // Свечение при фокусе.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(Theme.cyan, 0.45)
            opacity: control.activeFocus ? 1 : 0
            visible: Fx.animationsActive
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        // Акцентная линия снизу, растущая из центра при фокусе.
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            height: 2
            width: control.activeFocus ? parent.width : 0
            color: Theme.cyan
            Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }
    }
}
