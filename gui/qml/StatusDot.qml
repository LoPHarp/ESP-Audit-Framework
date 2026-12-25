import QtQuick

// Светящаяся точка-индикатор состояния (линк, питание, статус атаки).
// Чисто визуальный компонент. Публичный API:
//   property color color — цвет активного состояния
//   property bool active  — горит/погашена
//   property bool pulse   — пульсировать ли (при active и включённых анимациях)
Item {
    id: root
    property color color: Theme.green
    property bool active: true
    property bool pulse: true

    implicitWidth: 12
    implicitHeight: 12

    // Ореол.
    Rectangle {
        anchors.centerIn: parent
        width: 12; height: 12
        radius: width / 2
        color: "transparent"
        border.width: 1
        border.color: root.active ? Theme.alpha(root.color, 0.45) : Theme.alpha(Theme.muted, 0.35)
    }
    // Ядро.
    Rectangle {
        id: core
        anchors.centerIn: parent
        width: 6; height: 6
        radius: width / 2
        color: root.active ? root.color : Theme.muted

        SequentialAnimation on opacity {
            running: root.active && root.pulse && Fx.animationsActive
            loops: Animation.Infinite
            NumberAnimation { from: 1.0; to: 0.35; duration: 900; easing.type: Easing.InOutSine }
            NumberAnimation { from: 0.35; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
        }
    }
}
