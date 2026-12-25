import QtQuick

// Медленно плывущая горизонтальная «развёртка» поверх всего окна. Теперь это
// не одна линия, а тонкая каретка: яркая ведущая линия + мягкий шлейф под ней,
// с едва заметным мерцанием. Публичный API: property color color.
Item {
    id: root
    property color color: Theme.cyan
    visible: Fx.animationsActive
    clip: true

    Item {
        id: carriage
        width: parent.width
        height: 26

        // мягкий шлейф свечения
        Rectangle {
            width: parent.width
            height: 26
            gradient: Gradient {
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 1.0; color: Theme.alpha(root.color, 0.05) }
            }
        }
        // яркая ведущая линия
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: root.color
            opacity: 0.12
            SequentialAnimation on opacity {
                loops: Animation.Infinite
                running: root.visible
                NumberAnimation { from: 0.12; to: 0.06; duration: 140 }
                NumberAnimation { from: 0.06; to: 0.12; duration: 320 }
                PauseAnimation { duration: 90 }
            }
        }

        SequentialAnimation on y {
            loops: Animation.Infinite
            running: root.visible
            NumberAnimation { from: -26; to: root.height; duration: 5200; easing.type: Easing.Linear }
        }
    }
}
