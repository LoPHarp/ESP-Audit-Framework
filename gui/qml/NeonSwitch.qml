import QtQuick
import QtQuick.Controls.Basic

// Неоновый тумблер. Улучшения — только оформление: дорожка заливается акцентом,
// бегунок светится в активном состоянии, фокус-рамка. Публичный API без
// изменений: property color accent, property bool glitch.
Switch {
    id: control

    property color accent: Theme.green
    property bool glitch: true

    hoverEnabled: true
    spacing: 8
    font.pixelSize: 12
    font.bold: true
    font.letterSpacing: 1

    indicator: Rectangle {
        implicitWidth: 40
        implicitHeight: 20
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: 0
        color: Theme.bg
        border.width: control.visualFocus ? 2 : 1
        border.color: control.checked ? control.accent : (control.visualFocus ? Theme.cyan : Theme.border)
        Behavior on border.color { ColorAnimation { duration: 120 } }

        // Заливка дорожки акцентом при включении.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            color: Theme.alpha(control.accent, 0.18)
            opacity: control.checked ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        // Свечение-ореол бегунка.
        Rectangle {
            x: (control.checked ? parent.width - width - 1 : 1)
            y: 1
            width: 18
            height: 18
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(control.accent, 0.55)
            visible: control.checked && Fx.animationsActive
            Behavior on x { NumberAnimation { duration: 110 } }
        }

        // Бегунок.
        Rectangle {
            x: control.checked ? parent.width - width - 2 : 2
            y: 2
            width: 16
            height: 16
            radius: 0
            color: control.checked ? control.accent : Theme.muted
            Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
            Behavior on color { ColorAnimation { duration: 110 } }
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
