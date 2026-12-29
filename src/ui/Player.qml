import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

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
    Settings {
        id: preferences
        category: "Player"
        property bool floating: false
    }
    readonly property bool floating: preferences.floating
    Component.onCompleted: controls.bind(player)
    Binding {
        target: player.controls
        property: "enabled"
        value: player.visible && !player.asking && !player.showLog &&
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
    function toggleCapture() {
        if (controls.captured) controls.release()
        else if (controls.grab()) notify(qsTranslate("Emulator", "Mouse captured. Press Right Ctrl + Right Shift to release."))
        else notify(qsTranslate("Emulator", "Could not capture the mouse. Focus the player and try again."))
    }
    property bool showLog: false
    property bool ending: false
    property bool asking: false
    property double tapX: -1
    property double tapY: -1
    property var localKeys: []
    readonly property var keys: local ? localKeys : (machine.keys || [])
    readonly property bool ready: session.ready && !session.paused
    readonly property bool full: visibility === Window.FullScreen
    readonly property double aspect: {
        const size = (machine.resolution || "1280x720").split("x")
        return Number(size[0]) / Number(size[1])
    }
    title: (machine.liveOnly ? qsTranslate("Emulator", "Live session · ") : "") + (machine.name || "Android") + " — droid4linux"
    transientParent: null
    width: Math.min(Screen.desktopAvailableWidth * 0.94, 1220)
    height: Math.min(Screen.desktopAvailableHeight * 0.93, width / aspect + 24)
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
        if (!ready || !session.preview) return
        controls.release()
        mapping = !mapping
        tapX = -1
        if (mapping) {
            session.capture(false)
            keyboard.forceActiveFocus()
        }
    }
    function assign(key, label, x, y) {
        if (local) {
            const updated = localKeys.filter(k => k.key !== key)
            if (label) updated.push({key: key, label: label, x: x, y: y})
            localKeys = updated
        } else if (!manager.store.mapKey(profileId, key, label, x, y)) {
            notify(manager.store.error)
            return
        }
        tapX = -1
        keyboard.forceActiveFocus()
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
    onVisibleChanged: if (visible) keyboard.forceActiveFocus()
    Connections {
        target: player.session
        function onNotice(message) { player.notify(message) }
        function onStopped() {
            player.mapping = false
            const requested = player.powerRequested
            player.powerRequested = false
            player.asking = false
            if (requested || player.ending || player.manager.visible) {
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
        function onPressed(key, modifiers, scan) {
            if (key === Qt.Key_Escape) {
                if (player.controls.captured) player.controls.release()
                else if (player.mapping && player.tapX >= 0) player.tapX = -1
                else if (player.mapping) player.toggleMapping()
                else if (player.full) player.showNormal()
                else player.session.sendKey(4)
                return
            }
            if (player.mapping) {
                if (player.tapX >= 0 && ((key >= Qt.Key_0 && key <= Qt.Key_9)
                        || (key >= Qt.Key_A && key <= Qt.Key_Z)
                        || (key >= Qt.Key_Left && key <= Qt.Key_Down) || key === Qt.Key_Space))
                    player.assign(key, player.manager.hub.keyName(key), player.tapX, player.tapY)
                return
            }
            const modified = modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
            const binding = !modified && player.keys.find(item => Number(item.key) === key)
            if (binding && player.session.display)
                player.controls.mapped(scan, binding.x, binding.y)
            else if (binding)
                player.session.tap(binding.x, binding.y)
            else if (player.session.display)
                player.controls.key(scan, true)
        }
    }
    Shortcut {
        sequence: "Escape"
        enabled: player.asking
        onActivated: { player.asking = false; player.powerRequested = false }
    }
    Shortcut { sequence: "F11"; onActivated: player.toggleFull() }
    Shortcut {
        sequence: "Ctrl+Shift+M"
        enabled: !!player.session.display && !player.mapping && !player.showLog && !player.asking
        onActivated: player.toggleCapture()
    }
    Shortcut { sequence: "Ctrl+K"; onActivated: player.toggleMapping() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: player.session.capture(true) }
    component QuickTool: ActionButton {
        implicitWidth: 40; implicitHeight: 38; flat: true
        icon.width: 21; icon.height: 21
        id: tool
        focusPolicy: Qt.NoFocus
        ToolTip.visible: false
        // A native popup stays above the embedded SDL child window.
        ToolTip {
            popupType: Popup.Window
            visible: tool.hovered && tool.enabled && player.active
            delay: 250
            text: tool.hint
            x: -implicitWidth - 8
            y: (tool.height - implicitHeight) / 2
        }
        onClicked: keyboard.forceActiveFocus()
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            visible: player.asking || player.mapping || toastTimer.running
            Layout.fillWidth: true; implicitHeight: 48; color: theme.selection
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 13; anchors.rightMargin: 10
                Label {
                    Layout.fillWidth: true; wrapMode: Text.Wrap
                    text: player.asking ? qsTranslate("Emulator", "Force stop Android? You may lose unsaved changes.") :
                          toastTimer.running ? toast.text : player.tapX < 0 ? qsTranslate("Emulator", "Click a point and press a key. Click a marker to remove it.") : qsTranslate("Emulator", "Press a letter, number or arrow key to save. Esc cancels.")
                }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Cancel"); onClicked: { player.asking = false; player.powerRequested = false } }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Force stop"); danger: true; onClicked: player.stop() }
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
                        source: "qrc:/icons/box.png"; sourceSize.width: 142
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite; running: player.visible && !player.session.display
                            NumberAnimation { from: 0.65; to: 1; duration: 750 }
                            NumberAnimation { to: 0.65; duration: 750 }
                        }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter; color: "#f2f4f6"
                        text: player.session.ready ? qsTranslate("Emulator", "Android is open in a separate window") : player.session.state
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
                            player.controls.point(mouse.x / width, mouse.y / height, mouse.button, true)
                        }
                        onReleased: function(mouse) {
                            player.controls.point(mouse.x / width, mouse.y / height, mouse.button, false)
                        }
                        onPositionChanged: function(mouse) {
                            player.controls.point(mouse.x / width, mouse.y / height, 0, false)
                        }
                        onWheel: function(wheel) { player.controls.wheel(wheel.angleDelta.y) }
                        onCanceled: if (!player.controls.captured) player.controls.release()
                    }
                    Image {
                        anchors.fill: parent; visible: player.mapping
                        source: player.mapping ? player.session.preview : ""
                        cache: false
                        MouseArea {
                            anchors.fill: parent
                            onClicked: function(mouse) {
                                player.tapX = mouse.x / width
                                player.tapY = mouse.y / height
                                keyboard.forceActiveFocus()
                            }
                        }
                        Repeater {
                            model: player.keys
                            delegate: Button {
                                required property var modelData
                                x: Math.max(0, Math.min(parent.width - width, modelData.x * parent.width - width / 2))
                                y: Math.max(0, Math.min(parent.height - height, modelData.y * parent.height - height / 2))
                                text: modelData.label; implicitWidth: Math.max(38, contentItem.implicitWidth + 14); implicitHeight: 38
                                palette.buttonText: theme.onAccent
                                background: Rectangle {
                                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.78)
                                    radius: 19; border.color: "white"; border.width: 2
                                }
                                onClicked: player.assign(modelData.key, "", 0, 0)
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
            Item {
                id: dock
                visible: !player.floating
                Layout.preferredWidth: 54
                Layout.fillHeight: true
            }
        }
    }
    // A separate non-activating surface can cover the native SDL viewport.
    Window {
        id: floatingBar
        transientParent: player
        flags: Qt.ToolTip | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
        visible: player.floating && player.active && player.revealed && !player.controls.captured
        width: 54
        height: Math.min(650, player.height - 12)
        x: player.x + player.width - width
        y: player.y + Math.round((player.height - height) / 2)
        color: theme.panel
    }
    Timer {
        interval: 70
        running: player.floating && player.active && !player.controls.captured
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
        parent: player.floating ? floatingBar.contentItem : dock
        anchors.fill: parent
        color: theme.panel
        border.color: theme.border
        radius: player.floating ? 6 : 0
        ColumnLayout {
            anchors.fill: parent; anchors.topMargin: 5; anchors.bottomMargin: 6; spacing: 4
            QuickTool {
                Layout.alignment: Qt.AlignHCenter
                icon.name: player.floating ? "window-pin" : "go-next"
                hint: player.floating ? qsTranslate("Emulator", "Pin sidebar")
                                      : qsTranslate("Emulator", "Float sidebar and hide until the pointer reaches the right edge")
                onClicked: {
                    preferences.floating = !preferences.floating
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
                        icon.name: "input-mouse"
                        hint: qsTranslate("Emulator", "Capture mouse (Ctrl+Shift+M). Release with Right Ctrl + Right Shift.")
                        primary: player.controls.captured
                        enabled: !!player.session.display && !player.mapping && player.controls.enabled
                        onClicked: player.toggleCapture()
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
