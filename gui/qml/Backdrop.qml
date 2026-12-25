import QtQuick

// Фон: тёмная подложка + едва заметная сетка + КРУПНЫЙ полупрозрачный значок
// приложения (Wi-Fi + Bluetooth + схемы), который медленно «плавает» и изредка
// глитчит. Когда плата реально что-то делает по радио, соответствующая зона
// значка подсвечивается красным: Wi-Fi-атака → краснеют дуги Wi-Fi сверху,
// Bluetooth → краснеет значок BT по центру. Без летающих пакетов и матрицы.
Item {
    id: bg

    property real time: 0 // совместимость, не используется
    readonly property bool running: Fx.animationsActive

    clip: true

    // Что сейчас делает плата (по телеметрии).
    readonly property string atk: (serialLink && serialLink.telemetry ? (serialLink.telemetry.attack || "none") : "none")
    readonly property bool wifiHot: atk === "deauth" || atk === "beacon_spam" || atk === "pmkid" || atk === "pmf_bypass"
    readonly property bool btHot: atk === "ble_scan" || atk === "ble_spam"

    // Подложка: вертикальный градиент.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#05100f" }
            GradientStop { position: 0.5; color: Theme.bg }
            GradientStop { position: 1.0; color: "#040c0d" }
        }
    }

    // Тонкая сетка; яркость еле «дышит», без движения вбок.
    Canvas {
        id: grid
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = Theme.alpha(Theme.cyan, 0.05)
            ctx.lineWidth = 1
            var step = 46
            for (var x = 0; x < width; x += step) { ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke() }
            for (var y = 0; y < height; y += step) { ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke() }
        }
        SequentialAnimation on opacity {
            running: bg.running
            loops: Animation.Infinite
            NumberAnimation { from: 0.65; to: 1.0; duration: 4200; easing.type: Easing.InOutSine }
            NumberAnimation { from: 1.0; to: 0.65; duration: 4200; easing.type: Easing.InOutSine }
        }
    }

    // ----- Фоновый значок: плавает и изредка глитчит -----
    Item {
        id: emblem
        anchors.centerIn: parent
        width: Math.min(bg.width, bg.height) * 0.74
        height: width * (900 / 838)

        // лёгкое «плавание»
        SequentialAnimation on anchors.horizontalCenterOffset {
            running: bg.running; loops: Animation.Infinite
            NumberAnimation { from: -14; to: 14; duration: 19000; easing.type: Easing.InOutSine }
            NumberAnimation { from: 14; to: -14; duration: 19000; easing.type: Easing.InOutSine }
        }
        SequentialAnimation on anchors.verticalCenterOffset {
            running: bg.running; loops: Animation.Infinite
            NumberAnimation { from: 10; to: -12; duration: 23000; easing.type: Easing.InOutSine }
            NumberAnimation { from: -12; to: 10; duration: 23000; easing.type: Easing.InOutSine }
        }

        // сам значок — очень прозрачный
        Image {
            id: emImg
            anchors.fill: parent
            source: "qrc:/icons/emblem.png"
            fillMode: Image.PreserveAspectFit
            smooth: true
            opacity: 0.09
        }
        // двоение для редкого глича
        Image {
            id: emGhost
            anchors.fill: parent
            source: "qrc:/icons/emblem.png"
            fillMode: Image.PreserveAspectFit
            smooth: true
            opacity: 0
            x: 0
        }
        // редкий глич: на доли секунды двоение + вспышка прозрачности
        Timer {
            interval: 9000
            running: bg.running
            repeat: true
            onTriggered: { emGlitch.restart(); interval = 8000 + Math.floor(Math.random() * 9000) }
        }
        SequentialAnimation {
            id: emGlitch
            ParallelAnimation {
                NumberAnimation { target: emGhost; property: "opacity"; from: 0; to: 0.10; duration: 60 }
                NumberAnimation { target: emGhost; property: "x"; from: 0; to: 6; duration: 60 }
                NumberAnimation { target: emImg; property: "opacity"; from: 0.09; to: 0.16; duration: 60 }
            }
            ParallelAnimation {
                NumberAnimation { target: emGhost; property: "opacity"; to: 0; duration: 220 }
                NumberAnimation { target: emGhost; property: "x"; to: 0; duration: 220 }
                NumberAnimation { target: emImg; property: "opacity"; to: 0.09; duration: 220 }
            }
        }

        // ----- Красная подсветка активного радио -----
        // Wi-Fi: дуги сверху.
        Image {
            id: wifiGlow
            source: "qrc:/icons/redglow.png"
            width: emblem.width * 0.62
            height: width
            x: emblem.width * 0.5 - width / 2
            y: emblem.height * 0.26 - height / 2
            opacity: 0
            SequentialAnimation on opacity {
                running: bg.wifiHot && bg.running
                loops: Animation.Infinite
                NumberAnimation { from: 0.14; to: 0.6; duration: 720; easing.type: Easing.InOutSine }
                NumberAnimation { from: 0.6; to: 0.14; duration: 720; easing.type: Easing.InOutSine }
                onStopped: wifiGlow.opacity = 0
            }
        }
        // Bluetooth: значок BT по центру.
        Image {
            id: btGlow
            source: "qrc:/icons/redglow.png"
            width: emblem.width * 0.5
            height: width
            x: emblem.width * 0.5 - width / 2
            y: emblem.height * 0.52 - height / 2
            opacity: 0
            SequentialAnimation on opacity {
                running: bg.btHot && bg.running
                loops: Animation.Infinite
                NumberAnimation { from: 0.14; to: 0.62; duration: 700; easing.type: Easing.InOutSine }
                NumberAnimation { from: 0.62; to: 0.14; duration: 700; easing.type: Easing.InOutSine }
                onStopped: btGlow.opacity = 0
            }
        }
    }

    // Виньетка: верх/низ темнее.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#59000000" }
            GradientStop { position: 0.18; color: "#00000000" }
            GradientStop { position: 0.82; color: "#00000000" }
            GradientStop { position: 1.0; color: "#80000000" }
        }
    }
    // Виньетка: боковое затемнение.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#4d000000" }
            GradientStop { position: 0.12; color: "#00000000" }
            GradientStop { position: 0.88; color: "#00000000" }
            GradientStop { position: 1.0; color: "#4d000000" }
        }
    }
}
