import QtQuick

// Неоновые линейные иконки-глифы для заголовков панелей и векторов.
// Рисуются вектором (Canvas), обводка — в цвете акцента панели. Публичный API:
//   name  — какой глиф (см. switch ниже)
//   color — цвет обводки
//   size  — сторона иконки в px (рисунок в сетке 24×24, масштабируется)
Canvas {
    id: ic
    property string name: ""
    property color color: "#ffffff"
    property real size: 15
    property real weight: 0        // 0 → авто (size/11)

    width: size
    height: size
    antialiasing: true

    onColorChanged: requestPaint()
    onNameChanged: requestPaint()
    onSizeChanged: requestPaint()

    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        var u = size / 24.0
        ctx.save()
        ctx.scale(u, u)                 // дальше рисуем в сетке 24×24
        ctx.strokeStyle = ic.color
        ctx.fillStyle = ic.color
        ctx.lineWidth = (ic.weight > 0 ? ic.weight : Math.max(1.1, size / 11)) / u
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        function moveTo(x, y) { ctx.moveTo(x, y) }
        function lineTo(x, y) { ctx.lineTo(x, y) }
        function dot(x, y, r) { ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2); ctx.fill() }

        switch (ic.name) {
        case "wifi": // три дуги + точка — сети/точки доступа
            for (var i = 0; i < 3; ++i) {
                ctx.beginPath()
                ctx.arc(12, 19, 4 + i * 5, Math.PI * 1.25, Math.PI * 1.75)
                ctx.stroke()
            }
            dot(12, 19, 1.6)
            break
        case "globe": // скан сети — глобус с меридианами
            ctx.beginPath(); ctx.arc(12, 12, 9, 0, Math.PI * 2); ctx.stroke()
            ctx.save(); ctx.translate(12, 12); ctx.scale(0.5, 1)
            ctx.beginPath(); ctx.arc(0, 0, 9, 0, Math.PI * 2); ctx.stroke()
            ctx.restore()
            ctx.beginPath(); moveTo(3, 12); lineTo(21, 12); ctx.stroke()
            ctx.beginPath(); moveTo(12, 3); lineTo(12, 21); ctx.stroke()
            break
        case "target": // атаки — прицел
            ctx.beginPath(); ctx.arc(12, 12, 7.5, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath(); moveTo(12, 1.5); lineTo(12, 6); moveTo(12, 18); lineTo(12, 22.5)
            moveTo(1.5, 12); lineTo(6, 12); moveTo(18, 12); lineTo(22.5, 12); ctx.stroke()
            dot(12, 12, 1.8)
            break
        case "shield": // обход PMF — щит с разломом
            ctx.beginPath()
            moveTo(12, 2); lineTo(20, 5); lineTo(20, 12)
            ctx.quadraticCurveTo(20, 19, 12, 22)
            ctx.quadraticCurveTo(4, 19, 4, 12); lineTo(4, 5); ctx.closePath(); ctx.stroke()
            ctx.beginPath(); moveTo(13, 7); lineTo(10, 13); lineTo(13.5, 13); lineTo(10.5, 18); ctx.stroke()
            break
        case "bluetooth": // руна Bluetooth
            ctx.beginPath()
            moveTo(8, 8); lineTo(16, 16); lineTo(12, 20); lineTo(12, 4)
            lineTo(16, 8); lineTo(8, 16); ctx.stroke()
            break
        case "wave": // анализ эфира — спектр (столбики)
            var hs = [6, 12, 9, 16, 7, 11]
            for (var b = 0; b < hs.length; ++b) {
                var x = 3 + b * 3.4
                ctx.beginPath(); moveTo(x, 20); lineTo(x, 20 - hs[b]); ctx.stroke()
            }
            break
        case "alert": // детектор атак — треугольник с «!»
            ctx.beginPath(); moveTo(12, 3); lineTo(22, 20); lineTo(2, 20); ctx.closePath(); ctx.stroke()
            ctx.beginPath(); moveTo(12, 9); lineTo(12, 15); ctx.stroke()
            dot(12, 18, 1.2)
            break
        case "probe": // probe-запросы — антенна с волнами
            ctx.beginPath(); moveTo(8, 21); lineTo(12, 7); lineTo(16, 21); ctx.stroke()
            ctx.beginPath(); moveTo(9.3, 16); lineTo(14.7, 16); ctx.stroke()
            dot(12, 5, 1.8)
            ctx.beginPath(); ctx.arc(12, 5, 5, Math.PI * 1.15, Math.PI * 1.85); ctx.stroke()
            break
        case "twin": // evil-twin — два пересекающихся контура (двойник)
            ctx.beginPath(); ctx.arc(9, 12, 6.5, 0, Math.PI * 2); ctx.stroke()
            ctx.beginPath(); ctx.arc(15, 12, 6.5, 0, Math.PI * 2); ctx.stroke()
            break
        case "trophy": // трофеи — кубок
            ctx.beginPath()
            moveTo(8, 4); lineTo(16, 4); lineTo(16, 9)
            ctx.quadraticCurveTo(16, 13, 12, 13)
            ctx.quadraticCurveTo(8, 13, 8, 9); ctx.closePath(); ctx.stroke()
            ctx.beginPath(); ctx.arc(7, 6, 2.6, Math.PI * 0.5, Math.PI * 1.5); ctx.stroke()
            ctx.beginPath(); ctx.arc(17, 6, 2.6, Math.PI * 1.5, Math.PI * 0.5, true); ctx.stroke()
            ctx.beginPath(); moveTo(12, 13); lineTo(12, 17); moveTo(8.5, 20); lineTo(15.5, 20); lineTo(14, 17); lineTo(10, 17); ctx.closePath(); ctx.stroke()
            break
        case "gauge": // телеметрия — спидометр
            ctx.beginPath(); ctx.arc(12, 14, 8.5, Math.PI, Math.PI * 2); ctx.stroke()
            ctx.beginPath(); moveTo(12, 14); lineTo(17, 9); ctx.stroke()
            dot(12, 14, 1.5)
            break
        default:
            ctx.beginPath(); ctx.arc(12, 12, 7, 0, Math.PI * 2); ctx.stroke()
        }
        ctx.restore()
    }
}
