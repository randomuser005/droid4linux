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
    property bool collapsed: false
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
        } else manager.store.mapKey(profileId, key, label, x, y)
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
        if (!active && session) session.releaseKeys()
        else if (active) keyboard.forceActiveFocus()
    }
    onMappingChanged: if (mapping) session.releaseKeys()
    onShowLogChanged: if (showLog) session.releaseKeys()
    onAskingChanged: if (asking) session.releaseKeys()
    onVisibleChanged: if (visible) keyboard.forceActiveFocus()
    Connections {
        target: player.session
        function onNotice(message) { player.notify(message) }
        function onStopped() {
            player.mapping = false
            if (player.ending || player.manager.visible) {
                player.finish()
            } else {
                player.showLog = true
            }
        }
        function onChanged() {
            if (!player.session.ready) player.mapping = false
            if (player.session.busy) player.showLog = false
        }
    }
    Shortcut { sequence: "F11"; onActivated: player.toggleFull() }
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
                    text: player.asking ? qsTranslate("Emulator", "Stop now? You may lose unsaved changes.") :
                          toastTimer.running ? toast.text : player.tapX < 0 ? qsTranslate("Emulator", "Click a point and press a key. Click a marker to remove it.") : qsTranslate("Emulator", "Press a letter, number or arrow key to save. Esc cancels.")
                }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Cancel"); onClicked: player.asking = false }
                ActionButton { visible: player.asking; text: qsTranslate("Emulator", "Stop"); onClicked: player.stop() }
                ActionButton { visible: !player.asking && player.mapping; text: qsTranslate("Emulator", "Done"); primary: true; onClicked: player.toggleMapping() }
            }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            FocusScope {
                id: keyboard
                Layout.fillWidth: true; Layout.fillHeight: true; focus: true
                Keys.onPressed: function(event) {
                    if (event.isAutoRepeat || player.asking || player.showLog) return
                    if (event.key === Qt.Key_Escape) {
                        if (player.mapping && player.tapX >= 0) player.tapX = -1
                        else if (player.mapping) player.toggleMapping()
                        else if (player.full) player.showNormal()
                        else player.session.sendKey(4)
                        event.accepted = true
                        return
                    }
                    if (player.mapping && player.tapX >= 0) {
                        const key = event.key
                        if ((key >= Qt.Key_0 && key <= Qt.Key_9) || (key >= Qt.Key_A && key <= Qt.Key_Z)
                                || (key >= Qt.Key_Left && key <= Qt.Key_Down) || key === Qt.Key_Space) {
                            player.assign(key, player.manager.hub.keyName(key), player.tapX, player.tapY)
                            event.accepted = true
                        }
                    } else if (!player.mapping) {
                        const modified = event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
                        const k = !modified && player.ready && player.keys.find(k => k.key === event.key)
                        if (k) {
                            player.session.tap(k.x, k.y)
                            event.accepted = true
                        } else event.accepted = player.session.physicalKey(event.nativeScanCode, true)
                    }
                }
                Keys.onReleased: function(event) {
                    if (!event.isAutoRepeat)
                        event.accepted = player.session.physicalKey(event.nativeScanCode, false)
                }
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
            Rectangle {
                Layout.preferredWidth: player.collapsed ? 24 : 54
                Layout.fillHeight: true; color: theme.panel; clip: true
                Behavior on Layout.preferredWidth { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                ColumnLayout {
                    anchors.fill: parent; anchors.topMargin: 5; anchors.bottomMargin: 6; spacing: 4
                    QuickTool {
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: parent.width - 2
                        icon.name: player.collapsed ? "go-previous" : "go-next"
                        hint: player.collapsed ? qsTranslate("Emulator", "Show shortcuts") : qsTranslate("Emulator", "Collapse shortcuts")
                        onClicked: player.collapsed = !player.collapsed
                    }
                    Flickable {
                        visible: !player.collapsed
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
                        Layout.alignment: Qt.AlignHCenter; visible: !player.collapsed; icon.name: "system-shutdown"; hint: qsTranslate("Emulator", "Shut down Android")
                        onClicked: player.asking = true
                    }
                }
            }
        }
    }
    QtObject { id: toast; property string text }
    Timer { id: toastTimer; interval: 2800 }
}
