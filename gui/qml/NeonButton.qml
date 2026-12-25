import QtQuick
import QtQuick.Controls.Basic

// Неоновая кнопка. Улучшения — только оформление: подсветка-свечение при
// наведении, пульс рамки в фокусе, лёгкая просадка при нажатии. Публичный API
// без изменений: property color accent, property bool filled, property bool glitch.
Button {
    id: control

    property color accent: Theme.green
    property bool filled: false
    property bool glitch: true

    hoverEnabled: true
    implicitHeight: 34
    implicitWidth: contentItem.implicitWidth + 28
    font.pixelSize: 12
    font.bold: true
    font.letterSpacing: 1.2
    font.capitalization: Font.AllUppercase

    background: Rectangle {
        id: bg
        radius: 0
        scale: control.down ? 0.98 : 1.0
        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }

        color: {
            if (!control.enabled)
                return Theme.panel;
            if (control.filled)
                return control.down ? Qt.darker(control.accent, 1.5) : control.hovered ? Qt.lighter(control.accent, 1.2) : control.accent;
            return control.down ? Qt.tint(Theme.panel, Theme.alpha(control.accent, 0.32))
                                : control.hovered ? Qt.tint(Theme.panel, Theme.alpha(control.accent, 0.18))
                                                  : Theme.panel;
        }
        border.width: control.visualFocus ? 2 : 1
        border.color: !control.enabled ? Theme.border : control.visualFocus ? Theme.cyan : control.accent

        // Свечение при наведении — рамка за пределами кнопки.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(control.accent, 0.5)
            opacity: (control.hovered && control.enabled) ? 1 : 0
            visible: Fx.animationsActive
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        // Пульс рамки в фокусе клавиатуры.
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.width: 1
            border.color: Theme.cyan
            visible: control.visualFocus && Fx.animationsActive
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                running: control.visualFocus && Fx.animationsActive
                NumberAnimation { from: 0.8; to: 0.15; duration: 700; easing.type: Easing.InOutSine }
                NumberAnimation { from: 0.15; to: 0.8; duration: 700; easing.type: Easing.InOutSine }
            }
        }
    }

    contentItem: GlitchText {
        text: control.text
        font: control.font
        color: !control.enabled ? Theme.muted : control.filled ? Theme.bg : control.accent
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        hovered: control.hovered && control.enabled
        autoGlitch: control.glitch && control.enabled
    }
}
