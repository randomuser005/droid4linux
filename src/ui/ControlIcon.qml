import QtQuick

// Small line icons drawn in a common 24-unit coordinate system.
Canvas {
    id: icon
    required property string mode
    required property color ink
    implicitWidth: 28
    implicitHeight: 28
    onInkChanged: requestPaint()
    onModeChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width/24,height/24)
        c.strokeStyle = ink
        c.fillStyle = ink
        c.lineWidth = 1.55
        c.lineJoin = "round"
        c.lineCap = "round"
        function path(...p) {
            c.beginPath()
            c.moveTo(p[0],p[1])
            for(let i=2;i<p.length;i+=2) c.lineTo(p[i],p[i+1])
            c.stroke()
        }
        function ring(x,y,r,solid=false) {
            c.beginPath()
            c.arc(x,y,r,0,Math.PI*2)
            if (solid) c.fill()
            else c.stroke()
        }
        function cross(r) {
            path(12-r,12,12+r,12)
            path(12,12-r,12,12+r)
        }
        switch (mode) {
        case "tap": ring(12,12,8);ring(12,12,2,true);break
        case "repeat": ring(12,12,10);ring(12,12,6);ring(12,12,2,true);break
        case "pad": case "moba":
            if (mode==="moba") ring(12,12,11)
            path(9,9,9,4,15,4,15,9,20,9,20,15,15,15,15,20,9,20,9,15,4,15,4,9,9,9)
            ring(12,12,1,true);break
        case "aim": ring(12,12,7);cross(10);break
        case "look":
            c.beginPath();c.moveTo(2,12);c.bezierCurveTo(8,3,16,3,22,12)
            c.bezierCurveTo(16,21,8,21,2,12);c.stroke();ring(12,12,3);break
        case "script": path(7,7,2,12,7,17);path(17,7,22,12,17,17);path(14,4,10,20);break
        case "swipe": ring(6,18,3);path(9,15,20,4,12,4);path(20,4,20,12);break
        case "zoom": ring(10,10,7);path(15,15,21,21);path(7,10,13,10);path(10,7,10,13);break
        case "tilt": path(3,10,10,3,21,14,14,21,3,10);path(14,16,16,14);break
        case "skill": ring(12,12,10);ring(12,12,4);path(15,9,20,4);break
        case "rotate":
            c.beginPath();c.arc(12,12,8,-1.4,3.9);c.stroke();path(5,3,6,8,11,7);break
        case "edge": path(3,3,3,21);path(21,3,21,21);path(8,8,16,12,8,16,8,8);break
        case "scroll": path(8,7,12,3,16,7);path(12,3,12,21);path(8,17,12,21,16,17);break
        case "wheel": c.beginPath();c.roundedRect(5,2,14,20,7,7);c.stroke();path(12,6,12,10);break
        case "mousePad": ring(12,12,10);ring(9,15,4);path(12,12,17,7,13,7);path(17,7,17,11);break
        }
    }
}
