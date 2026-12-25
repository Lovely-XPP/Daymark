import QtQuick

Item {
    id: empty
    property string message: qsTr("暂无任务")
    property string glyph: "inbox"
    property string action: ""
    signal create()
    Column {
        anchors.centerIn:parent; spacing:empty.action?13:9
        Rectangle {
            width:empty.action?58:43; height:width; radius:width/2
            color:Desk.soft; anchors.horizontalCenter:parent.horizontalCenter
            Icon { name:empty.glyph; size:empty.action?28:23; color:Desk.teal; anchors.centerIn:parent }
        }
        Txt { text:empty.message; color:Desk.muted; anchors.horizontalCenter:parent.horizontalCenter }
        Btn {
            anchors.horizontalCenter:parent.horizontalCenter
            visible:!!empty.action; glyph:"plus"; text:empty.action
            implicitHeight:34; px:13; onClicked:empty.create()
        }
    }
}
