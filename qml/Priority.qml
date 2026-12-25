import QtQuick

Row {
    id: p
    property string level
    readonly property int idx:Desk.priorities.indexOf(level)
    spacing:4
    Icon { name:"flag"; size:15; color:Desk.prioColors[p.idx]; anchors.verticalCenter:parent.verticalCenter }
    Txt { text:Desk.prioNames[p.idx]; color:Desk.prioColors[p.idx]; px:12; anchors.verticalCenter:parent.verticalCenter }
}
