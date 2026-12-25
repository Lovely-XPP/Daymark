import QtQuick

Rectangle {
    id: meter
    property real value: 0
    Behavior on value { enabled:Desk.motion; NumberAnimation { duration: 240; easing.type:Easing.OutCubic } }
    property color tone: Desk.teal
    implicitHeight: 6
    radius: height/2
    color: Desk.track
    Rectangle {
        height: parent.height; radius: height/2; color:meter.tone
        width: Math.max(0,Math.min(1,meter.value/100))*parent.width
    }
}
