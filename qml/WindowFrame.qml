pragma ComponentBehavior: Bound

import QtQuick

Item {
    id:frame
    required property var shell
    visible:shell.corner>0
    readonly property int grip:6
    readonly property int diagonal:13
    readonly property color accent:Qt.tint(Desk.edge,Desk.tint(Desk.teal,shell.active ? .72 : .49))
    Rectangle {
        objectName:"windowBorder"
        anchors.fill:parent
        radius:frame.shell.corner
        color:"transparent"
        border.width:1.5; border.pixelAligned:false
        border.color:frame.accent
        Behavior on border.color { enabled:Desk.motion; ColorAnimation { duration:140 } }
    }
    // Delegate resizing to the platform to keep native constraints and screen coordinates.
    Repeater {
        model:[Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge,
               Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.TopEdge,
               Qt.LeftEdge | Qt.BottomEdge, Qt.RightEdge | Qt.BottomEdge]
        MouseArea {
            required property int modelData
            objectName:"resize"+modelData
            readonly property bool west:(modelData & Qt.LeftEdge)!==0
            readonly property bool east:(modelData & Qt.RightEdge)!==0
            readonly property bool north:(modelData & Qt.TopEdge)!==0
            readonly property bool south:(modelData & Qt.BottomEdge)!==0
            readonly property bool corner:(west || east) && (north || south)
            width:corner ? frame.diagonal : west || east ? frame.grip : frame.width-2*frame.diagonal
            height:corner ? frame.diagonal : north || south ? frame.grip : frame.height-2*frame.diagonal
            x:west ? 0 : east ? frame.width-width : frame.diagonal
            y:north ? 0 : south ? frame.height-height : frame.diagonal
            cursorShape:corner ? (west===north ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor)
                               : (west || east ? Qt.SizeHorCursor : Qt.SizeVerCursor)
            acceptedButtons:Qt.LeftButton
            onPressed:mouse=>{ mouse.accepted=frame.shell.startSystemResize(modelData) }
        }
    }
}
