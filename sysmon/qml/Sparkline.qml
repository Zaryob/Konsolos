import QtQuick
import Konsolos.System
import Konsolos.Common

// Temperature history; drawn again only when the list of samples changes.
Canvas {
    id: root

    property var values: []
    property color lineColor: Theme.accent
    property real lineWidth: 1.6

    implicitWidth: 170
    implicitHeight: 34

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
        if (span < 0.5)
            span = 0.5

        var pad = 2
        var plotWidth = root.width
        var plotHeight = root.height - pad * 2

        ctx.strokeStyle = root.lineColor
        ctx.lineWidth = root.lineWidth
        ctx.beginPath()
        for (var j = 0; j < samples.length; ++j) {
            var x = plotWidth * j / (samples.length - 1)
            var y = pad + plotHeight - plotHeight * (Number(samples[j]) - lo) / span
            if (j === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.stroke()
    }
}
