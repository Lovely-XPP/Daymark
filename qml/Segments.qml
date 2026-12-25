import QtQuick
import QtQuick.Controls

Rectangle {
    id: s
    property var testIds: []
    property var labels: []
    property int selected: 0
    property int itemWidth: 74
    signal picked(int position)
    implicitHeight: 36; implicitWidth: itemWidth * labels.length + 6
    radius: 9; color: Desk.track
    Rectangle {
        x:3+s.selected*s.itemWidth; y:3
        width:s.itemWidth; height:s.height-6
        radius:7; color:Desk.surface
        Behavior on x { enabled:Desk.motion; XAnimator { duration:175; easing.type:Easing.OutCubic } }
    }
    Row {
        anchors.centerIn:parent
        Repeater {
            model:s.labels
            AbstractButton {
                required property string modelData
                required property int index
                objectName: s.testIds[index] || ''
                height:s.height-6; width:s.itemWidth
                hoverEnabled:true; text:modelData
                onClicked:s.picked(index)
                background:Rectangle {
                    radius:7; color:"transparent"
                    border.width:parent.visualFocus?1:0; border.color:Desk.teal
                }
                contentItem:Txt {
                    horizontalAlignment:Text.AlignHCenter; text:parent.text; px:13
                    strong:index===s.selected; color:strong || parent.hovered ? Desk.teal : Desk.secondary
                }
                HoverHandler {cursorShape:Qt.PointingHandCursor}
            }
        }
    }
}
