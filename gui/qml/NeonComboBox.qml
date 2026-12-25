import QtQuick
import QtQuick.Controls.Basic

// Неоновый выпадающий список. Улучшения — только оформление: стрелка
// поворачивается при открытии, свечение при фокусе/наведении, у выделенного
// пункта акцентная засечка слева. Публичный API (свойства ComboBox) сохранён.
ComboBox {
    id: control

    font.pixelSize: 12
    implicitHeight: 32

    background: Rectangle {
        radius: 0
        color: Theme.bg
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.cyan : (control.hovered ? Theme.green : Theme.border)
        Behavior on border.color { ColorAnimation { duration: 120 } }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            color: "transparent"
            border.width: 1
            border.color: Theme.alpha(Theme.cyan, 0.4)
            opacity: (control.activeFocus || control.hovered) ? 1 : 0
            visible: Fx.animationsActive
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
    }

    contentItem: Text {
        leftPadding: 10
        rightPadding: control.indicator.width + 6
        text: control.displayText
        font: control.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.width - width - 8
        y: control.height / 2 - height / 2
        text: "▾"
        color: control.popup.visible ? Theme.cyan : Theme.green
        font.pixelSize: 11
        rotation: control.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
    }

    popup: Popup {
        y: control.height
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + 2, 240)
        padding: 1

        background: Rectangle {
            color: Theme.panelAlt
            border.color: Theme.cyan
            border.width: 1
            radius: 0
            Rectangle {
                x: 1; y: 0
                width: parent.width - 2
                height: 1
                color: Theme.alpha(Theme.cyan, 0.5)
            }
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }

    delegate: ItemDelegate {
        id: deleg
        required property int index
        required property var modelData
        width: control.width
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            leftPadding: 10
            text: deleg.modelData
            color: deleg.highlighted ? Theme.text : Theme.muted
            font.pixelSize: 12
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            color: deleg.highlighted ? Theme.alpha(Theme.green, 0.18) : "transparent"
            // акцентная засечка слева у выделенного пункта
            Rectangle {
                width: 2
                height: parent.height
                color: Theme.green
                visible: deleg.highlighted
            }
        }
    }
}
