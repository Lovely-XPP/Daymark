import QtQuick
import QtQuick.Controls

ComboBox {
    id: c
    implicitHeight: 40
    implicitWidth: 164
    hoverEnabled: true
    padding: 0
    leftPadding: 13
    rightPadding: 30
    font.pixelSize: 13
    contentItem: Txt { text: c.displayText; px: 13 }
    indicator: Icon { x: c.width-width-11; y: (c.height-height)/2; name:"chevron-down"; size:14; rotation: c.popup.visible?180:0; Behavior on rotation { enabled:Desk.motion; NumberAnimation { duration:140 } } }
    background: Rectangle {
        color: Desk.surface; radius: 8; border.color:c.visualFocus || c.popup.visible?Desk.teal:c.hovered?Desk.muted:Desk.outline
    }
    delegate: ItemDelegate {
        id: d
        required property int index
        width: ListView.view.width; height: 36
        highlighted: c.highlightedIndex===index
        contentItem: Txt { px:13; text:c.textAt(d.index); color:c.currentIndex===d.index?Desk.teal:Desk.ink }
        background: Rectangle { radius:6; color: d.highlighted?Desk.soft:"transparent" }
    }
    popup: Popup {
        width: c.width; y: c.height+4
        implicitHeight: Math.min(245, view.contentHeight+12)
        margins: 8; padding:6
        background: Rectangle { color:Desk.surface; border.color:Desk.outline; radius:9 }
        contentItem: ListView {
            id: view; clip:true; model:c.popup.visible?c.delegateModel:null
            currentIndex:c.highlightedIndex; highlightMoveDuration:0
            ScrollBar.vertical: ScrollBar {}
        }
    }
}
