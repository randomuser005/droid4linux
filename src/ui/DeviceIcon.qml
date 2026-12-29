import QtQuick

Rectangle {
    id: tile
    property bool selected: false
    color: selected ? theme.selection : theme.mix(theme.window, theme.windowText, theme.darkMode ? 0.12 : 0.09)
    border.color: selected ? theme.selectionBorder : "transparent"
    border.width: selected ? 1 : 0
    radius: 6
    implicitWidth: 44
    implicitHeight: implicitWidth
    Item {
        anchors.centerIn: parent
        width: 44
        height: 44
        scale: tile.width / 44
        Repeater {
            model: [-1, 1]
            Rectangle {
                required property int modelData
                width: 1.6; height: 10; radius: 1
                x: 21 + modelData * 11; y: 7
                rotation: 30 * modelData
                color: "#2ccf83"
            }
        }
        Rectangle {
            x: 3; y: 13; width: 38; height: 19
            color: "#2ed884"
            topLeftRadius: 19; topRightRadius: 19
            Rectangle { x: 9; y: 10; width: 3; height: 3; radius: 2; color: "white" }
            Rectangle { x: 26; y: 10; width: 3; height: 3; radius: 2; color: "white" }
        }
    }
}
