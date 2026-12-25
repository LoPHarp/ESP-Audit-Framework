import QtQuick

// Столбики уровня сигнала (как в анализаторе спектра). Чисто визуальный
// компонент. Публичный API:
//   property int level  — сколько столбиков «горит» (0..bars)
//   property int bars   — всего столбиков
//   property color color — цвет активных столбиков
// Верхний горящий столбик тихо пульсирует при включённых анимациях.
Item {
    id: root
    property int level: 0
    property int bars: 4
    property color color: Theme.green

    implicitWidth: bars * 6 - 2
    implicitHeight: 16

    Row {
        anchors.bottom: parent.bottom
        spacing: 2
        Repeater {
            model: root.bars
            delegate: Rectangle {
                required property int index
                readonly property bool lit: index < root.level
                readonly property bool tip: index === root.level - 1
                width: 4
                height: 5 + index * 3
                anchors.bottom: parent.bottom
                color: lit ? root.color : Theme.border
                Behavior on color { ColorAnimation { duration: 140 } }

                SequentialAnimation on opacity {
                    running: tip && Fx.animationsActive
                    loops: Animation.Infinite
                    NumberAnimation { from: 1.0; to: 0.45; duration: 650; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.45; to: 1.0; duration: 650; easing.type: Easing.InOutSine }
                }
            }
        }
    }
}
