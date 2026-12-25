import QtQuick

// Светящийся горизонтальный разделитель. Замена «голого» Rectangle height:1.
// Публичный API:
//   property color accent   — цвет свечения в центре
//   property real thickness — толщина линии
// При включённых анимациях вдоль линии медленно пробегает яркая точка.
Item {
    id: root
    property color accent: Theme.cyan
    property real thickness: 1

    implicitHeight: thickness

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: root.thickness
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Theme.alpha(Theme.border, 0.25) }
            GradientStop { position: 0.5; color: Theme.alpha(root.accent, 0.55) }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.border, 0.25) }
        }
    }

    // Бегущий импульс.
    Rectangle {
        id: pulse
        anchors.verticalCenter: parent.verticalCenter
        width: 48
        height: root.thickness
        visible: Fx.animationsActive && root.width > 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: root.accent }
            GradientStop { position: 1.0; color: "transparent" }
        }
        SequentialAnimation on x {
            loops: Animation.Infinite
            running: pulse.visible
            NumberAnimation { from: -48; to: root.width; duration: 3800; easing.type: Easing.InOutSine }
            PauseAnimation { duration: 1400 }
        }
    }
}
