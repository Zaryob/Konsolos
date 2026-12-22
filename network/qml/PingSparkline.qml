import QtQuick
import Konsolos.Network
import Konsolos.Common

// Ping samples, with a dashed line for the average.
Canvas {
    id: root

    property var values: []
    property double average: 0
    property color lineColor: Theme.appColor("network")
    property color guideColor: Theme.keycap

    implicitWidth: 320
    implicitHeight: 56

    onValuesChanged: root.requestPaint()
    onWidthChanged: root.requestPaint()
    onHeightChanged: root.requestPaint()

    onPaint: {
        var ctx = root.getContext("2d")
        ctx.clearRect(0, 0, root.width, root.height)

        var samples = root.values || []
        if (samples.length < 2)
            return

        var lo = Number(samples[0])
        var hi = lo
        for (var i = 1; i < samples.length; ++i) {
            var sample = Number(samples[i])
            if (!isFinite(sample))
                continue
            if (sample < lo)
                lo = sample
            if (sample > hi)
                hi = sample
        }

        var span = hi - lo
        if (span < 1)
            span = 1

        var pad = 3
        var plotHeight = root.height - pad * 2

        if (root.average > 0) {
            var level = Math.max(lo, Math.min(hi, root.average))
            var y = pad + plotHeight - plotHeight * (level - lo) / span
            ctx.strokeStyle = root.guideColor
            ctx.lineWidth = 1
            ctx.setLineDash([3, 3])
            ctx.beginPath()
            ctx.moveTo(0, y)
            ctx.lineTo(root.width, y)
            ctx.stroke()
            ctx.setLineDash([])
        }

        ctx.strokeStyle = root.lineColor
        ctx.lineWidth = 1.8
        ctx.beginPath()
        for (var j = 0; j < samples.length; ++j) {
            var x = root.width * j / (samples.length - 1)
            var py = pad + plotHeight - plotHeight * (Number(samples[j]) - lo) / span
            if (j === 0)
                ctx.moveTo(x, py)
            else
                ctx.lineTo(x, py)
        }
        ctx.stroke()
    }
}
