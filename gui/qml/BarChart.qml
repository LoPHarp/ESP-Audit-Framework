import QtQuick

// Столбиковая диаграмма на Canvas. Чисто визуальный компонент под стиль Theme.
// Публичный API:
//   property var values   — массив чисел (высоты столбиков)
//   property var labels   — подписи под столбиками (та же длина; можно пустой)
//   property var colors   — цвет каждого столбика (можно пустой → barColor)
//   property color barColor — цвет по умолчанию
//   property real maxValue — верх шкалы (0 → автоматически по максимуму)
//   property bool showValues — рисовать число над столбиком
// Перерисовывается сам при смене values/colors и размеров.
Item {
    id: root

    property var values: []
    property var labels: []
    property var colors: []
    property color barColor: Theme.cyan
    property real maxValue: 0
    property int labelSize: 9
    property bool showValues: true

    implicitHeight: 90

    onValuesChanged: cv.requestPaint()
    onColorsChanged: cv.requestPaint()
    onBarColorChanged: cv.requestPaint()

    Canvas {
        id: cv
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Component.onCompleted: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()

            var v = root.values || []
            var n = v.length
            if (n === 0)
                return

            var mx = root.maxValue
            if (mx <= 0) {
                mx = 1
                for (var i = 0; i < n; i++)
                    if (v[i] > mx) mx = v[i]
            }

            var hasLabels = (root.labels && root.labels.length === n)
            var labelH = hasLabels ? 14 : 0
            var valH = root.showValues ? 12 : 0
            var gTop = valH
            var gBot = height - labelH
            var gH = Math.max(1, gBot - gTop)

            var gap = Math.max(2, width * 0.012)
            var bw = (width - gap * (n - 1)) / n

            ctx.font = root.labelSize + "px " + Theme.mono
            ctx.textAlign = "center"

            for (var j = 0; j < n; j++) {
                var x = j * (bw + gap)
                var frac = v[j] / mx
                var bh = v[j] > 0 ? Math.max(2, gH * frac) : 0
                var y = gBot - bh
                var col = (root.colors && root.colors.length > j) ? root.colors[j] : root.barColor

                // лёгкий фон дорожки столбика
                ctx.fillStyle = Qt.rgba(col.r, col.g, col.b, 0.07)
                ctx.fillRect(x, gTop, bw, gH)

                if (bh > 0) {
                    ctx.shadowBlur = 8
                    ctx.shadowColor = col
                    ctx.fillStyle = Qt.rgba(col.r, col.g, col.b, 0.85)
                    ctx.fillRect(x, y, bw, bh)
                    // яркая кромка сверху
                    ctx.shadowBlur = 0
                    ctx.fillStyle = Qt.rgba(col.r, col.g, col.b, 1.0)
                    ctx.fillRect(x, y, bw, Math.min(2, bh))
                }
                ctx.shadowBlur = 0

                if (root.showValues && v[j] > 0) {
                    ctx.fillStyle = Theme.alpha(Theme.text, 0.85)
                    ctx.fillText("" + v[j], x + bw / 2, gTop + 9)
                }
                if (hasLabels) {
                    ctx.fillStyle = Theme.alpha(Theme.muted, 0.9)
                    ctx.fillText("" + root.labels[j], x + bw / 2, height - 3)
                }
            }
        }
    }
}
