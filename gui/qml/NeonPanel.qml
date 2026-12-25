import QtQuick
import QtQuick.Controls.Basic

// Панель: чистая, без уголков-«засечек». Тонкая рамка, акцентная полоса сверху
// и аккуратный заголовок с акцентным маркером слева. Заголовок — через title
// (пустой — шапка не рисуется). Публичный API: title, accent.
Frame {
    id: control

    property string title: ""
    property color accent: Theme.green
    property string icon: "" // имя глифа для Icon.qml, пусто — без иконки

    padding: 14
    topPadding: title.length > 0 ? 34 : 14

    background: Rectangle {
        color: Theme.glass
        border.width: 1
        border.color: Theme.border
        radius: 0

        // Тонкая акцентная полоса по верхней кромке — спокойный акцент без рамок.
        Rectangle {
            x: 0; y: 0
            width: parent.width
            height: 2
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Theme.alpha(control.accent, 0.85) }
                GradientStop { position: 0.7; color: Theme.alpha(control.accent, 0.12) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        // Заголовок: маленький акцентный маркер + иконка (если задана) + текст.
        Row {
            visible: control.title.length > 0
            x: 13; y: 8
            spacing: 8
            Rectangle {
                width: 3; height: 12
                color: control.accent
                anchors.verticalCenter: parent.verticalCenter
            }
            Icon {
                visible: control.icon.length > 0
                name: control.icon
                color: control.accent
                size: 17
                anchors.verticalCenter: parent.verticalCenter
            }
            GlitchText {
                text: control.title
                color: control.accent
                font.pixelSize: 12
                font.bold: true
                font.letterSpacing: 1.6
                font.capitalization: Font.AllUppercase
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Разделитель под заголовком — тонкая линия.
        Rectangle {
            visible: control.title.length > 0
            x: 13; y: 29
            width: parent.width - 26
            height: 1
            color: Theme.hairline
        }
    }
}
