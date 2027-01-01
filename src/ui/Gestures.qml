import QtQuick

// All state, timers and pointer IDs are private to this player.
Item {
    id: engine
    required property var player
    readonly property var link: player.session.link
    readonly property var controls: player.controls
    property var held: ({})
    property var timeline: []
    property var aiming: null
    property var skill: null
    property var stick: null
    property var edge: null
    property real px: 0.5
    property real py: 0.5
    property real panX: 0
    property real panY: 0
    property bool dragging: false
    property int serial: 100
    readonly property real ratio: player.aspect
    function control(mode) { return player.keys.find(k => k.mode===mode) }
    function touch(id,x,y) { link.contact(id,x,y,true) }
    function up(id) { link.contact(id,0,0,false) }
    function reset() {
        link.clear()
        held={}
        timeline=[]
        skill=null
        stick=null
        edge=null
        dragging=false
        aiming=null
        controls.aiming=false
        padTimer.stop()
        recenter.stop()
        activePad=null
    }
    function later(delay, action) {
        if (timeline.length>=2048) { reset(); return }
        timeline.push({at:Date.now()+delay,action:action})
        clock.start()
    }
    Timer {
        id: clock; interval: 12; repeat: true
        onTriggered: {
            let now=Date.now()
            while (timeline.length && timeline[0].at<=now) timeline.shift().action()
            if (!timeline.length) stop()
        }
    }
    function finishBatch() { timeline.sort((a,b)=>a.at-b.at) }
    function validScript(text) {
        let steps=text.split(",")
        return steps.length<=24 && steps.every(s=>{
            let parts=s.trim().split(/\s+/)
            return (parts[0]==="tap" && parts.length===3 && parts.slice(1).every(n=>/^\d+$/.test(n)&&Number(n)<=100)) ||
                   (parts[0]==="wait" && parts.length===2 && /^\d+$/.test(parts[1]) && Number(parts[1])<=5000)
        })
    }
    function tap(id,x,y,ms) {
        later(ms,()=>touch(id,x,y))
        later(ms+52,()=>up(id))
    }
    function zoom(b,inward) {
        const id=serial++, other=serial++
        for (let i=0;i<=14;i++) {
            let distance=0.018+(inward ? i : 14-i)*b.amount/1400
            later(i*16,()=>{touch(id,b.x-distance/ratio,b.y);touch(other,b.x+distance/ratio,b.y)})
        }
        later(250,()=>{up(other);up(id)})
        finishBatch()
    }
    function stroke(x,y,dx,dy,step=14) {
        const id=serial++
        for(let i=0;i<=10;i++) later(i*step,()=>touch(id,x+dx*i/10,y+dy*i/10))
        later(step*10+18,()=>up(id))
        finishBatch()
    }
    function radial(id,b,x,y,full) {
        let dx=(x-b.x)*ratio, dy=y-b.y, distance=Math.hypot(dx,dy)
        let r=b.amount/100
        let scale=distance>0 ? (full ? r : Math.min(distance,r))/distance : 0
        touch(id,b.x+dx*scale/ratio,b.y+dy*scale)
    }
    function padKeys(b) {
        if(b.codes && b.codes.length>=4) return b.codes.slice(0,4)
        return b.direction ? [Qt.Key_Up,Qt.Key_Right,Qt.Key_Down,Qt.Key_Left] : [Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A]
    }
    property var activePad: null
    property double started: 0
    property real distance: 0
    Timer {
        id: padTimer; interval: 16; repeat: true
        onTriggered: if(engine.activePad) engine.pad(engine.activePad)
    }
    function pad(b) {
        let k=padKeys(b)
        let dx=Number(!!held[k[1]])-Number(!!held[k[3]])
        let dy=Number(!!held[k[2]])-Number(!!held[k[0]])
        if (!dx && !dy) {
            up(2)
            activePad=null
            padTimer.stop()
            return
        }
        if (!activePad) {
            touch(2,b.x,b.y)
            activePad=b
            started=Date.now()
            distance=(b.deadZone || 0)
        }
        const target=b.codes && held[b.codes[5]] ? b.radius2 :
            b.codes && held[b.codes[4]] ? b.radius1 : b.amount
        const rate=Date.now()-started<(b.delay||0) ? b.activation : b.speed
        if (rate===undefined) distance=target
        else {
            const step=rate*padTimer.interval/1000
            distance+=Math.max(-step,Math.min(step,target-distance))
        }
        if (distance!==target) padTimer.start()
        else padTimer.stop()
        const d=distance/100/Math.hypot(dx,dy)
        touch(2,b.x+dx*d/ratio,b.y+dy*d)
    }
    function tilt(dir) {
        // Android-x86's kbd sensor reads the emulated PC keyboard.
        let scan=[111,114,116,113][dir]
        for(let code of [37,64,scan]) controls.key(code,true)
        for(let code of [scan,64,37]) controls.key(code,false)
    }
    function down(key,scan) {
        const padControl=control("pad")
        if (padControl && (padControl.codes || padKeys(padControl)).includes(key) && link.available) {
            held[key]=padControl
            pad(padControl)
            return true
        }
        const b=player.keys.find(item=>Number(item.key)===key)
        if (!b) return false
        const mode=b.mode || "tap"
        if (mode==="tilt") { tilt(b.direction); return true }
        if (!link.available) {
            if(mode==="tap") controls.mapped(scan,b.x,b.y)
            else player.notify(qsTranslate("Emulator","Waiting for Android touch controls."))
            return true
        }
        const id=serial++
        if(mode==="tap") {
            held[key]={id:id}
            touch(id,b.x,b.y)
        } else if(mode==="repeat") {
            for(let i=0;i<Math.min(40,b.amount);i++) tap(id,b.x,b.y,110*i)
        } else if(mode==="script" && validScript(b.script)) {
            let time=0
            for(let s of b.script.split(",")) {
                const a=s.trim().split(/\s+/)
                if(a[0]==="wait") time+=Number(a[1])
                else {tap(id,Number(a[1])/100,Number(a[2])/100,time);time+=100}
            }
        } else if(mode==="scroll" && b.endX!==undefined) {
            stroke(b.x,b.y,b.endX-b.x,b.endY-b.y,Math.max(5,140/b.amount))
        } else if(mode==="swipe") {
            stroke(b.x,b.y,[0,1,0,-1][b.direction]*b.amount/100/ratio,[-1,0,1,0][b.direction]*b.amount/100)
        } else if(mode==="rotate") {
            for(let i=0;i<=24;i++) {
                const t=(b.direction ? -1 : 1)*i*Math.PI/12
                later(16*i,()=>touch(id,b.x+b.amount*Math.cos(t)/100/ratio,b.y+b.amount*Math.sin(t)/100))
            }
            later(415,()=>up(id))
        } else if(mode==="zoom") zoom(b,b.direction===0)
        else if(mode==="skill") {
            if (skill) up(3)
            skill=b
            touch(3,b.x,b.y)
            radial(3,b,px,py,false)
        } else if(mode==="aim" || mode==="look" || mode==="mousePad") {
            if(controls.captured) controls.release()
            else if(controls.grab()) {
                aiming=b
                controls.aiming=true
                panX=mode==="aim" ? 0.55 : b.x
                panY=mode==="aim" ? 0.5 : b.y
                touch(4,panX,panY)
                player.notify(qsTranslate("Emulator","Mouse captured. Press Right Ctrl + Right Shift to release."))
            }
        }
        finishBatch()
        return true
    }
    function lift(key) {
        if(held[key]) {
            let b=held[key]
            delete held[key]
            if(b.mode==="pad") pad(b)
            else up(b.id)
        }
        if (skill && skill.key===key) { up(3);skill=null }
    }
    Timer {
        id: recenter
        interval: 140
        onTriggered: if(engine.aiming && engine.aiming.mode==="mousePad") {
            engine.panX=engine.aiming.x
            engine.panY=engine.aiming.y
            engine.touch(4,engine.panX,engine.panY)
        }
    }
    function relative(dx,dy) {
        if (!aiming) return
        if (aiming.mode==="mousePad") {
            const x=(panX-aiming.x)*ratio+dx/400
            const y=panY-aiming.y+dy/400
            const scale=Math.max(1,Math.hypot(x,y)*100/aiming.amount)
            panX=aiming.x+x/scale/ratio
            panY=aiming.y+y/scale
            touch(4,panX,panY)
            recenter.restart()
            return
        }
        panX+=dx*aiming.amount/8000/ratio
        panY+=dy*aiming.amount/8000
        if(Math.min(panX,panY,1-panX,1-panY)<0.02) {
            up(4)
            panX=aiming.mode==="aim" ? 0.55 : aiming.x
            panY=aiming.mode==="aim" ? 0.5 : aiming.y
        }
        touch(4,panX,panY)
    }
    function fire(button,down) {
        if (!aiming || button!==Qt.LeftButton || aiming.mode!=="aim") return
        if(down) touch(5,aiming.x,aiming.y)
        else up(5)
    }
    function point(x,y,button,pressed) {
        px=x; py=y
        if (!link.available) { controls.point(x,y,button,pressed);return }
        if (button===Qt.MiddleButton && player.keys.some(k=>k.key===0x03000040)) {
            if(pressed) down(0x03000040,0)
            return
        }
        if (button===Qt.RightButton) {
            let b=control("moba")
            if(!b) { if(pressed) player.session.sendKey(4);return }
            if(pressed) {stick=b;touch(6,b.x,b.y)}
            else {up(6);stick=null}
        }
        if(stick) radial(6,stick,x,y,true)
        if(skill) radial(3,skill,x,y,false)
        if(button===Qt.LeftButton) {
            dragging=pressed
            if(!pressed) up(1)
        }
        if(dragging) touch(1,x,y)
        edge=(!dragging && !skill && !stick && Math.min(x,y,1-x,1-y)<0.03) ? control("edge") || null : null
    }
    Timer {
        interval: 210; repeat: true; running: !!engine.edge
        onTriggered: {
            let b=engine.edge
            engine.stroke(b.x,b.y,(px<0.03 ? 1 : px>0.97 ? -1 : 0)*b.amount/100/ratio,
                         (py<0.03 ? 1 : py>0.97 ? -1 : 0)*b.amount/100)
        }
    }
    function wheel(delta,ctrl) {
        const w=control("wheel"), scroll=player.keys.find(k=>k.mode==="scroll" && k.endX===undefined)
        if(!delta) return
        if(!link.available || (!w && !scroll)) {controls.wheel(delta);return}
        if(w && (!!w.direction!==ctrl)) zoom(w,delta>0)
        else {
            const b=scroll||w
            stroke(b.x,b.y,0,(delta>0 ? 1 : -1)*b.amount/100)
        }
    }
}
