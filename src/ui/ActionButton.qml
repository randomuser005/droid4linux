import QtQuick
import QtQuick.Controls

Button {
    id: action
    property bool primary: false
    property bool danger: false
    property bool linkStyle: false
    property string hint: ""
    readonly property color foreground: primary ? theme.primaryText
        : danger ? theme.negativeText : linkStyle ? theme.accentText : theme.buttonText
    implicitHeight: 36
    leftPadding: text ? 11 : 7
    rightPadding: leftPadding
    spacing: 7
    font.weight: primary ? Font.DemiBold : Font.Normal
    icon.width: 17
    icon.height: 17
    icon.color: foreground
    palette.buttonText: foreground
    palette.windowText: foreground
    opacity: enabled ? 1 : 0.5
    Accessible.name: hint || text
    ToolTip.visible: hovered && !!hint
    ToolTip.delay: 450
    ToolTip.text: hint
    background: Rectangle {
        radius: 4
        border.color: action.primary
            ? (action.hovered || action.visualFocus ? theme.accent : theme.primaryBorder)
            : action.danger
                ? (action.hovered || action.visualFocus ? theme.negative
                    : action.flat ? "transparent" : theme.mix(theme.button, theme.negative, 0.45))
                : (action.hovered || action.visualFocus ? theme.selectionBorder
                    : action.flat ? "transparent" : theme.border)
        color: action.primary
            ? (action.down ? theme.primaryPressed : action.hovered ? theme.primaryHover : theme.primary)
            : action.danger
                ? (action.down ? theme.mix(theme.button, theme.negative, 0.30)
                    : action.hovered ? theme.mix(theme.button, theme.negative, 0.16)
                    : action.flat ? "transparent" : theme.button)
                : (action.down ? theme.pressed : action.hovered ? theme.hover
                    : action.flat ? "transparent" : theme.button)
        Behavior on color { ColorAnimation { duration: 120 } }
    }
}
