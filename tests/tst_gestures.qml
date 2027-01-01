import QtQuick
import QtTest
import "../src/ui"

TestCase {
    id: test
    name: "Gestures"
    property var events: []
    property var keys: []
    property var controls: fake
    property var session: fake
    property real aspect: 1.6
    QtObject {
        id: fake
        property bool available: true
        property var link: fake
        property bool aiming: false
        property bool captured: false
        function grab() { captured=true;return true }
        function release() { captured=false;g.reset() }
        function clear() { events=[] }
        function contact(id,x,y,down) { events.push({id:id,x:x,y:y,down:down}) }
        function key(scan,down) { events.push({id:scan,down:down}) }
        function wheel(delta) { events.push(delta) }
    }
    function notify(text) {}
    Gestures { id: g; player: test }
    function item(mode,key=Qt.Key_E) {
        return {mode:mode,x:0.5,y:0.5,key:key,direction:0,amount:3,script:"tap 20 30, wait 10, tap 50 60"}
    }
    function cleanup() { fake.release(); keys=[] }
    function test_tapAndPad() {
        keys=[item("pad",999),item("tap")]
        verify(g.down(Qt.Key_W,25))
        verify(g.down(Qt.Key_E,26))
        verify(events[1].y<0.5)
        verify(events[2].id!==events[1].id)
        g.lift(Qt.Key_W)
        g.lift(Qt.Key_E)
        compare(events.filter(e=>!e.down).length,2)
    }
    function test_scheduled_data() {
        return [{tag:"repeat",n:3},{tag:"script",n:2},{tag:"swipe",n:1},{tag:"zoom",n:2},{tag:"rotate",n:1}]
    }
    function test_scheduled(data) {
        keys=[item(data.tag)]
        verify(g.down(Qt.Key_E,26))
        tryVerify(()=>events.filter(e=>!e.down).length===data.n,1500)
        compare(g.timeline.length,0)
        verify(!g.validScript("exec bash"))
        verify(!g.validScript("tap 140 0"))
        verify(!g.validScript("wait 5001"))
    }
    function test_pointer() {
        keys=[item("moba",999),item("skill")]
        g.point(.9,.5,Qt.RightButton,true)
        verify(events[1].x>0.5)
        g.down(Qt.Key_E,26)
        g.point(.4,.6,0,false)
        g.lift(Qt.Key_E)
        g.point(.5,.5,Qt.RightButton,false)
        compare(events.filter(e=>!e.down).length,2)
    }
    function test_mousePad() {
        keys=[item("mousePad")]
        verify(g.down(Qt.Key_E,26))
        verify(fake.captured)
        g.relative(200,0)
        verify(Math.abs((events[1].x-.5)*aspect-.03)<.001)
        tryVerify(()=>events.length>=3)
        compare(events[2].x,.5)
        fake.release()
        verify(!fake.captured)
    }
    function test_atEnd() {
        keys=[Object.assign(item("scroll"),{endX:.22,endY:.84,amount:10})]
        g.down(Qt.Key_E,26)
        tryVerify(()=>events.length>=12)
        verify(Math.abs(events[10].x-.22)<.001)
        verify(Math.abs(events[10].y-.84)<.001)
        verify(!events[11].down)
    }
    function test_customPad() {
        keys=[Object.assign(item("pad",999),{codes:[Qt.Key_I,Qt.Key_L,Qt.Key_K,Qt.Key_J,Qt.Key_U,0],radius1:10})]
        verify(!g.down(Qt.Key_W,25))
        verify(g.down(Qt.Key_I,31))
        verify(g.down(Qt.Key_U,30))
        compare(events[events.length-1].y,.4)
        g.lift(Qt.Key_U)
        compare(events[events.length-1].y,.47)
    }
    function test_camera() {
        for(let mode of ["aim","look"]) {
            keys=[item(mode)]
            g.down(Qt.Key_E,26)
            verify(fake.aiming)
            g.relative(10,10)
            verify(events[1].x>events[0].x)
            g.fire(Qt.LeftButton,true)
            g.fire(Qt.LeftButton,false)
            compare(events.length,mode==="aim" ? 4 : 2)
            fake.release()
        }
    }
    function test_wheelAndEdge() {
        keys=[item("wheel",998),item("scroll",999),item("edge",997)]
        g.wheel(120,false)
        tryVerify(()=>events.filter(e=>!e.down).length===1)
        fake.clear()
        g.wheel(-120,true)
        tryVerify(()=>events.filter(e=>!e.down).length===2)
        fake.clear()
        g.point(0.99,0.4,0,false)
        tryVerify(()=>events.length>2)
        g.point(0.5,0.5,0,false)
        compare(g.edge,null)
    }
    function test_tiltAndReset() {
        keys=[item("tilt")]
        g.down(Qt.Key_E,26)
        compare(events.length,6)
        keys=[item("repeat")]
        g.down(Qt.Key_E,26)
        g.reset()
        wait(120)
        compare(events.length,0)
    }
}
