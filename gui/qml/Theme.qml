pragma Singleton
import QtQuick

// Палитра «кибер-консоль / HUD»: неоновый зелёный / бирюза / синий / фиолет на
// тёмном сине-бирюзовом фоне. Значения подогнаны под иконку приложения
// (Wi-Fi + Bluetooth, сгенерирована в Gemini): тон фона/рамок стал бирюзовее,
// добавлен синий токен Bluetooth. danger/warn оставлены для статусов интерфейса.
QtObject {
    readonly property color bg: "#0a161b"
    readonly property color panel: "#0f2129"
    readonly property color panelAlt: "#16303a"
    readonly property color border: "#1d555b"
    readonly property color text: "#d7fff0"
    // Приглушённый — но всё ещё читаемый — текст подписей/подсказок.
    readonly property color muted: "#8ac5b5"
    readonly property color green: "#4dff8a"
    readonly property color cyan: "#31ddd8"
    readonly property color blue: "#3a9ee0"
    readonly property color purple: "#9d5cff"
    readonly property color danger: "#ff4d6d"
    readonly property color warn: "#ffb74d"
    readonly property color link: "#31ddd8"
    readonly property string mono: Qt.platform.os === "windows" ? "Consolas" : "monospace"
    readonly property int gap: 12
    readonly property int radius: 0

    // --- Дополнительные токены (чисто визуальные, ничего не ломают) ---
    // Полупрозрачное «стекло» для панелей поверх фонового шейдера.
    readonly property color glass: Qt.rgba(panel.r, panel.g, panel.b, 0.72)
    readonly property color glassSoft: Qt.rgba(panel.r, panel.g, panel.b, 0.58)
    // Линия-сетка для тонких разделителей внутри панелей.
    readonly property color hairline: Qt.rgba(border.r, border.g, border.b, 0.6)

    // Любой цвет с заданной альфой — для рамок свечения и подложек.
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    // Чуть ярче исходного (для hover/подсветки без смены тона).
    function hot(c) { return Qt.lighter(c, 1.25) }
}
