import QtQuick
import QtQuick.Controls
import QtQuick.Layouts


Dialog {
    id: editor
    required property var store
    property var profile: ({})
    property string image
    property string edition
    property string houdiniZip
    readonly property bool useHoudini: !legacy.checked && translator.currentIndex === 2
    required property var hub
    property var folders: []
    property var usbs: []
    property var devices: []
    property bool authorizing: false
    readonly property var blocked: devices.concat(camera.model || []).find(d=>d.access===false && (usbs.includes(d.id) || camera.currentValue===d.id))
    readonly property var rates: [0,30,60,75,90,120,144,165,240]
    signal saved(string id)
    title: profile.id ? qsTranslate("Emulator", "Edit instance") : qsTranslate("Emulator", "New instance")
    modal: true
    anchors.centerIn: parent
    width: Math.min(parent.width-18,714)
    padding: 20
    closePolicy: store.downloading ? Popup.NoAutoClose : Popup.CloseOnEscape
    component Device: ComboBox {
        required property string kind
        Layout.fillWidth: true
        textRole: "label"
        valueRole: "id"
        function refresh(current) {
            let id = current===undefined ? editor.profile[kind] || "" : current
            let list = [{id:"",label: kind==="gpu" ? qsTranslate("Emulator","Automatic") : qsTranslate("Emulator","Off")}].concat(editor.store.devices(kind))
            if (id && !list.some(d => d.id===id)) list.push({id:id,label:qsTranslate("Emulator","Unavailable") + " · " + id})
            model = list
            currentIndex = indexOfValue(id)
        }
        ToolTip.visible: hovered && currentIndex>0
        ToolTip.text: currentText
    }
    component Hint: Label { Layout.fillWidth: true; wrapMode: Text.Wrap; color: theme.subtleText }
    Dialog {
        id: houdiniGuide
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(530, parent.width - 24)
        title: qsTranslate("Emulator","How to get Intel Houdini")
        standardButtons: Dialog.Close
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTranslate("Emulator","Houdini is proprietary. The linked community repository contains prebuilt files from Google Play Games for PC. Check that your license permits use before downloading.")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTranslate("Emulator","1. Open the tested revision on GitHub and choose Code → Download ZIP. Keep the ZIP intact. Only version 14.0.0 com1.3 is supported.")
            }
            ActionButton {
                text: qsTranslate("Emulator","Open tested revision on GitHub")
                icon.name: "internet-services"
                onClicked: Qt.openUrlExternally("https://github.com/supremegamers/vendor_intel_proprietary_houdini/tree/2f8f088671182e17e67321e098e8411a3972a628")
            }
            Label {
                Layout.fillWidth: true; wrapMode: Text.Wrap
                text: qsTranslate("Emulator","2. Select Choose ZIP, save the instance and start Android. Keep the file in place. The player checks this SHA-256 at every boot.")
            }
            TextField {
                Layout.fillWidth: true; readOnly: true; selectByMouse: true
                font.family: "monospace"; font.pixelSize: 11
                text: "2e82cdc88ddc4d418f7fb861aeebb7c49c83a91b97f57da10510b5e1146a4ed5"
            }
            Hint { text: qsTranslate("Emulator","3. Look for libhoudini.so in the player log. To switch back, stop Android and select the image translator.") }
        }
    }
    function edit(row) {
        profile = row || {}
        tabs.currentIndex = 0
        name.text = profile.name || ""
        image = profile.iso || store.installedImage
        edition = profile.edition || (image===store.installedImage ? store.installedEdition : "")
        folders = Array.from(profile.folders || [])
        usbs = Array.from(profile.usbs || [])
        density.currentIndex=Math.max(0,density.values.indexOf(profile.density))
        refresh.currentIndex=Math.max(0,rates.indexOf(profile.refresh))
        scan()
        ram.value = Math.min(profile.memory || 4,store.maxMemory)
        cores.value = Math.min(profile.cores || 4,store.maxCores)
        dynamicSize.checked = !!profile.dynamicResolution
        resolution.currentIndex = Math.max(0, store.resolutions.indexOf(profile.resolution))
        gpu.currentIndex = profile.software ? 2 : profile.venus ? 1 : 0
        vram.currentIndex = Math.max(0, vram.model.indexOf(String(profile.vram || (profile.venus ? 2048 : 256))))
        for (let d of [adapter, microphone, camera, pointerDevice]) d.refresh()
        network.checked = profile.internet !== false
        legacy.checked = !!profile.legacy
        translator.currentIndex = profile.armTranslator === "houdini" ? 2 : profile.arm64Compat === false ? 1 : 0
        houdiniZip = profile.houdiniZip || ""
        clipboard.checked = !!profile.clipboard
        feedback.text = ""
        open()
        name.forceActiveFocus()
    }
    function chooseImage() {
        const file = store.localPath(hub.pickFile(qsTranslate("Emulator","Choose an Android image"),"Bliss OS / Android-x86 (*.iso *.ISO)"))
        if (file) { image=file; edition="" }
    }
    function addFolder() {
        const path=store.localPath(hub.pickFile(qsTranslate("Emulator","Share folder…"),""))
        if (path && !folders.some(f=>f.path===path)) folders=folders.concat([{path:path,write:false}])
    }
    function scan() {
        const list = Array.from(store.devices("usb"))
        for (const id of usbs)
            if (!list.some(d=>d.id===id)) list.push({id:id,label:id,kind:qsTranslate("Emulator","Unavailable"),icon:"dialog-warning"})
        devices=list
    }
    Connections {
        target: editor.store
        function onUsbChecked(granted) {
            editor.authorizing=false
            camera.refresh(camera.currentValue)
            editor.scan()
            feedback.text=granted ? "" : qsTranslate("Emulator","Could not authorize the device. Check Polkit and setfacl.")
        }
        function onDownloaded(path, label) { editor.image = path; editor.edition = label; feedback.text = "" }
        function onDownloadChanged() { feedback.text = editor.store.downloadText }
    }
    contentItem: ColumnLayout {
        spacing: 12
        TabBar {
            id: tabs; Layout.fillWidth: true
            TabButton { text: qsTranslate("Emulator","Android image") }
            TabButton { text: qsTranslate("Emulator","Hardware") }
            TabButton { text: qsTranslate("Emulator","Devices") }
            TabButton { text: qsTranslate("Emulator","Sharing") }
        }
        StackLayout {
            currentIndex: tabs.currentIndex
            Layout.preferredHeight: 364
            ColumnLayout {
                spacing: 7
                Label { text: qsTranslate("Emulator","What would you like to call this instance?") }
                TextField {
                    id: name; Layout.fillWidth: true; maximumLength: 60
                    placeholderText: qsTranslate("Emulator","Example: Android for games")
                }
                Label {
                    Layout.fillWidth: true; font.bold: true; elide: Text.ElideMiddle; textFormat: Text.PlainText
                    text: editor.edition || editor.image.split("/").pop() || qsTranslate("Emulator","Choose an Android image")
                }
                RowLayout {
                    Label {
                        Layout.fillWidth: true; elide: Text.ElideMiddle; textFormat: Text.PlainText
                        text: editor.image
                        ToolTip.visible: imageHover.hovered
                        ToolTip.text: text
                        HoverHandler { id: imageHover }
                    }
                    ActionButton {
                        text: qsTranslate("Emulator","Choose ISO…")
                        visible: !editor.profile.diskDir; enabled: !editor.store.downloading
                        onClicked: editor.chooseImage()
                    }
                }
                RowLayout {
                    visible: !editor.profile.diskDir
                    ComboBox {
                        id: variant; Layout.fillWidth: true; enabled: !editor.store.downloading
                        model: ["Bliss OS 16.9.7 · FOSS","Bliss OS 16.9.7 · Google Play"]
                    }
                    ActionButton {
                        text: editor.store.downloading ? qsTranslate("Emulator","Cancel download") : qsTranslate("Emulator","Download")
                        onClicked: editor.store.downloading ? editor.store.cancelDownload() : editor.store.download(variant.currentIndex ? "gapps" : "foss")
                    }
                }
                Hint { visible: !editor.profile.diskDir; text: qsTranslate("Emulator","FOSS excludes Google Play. Both downloads are archived Android 13 images. Use a trusted local ISO for other versions.") }
                CheckBox { id: legacy; text: qsTranslate("Emulator","Compatibility mode for older Android-x86 images") }
                RowLayout {
                    enabled: !legacy.checked
                    Label { text: qsTranslate("Emulator","ARM translator") }
                    ComboBox {
                        id: translator
                        Layout.fillWidth: true
                        model: [qsTranslate("Emulator","Image default + ARM64 fix (Bliss 16.9.7)"),
                                qsTranslate("Emulator","Image default"),
                                qsTranslate("Emulator","Intel Houdini (experimental)")]
                    }
                    ActionButton {
                        visible: editor.useHoudini
                        text: qsTranslate("Emulator","Guide")
                        hint: qsTranslate("Emulator","How to get Intel Houdini")
                        onClicked: houdiniGuide.open()
                    }
                    ActionButton {
                        visible: editor.useHoudini
                        text: qsTranslate("Emulator","Choose ZIP…")
                        onClicked: {
                            const file = editor.store.localPath(editor.hub.pickFile(qsTranslate("Emulator","Choose Houdini ZIP"),"Houdini (*.zip *.ZIP)"))
                            if (file) editor.houdiniZip = file
                        }
                    }
                }
                Hint {
                    visible: editor.useHoudini
                    textFormat: Text.PlainText
                    text: qsTranslate("Emulator","Bliss 16.9.7 only. Use a licensed Houdini 14.0.0 com1.3 ZIP.")
                          + (editor.houdiniZip ? " " + editor.houdiniZip.split("/").pop() : "")
                    maximumLineCount: 2
                    elide: Text.ElideMiddle
                    ToolTip.visible: zipHover.hovered && !!editor.houdiniZip
                    ToolTip.text: editor.houdiniZip
                    HoverHandler { id: zipHover }
                }
                Item { Layout.fillHeight: true }
            }
            ColumnLayout {
                spacing: 3
                GridLayout {
                    columns: 2; columnSpacing: 14; rowSpacing: 4; Layout.fillWidth: true
                    Label { text: qsTranslate("Emulator","Memory (GiB)") }
                    Label { text: qsTranslate("Emulator","Processor cores") }
                    SpinBox { id: ram; from: 2; to: Math.max(2,editor.store.maxMemory); Layout.fillWidth: true; editable: true }
                    SpinBox { id: cores; from: 1; to: editor.store.maxCores; Layout.fillWidth: true; editable: true }
                    Label { text: qsTranslate("Emulator","Screen size") }
                    Label { text: qsTranslate("Emulator","Graphics") }
                    ComboBox { id: resolution; Layout.fillWidth: true; model: editor.store.resolutions }
                    ComboBox {
                        id: gpu; Layout.fillWidth: true
                        model: [qsTranslate("Emulator","Standard (VirGL)"),"Venus (Vulkan)",qsTranslate("Emulator","Software (CPU)")]
                    }
                    Label { text: qsTranslate("Emulator","Graphics card") }
                    Label { text: qsTranslate("Emulator","Graphics memory (MiB)") }
                    Device { id: adapter; kind: "gpu"; enabled: gpu.currentIndex !== 2 }
                    ComboBox { id: vram; enabled: gpu.currentIndex !== 2; Layout.fillWidth: true; model: ["128","256","512","1024","2048","4096"] }
                }
                RowLayout {
                    Label { text: qsTranslate("Emulator","Refresh rate") }
                    ComboBox {
                        id: refresh; Layout.preferredWidth: 160
                        model: editor.rates.map(hz=>hz ? hz+" Hz" : qsTranslate("Emulator","Automatic"))
                    }
                    Label { text: qsTranslate("Emulator","Interface size (DPI)") }
                    ComboBox {
                        id: density; Layout.fillWidth: true
                        readonly property var values: [0,120,160,180,200,213,240,280,320,360,400,420,480,560,640]
                        model: values.map(d=>d ? String(d) : qsTranslate("Emulator","Automatic"))
                    }
                }
                CheckBox {
                    id: dynamicSize
                    text: qsTranslate("Emulator","Dynamic resolution · Fit Android to the player window")
                }
                CheckBox { id: network; text: qsTranslate("Emulator","Allow access to the internet and local network") }
                Hint { text: qsTranslate("Emulator","Venus requests Vulkan on compatible Android images. Check the log for the detected device. OpenGL still uses VirGL. Software uses the CPU.") }
                Item { Layout.fillHeight: true }
            }
            ColumnLayout {
                spacing: 9
                GridLayout {
                    columns: 2; columnSpacing: 16; rowSpacing: 8; Layout.fillWidth: true
                    Label { text: qsTranslate("Emulator","Microphone") }
                    Device { id: microphone; kind: "mic" }
                    Label { text: qsTranslate("Emulator","Mouse only") }
                    Device {
                        id: pointerDevice; kind: "mouse"
                        onActivated: editor.usbs=editor.usbs.filter(id=>id!==currentValue)
                    }
                    Label { text: qsTranslate("Emulator","USB camera") }
                    Device { id: camera; kind: "camera" }
                }
                Hint {
                    visible: !!pointerDevice.currentValue
                    text: qsTranslate("Emulator","The player routes just the pointer while focused. Right Ctrl + Right Shift releases it.")
                }
                RowLayout {
                    Label { text: qsTranslate("Emulator","USB devices"); font.bold: true; Layout.fillWidth: true }
                    ActionButton { text: qsTranslate("Emulator","Refresh"); icon.name: "view-refresh"; onClicked: { editor.scan();pointerDevice.refresh(pointerDevice.currentValue) } }
                }
                ListView {
                    id: usbList
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    model: editor.devices
                    ScrollBar.vertical: ScrollBar {}
                    Label { anchors.centerIn: parent; visible: !usbList.count; text: qsTranslate("Emulator","No USB devices found") }
                    delegate: CheckDelegate {
                        id: usbItem
                        enabled: pointerDevice.currentValue!==modelData.id
                        required property var modelData
                        width: usbList.width-14
                        checked: editor.usbs.includes(modelData.id)
                        icon.color: "transparent"
                        icon.name: modelData.icon
                        icon.width: 26; icon.height: 26
                        text: modelData.kind + "  ·  " + modelData.label
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        onClicked: editor.usbs=checked ? editor.usbs.concat([modelData.id]) : editor.usbs.filter(id=>id!==modelData.id)
                    }
                }
                RowLayout {
                    visible: !!editor.blocked
                    Label {
                        Layout.fillWidth: true; textFormat: Text.PlainText; elide: Text.ElideRight
                        text: (editor.blocked?.kind || "")+" · "+(editor.blocked?.label || "")
                    }
                    ActionButton {
                        enabled: !editor.authorizing
                        text: qsTranslate("Emulator","Allow until unplugged…")
                        hint: qsTranslate("Emulator","Ask Linux to grant this user access to this USB device until it is unplugged.")
                        onClicked: { editor.authorizing=true; editor.store.grantUsb(editor.blocked.id) }
                    }
                }
                Hint { text: qsTranslate("Emulator","Linux loses access to selected USB devices while Android runs. A receiver may take both keyboard and mouse. Keep another input device available.") }
            }
            ColumnLayout {
                spacing: 8
                CheckBox { id: clipboard; text: qsTranslate("Emulator","Sync clipboard text while this player has focus") }
                RowLayout {
                    Label { Layout.fillWidth: true; font.bold: true; text: qsTranslate("Emulator","Shared folders") }
                    ActionButton { text: qsTranslate("Emulator","Share folder…"); icon.name: "folder-new"; onClicked: editor.addFolder() }
                }
                ListView {
                    id: shares
                    Layout.fillHeight: true; Layout.fillWidth: true; clip: true; spacing: 5
                    ScrollBar.vertical: ScrollBar {}
                    model: editor.folders
                    delegate: RowLayout {
                        required property var modelData
                        required property int index
                        width: shares.width-14
                        Label {
                            text: modelData.path; textFormat: Text.PlainText; elide: Text.ElideMiddle; Layout.fillWidth: true
                            HoverHandler { id: pathHover }
                            ToolTip.visible: pathHover.hovered
                            ToolTip.text: text
                        }
                        ComboBox {
                            Layout.preferredWidth: 186
                            model: [qsTranslate("Emulator","Read only"),qsTranslate("Emulator","Full access")]
                            currentIndex: modelData.write ? 1 : 0
                            onActivated: choice => editor.folders=editor.folders.map((f,i)=>i===index ? {path:f.path,write:choice===1} : f)
                        }
                        ActionButton {
                            icon.name: "list-remove"; hint: qsTranslate("Emulator","Stop sharing")
                            onClicked: editor.folders=editor.folders.filter((f,i)=>i!==index)
                        }
                    }
                }
                Hint { text: qsTranslate("Emulator","In Android Files, open Linux folders after installing droid4linux Integration from the sidebar. Designed for Bliss OS 16.9.7. Other builds may not work.") }
                Hint { color: theme.negativeText; text: qsTranslate("Emulator","Full access lets Android create, change and delete files on this computer. Only share trusted folders.") }
            }
        }
        Label { id: feedback; visible: !!text; elide: Text.ElideMiddle; Layout.fillWidth: true; textFormat: Text.PlainText }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            ActionButton { text: qsTranslate("Emulator","Cancel"); enabled: !editor.store.downloading; onClicked: editor.close() }
            ActionButton {
                text: editor.profile.id ? qsTranslate("Emulator","Save") : qsTranslate("Emulator","Create instance")
                primary: true
                enabled: name.text.trim().length > 0 && !!editor.image && !editor.store.downloading && !editor.authorizing && !editor.blocked && editor.store.maxMemory >= 2 && (!editor.useHoudini || !!editor.houdiniZip)
                onClicked: {
                    const key = editor.store.save(editor.profile.id || "", {name: name.text, iso: editor.image,
                        edition: editor.edition, memory: ram.value, cores: cores.value, legacy: legacy.checked,
                        arm64Compat: translator.currentIndex === 0, armTranslator: editor.useHoudini ? "houdini" : "image",
                        houdiniZip: editor.houdiniZip,
                        resolution: resolution.currentText, dynamicResolution: dynamicSize.checked, venus: gpu.currentIndex===1, software: gpu.currentIndex===2,
                        internet: network.checked, vram: Number(vram.currentText), gpu: adapter.enabled ? adapter.currentValue : "",
                        mic: microphone.currentValue, mouse: pointerDevice.currentValue, usbs: editor.usbs, refresh: editor.rates[refresh.currentIndex], density: density.values[density.currentIndex], camera: camera.currentValue,
                        folders: editor.folders, clipboard: clipboard.checked})
                    if (key) {
                        editor.saved(key)
                        editor.close()
                    } else feedback.text = editor.store.error
                }
            }
        }
    }
}
