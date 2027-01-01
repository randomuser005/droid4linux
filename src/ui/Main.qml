import QtQuick
import QtQuick.Controls
import QtQuick.Layouts


ApplicationWindow {
    id: root
    required property var store
    required property var hub
    required property var temporary
    required property bool quickStart
    property string selection: store.defaultId
    readonly property var rows: store.machines
    readonly property var machine: rows.find(m => m.id === selection) || ({})
    readonly property var vm: machine.id ? hub.session(machine.id) : null
    readonly property bool busy: vm ? vm.busy : false
    readonly property bool preparing: !!machine.id && store.installing === machine.id
    readonly property bool editable: !!machine.id && !busy && !preparing
    property var players: ({})
    property var liveProfiles: ({})
    property int page: 0
    property double now: Date.now()
    property int running: hub.running
    property bool quitting: false
    property bool standalone: !!temporary.id

    visible: !standalone && (!quickStart || !store.defaultId)
    title: "droid4linux " + Qt.application.version
    width: Math.min(1220, Screen.desktopAvailableWidth * 0.94)
    height: Math.min(800, Screen.desktopAvailableHeight * 0.93)
    minimumWidth: 910
    minimumHeight: 630
    font.pixelSize: 14
    color: theme.window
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
    readonly property color rule: theme.border
    readonly property color subtle: theme.subtleText
    readonly property color blue: theme.accentText
    function showManager() {
        showNormal()
        raise()
        requestActivate()
    }
    property string temporaryLog: ""
    function showFailure(id,log) {
        search.clear()
        if (rows.some(row=>row.id===id)) {
            pick(id)
            page=2
        } else {
            temporaryLog=log
        }
        showManager()
    }
    function pick(id) {
        temporaryLog=""
        selection = id
        page = 0
    }
    function play(row) {
        if (!row || !row.id || store.installing === row.id)
            return
        const id = row.id
        let w = players[id]
        if (!w) {
            w = player.createObject(null, {manager: root, profileId: id, session: hub.session(id)})
            players[id] = w
        }
        w.show()
        w.raise()
        w.requestActivate()
        if (!w.session.busy)
            w.session.start(Object.assign({},row,{hostHz:Math.round(w.screen.refreshRate)||60}))
    }
    function shutdownSelected() {
        if (!vm || !vm.controlled) return
        const wasVisible=players[selection]?.visible
        play(machine)
        if (vm.paused) {
            shutdownPending.target=vm
            if (wasVisible) vm.pause()
        } else vm.powerdown()
    }
    Connections {
        id: shutdownPending
        target: null
        function onChanged() {
            const vm=target
            if (!vm || !vm.controlled) { target=null;return }
            if (!vm.paused) { target=null;vm.powerdown() }
        }
    }
    function removeCurrent() {
        const id = root.selection
        if (!root.editable)
            return
        if (!root.store.remove(id))
            return
        if (players[id]) {
            players[id].destroy()
            delete players[id]
        }
        root.hub.forget(id)
        root.pick(root.store.defaultId)
    }
    function startLiveFile(url) {
        const path = store.localPath(url)
        if (!path)
            return
        const id = "live-" + Date.now()
        liveProfiles[id] = {id: id, name: path.split("/").pop() || "Android", iso: path,
            memory: Math.min(4,store.maxMemory), cores: Math.min(4,store.maxCores), resolution: "1280x720", venus: false,
            internet: true, liveOnly: true}
        play(liveProfiles[id])
    }
    function endLive(id) {
        const w = players[id]
        if (w) {
            delete players[id]
            w.destroy()
        }
        if (liveProfiles[id])
            delete liveProfiles[id]
        root.hub.forget(id)
    }
    function initial(direct) {
        if (direct && store.defaultId) {
            pick(store.defaultId)
            play(machine)
        } else showManager()
    }
    function cpuLabel() {
        return machine.cores===1 ? qsTranslate("Emulator","1 core") : (machine.cores || 0) + qsTranslate("Emulator", " cores")
    }
    function elapsed(ms) {
        const sec = Math.max(0, Math.floor(ms / 1000))
        return Math.floor(sec / 60) + " min " + (sec % 60) + " s"
    }
    function quitNow() {
        quitting = true
        hub.stopAll()
        if (!hub.running) hub.exitApp()
    }
    onClosing: function(event) {
        event.accepted = false
        if (store.installing) {
            info(qsTranslate("Emulator", "Installation is in progress. Wait for it to finish before closing."))
        } else if (hub.running) {
            closePrompt.open()
        } else hub.exitApp()
    }
    onRunningChanged: if (quitting && !running) hub.exitApp()
    Component.onCompleted: {
        if (standalone) play(temporary)
        else if (quickStart) initial(true)
        if (store.error) info(store.error)
    }
    function info(text) {
        message.text = text
        alert.open()
    }
    Connections {
        target: root.hub
        function onActivate(direct) { root.initial(direct) }
    }
    Connections {
        target: root.store
        function onExpanded(id) {
            root.pick(id)
            root.info(qsTranslate("Emulator","Disk expanded to %1 GiB.").arg(root.machine.size))
        }
        function onInstalled(id) {
            root.pick(id)
            root.info(qsTranslate("Emulator", "Android is installed. Your apps and files will stay on this instance's disk."))
        }
        function onErrorChanged() { if (root.store.error && !editor.visible) root.info(root.store.error) }
    }
    Timer {
        interval: 1000; running: root.visible; repeat: true
        onTriggered: root.now = Date.now()
    }
    Timer {
        interval: 3500
        running: root.visible && root.visibility !== Window.Minimized && root.page === 0 && !!root.vm && root.vm.ready
        repeat: true
        onTriggered: root.vm.capture(false)
    }

    Component { id: player; Player {} }
    MachineEditor {
        id: editor
        hub: root.hub
        store: root.store
        onSaved: function(id) { search.clear(); root.pick(id) }
    }
    PopupBox {
        id: preferences
        title: qsTranslate("Emulator","Application settings")
        standardButtons: Dialog.Ok
        contentItem: GridLayout {
            columns: 2; rowSpacing: 14; columnSpacing: 16
            Label { text: qsTranslate("Emulator","Language") }
            LanguagePicker { hub: root.hub; Layout.fillWidth: true }
            Label { text: qsTranslate("Emulator","Appearance") }
            ComboBox {
                Layout.fillWidth: true
                model: [qsTranslate("Emulator","System theme"),qsTranslate("Emulator","Light"),qsTranslate("Emulator","Dark")]
                currentIndex: ["auto","light","dark"].indexOf(theme.mode)
                onActivated: index => theme.mode=["auto","light","dark"][index]
            }
        }
    }
    PopupBox {
        id: about
        standardButtons: Dialog.Ok
        title: qsTranslate("Emulator","About droid4linux")
        contentItem: ColumnLayout {
            spacing: 12
            Image { source: "qrc:/icons/icon.png"; sourceSize.width: 92; Layout.alignment: Qt.AlignHCenter }
            Heading { text: "droid4linux " + Qt.application.version; Layout.alignment: Qt.AlignHCenter }
            Note { text: qsTranslate("Emulator","Run Android on Linux with QEMU and KVM.") }
            Note { text: "Qt " + qtVersion + "  ·  Linux x86-64" }
            RowLayout {
                ActionButton { text: "GitHub"; onClicked: Qt.openUrlExternally("https://github.com/randomuser005/droid4linux") }
                ActionButton { text: qsTranslate("Emulator","Report a problem"); onClicked: Qt.openUrlExternally("https://github.com/randomuser005/droid4linux/issues") }
            }
        }
    }
    component Rule: Rectangle { implicitHeight: 1; color: root.rule; Layout.fillWidth: true }
    component Heading: Label { font.pixelSize: 16; font.weight: Font.DemiBold }
    component Note: Label { color: root.subtle; wrapMode: Text.Wrap; Layout.fillWidth: true }
    component Box: Rectangle { color: theme.surface; border.color: root.rule; radius: 6 }
    component PopupBox: Dialog {
        width: 460; anchors.centerIn: parent; modal: true; padding: 20
        standardButtons: Dialog.Ok | Dialog.Cancel
        footer: DialogButtonBox {
            alignment: Qt.AlignRight
            spacing: 8
            padding: 0
            topPadding: 14
            rightPadding: 20
            bottomPadding: 20
            background: null
            delegate: Button { implicitWidth: 104 }
        }
    }
    PopupBox {
        id: alert
        title: "droid4linux " + Qt.application.version
        standardButtons: Dialog.Ok
        contentItem: Label { id: message; textFormat: Text.PlainText; wrapMode: Text.Wrap }
    }
    PopupBox {
        id: closePrompt
        title: qsTranslate("Emulator", "Instances are running")
        contentItem: ColumnLayout {
            Note { text: qsTranslate("Emulator", "Stopping now may discard unsaved changes. You can close just the manager.") }
            ActionButton { text: qsTranslate("Emulator", "Keep Android running"); onClicked: { closePrompt.close(); root.hide() } }
        }
        onOpened: standardButton(Dialog.Ok).text = qsTranslate("Emulator", "Stop all")
        onAccepted: root.quitNow()
    }
    PopupBox {
        id: removePrompt
        title: qsTranslate("Emulator", "Delete instance?")
        contentItem: Note {
            text: root.machine.diskDir
                ? qsTranslate("Emulator", "The settings, key mappings, snapshots and virtual disk of ") + root.machine.name + qsTranslate("Emulator", " (including Android apps and files) will be permanently deleted. The ISO will be kept.")
                : qsTranslate("Emulator", "The settings and key mappings of ") + root.machine.name + qsTranslate("Emulator", " will be deleted. The ISO will be kept.")
        }
        onOpened: standardButton(Dialog.Ok).text = qsTranslate("Emulator", "Delete")
        onAccepted: root.removeCurrent()
    }
    PopupBox {
        id: expansion
        title: qsTranslate("Emulator","Expand virtual disk")
        property string machineId
        contentItem: ColumnLayout {
            spacing: 12
            Note { text: qsTranslate("Emulator","Current size of %1 is %2 GiB. Choose a larger size.").arg(root.machine.name || "").arg(root.machine.size || 0) }
            SpinBox { id: expandedSize; Layout.fillWidth: true; editable: true; from: (root.machine.size||0)+1; to: 512 }
            Note { text: qsTranslate("Emulator","The disk and Android filesystem will grow together. Back up important files. Expansion needs temporary space and is unavailable for disks with saved snapshots.") }
        }
        onOpened: {
            machineId=root.selection
            expandedSize.value=Math.min(512,Math.max(expandedSize.from,root.machine.size*2))
            standardButton(Dialog.Ok).text=qsTranslate("Emulator","Expand")
        }
        onAccepted: if(root.editable && root.selection===machineId) root.store.expandDisk(machineId,expandedSize.value)
    }
    PopupBox {
        id: installation
        title: qsTranslate("Emulator", "Install Android")
        contentItem: ColumnLayout {
            spacing: 15
            Note { text: qsTranslate("Emulator", "Create a dedicated disk for ") + root.machine.name + qsTranslate("Emulator", ". Your apps and files will still be available after restarting.") }
            Label { text: qsTranslate("Emulator", "Maximum disk size") }
            ComboBox {
                id: size
                Layout.fillWidth: true
                model: ["8 GiB", "16 GiB", "32 GiB", "40 GiB", "64 GiB", "128 GiB"]
                currentIndex: 2
            }
            Note { text: qsTranslate("Emulator", "The disk grows as needed. Allow about 8 GiB of free space to install Bliss OS 16.9.7. Your computer's physical disk will not be formatted.") }
        }
        onOpened: standardButton(Dialog.Ok).text = qsTranslate("Emulator", "Install")
        onAccepted: if (root.editable) root.store.install(root.selection, parseInt(size.currentText))
    }
    PopupBox {
        id: restorePrompt
        property int index
        title: qsTranslate("Emulator", "Restore snapshot?")
        contentItem: Note { text: qsTranslate("Emulator", "This replaces the settings. If the snapshot includes a disk, all changes made in Android since the snapshot will be lost.") }
        onAccepted: if (root.editable) root.store.restore(root.selection, index)
    }
    Menu {
        id: instanceMenu
        width: 254
        MenuItem { text: root.busy ? qsTranslate("Emulator","Show screen") : root.machine.diskDir ? qsTranslate("Emulator","Start") : qsTranslate("Emulator","Start Live"); enabled: !root.preparing; onTriggered: root.play(root.machine) }
        MenuItem { text: qsTranslate("Emulator","Edit instance…"); enabled: root.editable; onTriggered: editor.edit(root.machine) }
        MenuItem { text: qsTranslate("Emulator","Set as default"); enabled: root.selection!==root.store.defaultId; onTriggered: root.store.setDefault(root.selection) }
        MenuItem {
            text: root.machine.diskDir ? qsTranslate("Emulator","Expand virtual disk…") : qsTranslate("Emulator","Install Android…")
            enabled: root.editable && !root.store.installing && (!root.machine.diskDir || root.machine.size<512)
            onTriggered: root.machine.diskDir ? expansion.open() : installation.open()
        }
        MenuItem { text: qsTranslate("Emulator","Shut down from Android"); enabled: root.busy && root.vm.controlled; onTriggered: root.shutdownSelected() }
        MenuSeparator {}
        MenuItem { text: qsTranslate("Emulator","Delete instance…"); enabled: root.editable; onTriggered: removePrompt.open() }
    }
    function chooseLive() {
        startLiveFile(hub.pickFile(qsTranslate("Emulator","Run ISO in Live mode"),"Bliss OS (*.iso *.ISO)"))
    }
    Menu {
        id: settings
        width: 278
        MenuItem { text: qsTranslate("Emulator","Application settings"); onTriggered: preferences.open() }
        MenuSeparator {}
        MenuItem { text: qsTranslate("Emulator", "Run ISO in Live mode…"); onTriggered: root.chooseLive() }
        MenuSeparator {}
        MenuItem { text: qsTranslate("Emulator", "New instance…"); onTriggered: editor.edit({}) }
        MenuItem { text: qsTranslate("Emulator", "Edit instance…"); enabled: root.editable; onTriggered: editor.edit(root.machine) }
        MenuItem { text: qsTranslate("Emulator", "Delete instance…"); enabled: root.editable; onTriggered: removePrompt.open() }
        MenuSeparator {}
        MenuItem {
            text: qsTranslate("Emulator", "System check")
            enabled: !!root.vm
            onTriggered: root.info(root.vm.report)
        }
    }
    Menu {
        id: power
        MenuItem { text: qsTranslate("Emulator", "Shut down from Android"); enabled: !!root.vm && root.vm.controlled; onTriggered: root.shutdownSelected() }
        MenuItem { text: qsTranslate("Emulator", "Restart"); enabled: !!root.vm && root.vm.controlled; onTriggered: root.vm.reset() }
        MenuItem { text: qsTranslate("Emulator", "Force stop…"); onTriggered: forcePrompt.open() }
    }
    PopupBox {
        id: forcePrompt
        title: qsTranslate("Emulator", "Force stop?")
        contentItem: Note { text: qsTranslate("Emulator", "Use this only if Android is frozen. Unsaved files may be lost.") }
        onAccepted: if (root.vm) root.vm.stop()
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 36; color: theme.panel
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 6; spacing: 2
                ActionButton { flat: true; text: qsTranslate("Emulator", "Settings"); onClicked: settings.popup(this, 0, height) }
                ActionButton {
                    flat: true; text: qsTranslate("Emulator", "Help")
                    onClicked: root.info(qsTranslate("Emulator", "Create an instance or select one on the left. Start Live lets you try Android temporarily. Choose Install Android to keep apps and files. Run ISO in Live mode opens an image without creating an instance. The star marks the default instance for the system shortcut.\n\nIn the player, press Ctrl+K to map keys or F11 for full screen."))
                }
                ActionButton { flat: true; text: qsTranslate("Emulator","About"); onClicked: about.open() }
                Item { Layout.fillWidth: true }

            }
        }
        Rule {}
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 60; color: theme.panel
            RowLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 10
                ActionButton { text: qsTranslate("Emulator", "New instance"); icon.name: "list-add"; primary: true; onClicked: editor.edit({}) }
                Rectangle { implicitWidth: 1; implicitHeight: 28; color: root.rule }
                ActionButton {
                    icon.name: root.busy && !root.vm.paused ? "media-playback-pause" : "media-playback-start"
                    text: root.busy ? (root.vm.paused ? qsTranslate("Emulator", "Resume") : qsTranslate("Emulator", "Pause")) : (root.machine.id && !root.machine.diskDir ? qsTranslate("Emulator", "Start Live") : qsTranslate("Emulator", "Start"))
                    hint: root.busy ? "" : root.machine.id && !root.machine.diskDir ? qsTranslate("Emulator", "Start Live without installing") : qsTranslate("Emulator", "Start Android")
                    enabled: root.editable || (root.busy && root.vm.controlled)
                    onClicked: root.busy && root.players[root.selection]?.visible ? root.vm.pause() : root.play(root.machine)
                }
                ActionButton { text: qsTranslate("Emulator", "Shut down  ⌄"); icon.name: "system-shutdown"; enabled: root.busy; onClicked: power.popup(this,0,height) }
                ActionButton { text: qsTranslate("Emulator", "Show screen"); icon.name: "video-display"; enabled: root.busy; onClicked: root.play(root.machine) }
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: root.selection === root.store.defaultId && !!root.selection ? qsTranslate("Emulator", "Default") : qsTranslate("Emulator", "Set as default")
                    icon.name: "favorite"; enabled: !!root.selection && root.selection !== root.store.defaultId
                    onClicked: root.store.setDefault(root.selection)
                }
                ActionButton { text: root.width > 1000 ? qsTranslate("Emulator", "Settings") : ""; hint: qsTranslate("Emulator", "Edit instance"); icon.name: "configure"; enabled: root.editable; onClicked: editor.edit(root.machine) }
                ActionButton { text: qsTranslate("Emulator", "Delete"); hint: qsTranslate("Emulator", "Delete selected instance"); icon.name: "edit-delete"; danger: true; enabled: root.editable; onClicked: removePrompt.open() }
            }
        }
        Rule {}
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
            Rectangle {
                Layout.preferredWidth: Math.max(225, Math.min(304, root.width * 0.245))
                Layout.fillHeight: true; color: theme.sidebar
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 15; spacing: 12
                    RowLayout {
                        Heading { text: qsTranslate("Emulator", "Instances"); Layout.fillWidth: true }
                        Label {
                            text: root.rows.length; padding: 4; leftPadding: 9; rightPadding: 9; color: root.subtle
                            background: Rectangle { color: theme.badge; radius: 5 }
                        }
                    }
                    TextField {
                        id: search
                        Layout.fillWidth: true; implicitHeight: 38
                        leftPadding: 35; placeholderText: qsTranslate("Emulator", "Search instances")
                        color: theme.text
                        background: Rectangle { radius: 4; border.color: search.activeFocus ? theme.accent : root.rule; color: theme.base }
                        ActionButton { anchors.verticalCenter: parent.verticalCenter; icon.name: "edit-find"; flat: true; onClicked: search.forceActiveFocus() }
                    }
                    ListView {
                        id: list
                        Layout.fillHeight: true; Layout.fillWidth: true; spacing: 5; clip: true
                        model: root.rows.filter(m => m.name.toLowerCase().includes(search.text.toLowerCase()))
                        delegate: ItemDelegate {
                            id: row
                            required property var modelData
                            readonly property bool selected: root.selection === modelData.id
                            readonly property var session: root.hub.session(modelData.id)
                            width: ListView.view.width; height: 68
                            onClicked: root.pick(modelData.id)
                            onDoubleClicked: root.play(modelData)
                            TapHandler {
                                acceptedButtons: Qt.RightButton
                                onTapped: function(point) {
                                    root.pick(row.modelData.id)
                                    instanceMenu.popup(row,point.position.x,point.position.y)
                                }
                            }
                            background: Rectangle {
                                radius: 5; border.color: row.selected ? theme.selectionBorder : "transparent"
                                color: row.selected ? theme.selection : row.hovered ? theme.rowHover : "transparent"
                                Behavior on color { ColorAnimation { duration: 120 } }
                            }
                            contentItem: RowLayout {
                                spacing: 10
                                DeviceIcon { selected: row.selected; implicitWidth: 38 }
                                ColumnLayout {
                                    spacing: 3; Layout.fillWidth: true
                                    Label { text: row.modelData.name; elide: Text.ElideRight; Layout.fillWidth: true; font.pixelSize: 15; font.bold: row.selected }
                                    Label {
                                        font.pixelSize: 13; color: row.session.busy ? theme.positiveText : root.subtle
                                        text: "●  " + (row.session.busy ? (row.session.paused ? qsTranslate("Emulator", "Paused") : row.session.ready ? qsTranslate("Emulator", "Running") : qsTranslate("Emulator", "Starting")) : root.store.installing === row.modelData.id ? root.store.progress : qsTranslate("Emulator", "Powered off"))
                                    }
                                }
                                Label { text: "★"; font.pixelSize: 19; color: root.blue; visible: root.store.defaultId === row.modelData.id }
                            }
                        }
                        Note { visible: !list.count; width: list.width; text: search.text ? qsTranslate("Emulator", "No results") : qsTranslate("Emulator", "No instances yet") }
                    }
                }
            }
            Rectangle { implicitWidth: 1; Layout.fillHeight: true; color: root.rule }
            ColumnLayout {
                visible: !!root.temporaryLog
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 18
                RowLayout {
                    Heading { text: qsTranslate("Emulator","Log") + " · " + qsTranslate("Emulator","Live mode (temporary)"); Layout.fillWidth: true }
                    ActionButton { text: qsTranslate("Emulator","Close"); onClicked: root.temporaryLog="" }
                }
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    TextArea { readOnly: true; text: root.temporaryLog; selectByMouse: true; wrapMode: TextEdit.Wrap; font.family: "monospace"; onTextChanged: cursorPosition=length }
                }
            }
            Item {
                visible: !root.temporaryLog
                Layout.fillWidth: true; Layout.fillHeight: true
                ColumnLayout {
                    visible: !root.machine.id; anchors.centerIn: parent; spacing: 15
                    Image { source: "qrc:/icons/box.png"; sourceSize.width: 180; Layout.alignment: Qt.AlignHCenter }
                    Heading { text: qsTranslate("Emulator", "Ready to get started?"); Layout.alignment: Qt.AlignHCenter; font.pixelSize: 24 }
                    Label { text: qsTranslate("Emulator", "Create your first instance to run Android on Linux."); color: root.subtle }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter; spacing: 10
                        ActionButton { primary: true; text: qsTranslate("Emulator", "New instance"); icon.name: "list-add"; onClicked: editor.edit({}) }
                        ActionButton { text: qsTranslate("Emulator", "Run ISO in Live mode"); icon.name: "media-playback-start"; hint: qsTranslate("Emulator", "Try a Bliss OS ISO without installing"); onClicked: root.chooseLive() }
                    }
                }
                ColumnLayout {
                    visible: !!root.machine.id
                    anchors.fill: parent; anchors.margins: 22; spacing: 14
                    RowLayout {
                        Layout.fillWidth: true; spacing: 13
                        DeviceIcon { selected: true; implicitWidth: 52 }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 3
                            Label { text: root.machine.name || ""; font.pixelSize: 26; font.weight: Font.DemiBold; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: root.machine.edition || ""; color: root.subtle; Layout.fillWidth: true; elide: Text.ElideMiddle }
                        }
                        Label {
                            padding: 8; font.weight: Font.DemiBold
                            text: "●  " + (root.preparing ? root.store.progress : !root.busy ? qsTranslate("Emulator", "Powered off") : root.vm.paused ? qsTranslate("Emulator", "Paused") : root.vm.state)
                            color: root.busy ? theme.positiveText : root.subtle
                            background: Rectangle { color: root.busy ? theme.positiveBg : theme.badge; radius: 5 }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 0
                        Row {
                            Repeater {
                                model: [qsTranslate("Emulator", "Overview"), "Hardware", qsTranslate("Emulator", "Log"), qsTranslate("Emulator", "Snapshots")]
                                delegate: ActionButton {
                                    required property int index
                                    required property string modelData
                                    text: modelData; implicitHeight: 42; leftPadding: 16; rightPadding: 16
                                    primary: root.page === index
                                    background: Rectangle {
                                        color: parent.primary ? theme.selection : parent.hovered ? theme.hover : "transparent"
                                        Rectangle { anchors.bottom: parent.bottom; height: 2; width: parent.width; color: theme.accent; visible: parent.parent.primary }
                                    }
                                    onClicked: root.page = index
                                }
                            }
                        }
                        Rule {}
                    }
                    StackLayout {
                        currentIndex: root.page; Layout.fillWidth: true; Layout.fillHeight: true
                        RowLayout {
                            spacing: 16
                            Box {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                ColumnLayout {
                                    anchors.fill: parent; anchors.margins: 1; spacing: 0
                                    RowLayout {
                                        Layout.fillWidth: true; Layout.leftMargin: 14; Layout.rightMargin: 9; Layout.preferredHeight: 48
                                        Heading { text: qsTranslate("Emulator", "Preview"); Layout.fillWidth: true }
                                        ActionButton { icon.name: "view-fullscreen"; hint: qsTranslate("Emulator", "Show screen"); enabled: root.busy; implicitHeight: 30; onClicked: root.play(root.machine) }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true; Layout.fillHeight: true
                                        color: root.busy && root.vm.preview ? theme.video : theme.preview
                                        Image {
                                            anchors.fill: parent; fillMode: Image.PreserveAspectFit
                                            source: root.vm ? root.vm.preview : ""; cache: false
                                        }
                                        MouseArea {
                                            anchors.fill: parent; enabled: root.busy
                                            cursorShape: Qt.PointingHandCursor; onClicked: root.play(root.machine)
                                        }
                                        ColumnLayout {
                                            visible: !root.vm || !root.vm.preview
                                            anchors.centerIn: parent; width: parent.width - 22; spacing: 8
                                            Image {
                                                source: "qrc:/icons/box.png"; sourceSize.width: 160
                                                Layout.preferredWidth: Math.min(148, parent.parent.height * 0.42)
                                                Layout.preferredHeight: Layout.preferredWidth
                                                Layout.alignment: Qt.AlignHCenter; fillMode: Image.PreserveAspectFit
                                            }
                                            Note {
                                                horizontalAlignment: Text.AlignHCenter
                                                text: root.preparing ? root.store.progress : root.busy ? qsTranslate("Emulator", "Waiting for the Android screen…") :
                                                      root.machine.diskDir ? qsTranslate("Emulator", "Your apps are saved in this instance.") : qsTranslate("Emulator", "Live mode is temporary. Install Android to keep your apps and files.")
                                            }
                                            ProgressBar { visible: root.preparing || root.busy; indeterminate: visible; Layout.alignment: Qt.AlignHCenter }
                                            ActionButton {
                                                visible: root.editable; primary: true; Layout.alignment: Qt.AlignHCenter
                                                text: root.machine.diskDir ? qsTranslate("Emulator", "Start Android") : qsTranslate("Emulator", "Start in Live mode")
                                                hint: root.machine.diskDir ? "" : qsTranslate("Emulator", "Try without installing. Apps and files are lost when you exit.")
                                                icon.name: "media-playback-start"
                                                onClicked: root.play(root.machine)
                                            }
                                            ActionButton {
                                                visible: root.editable && !root.machine.diskDir
                                                Layout.alignment: Qt.AlignHCenter
                                                text: qsTranslate("Emulator", "Install Android…")
                                                icon.name: "drive-harddisk"
                                                onClicked: installation.open()
                                            }
                                        }
                                    }
                                    Label { text: qsTranslate("Emulator", "Display 1   ·   ") + (root.machine.dynamicResolution ? qsTranslate("Emulator","Dynamic resolution") : (root.machine.resolution || "").replace("x", " × ")); padding: 12; color: root.subtle }
                                }
                            }
                            Box {
                                Layout.preferredWidth: Math.min(278, root.width * 0.235); Layout.fillHeight: true
                                ColumnLayout {
                                    anchors.fill: parent; anchors.margins: 14; spacing: 4
                                    Heading { text: "Hardware"; Layout.bottomMargin: 10 }
                                    Repeater {
                                        model: [[qsTranslate("Emulator", "Processor"), root.cpuLabel(), "cpu"],
                                                [qsTranslate("Emulator", "Memory"), (root.machine.memory || 0) + " GiB", "memory"],
                                                [qsTranslate("Emulator", "Storage"), root.machine.size ? root.machine.size + qsTranslate("Emulator", " GiB · virtual disk") : qsTranslate("Emulator", "Temporary (Live)"), "drive-harddisk"],
                                                [qsTranslate("Emulator", "Network"), root.machine.internet ? qsTranslate("Emulator", "Internet enabled") : qsTranslate("Emulator", "Offline"), "network-wired"]]
                                        delegate: ColumnLayout {
                                            required property var modelData
                                            Layout.fillWidth: true; Layout.fillHeight: true
                                            Rule {}
                                            RowLayout {
                                                spacing: 6
                                                ActionButton { flat: true; icon.name: parent.parent.modelData[2]; enabled: false }
                                                ColumnLayout {
                                                    spacing: 1
                                                    Label { text: parent.parent.parent.modelData[0]; color: root.subtle; font.pixelSize: 13 }
                                                    Label { text: parent.parent.parent.modelData[1]; font.weight: Font.DemiBold; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }
                                                }
                                            }
                                        }
                                    }
                                    Rule {}
                                    ActionButton { flat: true; linkStyle: true; text: qsTranslate("Emulator", "Edit hardware…"); icon.name: "configure"; enabled: root.editable; onClicked: editor.edit(root.machine) }
                                }
                            }
                        }
                        Box {
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 20; spacing: 12
                                Heading { text: qsTranslate("Emulator", "Android resources") }
                                Label { text: root.cpuLabel() + "   ·   " + (root.machine.memory || "") + qsTranslate("Emulator", " GiB of memory   ·   ") + (root.machine.dynamicResolution ? qsTranslate("Emulator","Dynamic resolution") : (root.machine.resolution || "")) }
                                Label { text: (root.machine.software ? qsTranslate("Emulator","Software (CPU)") : root.machine.venus ? "Venus (Vulkan) + VirGL (OpenGL)" : "VirGL") + (root.machine.internet ? qsTranslate("Emulator", "   ·   Internet enabled") : qsTranslate("Emulator", "   ·   Restricted network")) }
                                Note { text: root.machine.diskDir ? qsTranslate("Emulator", "Virtual disk of ") + root.machine.size + qsTranslate("Emulator", " GiB. Apps and files are saved.") : qsTranslate("Emulator", "This instance uses a temporary image. Start Live to try it or install Android on a virtual disk to keep your apps.") }
                                RowLayout {
                                    ActionButton {
                                        text: root.machine.diskDir ? qsTranslate("Emulator", "Start Android") : qsTranslate("Emulator", "Start in Live mode")
                                        icon.name: "media-playback-start"; primary: true; enabled: root.editable
                                        onClicked: root.play(root.machine)
                                    }
                                    ActionButton {
                                        text: root.machine.diskDir ? qsTranslate("Emulator","Expand virtual disk…") : qsTranslate("Emulator","Install Android…")
                                        icon.name: "drive-harddisk"
                                        enabled: root.editable && !root.store.installing && (!root.machine.diskDir || root.machine.size<512)
                                        onClicked: root.machine.diskDir ? expansion.open() : installation.open()
                                    }
                                    ActionButton { text: qsTranslate("Emulator", "Edit hardware…"); icon.name: "configure"; enabled: root.editable; onClicked: editor.edit(root.machine) }
                                }
                                Note { visible: root.busy; text: qsTranslate("Emulator", "Shut down the instance before changing its hardware.") }
                                Item { Layout.fillHeight: true }
                            }
                        }
                        ScrollView {
                            clip: true
                            TextArea {
                                font.family: "monospace"; font.pixelSize: 13; selectByMouse: true; readOnly: true; wrapMode: TextEdit.Wrap
                                color: theme.text
                                selectionColor: theme.highlight; selectedTextColor: theme.highlightedText
                                background: Rectangle { color: theme.base; border.color: theme.border; radius: 4 }
                                text: root.vm ? root.vm.log : ""; placeholderText: qsTranslate("Emulator", "The log will appear when you start Android.")
                                onTextChanged: cursorPosition = length
                            }
                        }
                        ColumnLayout {
                            spacing: 12
                            Note {
                                text: root.busy ? qsTranslate("Emulator", "Shut down the instance to save or restore a snapshot.") :
                                      root.machine.diskDir ? qsTranslate("Emulator", "Save the disk, hardware settings and key mappings so you can restore them later.") : qsTranslate("Emulator", "Without an installed disk, only settings and key mappings are saved.")
                            }
                            RowLayout {
                                TextField { id: pointName; Layout.fillWidth: true; placeholderText: qsTranslate("Emulator", "Snapshot name"); maximumLength: 64 }
                                ActionButton {
                                    text: qsTranslate("Emulator", "Save snapshot"); primary: true; enabled: root.editable && !!pointName.text.trim()
                                    onClicked: if (root.store.snapshot(root.selection, pointName.text)) pointName.clear()
                                }
                            }
                            ListView {
                                Layout.fillHeight: true; Layout.fillWidth: true; clip: true
                                model: root.machine.snapshots || []
                                delegate: RowLayout {
                                    required property var modelData
                                    required property int index
                                    width: ListView.view.width; height: 54
                                    Label { Layout.fillWidth: true; text: modelData.label; elide: Text.ElideRight }
                                    Label { text: modelData.settings.diskDir ? qsTranslate("Emulator", "Disk and settings") : qsTranslate("Emulator", "Settings only"); color: root.subtle }
                                    ActionButton { text: qsTranslate("Emulator", "Restore…"); enabled: root.editable; onClicked: { restorePrompt.index = index; restorePrompt.open() } }
                                }
                            }
                        }
                    }
                    Box {
                        Layout.fillWidth: true; implicitHeight: 44; border.color: theme.borderSoft
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14
                            Note {
                                text: root.busy ? qsTranslate("Emulator", "Started at ") + Qt.formatTime(new Date(root.vm.started), "hh:mm") :
                                      root.preparing ? root.store.progress : root.machine.diskDir ? qsTranslate("Emulator", "Android installed") : qsTranslate("Emulator", "Live mode (temporary)")
                            }
                            Label { text: root.busy ? qsTranslate("Emulator", "Time running: ") + root.elapsed(root.now - root.vm.started) : ""; color: root.subtle }
                        }
                    }
                }
            }
        }
        Rule {}
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 36; color: theme.panel
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 14
                Label { text: "●"; color: root.running ? theme.positiveText : root.subtle }
                Label { text: root.rows.length + (root.rows.length === 1 ? qsTranslate("Emulator", " instance") : qsTranslate("Emulator", " instances")) + "  ·  " + root.running + qsTranslate("Emulator", " running"); color: root.subtle }
                Item { Layout.fillWidth: true }
            }
        }
    }
}
