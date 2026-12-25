import QtQuick

// Горизонтальная планка-подложка (шапка/футер). Улучшение — только оформление:
// полупрозрачное «стекло» и акцентная кромка снизу с лёгким градиентом.
// Дети кладутся как обычно (default property Rectangle).
Rectangle {
    id: root
    property color accent: Theme.cyan
    color: Theme.glassSoft

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Theme.alpha(root.accent, 0.45) }
            GradientStop { position: 0.5; color: Theme.border }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.border, 0.2) }
        }
    }
}
