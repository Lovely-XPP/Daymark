import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

RowLayout {
    id: picker
    property string prefix:"theme"
    property bool large:false
    signal picked(string key)
    spacing:large?16:9
    Repeater {
        model:Desk.themes
        AbstractButton {
            id: swatch
            required property var modelData
            readonly property bool chosen: Desk.theme.key===modelData.key
            Layout.fillWidth:true; Layout.preferredWidth:1
            implicitHeight:picker.large ? 104 : 78
            text:modelData.name; objectName:picker.prefix+"_"+modelData.key
            Accessible.name:text+(modelData.dark?qsTr("，深色"):qsTr("，浅色"))+(chosen?qsTr("，当前主题"):"")
            hoverEnabled:true
            HoverHandler { cursorShape:Qt.PointingHandCursor }
            onClicked:picker.picked(modelData.key)
            background: Rectangle {
                radius:12; color:swatch.modelData.surface
                border.width:swatch.chosen?2:1
                border.color:swatch.chosen || swatch.hovered || swatch.visualFocus ? Desk.teal : Desk.outline
                Behavior on border.color { enabled:Desk.motion; ColorAnimation { duration:115 } }
            }
            contentItem:Item {
                Image {
                    anchors { top:parent.top; left:parent.left; right:parent.right; margins:5 }
                    height:parent.height-(picker.large?44:38); mipmap:true
                    source:"image://scenery/"+swatch.modelData.key+"/tile"
                    sourceSize:Qt.size(480,156)
                }
                Row {
                    anchors { bottom:parent.bottom; bottomMargin:picker.large?10:8; horizontalCenter:parent.horizontalCenter }
                    spacing:6
                    Icon {
                        name:swatch.modelData.dark?"moon":"sun"; size:picker.large?16:14
                        color:swatch.modelData.teal; anchors.verticalCenter:parent.verticalCenter
                    }
                    Txt {
                        text:swatch.text; px:picker.large?14:13; strong:true; color:swatch.modelData.ink
                        anchors.verticalCenter:parent.verticalCenter
                    }
                }
                Rectangle {
                    anchors { right:parent.right; top:parent.top; margins:9 }
                    width:20; height:20; radius:10; color:swatch.modelData.primary
                    scale:swatch.chosen ? 1 : 0
                    Behavior on scale { enabled:Desk.motion; NumberAnimation { duration:130; easing.type:Easing.OutCubic } }
                    Icon { anchors.centerIn:parent; name:"check"; color:swatch.modelData.dark ? swatch.modelData.canvas : "#fff"; size:15 }
                }
            }
        }
    }
}
