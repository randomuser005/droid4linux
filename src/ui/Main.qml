import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    required property var vm
    required property url iso
    required property bool useVenus
    property bool exiting: false

    visible: true
    title: "droid4linux"
    width: Math.min(1280, Screen.desktopAvailableWidth * 0.93)
    height: Math.min(860, Screen.desktopAvailableHeight * 0.92)
    minimumWidth: 890
    minimumHeight: 610
    color: "#101418"
    palette.window: "#1b2128"
    palette.windowText: "#e9eef1"
    palette.text: "#e9eef1"
    palette.base: "#11161c"
    palette.button: "#303941"
    palette.buttonText: "#edf2f6"
    palette.highlight: "#75e3bf"
    palette.highlightedText: "#082920"
    font.pixelSize: 14

    onClosing: function(close) {
        if (vm.busy) {
            close.accepted = false
            exiting = true
            vm.stop()
        }
    }

    Connections {
        target: root.vm
        function onStopped() {
            if (root.exiting)
                Qt.quit()
        }
    }

    FileDialog {
        id: picker
        title: "Selecionar ISO do Bliss OS"
        nameFilters: ["Imagem do Bliss OS (*.iso *.ISO)"]
        onAccepted: root.iso = selectedFile
    }

    component Caption: Label {
        color: "#a4b2c1"
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.letterSpacing: 1
    }

    component ActionButton: Button {
        id: action
        property bool primary: false
        implicitHeight: 36
        leftPadding: 14
        rightPadding: 14
        opacity: enabled ? 1 : 0.45
        background: Rectangle {
            radius: 7
            color: action.primary ? (action.hovered ? "#99f4d6" : "#75e3bf")
                                  : (action.hovered ? "#394551" : "#29323b")
            border.color: action.visualFocus ? "#ffffff" : "transparent"
        }
        palette.buttonText: primary ? "#10251e" : "#e9eef1"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16
        RowLayout {
            spacing: 10
            Label { text: "droid4linux"; font.pixelSize: 24; font.bold: true }
            Caption { text: "  /  BLISS OS LIVE" }
            Item { Layout.fillWidth: true }
            Rectangle {
                implicitWidth: 8
                implicitHeight: 8
                radius: 4
                color: root.vm.controlled ? "#75e3bf" : "#93a1af"
            }
            Label { text: root.vm.state; rightPadding: 10 }
            ActionButton { text: "Reiniciar"; enabled: root.vm.controlled; onClicked: root.vm.reset() }
            ActionButton { text: "Desligar"; enabled: root.vm.controlled; onClicked: root.vm.powerdown() }
            ActionButton { text: "Encerrar"; enabled: root.vm.busy; onClicked: root.vm.stop() }
        }
        RowLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            spacing: 16
            Rectangle {
                Layout.preferredWidth: 272
                Layout.fillHeight: true
                color: "#1b2128"
                radius: 12
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12
                    Caption { text: "IMAGEM DO SISTEMA" }
                    ActionButton {
                        text: root.iso.toString() ? root.iso.toString().split("/").pop() : "Selecionar ISO…"
                        Layout.fillWidth: true
                        Layout.maximumWidth: 240
                        enabled: !root.vm.busy
                        onClicked: picker.open()
                        ToolTip.visible: hovered && root.iso.toString().length > 0
                        ToolTip.text: root.iso.toString()
                    }
                    Caption { text: "GRÁFICOS" }
                    ComboBox {
                        id: backend
                        Layout.fillWidth: true
                        model: ["VirGL", "Venus (experimental)"]
                        currentIndex: root.useVenus ? 1 : 0
                        enabled: !root.vm.busy && root.vm.venus
                        onActivated: root.useVenus = currentIndex === 1
                    }
                    GridLayout {
                        columns: 2
                        columnSpacing: 12
                        enabled: !root.vm.busy
                        Caption { text: "RAM (GiB)" }
                        Caption { text: "vCPU" }
                        SpinBox { id: ram; from: 2; to: 16; value: 4; Layout.preferredWidth: 114 }
                        SpinBox { id: cpu; from: 2; to: 16; value: 4; Layout.preferredWidth: 114 }
                    }
                    ActionButton {
                        primary: true
                        text: "Iniciar sessão Live"
                        Layout.fillWidth: true
                        enabled: root.vm.available && !root.vm.busy && root.iso.toString().length > 0
                                 && (!root.useVenus || root.vm.venus)
                        onClicked: root.vm.start(root.iso, root.useVenus, ram.value * 1024, cpu.value)
                    }
                    Rectangle { color: "#35414b"; implicitHeight: 1; Layout.fillWidth: true }
                    Caption { text: "DIAGNÓSTICO DO HOST" }
                    Label {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        text: root.vm.report
                        color: "#c5d2dc"
                        lineHeight: 1.28
                        font.pixelSize: 13
                        wrapMode: Text.Wrap
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 16
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: "#080b0e"
                    border.color: "#293038"
                    Column {
                        visible: !root.vm.display
                        anchors.centerIn: parent
                        spacing: 12
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: root.vm.busy ? "Sessão Live" : "Bliss OS"
                            font.pixelSize: 30
                            font.weight: Font.DemiBold
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            horizontalAlignment: Text.AlignHCenter
                            lineHeight: 1.4
                            color: "#9cabb9"
                            text: root.vm.busy ? "Confira a janela do QEMU e o registro abaixo."
                                : "Selecione uma ISO para testar o Android.\nOs dados são descartados ao encerrar a sessão."
                        }
                    }
                    WindowContainer {
                        id: screenArea
                        // SDL may recenter its X11 window when the guest changes modes.
                        function alignGuest() {
                            if (!window)
                                return
                            const pos = mapToItem(null, 0, 0)
                            window.x = Math.round(pos.x)
                            window.y = Math.round(pos.y)
                            window.width = Math.round(width)
                            window.height = Math.round(height)
                        }
                        Connections {
                            target: screenArea.window
                            function onXChanged() { Qt.callLater(screenArea.alignGuest) }
                            function onYChanged() { Qt.callLater(screenArea.alignGuest) }
                            function onWidthChanged() { Qt.callLater(screenArea.alignGuest) }
                            function onHeightChanged() { Qt.callLater(screenArea.alignGuest) }
                        }
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 4, (parent.height - 4) * 16 / 9)
                        height: width * 9 / 16
                        window: root.vm.display
                    }
                }
                Caption { text: "REGISTRO DA SESSÃO" }
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(92, root.height * 0.16)
                    clip: true
                    TextArea {
                        readOnly: true
                        font.family: "monospace"
                        font.pixelSize: 12
                        color: "#bdccda"
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        text: root.vm.log
                        placeholderText: "Os eventos do QEMU e do ADB aparecerão aqui."
                        onTextChanged: cursorPosition = length
                    }
                }
            }
        }
    }
}
