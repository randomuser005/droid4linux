import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Dialog {
    id: editor
    required property var store
    property var profile: ({})
    property string image
    property bool linked
    signal saved(string id)
    title: profile.id ? qsTranslate("Emulator", "Edit instance") : qsTranslate("Emulator", "New instance")
    modal: true
    anchors.centerIn: parent
    width: 514
    padding: 22
    function edit(row) {
        profile = row || {}
        name.text = profile.name || ""
        image = profile.iso || store.installedImage
        linked = profile.id ? !!profile.installed : !!image
        ram.value = profile.memory || 4
        cores.value = profile.cores || 4
        resolution.currentIndex = Math.max(0, resolution.model.indexOf(profile.resolution))
        gpu.currentIndex = profile.venus ? 1 : 0
        split.checked = !!profile.separate
        network.checked = profile.internet !== false
        feedback.text = ""
        open()
        name.forceActiveFocus()
    }

    Files.FileDialog {
        id: picker
        title: qsTranslate("Emulator", "Choose an Android image")
        nameFilters: ["Bliss OS (*.iso *.ISO)"]
        onAccepted: {
            editor.image = editor.store.localPath(selectedFile)
            editor.linked = false
        }
    }
    contentItem: ColumnLayout {
        spacing: 13
        Label { text: qsTranslate("Emulator", "What would you like to call this instance?") }
        TextField {
            id: name
            Layout.fillWidth: true
            maximumLength: 60
            placeholderText: qsTranslate("Emulator", "Example: Android for games")
        }
        RowLayout {
            visible: !editor.profile.diskDir
            Label {
                text: editor.linked ? qsTranslate("Emulator", "Use the installer's Android image") : editor.image.split("/").pop() || qsTranslate("Emulator", "Choose an Android image")
                Layout.fillWidth: true
                elide: Text.ElideMiddle
            }
            ActionButton {
                text: qsTranslate("Emulator", "Use installed image")
                visible: !!editor.store.installedImage && !editor.linked
                onClicked: { editor.image = editor.store.installedImage; editor.linked = true }
            }
            ActionButton { text: qsTranslate("Emulator", "Choose ISO…"); onClicked: picker.open() }
        }
        Label { text: qsTranslate("Emulator", "Computer resources"); font.bold: true; Layout.topMargin: 6 }
        GridLayout {
            columns: 2
            columnSpacing: 16
            rowSpacing: 8
            Layout.fillWidth: true
            Label { text: qsTranslate("Emulator", "Memory (GiB)") }
            Label { text: qsTranslate("Emulator", "Processor cores") }
            SpinBox { id: ram; from: 2; to: 16; Layout.fillWidth: true; editable: true }
            SpinBox { id: cores; from: 2; to: 16; Layout.fillWidth: true; editable: true }
            Label { text: qsTranslate("Emulator", "Screen size") }
            Label { text: qsTranslate("Emulator", "Graphics") }
            ComboBox { id: resolution; Layout.fillWidth: true; model: ["1280x720", "1600x900", "1920x1080"] }
            ComboBox { id: gpu; Layout.fillWidth: true; model: [qsTranslate("Emulator", "Standard (VirGL)"), "Experimental (Venus)"] }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap
            color: theme.subtleText
            text: qsTranslate("Emulator", "Start with 4 GiB and 4 cores. Leave resources available for Linux.")
        }
        CheckBox { id: split; text: qsTranslate("Emulator", "Open the Android screen in a separate window") }
        CheckBox { id: network; text: qsTranslate("Emulator", "Allow access to the internet and local network") }
        Label {
            Layout.fillWidth: true; wrapMode: Text.Wrap; color: theme.subtleText
            text: network.checked ? qsTranslate("Emulator", "Only use trusted images. Bliss OS 16.9.7 no longer receives updates.")
                                  : editor.profile.diskDir ? qsTranslate("Emulator", "Your apps and files stay on this instance's disk.")
                                  : qsTranslate("Emulator", "You can try this instance in Live mode. Choose Install Android later to keep your apps and files.")
        }
        Label { id: feedback; visible: !!text; color: theme.negativeText; wrapMode: Text.Wrap; Layout.fillWidth: true }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            ActionButton { text: qsTranslate("Emulator", "Cancel"); onClicked: editor.close() }
            ActionButton {
                text: editor.profile.id ? qsTranslate("Emulator", "Save") : qsTranslate("Emulator", "Create instance")
                primary: true
                enabled: name.text.trim().length > 0 && !!editor.image
                onClicked: {
                    const key = editor.store.save(editor.profile.id || "", {name: name.text, iso: editor.image,
                        installed: editor.linked, memory: ram.value, cores: cores.value,
                        resolution: resolution.currentText, venus: gpu.currentIndex === 1,
                        separate: split.checked, internet: network.checked})
                    if (key) {
                        editor.saved(key)
                        editor.close()
                    } else feedback.text = editor.store.error
                }
            }
        }
    }
}
