import QtQuick
import QtQuick.Controls
import QtQuick.Layouts


ApplicationWindow {
    id: player
    required property var session
    required property var manager
    required property string profileId
    readonly property var machine: profileId === "temporary" ? manager.temporary
        : (manager.rows.find(m => m.id === profileId) || manager.liveProfiles[profileId] || ({}))
    readonly property bool local: profileId === "temporary" || !!machine.liveOnly
    property bool mapping: false
    property bool powerRequested: false
    property bool revealed: false
    readonly property var controls: session.controls
    property bool localFloating: false
    readonly property bool floating: local ? localFloating : !!machine.floating
    readonly property bool autoHide: floating || full
    property alias gestures: gestures
    Gestures { id: gestures; player: player }
    Binding { target: player.session.link; property: "focused"; value: player.active && player.ready && !player.mapping }
    Dialog {
        id: liveWarning
        anchors.centerIn: parent
        popupType: Popup.Window
        modal: true
        width: 390
        title: qsTranslate("Emulator","Temporary installation")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            wrapMode: Text.Wrap
            text: qsTranslate("Emulator","Apps installed in Live mode disappear when Android stops. Install Android from the manager to keep apps. Continue in Live mode?")
        }
        onAccepted: apk.open()
    }
    QtObject {
        id: apk
        property bool visible: false
        function open() {
            visible=true
            player.session.link.installApk(player.manager.hub.pickFile(qsTranslate("Emulator","Install a trusted APK"),"Android (*.apk *.APK)"))
            visible=false
        }
    }
    Component.onCompleted: controls.bind(player)
    Binding {
        target: player.controls
        property: "enabled"
        value: player.visible && !apk.visible && !liveWarning.visible && (!player.mapping || player.tapX >= 0 || panel.waiting>=0) && !player.asking && !player.showLog &&
               player.session.controlled && !player.session.paused &&
               (!!player.session.display || player.mapping || player.ready)
    }
    function requestShutdown() {
        if (powerRequested) {
            asking = true
            return
        }
        mapping = false
        showLog = false
        powerRequested = true
        session.powerdown()
    }
    readonly property bool pointerFocus: player.active && player.ready && !player.showLog && !player.mapping &&
        !player.asking && !player.controls.captured && !apk.visible && !liveWarning.visible
    onPointerFocusChanged: controls.pointerFocus(pointerFocus, aspect<1)
    onAspectChanged: if (pointerFocus) controls.pointerFocus(true,aspect<1)
    OverlayWindow {
        visible: player.pointerFocus && player.controls.pointerVisible
        x: player.x+surface.x+player.controls.pointer.x*surface.width
        y: player.y+keyboard.parent.y+keyboard.y+surface.y+player.controls.pointer.y*surface.height
        width: 23; height: 28; color: "transparent"
        Canvas {
            anchors.fill: parent
            onPaint: {
                const c=getContext("2d")
                c.beginPath();c.moveTo(1,1);c.lineTo(2,21);c.lineTo(7,16)
                c.lineTo(12,26);c.lineTo(16,24);c.lineTo(11,14);c.lineTo(20,14);c.closePath()
                c.fillStyle="white";c.fill();c.strokeStyle="#18202d";c.lineWidth=1.6;c.stroke()
            }
        }
    }
    property bool showFps: false
    Binding { target: player.session.link; property: "monitor"; value: player.showFps && player.visible && player.ready }
    component OverlayWindow: Window {
        transientParent: player
        flags: Qt.ToolTip | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
        color: "#e61a2028"
    }
    OverlayWindow {
        visible: player.active && player.ready && player.showFps && !player.mapping && !player.showLog
        width: counter.implicitWidth+20; height: counter.implicitHeight+12
        x: player.x + surface.x + 10
        y: player.y + keyboard.parent.y + surface.y + keyboard.y + 10
        Label {
            id: counter; anchors.centerIn: parent; color: "#80f2ba"; font.bold: true
            text: (player.session.link.fps<0 ? "—" : player.session.link.fps)+" FPS  ·  "+(player.session.link.hz || "—")+" Hz"
        }
    }
    OverlayWindow {
        id: tip
        property var target: null
        width: tipText.width+20; height: tipText.implicitHeight+14
        Label {
            id: tipText
            text: tip.target ? tip.target.hint : ""
            color: "white"; anchors.centerIn: parent
            width: Math.min(350,implicitWidth)
            wrapMode: Text.Wrap
        }
        function position() {
            if (!target || !target.hovered || !target.visible || !player.active) { hide(); return }
            const p=target.mapToGlobal(0,target.height/2)
            x=Math.max(player.x+4,Math.round(p.x-width-10))
            y=Math.max(player.y+4,Math.min(player.y+player.height-height-4,Math.round(p.y-height/2)))
            show()
        }
    }
    Timer { id: tipDelay; interval: 320; onTriggered: tip.position() }
    Timer { running: tip.visible; interval: 70; repeat: true; onTriggered: tip.position() }
    property bool showLog: false
    property bool ending: false
    property bool asking: false
    property double tapX: -1
    property double tapY: -1
    property var localMaps: ({})
    property var history: []
    readonly property string appId: session.link.activePackage
    readonly property var keys: appId ? ((local ? localMaps : machine.appKeys || ({}))[appId] || []) : []
    onAppIdChanged: {
        controls.release()
        history = []
        if (mapping) {
            mapping = false
            notify(qsTranslate("Emulator","The active app changed. Open the editor again for this app."))
        }
    }
    // Measure the normal viewport. Opening the editor or showing a notice must
    // never reconfigure the app under the preview.
    readonly property size viewport: Qt.size(Math.round((width - (autoHide ? 0 : 54)) * Screen.devicePixelRatio),
                                              Math.round(height * Screen.devicePixelRatio))
    readonly property bool canResize: ready && visible && machine.dynamicResolution === true && !mapping &&
                                      visibility !== Window.Minimized && !showLog
    onViewportChanged: if (canResize) resizeTimer.restart()
    onCanResizeChanged: if (canResize) resizeTimer.restart()
    Timer {
        id: resizeTimer
        interval: 350
        onTriggered: if (player.canResize)
            player.session.link.resizeDisplay(player.viewport.width, player.viewport.height)
    }
    readonly property bool ready: session.ready && !session.paused
    readonly property bool full: visibility === Window.FullScreen
    readonly property double initialAspect: {
        const size = (machine.resolution || "1280x720").split("x")
        return Number(size[0]) / Number(size[1])
    }
    readonly property double aspect: {
        if (session.ready && session.link.logicalAspect > 0) return session.link.logicalAspect
        const ratio=initialAspect
        return session.ready && (ratio<1)!==session.link.portrait ? 1/ratio : ratio
    }
    title: (machine.liveOnly ? qsTranslate("Emulator", "Live session · ") : "") + (machine.name || "Android") + " — droid4linux " + Qt.application.version
    transientParent: null
    readonly property real startWidth: Math.min(Screen.desktopAvailableWidth * 0.94, initialAspect<1 ? 680 : 1220)
    width: startWidth
    height: Math.min(Screen.desktopAvailableHeight * 0.93, startWidth / initialAspect + 24)
    minimumWidth: 640
    minimumHeight: 400
    color: theme.video
    palette.window: theme.window
    palette.windowText: theme.windowText
    palette.base: theme.base
    palette.alternateBase: theme.alternateBase
    palette.text: theme.text
    palette.button: theme.button
    palette.buttonText: theme.buttonText
    palette.brightText: theme.brightText
    palette.light: theme.light
    palette.midlight: theme.midlight
    palette.dark: theme.dark
    palette.mid: theme.mid
    palette.shadow: theme.shadow
    palette.highlight: theme.highlight
    palette.highlightedText: theme.highlightedText
    palette.toolTipBase: theme.toolTipBase
    palette.toolTipText: theme.toolTipText
    palette.placeholderText: theme.placeholderText
    palette.link: theme.link
    palette.linkVisited: theme.linkVisited
    palette.accent: theme.accent
    font.pixelSize: 14
    function toggleFull() { full ? showNormal() : showFullScreen() }
    function notify(text) { toast.text = text; toastTimer.restart() }
    function toggleMapping() {
        if (!ready || !session.preview || showLog) return
        if (!appId) {
            notify(qsTranslate("Emulator","Waiting for the active Android app."))
            return
        }
        controls.release()
        mapping = !mapping
        tapX = -1
        if (mapping) {
            history = []
            panel.reset()
            session.capture(false)
            keyboard.forceActiveFocus()
        }
    }
    function commitKeys(updated, remember = true) {
        if (!mapping || !appId) return false
        const previous = Array.from(keys)
        if (local) {
            const maps = Object.assign({},localMaps)
            maps[appId] = updated
            localMaps = maps
        } else if (!manager.store.saveControls(profileId,appId,updated)) {
            notify(manager.store.error || qsTranslate("Emulator","Could not save the controls."))
            return false
        }
        if (remember) history = history.slice(-29).concat([previous])
        tapX = -1
        keyboard.forceActiveFocus()
        return true
    }
    function undo() {
        if (history.length && commitKeys(history[history.length-1],false)) {
            history = history.slice(0,-1)
            panel.reset()
        }
    }
    function assign(key, label, x, y, options, replaceKey = key) {
        const updated = keys.filter(k => k.key !== key && k.key !== replaceKey)
        if (label) updated.push(Object.assign({},options || {},{key:key,label:label,x:x,y:y}))
        return commitKeys(updated)
    }
    function stop() {
        asking = false
        ending = true
        session.stop()
        if (!session.busy) finish()
    }
    function finish() {
        hide()
        ending = false
        if (!manager.visible && !manager.running && !manager.store.installing)
            manager.hub.exitApp()
        if (machine.liveOnly) {
            const id = profileId
            Qt.callLater(function() { manager.endLive(id) })
        }
    }
    onClosing: function(event) {
        event.accepted = false
        if (manager.visible && !(machine.liveOnly && session.busy)) {
            mapping = false
            hide()
        } else if (!session.busy) finish()
        else asking = true
    }
    onActiveChanged: {
        if (!active && session) controls.release()
        else if (active) keyboard.forceActiveFocus()
    }
    onMappingChanged: if (mapping) controls.release()
    onShowLogChanged: if (showLog) controls.release()
    onAskingChanged: if (asking) controls.release()
    onVisibleChanged: {
        if (visible) keyboard.forceActiveFocus()
        if (session) session.setPlayerVisible(visible)
    }
    Connections {
        target: player.session
        function onNotice(message) { player.notify(message) }
        function onStopped() {
            player.mapping = false
            const requested = player.powerRequested
            player.powerRequested = false
            player.asking = false
            if (player.session.failed && !player.manager.quitting) {
                player.manager.showFailure(player.profileId,player.session.log)
                player.finish()
            } else if (requested || player.ending || player.manager.visible) {
                player.finish()
            } else {
                player.showLog = true
            }
        }
        function onChanged() {
            if (!player.session.ready) player.mapping = false
            if (!player.session.ready && player.session.busy) player.powerRequested = false
            if (player.session.busy) player.showLog = false
        }
    }
    Connections {
        target: player.controls
        function onCleared() { gestures.reset() }
        function onLifted(key,scan) { gestures.lift(key); gestures.lift(key | Qt.ControlModifier) }
        function onRelative(x,y) { gestures.relative(x,y) }
        function onMouseButton(button,down) { gestures.fire(button,down) }
        function onScrolled(delta) { gestures.wheel(delta,false) }
        function onPressed(key, modifiers, scan) {
            if (player.mapping && panel.waiting>=0) { panel.setCode(key);return }
            if (key === Qt.Key_Escape) {
                if (player.controls.captured) player.controls.release()
                else if (player.mapping && player.tapX >= 0) panel.clear()
                else if (player.mapping) player.toggleMapping()
                else if (player.full) player.showNormal()
                else player.session.sendKey(4)
                return
            }
            if (player.mapping) {
                if (player.tapX >= 0 && !panel.needsEnd && ((key >= Qt.Key_0 && key <= Qt.Key_9)
                        || (key >= Qt.Key_A && key <= Qt.Key_Z)
                        || (key >= Qt.Key_Left && key <= Qt.Key_Down) || key === Qt.Key_Space)) {
                    const code = panel.shortcut(key,modifiers)
                    panel.save(code, player.manager.hub.keyName(code))
                }
                return
            }
            const modified = modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
            if (modified === Qt.ControlModifier && gestures.down(key | Qt.ControlModifier,scan)) return
            if (!modified && gestures.down(key,scan)) return
            if (player.session.display)
                player.controls.key(scan, true)
        }
    }
    Shortcut {
        sequence: "Escape"
        enabled: player.asking
        onActivated: { player.asking = false; player.powerRequested = false }
    }
    Shortcut { sequence: "Escape"; enabled: player.mapping && player.tapX<0 && panel.waiting<0; onActivated: player.toggleMapping() }
    Shortcut { sequence: "F11"; onActivated: player.toggleFull() }
    Shortcut { sequence: "Ctrl+Z"; enabled: player.mapping; onActivated: player.undo() }
    Shortcut { sequence: "Ctrl+K"; onActivated: player.toggleMapping() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: player.session.capture(true) }
    component QuickTool: ActionButton {
        implicitWidth: 40; implicitHeight: 38; flat: true
        icon.width: 21; icon.height: 21
        id: tool
        focusPolicy: Qt.NoFocus
        ToolTip.visible: false
        onHoveredChanged: {
            if (hovered && enabled) { tip.target=tool; tipDelay.restart() }
            else if (tip.target===tool) { tipDelay.stop(); tip.hide(); tip.target=null }
        }
        onClicked: keyboard.forceActiveFocus()
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            visible: player.asking || player.mapping || toastTimer.running
            Layout.fillWidth: true; implicitHeight: 48; color: player.mapping ? theme.panel : theme.selection
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 13; anchors.rightMargin: 10
                Label {
                    visible: player.mapping && !player.asking && !toastTimer.running
                    text: qsTranslate("Emulator","Controls editor")
                    font.bold: true
                }
                Rectangle {
                    visible: player.mapping && !player.asking && !toastTimer.running
                    implicitWidth: 1; implicitHeight: 20; color: theme.border
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                    text: player.asking ? qsTranslate("Emulator", "Force stop Android? You may lose unsaved changes.") :
                          toastTimer.running ? toast.text : panel.waiting>=0 ? qsTranslate("Emulator","Press a key. Esc cancels.") :
                          player.tapX>=0 && panel.needsEnd ? qsTranslate("Emulator","Choose the end point.") : player.tapX < 0 ? player.appId : qsTranslate("Emulator", "Press a key or Ctrl + digit. Esc cancels.")
                }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Cancel"); onClicked: { player.asking = false; player.powerRequested = false } }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Force stop"); danger: true; onClicked: player.stop() }
                ActionButton {
                    visible: !player.asking && player.mapping
                    enabled: player.history.length > 0
                    text: qsTranslate("Emulator","Undo")
                    icon.name: "edit-undo"
                    onClicked: player.undo()
                }
                ActionButton { visible: !player.asking && player.mapping; text: qsTranslate("Emulator", "Done"); primary: true; onClicked: player.toggleMapping() }
            }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            FocusScope {
                id: keyboard
                Layout.fillWidth: true; Layout.fillHeight: true; focus: true
                Column {
                    visible: !player.session.display && !player.mapping && !player.showLog
                    anchors.centerIn: parent; spacing: 12
                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "qrc:/icons/icon.png"; sourceSize.width: 142
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite; running: player.visible && !player.session.display
                            NumberAnimation { from: 0.65; to: 1; duration: 750 }
                            NumberAnimation { to: 0.65; duration: 750 }
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter; color: "#f2f4f6"
                        text: player.session.state
                    }
                }
                Item {
                    id: surface
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height * player.aspect)
                    height: width / player.aspect
                    WindowContainer {
                        anchors.fill: parent
                        visible: !player.mapping && !player.showLog
                        focusPolicy: Qt.NoFocus
                        window: player.session.display
                    }
                    MouseArea {
                        anchors.fill: parent
                        enabled: !!player.session.display && !player.mapping && !player.showLog && !player.controls.captured
                        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                        hoverEnabled: true
                        onPressed: function(mouse) {
                            keyboard.forceActiveFocus()
                            gestures.point(mouse.x / width, mouse.y / height, mouse.button, true)
                        }
                        onReleased: function(mouse) {
                            gestures.point(mouse.x / width, mouse.y / height, mouse.button, false)
                        }
                        onPositionChanged: function(mouse) {
                            gestures.point(mouse.x / width, mouse.y / height, 0, false)
                        }
                        onWheel: function(wheel) { gestures.wheel(wheel.angleDelta.y,!!(wheel.modifiers & Qt.ControlModifier)) }
                        onExited: gestures.edge = null
                        onCanceled: if (!player.controls.captured) player.controls.release()
                    }
                    Image {
                        anchors.fill: parent; visible: player.mapping
                        id: preview
                        source: player.mapping ? player.session.preview : ""
                        clip: true
                        Rectangle { anchors.fill: parent; color: "#47122540" }
                        cache: false
                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                            onClicked: function(mouse) {
                                if (mouse.button===Qt.MiddleButton) {
                                    if (panel.mode==="scroll" && player.tapX>=0 && !panel.needsEnd) panel.save(0x03000040,"M3")
                                    return
                                }
                                panel.placement(mouse.x/width,mouse.y/height)
                                keyboard.forceActiveFocus()
                            }
                        }
                        Repeater {
                            model: player.keys.filter(b=>b.mode==="scroll" && b.endX>=0)
                            delegate: Route { required property var modelData; path: modelData }
                        }
                        Route {
                            visible: player.tapX>=0 && panel.mode==="scroll" && panel.endX>=0
                            path: ({x:player.tapX,y:player.tapY,endX:panel.endX,endY:panel.endY})
                        }
                        Repeater {
                            model: player.keys
                            delegate: Item {
                                id: marker
                                required property var modelData
                                readonly property bool isPad: modelData.mode === "pad"
                                readonly property bool selected: panel.selected?.key === modelData.key
                                width: isPad ? Math.max(70, 2*modelData.amount*preview.height/100) : Math.max(28,tag.implicitWidth + 16)
                                height: isPad ? width : 26
                                property real shiftX: 0
                                property real shiftY: 0
                                x: Math.max(-width/2,Math.min(preview.width-width/2,modelData.x*preview.width-width/2+shiftX))
                                y: Math.max(-height/2,Math.min(preview.height-height/2,modelData.y*preview.height-height/2+shiftY))
                                z: drag.active ? 4 : selected ? 2 : 1
                                Pad {
                                    visible: marker.isPad
                                    binding: marker.isPad ? marker.modelData : ({x:0,y:0,amount:1})
                                    anchors.centerIn: parent
                                    width: marker.width
                                    border.color: marker.selected ? "#66ebff" : "#36a7ff"
                                }
                                Rectangle {
                                    visible: !marker.isPad
                                    anchors.fill: parent; radius: height/2
                                    color: marker.selected ? "#b9eaff" : "#f8fbff"
                                    border.color: marker.selected || hover.hovered ? "#239bf5" : "#8d9eb8"
                                    border.width: marker.selected || hover.hovered ? 2 : 1
                                    Label {
                                        id: tag; anchors.centerIn: parent
                                        text: marker.modelData.label
                                        font.pixelSize: 12; font.bold: true; color: "#11223b"
                                    }
                                }
                                HoverHandler { id: hover; cursorShape: Qt.OpenHandCursor }
                                DragHandler {
                                    id: drag
                                    target: null
                                    cursorShape: Qt.ClosedHandCursor
                                    onTranslationChanged: {
                                        if (active) {
                                            marker.shiftX = activeTranslation.x
                                            marker.shiftY = activeTranslation.y
                                        }
                                    }
                                    onActiveChanged: if (!active) {
                                        const dx = marker.shiftX / preview.width, dy = marker.shiftY / preview.height
                                        marker.shiftX = marker.shiftY = 0
                                        if (dx || dy) panel.moveMarker(marker.modelData,dx,dy)
                                    }
                                }
                                TapHandler {
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    onTapped: (point,button) => button === Qt.RightButton ? panel.remove(marker.modelData) : panel.edit(marker.modelData)
                                }
                            }
                        }
                        Rectangle {
                            visible: player.tapX >= 0; width: 34; height: 34; radius: 17
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.82)
                            border.width: 2; border.color: "white"
                            x: player.tapX * parent.width - 17; y: player.tapY * parent.height - 17
                            Label { anchors.centerIn: parent; text: "?"; font.bold: true; color: theme.onAccent }
                        }
                    }
                }
                ScrollView {
                    anchors.fill: parent; visible: player.showLog; clip: true
                    TextArea {
                        text: player.session.log; readOnly: true; wrapMode: TextEdit.Wrap; selectByMouse: true
                        background: Rectangle { color: theme.base }
                        color: theme.text
                        selectionColor: theme.highlight; selectedTextColor: theme.highlightedText
                        font.family: "monospace"
                    }
                }
            }
            MappingPanel {
                id: panel
                visible: player.mapping
                player: player
                target: preview
                Layout.preferredWidth: Math.min(304, Math.max(244,player.width*0.26))
                Layout.fillHeight: true
            }
            Item {
                id: dock
                visible: !player.mapping && !player.floating && !player.full
                Layout.preferredWidth: 54
                Layout.fillHeight: true
            }
        }
    }
    component Route: Rectangle {
        required property var path
        x: path.x*parent.width; y: path.y*parent.height
        readonly property real dx: (path.endX-path.x)*parent.width
        readonly property real dy: (path.endY-path.y)*parent.height
        rotation: Math.atan2(dy,dx)*180/Math.PI
        transformOrigin: Item.Left
        width: Math.hypot(dx,dy); height: 3; color: "#40d3ff"
        Label { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "▶"; font.pixelSize: 21; color: "white" }
    }
    component Pad: Rectangle {
        id: circle
        required property var binding
        x: binding.x*parent.width-width/2
        y: binding.y*parent.height-height/2
        width: Math.max(70,2*binding.amount*parent.height/100)
        height: width; radius: width/2; color: "#55101c28"; border.width: 2; border.color: "#40bdff"
        Repeater {
            model: gestures.padKeys(circle.binding)
            delegate: Rectangle {
                required property int index
                required property int modelData
                width: circle.width*.28; height: width; radius: 4; color: "#edffffff"
                x: circle.radius-width/2+[0,1,0,-1][index]*circle.width*.31
                y: circle.radius-height/2+[-1,0,1,0][index]*circle.height*.31
                rotation: index*90
                Rectangle { width: parent.width*.58; height: width; rotation: 45; anchors.horizontalCenter: parent.horizontalCenter; y: parent.height*.5; color: "white" }
                Label { anchors.centerIn: parent; rotation: -parent.rotation; color: "#102030"; text: player.manager.hub.keyName(parent.modelData); font.bold: true; font.pixelSize: Math.min(17,parent.width*.55) }
            }
        }
    }
    OverlayWindow {
        id: padOverlay
        readonly property var pad: player.keys.find(b=>b.mode==="pad" && b.showKeys)
        visible: !!pad && player.active && player.ready && !player.mapping && !player.showLog
        color: "transparent"
        x: player.x+surface.x; y: player.y+keyboard.parent.y+keyboard.y+surface.y
        width: surface.width; height: surface.height
        Pad { binding: padOverlay.pad || ({x:0,y:0,amount:1}); opacity: .62 }
    }
    // A separate non-activating surface can cover the native SDL viewport.
    Window {
        id: floatingBar
        transientParent: player
        flags: Qt.ToolTip | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
        visible: !player.mapping && player.autoHide && player.active && player.revealed && !player.controls.captured
        width: 54
        height: Math.min(650, player.height - 12)
        x: player.x + player.width - width
        y: player.y + Math.round((player.height - height) / 2)
        color: theme.panel
    }
    Timer {
        interval: 70
        running: player.autoHide && player.active && !player.controls.captured
        repeat: true
        onTriggered: {
            if (player.controls.nearRightEdge(player.revealed ? 66 : 10)) {
                dismiss.stop()
                player.revealed = true
            } else if (player.revealed && !dismiss.running) dismiss.start()
        }
    }
    Timer { id: dismiss; interval: 350; onTriggered: player.revealed = false }
    Rectangle {
        parent: player.autoHide ? floatingBar.contentItem : dock
        anchors.fill: parent
        color: theme.panel
        border.color: theme.border
        radius: player.floating ? 6 : 0
        ColumnLayout {
            anchors.fill: parent; anchors.topMargin: 5; anchors.bottomMargin: 6; spacing: 4
            QuickTool {
                Layout.alignment: Qt.AlignHCenter
                visible: !player.full
                icon.name: player.floating ? "window-pin" : "go-next"
                hint: player.floating ? qsTranslate("Emulator", "Pin sidebar")
                                      : qsTranslate("Emulator", "Float sidebar and hide until the pointer reaches the right edge")
                onClicked: {
                    if (player.local) player.localFloating = !player.localFloating
                    else player.manager.store.floating(player.profileId,!player.floating)
                    player.revealed = false
                }
            }
            Flickable {
                Layout.fillWidth: true; Layout.fillHeight: true
                contentHeight: tools.implicitHeight; clip: true; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                Column {
                    id: tools
                    anchors.horizontalCenter: parent.horizontalCenter; spacing: 4
                    QuickTool { icon.name: player.full ? "view-restore" : "view-fullscreen"; hint: qsTranslate("Emulator", "Full screen (F11)"); onClicked: player.toggleFull() }
                    QuickTool {
                        icon.name: "input-keyboard"; hint: qsTranslate("Emulator", "Map keys (Ctrl+K)"); primary: player.mapping
                        enabled: player.ready && !!player.session.preview && !player.showLog
                        onClicked: player.toggleMapping()
                    }
                    QuickTool {
                        icon.name: "list-add"
                        hint: qsTranslate("Emulator","Install droid4linux Integration for Bliss OS 16.9.7. Other builds may not work.")
                        visible: player.ready && player.session.link.missing
                        enabled: !player.session.link.copying
                        onClicked: player.session.link.installIntegration()
                    }
                    QuickTool { icon.name: "package-x-generic"; hint: qsTranslate("Emulator","Install APK from computer"); enabled: player.ready && !player.session.link.copying; onClicked: player.machine.diskDir ? apk.open() : liveWarning.open() }
                    QuickTool {
                        icon.name: "object-rotate-right"
                        readonly property var modes: [qsTranslate("Emulator","Follow app orientation"),qsTranslate("Emulator","Force portrait"),qsTranslate("Emulator","Force landscape")]
                        hint: modes[(player.session.link.rotation+1)%3]
                        primary: player.session.link.rotation!==0
                        enabled: player.ready
                        onClicked: {
                            const mode=(player.session.link.rotation+1)%3
                            player.session.link.rotate(mode)
                            player.notify(modes[mode])
                        }
                    }
                    QuickTool {
                        text: "FPS"; font.pixelSize: 11; leftPadding: 3; rightPadding: 3; hint: qsTranslate("Emulator","Android frame rate and refresh rate")
                        primary: player.showFps; enabled: player.ready
                        onClicked: player.showFps=!player.showFps
                    }
                    QuickTool { icon.name: "camera-photo"; hint: qsTranslate("Emulator", "Save screenshot to Pictures"); enabled: player.ready; onClicked: player.session.capture(true) }
                    QuickTool { icon.name: player.session.paused ? "media-playback-start" : "media-playback-pause"; hint: player.session.paused ? qsTranslate("Emulator", "Resume") : qsTranslate("Emulator", "Pause"); enabled: player.session.controlled; onClicked: player.session.pause() }
                    Rectangle { height: 1; width: 40; color: theme.border }
                    QuickTool { icon.name: "audio-volume-high"; hint: qsTranslate("Emulator", "Volume up"); enabled: player.ready; onClicked: player.session.sendKey(24) }
                    QuickTool { icon.name: "audio-volume-low"; hint: qsTranslate("Emulator", "Volume down"); enabled: player.ready; onClicked: player.session.sendKey(25) }
                    QuickTool { icon.name: "go-previous"; hint: qsTranslate("Emulator", "Back (Esc)"); enabled: player.ready; onClicked: player.session.sendKey(4) }
                    QuickTool { icon.name: "go-home"; hint: qsTranslate("Emulator", "Home"); enabled: player.ready; onClicked: player.session.sendKey(3) }
                    QuickTool { icon.name: "view-grid"; hint: qsTranslate("Emulator", "Recent apps"); enabled: player.ready; onClicked: player.session.sendKey(187) }
                    Rectangle { height: 1; width: 40; color: theme.border }
                    QuickTool { icon.name: "utilities-terminal"; hint: qsTranslate("Emulator", "Show log"); primary: player.showLog; onClicked: { player.mapping = false; player.showLog = !player.showLog } }
                    QuickTool { icon.name: "view-list-details"; hint: qsTranslate("Emulator", "Manage instances"); visible: !player.manager.standalone; onClicked: player.manager.showManager() }
                }
            }
            QuickTool {
                Layout.alignment: Qt.AlignHCenter; icon.name: "system-shutdown"; hint: player.powerRequested ? qsTranslate("Emulator", "Force stop…") : qsTranslate("Emulator", "Shut down Android")
                enabled: player.session.busy && !player.session.paused
                danger: player.powerRequested
                onClicked: player.requestShutdown()
            }
        }
    }
    QtObject { id: toast; property string text }
    Timer { id: toastTimer; interval: 2800 }
}
