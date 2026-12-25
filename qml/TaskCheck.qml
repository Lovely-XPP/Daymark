import QtQuick
import QtQuick.Controls

AbstractButton {
    id: b
    required property var task
    readonly property bool done:task.status==="done"
    objectName:"check"+task.id
    implicitWidth:28; implicitHeight:32
    hoverEnabled:true
    Accessible.name:done?qsTr("重新打开任务"):qsTr("完成任务")
    onClicked:Desk.toggle(task)
    HoverHandler { cursorShape:Qt.PointingHandCursor }
    background:Item {
        Rectangle {
            scale:b.down ? 0.88:b.hovered?1.08:1
            Behavior on scale { enabled:Desk.motion; ScaleAnimator { duration:130; easing.type:Easing.OutQuad } }
            width:19; height:19; radius:6; anchors.centerIn:parent
            color:b.done?Desk.primary:Desk.surface
            border.color:b.done || b.hovered || b.visualFocus?Desk.teal:Desk.tint(Desk.muted,.6)
            border.width:1.35
            Icon { name:"check"; anchors.centerIn:parent; visible:b.done||b.hovered; color:b.done?Desk.primaryText:Desk.teal; size:14 }
        }
    }
}
