import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    required property var player
    required property Item target
    color: theme.panel
    border.color: theme.border
    property int kind: 0
    property int dragged: -1
    property point dragPoint
    readonly property string initialScript: "tap 50 50, wait 350, tap 50 80"
    readonly property var modes: ["tap","repeat","pad","aim","look","script","swipe","zoom","tilt","moba","skill","rotate","edge","scroll","wheel","mousePad"]
    readonly property string mode: modes[kind] || "tap"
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
    function reset() { kind=0; clear(); scroller.contentY=0 }
    function choose(index) {
        kind=index
        clear()
        scroller.contentY=0
        if (automatic && player.gestures.control(mode)) edit(player.gestures.control(mode))
    }
    function shortcut(key, modifiers) {
        return key>=Qt.Key_0 && key<=Qt.Key_9 && (modifiers & Qt.ControlModifier) ? (key | Qt.ControlModifier) : key
    }
    function remove(b) {
        if (player.assign(b.key,"",0,0)) clear()
    }
    function moveMarker(b,dx,dy) {
        const moved=Object.assign({},b)
        const clamp=v=>Math.min(1,Math.max(0,v))
        moved.x=clamp(b.x+dx)
        moved.y=clamp(b.y+dy)
        if (b.mode==="scroll" && b.endX>=0) {
            moved.endX=clamp(b.endX+dx)
            moved.endY=clamp(b.endY+dy)
        }
        if (player.assign(b.key,b.label,moved.x,moved.y,moved)) edit(moved)
    }
    function clear() {
        waiting=-1; endX=-1; endY=-1; player.tapX=-1; selected=null
        script.text=initialScript
        direction.currentIndex=0; amount.value=mode==="repeat" ? 3 : 10
        codes=[Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A,0,0]
        radius1.value=5; radius2.value=16; speed.value=200; delay.value=70
        activation.value=0; deadZone.value=0; showKeys.checked=false
    }
    function edit(b) {
        kind=Math.max(0,modes.indexOf(b.mode || "tap"))
        clear()
        selected=b
        direction.currentIndex=b.direction || 0
        codes=Array.from(b.codes || player.gestures.padKeys(b))
        while(codes.length<6) codes=codes.concat([0])
        script.text=b.script || initialScript
        endX=b.endX ?? -1
        endY=b.endY ?? -1
        scroller.contentY=0
        amount.value=b.amount || 10; radius1.value=b.radius1 ?? 5; radius2.value=b.radius2 ?? 16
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
        if (!automatic && player.tapX<0) selected=null
        endX=-1;endY=-1
        player.tapX=x
        player.tapY=y
        if (automatic) save(0x03000000+kind,mode==="pad" ? direction.currentText : labels[kind])
    }
    function save(key,label) {
        if(needsEnd) return
        if(isPad) {
            const previous=selected || player.gestures.control("pad")
            const binding={mode:"pad",key:previous ? previous.key : key,label:"D-pad",
                direction:direction.currentIndex,codes:codes,amount:amount.value,radius1:radius1.value,radius2:radius2.value,
                speed:speed.value,delay:delay.value,activation:activation.value,deadZone:deadZone.value,showKeys:showKeys.checked,
                x:player.tapX<0 ? previous.x : player.tapX,y:player.tapX<0 ? previous.y : player.tapY}
            if (player.assign(binding.key,binding.label,binding.x,binding.y,binding)) selected=binding
            return
        }
        if (mode==="script" && !player.gestures.validScript(script.text)) {
            player.notify(qsTranslate("Emulator","Use tap X Y or wait MS, separated by commas. X and Y are percentages."))
            return
        }
        const binding={mode:mode,direction:direction.currentIndex, key:key,label:label,
            x:player.tapX<0 ? selected.x : player.tapX, y:player.tapX<0 ? selected.y : player.tapY,
            amount:amount.value,endX:endX,endY:endY,script: mode==="script" ? script.text : ""}
        if (player.assign(key,label,binding.x,binding.y,binding,selected?.key ?? key)) selected=binding
    }
    function rebind() {
        player.tapX=selected.x
        player.tapY=selected.y
    }
    function drop(index,point) {
        const at=target.mapFromItem(panel,point.x,point.y)
        if (at.x>=0 && at.x<=target.width && at.y>=0 && at.y<=target.height) {
            choose(index)
            placement(at.x/target.width,at.y/target.height)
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

    Flickable {
        id: scroller
        anchors.fill: parent
        anchors.margins: 1
        contentWidth: width
        contentHeight: contents.implicitHeight+24
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ColumnLayout {
            id: contents
            x: 12; y: 12
            width: scroller.width-26
            spacing: 9
            RowLayout {
                Layout.fillWidth: true
                ActionButton {
                    visible: panel.kind!==0 || !!panel.selected
                    icon.name: "go-previous"
                    hint: qsTranslate("Emulator","Back to controls")
                    onClicked: panel.reset()
                }
                Label {
                    Layout.fillWidth: true
                    font.bold: true
                    text: panel.selected && !panel.automatic ? panel.selected.label : panel.labels[panel.kind]
                    elide: Text.ElideRight
                }
                ActionButton {
                    visible: !!panel.selected && !panel.automatic
                    hint: qsTranslate("Emulator","Change key")
                    icon.name: "input-keyboard"
                    onClicked: panel.rebind()
                }
                ActionButton {
                    visible: !!panel.selected
                    danger: true
                    icon.name: "edit-delete"
                    hint: qsTranslate("Emulator","Delete")
                    onClicked: panel.remove(panel.selected)
                }
            }
            RowLayout {
                visible: panel.directional || !["script","tap","tilt"].includes(panel.mode)
                ComboBox {
                    id: direction
                    visible: panel.directional
                    Layout.fillWidth: true
                    Layout.minimumWidth: 78
                    onActivated: if (panel.isPad) panel.codes=(currentIndex ? [Qt.Key_Up,Qt.Key_Right,Qt.Key_Down,Qt.Key_Left] : [Qt.Key_W,Qt.Key_D,Qt.Key_S,Qt.Key_A]).concat(panel.codes.slice(4))
                    model: panel.mode==="zoom" ? [qsTranslate("Emulator","Zoom in"),qsTranslate("Emulator","Zoom out")] :
                        panel.mode==="rotate" ? [qsTranslate("Emulator","Clockwise"),qsTranslate("Emulator","Counterclockwise")] :
                        panel.mode==="pad" ? ["WASD","↑ ← ↓ →"] :
                        panel.mode==="wheel" ? [panel.labels[13],panel.labels[7]] :
                        [qsTranslate("Emulator","Up"),qsTranslate("Emulator","Right"),qsTranslate("Emulator","Down"),qsTranslate("Emulator","Left")]
                }
                Value {
                    id: amount
                    from: 1
                    title: panel.mode==="repeat" ? qsTranslate("Emulator","Taps") :
                        ["aim","look","scroll","wheel","edge"].includes(panel.mode) ? qsTranslate("Emulator","Speed") : qsTranslate("Emulator","Radius %")
                    visible: !["script","tap","tilt"].includes(panel.mode)
                }
            }
            GridLayout {
                visible: panel.isPad
                columns: 3; rowSpacing: 4; columnSpacing: 4
                Repeater {
                    model: ["↑","→","↓","←","×1","×2"]
                    ActionButton {
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true; Layout.preferredWidth: 60
                        leftPadding: 2; rightPadding: 2
                        primary: panel.waiting===index
                        text: modelData+" "+(primary ? "…" : panel.codes[index] ? player.manager.hub.keyName(panel.codes[index]) : "–")
                        onClicked: panel.waiting=index
                    }
                }
            }
            GridLayout {
                visible: panel.isPad
                columns: 2
                Value { id: radius1; title: qsTranslate("Emulator","Radius 1") }
                Value { id: radius2; title: qsTranslate("Emulator","Radius 2") }
                Value { id: speed; from: 1; to: 999; title: qsTranslate("Emulator","Speed") }
                Value { id: delay; to: 999; title: qsTranslate("Emulator","Delay (ms)") }
                Value { id: activation; to: 999; title: qsTranslate("Emulator","Start speed") }
                Value { id: deadZone; title: qsTranslate("Emulator","Dead zone") }
            }
            TextField {
                id: script; Layout.fillWidth: true; visible: panel.mode==="script"
                maximumLength: 512; text: panel.initialScript
                placeholderText: "tap 50 50, wait 350, tap 50 80"
            }

            CheckBox { id: showKeys; visible: panel.isPad; text: qsTranslate("Emulator","Show keys") }
            ActionButton {
                Layout.fillWidth: true; primary: true
                visible: !!panel.selected && panel.mode!=="tap" && player.tapX<0
                text: qsTranslate("Emulator","Apply")
                onClicked: panel.save(panel.selected.key,panel.selected.label)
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
                      qsTranslate("Emulator","Click a point and press a key. Drag a marker to move it or right-click to delete it.")
            }
            ActionButton {
                visible: !player.local && !!player.machine.keys?.length && !player.keys.length
                Layout.fillWidth: true
                text: qsTranslate("Emulator","Import previous controls")
                onClicked: player.commitKeys(Array.from(player.machine.keys))
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.border }
            Label { font.bold: true; text: qsTranslate("Emulator","Add controls") }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap; font.pixelSize: 12; color: theme.subtleText
                text: qsTranslate("Emulator","Drag a control onto the screen or select it and click a point.")
            }
            GridLayout {
                columns: 3
                columnSpacing: 5; rowSpacing: 5
                Layout.fillWidth: true
                Repeater {
                    model: panel.labels
                    delegate: Rectangle {
                        id: tile
                        required property int index
                        required property string modelData
                        readonly property bool chosen: panel.kind===index
                        Layout.fillWidth: true; Layout.preferredWidth: 74; implicitHeight: 73
                        radius: 6
                        color: chosen ? theme.selection : pick.containsMouse ? theme.hover : theme.surface
                        border.color: chosen ? theme.accent : pick.containsMouse ? theme.selectionBorder : theme.border
                        ToolTip.visible: pick.containsMouse && !pick.pressed
                        ToolTip.text: modelData
                        ToolTip.delay: 500
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData
                        Accessible.onPressAction: panel.choose(index)
                        ControlIcon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 9; mode: panel.modes[tile.index]; ink: theme.accentText
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 39; width: parent.width-4; height: 32
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.Wrap; elide: Text.ElideRight; maximumLineCount: 2
                            font.pixelSize: 11; minimumPixelSize: 9; fontSizeMode: Text.Fit; font.weight: Font.Medium
                            text: tile.modelData
                        }
                        MouseArea {
                            id: pick
                            anchors.fill: parent
                            hoverEnabled: true
                            preventStealing: true
                            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                            property point start
                            onPressed: mouse => start = Qt.point(mouse.x,mouse.y)
                            onPositionChanged: mouse => {
                                if (!pressed || Math.hypot(mouse.x-start.x,mouse.y-start.y)<5) return
                                panel.dragged = tile.index
                                panel.dragPoint = mapToItem(panel,mouse.x,mouse.y)
                            }
                            onReleased: mouse => {
                                const active = panel.dragged>=0
                                panel.dragged = -1
                                if (active) panel.drop(tile.index,mapToItem(panel,mouse.x,mouse.y))
                                else panel.choose(tile.index)
                            }
                            onCanceled: panel.dragged = -1
                        }
                    }
                }
            }
        }
    }
    Rectangle {
        visible: panel.dragged>=0
        x: panel.dragPoint.x-22; y: panel.dragPoint.y-22
        width: 44; height: 44; radius: 22
        color: "#e21a3654"; border.color: "#59cdff"; border.width: 2
        ControlIcon { anchors.centerIn: parent; mode: panel.modes[panel.dragged] || "tap"; ink: "white" }
    }
}
