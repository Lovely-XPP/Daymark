import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control
    property bool value:false
    implicitWidth:43; implicitHeight:29
    hoverEnabled:true
    Accessible.role:Accessible.CheckBox
    Accessible.name:text
    Accessible.checked:value
    HoverHandler {cursorShape:Qt.PointingHandCursor}
    background:Rectangle {
        width:42; height:24; radius:12; anchors.centerIn:parent
        color:control.value?Desk.primary:Desk.outline
        border.color:control.visualFocus || control.hovered?Desk.teal:"transparent"
        Behavior on color { enabled:Desk.motion; ColorAnimation {duration:135} }
        Rectangle {
            x:control.value?21:3; y:3
            width:18; height:18; radius:9; color:control.value?Desk.primaryText:"white"
            Behavior on x { enabled:Desk.motion; XAnimator {duration:155; easing.type:Easing.OutCubic} }
        }
    }
}
