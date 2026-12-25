import QtQuick

Canvas {
    id: spark
    property color tone
    property var points
    onPointsChanged:requestPaint()
    onToneChanged:requestPaint()
    onPaint:{
        if (!points || points.length<2) return
        const ctx = getContext("2d")
        ctx.reset()
        const low = Math.min(...points), high = Math.max(...points)
        const x = i=>3+i*(width-6)/(points.length-1)
        const y = i=>high===low ? height*.55 : 5+(high-points[i])*(height-13)/(high-low)
        const last = points.length-1
        ctx.beginPath()
        ctx.moveTo(x(0),y(0))
        for (let i=1;i<=last;i++) {
            const middle = (x(i-1)+x(i))*.5
            ctx.bezierCurveTo(middle,y(i-1),middle,y(i),x(i),y(i))
        }
        ctx.lineWidth=2.0;ctx.lineCap="round";ctx.strokeStyle=tone
        ctx.stroke()
        ctx.lineTo(x(last),height);ctx.lineTo(x(0),height);ctx.closePath()
        const shade = ctx.createLinearGradient(0,2,0,height)
        shade.addColorStop(0,Desk.tint(tone,.23))
        shade.addColorStop(1,Desk.tint(tone,.008))
        ctx.fillStyle=shade;ctx.fill()
    }
}
