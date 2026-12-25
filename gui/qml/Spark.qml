import QtQuick

// Спарклайн (мини-график линией с заливкой) на Canvas, под стиль Theme.
// Публичный API:
//   property var data      — массив чисел (старые → новые)
//   property color lineColor
//   property real maxValue — верх шкалы (0 → автоматически)
// Перерисовывается сам при смене data и размеров.
Item {
    id: root

    property var samples: []
    property color lineColor: Theme.green
    property real maxValue: 0

    implicitHeight: 52

    onSamplesChanged: cv.requestPaint()
    onLineColorChanged: cv.requestPaint()

    Canvas {
        id: cv
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Component.onCompleted: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()

            // базовая линия
            ctx.strokeStyle = Theme.alpha(Theme.border, 0.6)
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(0, height - 0.5)
            ctx.lineTo(width, height - 0.5)
            ctx.stroke()

            var d = root.samples || []
            var n = d.length
            if (n < 2)
                return

            var mx = root.maxValue
            if (mx <= 0) {
                mx = 1
                for (var i = 0; i < n; i++)
                    if (d[i] > mx) mx = d[i]
            }

            var pad = 3
            var gH = Math.max(1, height - pad * 2)
            var c = root.lineColor

            function px(k) { return (k / (n - 1)) * width }
            function py(val) { return pad + gH * (1 - val / mx) }

            // заливка под линией
            ctx.beginPath()
            ctx.moveTo(0, height)
            for (var a = 0; a < n; a++)
                ctx.lineTo(px(a), py(d[a]))
            ctx.lineTo(width, height)
            ctx.closePath()
            ctx.fillStyle = Qt.rgba(c.r, c.g, c.b, 0.12)
            ctx.fill()

            // сама линия с мягким свечением
            ctx.beginPath()
            for (var b = 0; b < n; b++) {
                var X = px(b), Y = py(d[b])
                if (b === 0) ctx.moveTo(X, Y)
                else ctx.lineTo(X, Y)
            }
            ctx.strokeStyle = c
            ctx.lineWidth = 1.6
            ctx.shadowBlur = 6
            ctx.shadowColor = c
            ctx.stroke()
            ctx.shadowBlur = 0

            // точка на последнем значении
            ctx.fillStyle = c
            ctx.beginPath()
            ctx.arc(px(n - 1), py(d[n - 1]), 2.2, 0, Math.PI * 2)
            ctx.fill()
        }
    }
}
