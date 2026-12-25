pragma Singleton
import QtQuick

// Глобальные переключатели анимаций + общий «пульс» глитча.
QtObject {
    id: root
    property bool animationsActive: true
    property bool motionEnabled: true

    // Пульс глитча: раз в ~4 сек. На каждый удар каждый GlitchText мигает лишь
    // с вероятностью glitchChance — так одновременно дёргается примерно одна
    // надпись, а не весь экран.
    property int beat: 0
    readonly property real glitchChance: 0.12

    property Timer _beat: Timer {
        interval: 4000
        repeat: true
        running: root.animationsActive
        onTriggered: root.beat = root.beat + 1
    }
}
