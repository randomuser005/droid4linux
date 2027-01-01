import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: panel
    required property var player
    readonly property var modes: ["tap","repeat","pad","aim","look","script","swipe","zoom","tilt","moba","skill","rotate","edge","scroll","wheel","mousePad"]
    readonly property string mode: modes[kind.currentIndex] || "tap"
    readonly property bool automatic: ["pad","moba","edge","wheel"].includes(mode)
    readonly property bool directional: ["swipe","tilt","zoom","rotate","wheel","pad"].includes(mode)
    readonly property var labels: [qsTranslate("Emulator","Tap spot"),qsTranslate("Emulator","Repeated tap"),
        qsTranslate("Emulator","D-pad"),qsTranslate("Emulator","Aim, pan and shoot"),qsTranslate("Emulator","Free look"),
        qsTranslate("Emulator","Script"),qsTranslate("Emulator","Swipe"),qsTranslate("Emulator","Zoom"),
        qsTranslate("Emulator","Tilt"),qsTranslate("Emulator","MOBA D-pad"),qsTranslate("Emulator","MOBA skill pad"),
        qsTranslate("Emulator","Rotate"),qsTranslate("Emulator","Edge scroll"),qsTranslate("Emulator","Scroll"),qsTranslate("Emulator","Mouse wheel"),qsTranslate("Emulator","Mouse joystick")]
    property int waiting: -1
    property var codes: [Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A,0,0]
    property double endX: -1
    property double endY: -1
    property var selected: null
    readonly property bool isPad: mode==="pad"
    readonly property bool needsEnd: mode==="scroll" && endX<0
    function reset() { kind.currentIndex=0; clear() }
    function clear() {
        waiting=-1; endX=-1; endY=-1; player.tapX=-1; selected=null
        direction.currentIndex=0; amount.value=mode==="repeat" ? 3 : 10
        codes=[Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A,0,0]
        radius1.value=5; radius2.value=16; speed.value=200; delay.value=70
        activation.value=0; deadZone.value=0; showKeys.checked=false
    }
    function editPad(b) {
        kind.currentIndex=2
        clear()
        selected=b
        direction.currentIndex=b.direction || 0
        codes=b.codes || player.gestures.padKeys(b).concat([0,0])
        amount.value=b.amount; radius1.value=b.radius1 || 5; radius2.value=b.radius2 || 16
        speed.value=b.speed || 200; delay.value=b.delay || 0
        activation.value=b.activation || 0; deadZone.value=b.deadZone || 0; showKeys.checked=!!b.showKeys
    }
    function setCode(key) {
        if (key===Qt.Key_Escape) { waiting=-1;return }
        if ((key===Qt.Key_Delete || key===Qt.Key_Backspace) && waiting>=4) key=0
        if (key && codes.some((k,i)=>i!==waiting && k===key)) {
            player.notify(qsTranslate("Emulator","Choose a different key for each direction."))
            return
        }
        codes=codes.map((k,i)=>i===waiting ? key : k)
        waiting=-1
    }
    function placement(x,y) {
        if (mode==="scroll" && player.tapX>=0 && endX<0) { endX=x;endY=y;return }
        endX=-1;endY=-1
        player.tapX=x
        player.tapY=y
        if (automatic) save(0x03000000+kind.currentIndex,mode==="pad" ? direction.currentText : labels[kind.currentIndex])
    }
    function save(key,label) {
        if(needsEnd) return
        if(isPad) {
            const previous=selected || player.gestures.control("pad")
            const binding={mode:"pad",key:previous ? previous.key : key,label:"D-pad",
                direction:direction.currentIndex,codes:codes,amount:amount.value,radius1:radius1.value,radius2:radius2.value,
                speed:speed.value,delay:delay.value,activation:activation.value,deadZone:deadZone.value,showKeys:showKeys.checked,
                x:player.tapX<0 ? previous.x : player.tapX,y:player.tapX<0 ? previous.y : player.tapY}
            player.assign(binding.key,binding.label,binding.x,binding.y,binding)
            selected=binding
            return
        }
        if (mode==="script" && !player.gestures.validScript(script.text)) {
            player.notify(qsTranslate("Emulator","Use tap X Y or wait MS, separated by commas. X and Y are percentages."))
            return
        }
        player.assign(key,label,player.tapX,player.tapY,{mode:mode,direction:direction.currentIndex,
            amount:amount.value,endX:panel.endX,endY:panel.endY,script: mode==="script" ? script.text : ""})
    }
    RowLayout {
        Layout.fillWidth: true
        ComboBox {
            id: kind; Layout.fillWidth: true; model: panel.labels
            onActivated: { panel.clear(); if(panel.isPad && player.gestures.control("pad")) panel.editPad(player.gestures.control("pad")) }
        }
        ComboBox {
            id: direction; visible: panel.directional; Layout.preferredWidth: 145
            onActivated: if (panel.isPad) panel.codes=(currentIndex ? [Qt.Key_Up,Qt.Key_Right,Qt.Key_Down,Qt.Key_Left] : [Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A]).concat(panel.codes.slice(4))
            model: panel.mode==="zoom" ? [qsTranslate("Emulator","Zoom in"),qsTranslate("Emulator","Zoom out")] :
                panel.mode==="rotate" ? [qsTranslate("Emulator","Clockwise"),qsTranslate("Emulator","Counterclockwise")] :
                panel.mode==="pad" ? ["WASD","↑ ← ↓ →"] :
                panel.mode==="wheel" ? [panel.labels[13],panel.labels[7]] :
                [qsTranslate("Emulator","Up"),qsTranslate("Emulator","Right"),qsTranslate("Emulator","Down"),qsTranslate("Emulator","Left")]
        }
        Label {
            visible: amount.visible
            text: panel.mode==="repeat" ? qsTranslate("Emulator","Taps") :
                ["aim","look","scroll","wheel","edge"].includes(panel.mode) ? qsTranslate("Emulator","Speed") : qsTranslate("Emulator","Radius %")
        }
        SpinBox {
            id: amount; from: 1; to: 40; value: 10
            visible: !["script","tap","tilt"].includes(panel.mode)
        }
    }
    RowLayout {
        visible: panel.isPad
        spacing: 4
        Repeater {
            model: ["↑","→","↓","←","×1","×2"]
            ActionButton {
                required property int index
                required property string modelData
                Layout.fillWidth: true
                primary: panel.waiting===index
                text: modelData+" "+(primary ? "…" : panel.codes[index] ? player.manager.hub.keyName(panel.codes[index]) : "–")
                onClicked: panel.waiting=index
            }
        }
        CheckBox { id: showKeys; text: qsTranslate("Emulator","Show keys") }
        ActionButton { visible: !!panel.selected; primary: true; text: qsTranslate("Emulator","Apply"); onClicked: panel.save(0,"") }
        ActionButton {
            visible: !!panel.selected; icon.name: "edit-delete"; hint: qsTranslate("Emulator","Delete")
            onClicked: { player.assign(panel.selected.key,"",0,0);panel.clear() }
        }
    }
    component Value: ColumnLayout {
        required property string title
        property alias value: field.value
        property alias from: field.from
        property alias to: field.to
        Layout.fillWidth: true
        Label { text: parent.title; font.pixelSize: 12 }
        SpinBox { id: field; from: 0; to: 40; editable: true; Layout.fillWidth: true; Layout.minimumWidth: 88 }
    }
    RowLayout {
        visible: panel.isPad
        Value { id: radius1; title: qsTranslate("Emulator","Radius 1") }
        Value { id: radius2; title: qsTranslate("Emulator","Radius 2") }
        Value { id: speed; from: 1; to: 999; title: qsTranslate("Emulator","Speed") }
        Value { id: delay; to: 999; title: qsTranslate("Emulator","Delay (ms)") }
        Value { id: activation; to: 999; title: qsTranslate("Emulator","Start speed") }
        Value { id: deadZone; title: qsTranslate("Emulator","Dead zone") }
    }
    TextField {
        id: script; Layout.fillWidth: true; visible: panel.mode==="script"
        maximumLength: 512; text: "tap 50 50, wait 350, tap 50 80"
        placeholderText: "tap 50 50, wait 350, tap 50 80"
    }
    Label {
        Layout.fillWidth: true; wrapMode: Text.Wrap; font.pixelSize: 12; color: theme.subtleText
        text: panel.mode==="scroll" ? qsTranslate("Emulator","Click the start and end points, then press a key or click the middle mouse button.") :
              panel.isPad ? qsTranslate("Emulator","Click to place the joystick. Select a direction or speed modifier (×1, ×2), press a key and apply.") :
              panel.mode==="mousePad" ? qsTranslate("Emulator","Place the joystick and press a key. Use it to capture the mouse. Right Ctrl + Right Shift releases it.") :
              panel.mode==="aim" ? qsTranslate("Emulator","Place the fire button. The assigned key captures the mouse for aiming. Left click fires.") :
              panel.mode==="look" ? qsTranslate("Emulator","Place the camera control. Press its key to capture the mouse and look around.") :
              panel.mode==="skill" ? qsTranslate("Emulator","Hold the skill key, aim with the mouse, then release to cast.") :
              panel.mode==="tilt" ? qsTranslate("Emulator","Requires the Android-x86 keyboard orientation sensor.") :
              panel.mode==="script" ? qsTranslate("Emulator","Use tap X Y or wait MS, separated by commas. X and Y are percentages.") :
              panel.automatic ? qsTranslate("Emulator","Click to place. This control uses its own keys or mouse input.") :
              qsTranslate("Emulator","Click a point and press a key. Click a marker to remove it.")
    }
}
