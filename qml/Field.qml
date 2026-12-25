import QtQuick
import QtQuick.Controls

TextField {
    id: field
    implicitHeight: 40
    leftPadding: 12; rightPadding:12
    font.pixelSize: 14
    color:Desk.ink
    placeholderTextColor:Desk.muted
    selectByMouse: true
    selectionColor: Desk.soft
    selectedTextColor: Desk.ink
    background: Rectangle {
        color: Desk.surface; radius:8
        border.color:field.activeFocus ? Desk.teal : Desk.outline
    }
}
