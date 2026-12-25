import QtQuick

Rectangle {
    id: a
    property var person
    property int size: 32
    implicitWidth: size; implicitHeight: size; radius: size/2
    color: person ? person.color : Desk.subtle
    Txt {
        anchors.centerIn: parent
        visible: !!a.person && !!a.person.id
        text: a.person ? a.person.name.substring(0,1).toUpperCase() : ""
        color: Qt.darker(a.color,2.7)
        px: Math.round(a.size*.43)
        strong: true
    }
    Icon { anchors.centerIn: parent; visible: !a.person || !a.person.id; name:"user"; size:Math.round(a.size*.55) }
}
