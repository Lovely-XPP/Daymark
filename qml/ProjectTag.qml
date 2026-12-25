import QtQuick

Rectangle {
    id: tag
    property var project
    property int limit: 148
    implicitWidth:Math.min(limit,label.implicitWidth+20); implicitHeight:25; radius:6
    color:Desk.tint(project.color,.1)
    Txt {
        id:label; anchors.centerIn:parent; text:tag.project.name
        width:Math.min(implicitWidth,parent.width-16)
        px:12; color:Desk.readable(tag.project.color)
    }
}
