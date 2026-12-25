import QtQuick
import QtQuick.Controls.Basic

// Неоновый чекбокс. Улучшения — только оформление: индикатор светится при
// включении, галочка-квадрат появляется с коротким масштабом, фокус-рамка.
// Публичный API без изменений: property bool glitch.
CheckBox {
    id: control

    property bool glitch: true

    hoverEnabled: true
    spacing: 8
    font.pixelSize: 12
    font.bold: true
    font.letterSpacing: 1

    indicator: Rectangle {
        implicitWidth: 18
        implicitHeight: 18
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: 0
        color: Theme.bg
        border.width: control.visualFocus ? 2 : 1
        border.color: control.checked ? Theme.green
                                       : control.visualFocus ? Theme.cyan
                                       : control.hovered ? Theme.green : Theme.border
        Behavior on border.color { ColorAnimation { duration: 120 } }

        // Свечение активного состояния.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(Theme.green, 0.5)
            opacity: control.checked ? 1 : 0
            visible: Fx.animationsActive
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        Rectangle {
            anchors.centerIn: parent
            width: 8
            height: 8
            radius: 0
            color: Theme.green
            visible: control.checked
            scale: control.checked ? 1 : 0
            Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutBack } }
        }
    }

    contentItem: Item {
        readonly property real inset: control.indicator.width + control.spacing

        implicitWidth: label.implicitWidth + inset
        implicitHeight: label.implicitHeight

        GlitchText {
            id: label
            x: parent.inset
            width: parent.width - parent.inset
            height: parent.height
            text: control.text
            font: control.font
            color: control.checked ? Theme.text : Theme.muted
            hovered: control.hovered
            autoGlitch: control.glitch
        }
    }
}
