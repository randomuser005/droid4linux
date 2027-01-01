import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ComboBox {
    id: picker
    required property var hub
    model: ["auto","pt","en"]
    currentIndex: model.indexOf(hub.language)
    onActivated: index => hub.language = model[index]
    function label(code) {
        return code==="auto" ? qsTranslate("Emulator","System language") : code==="pt" ? "Português" : "English"
    }
    displayText: label(hub.language)
    component LanguageRow: RowLayout {
        required property string code
        spacing: 9
        Canvas {
            Layout.preferredWidth: 24
            Layout.preferredHeight: 16
            visible: parent.code!=="auto"
            property string flag: parent.code
            onFlagChanged: requestPaint()
            onPaint: {
                const c=getContext("2d")
                c.clearRect(0,0,24,16)
                if (flag==="pt") {
                    c.fillStyle="#009c3b"; c.fillRect(0,0,24,16)
                    c.fillStyle="#ffdf00"; c.beginPath()
                    c.moveTo(2,8); c.lineTo(12,1.5); c.lineTo(22,8); c.lineTo(12,14.5); c.closePath(); c.fill()
                    c.fillStyle="#002776"; c.beginPath(); c.arc(12,8,4,0,2*Math.PI); c.fill()
                    c.strokeStyle="white"; c.lineWidth=1; c.beginPath(); c.moveTo(8,7); c.quadraticCurveTo(12,6.6,15.6,9.6); c.stroke()
                } else if (flag==="en") {
                    c.fillStyle="white"; c.fillRect(0,0,24,16)
                    c.fillStyle="#b22234"
                    for (let i=0;i<13;i+=2) c.fillRect(0,i*16/13,24,16/13)
                    c.fillStyle="#3c3b6e"; c.fillRect(0,0,11,9)
                    c.fillStyle="white"
                    for (let j=1;j<9;j+=2)
                        for (let k=1;k<11;k+=2) c.fillRect(k,j,1,1)
                }
            }
        }
        Label { text: picker.label(parent.code); Layout.fillWidth: true; elide: Text.ElideRight }
    }
    contentItem: LanguageRow { code: picker.hub.language }
    delegate: ItemDelegate {
        required property string modelData
        required property int index
        width: picker.width
        highlighted: picker.highlightedIndex===index
        contentItem: LanguageRow { code: modelData }
    }
}
