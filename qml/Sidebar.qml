import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Item {
    id: side
    clip:true
    property bool compact
    property int corner
    Rectangle {
        y:-side.corner; width:parent.width+side.corner; height:parent.height+side.corner
        radius:side.corner; color:Desk.surface
    }
    Rectangle { anchors.right:parent.right; height:parent.height; width:1; color:Desk.edge }
    component NavItem: AbstractButton {
        id: nav
        required property int route
        property bool active: Desk.page===route
        Layout.fillWidth:true
        implicitHeight:side.height<690?41:46
        text:Desk.titles[route]
        hoverEnabled:true
        objectName:"nav"+route
        onClicked:Desk.go(route)
        ToolTip.text:text
        ToolTip.visible:hovered && side.compact
        HoverHandler {cursorShape:Qt.PointingHandCursor}
        background:Rectangle {
            radius:10; color:nav.active?Desk.soft:nav.hovered?Desk.hover:"transparent"
            border.color:nav.visualFocus?Desk.teal:"transparent"
            Behavior on color { enabled:Desk.motion; ColorAnimation { duration:150 } }
            Rectangle {
                width:3; height:nav.active ? 20 : 0; radius:1.5
                anchors.left:parent.left; anchors.verticalCenter:parent.verticalCenter; color:Desk.teal
                Behavior on height { enabled:Desk.motion; NumberAnimation { duration:180; easing.type:Easing.OutCubic } }
            }
        }
        contentItem:RowLayout {
            spacing:13
            Icon { name:Desk.icons[nav.route]; color:nav.active?Desk.teal:Desk.muted; size:20; Layout.leftMargin:side.compact?0:15; Layout.alignment:Qt.AlignHCenter }
            Txt { visible:!side.compact; Layout.fillWidth:true; text:nav.text; strong:nav.active; color:nav.active?Desk.teal:Desk.secondary; px:15 }
            Rectangle {
                visible:!side.compact && nav.route===1 && Desk.stats.todayTasks.length>0
                color:nav.active?Desk.surface:Desk.subtle; radius:10; implicitWidth:Math.max(23,counter.implicitWidth+12); implicitHeight:21; Layout.rightMargin:13
                Txt { id:counter; anchors.centerIn:parent; text:Desk.stats.todayTasks.length; px:12; strong:true; color:nav.active?Desk.teal:Desk.secondary }
            }
        }
    }
    ColumnLayout {
        anchors.fill:parent
        anchors.leftMargin:compact?10:15; anchors.rightMargin:compact?10:15; spacing:0
        anchors.topMargin:compact?15:8
        RowLayout {
            visible:!side.compact; Layout.fillWidth:true; Layout.leftMargin:15; Layout.rightMargin:8
            Layout.topMargin:7; Layout.bottomMargin:8; Layout.preferredHeight:25
            Txt { text:qsTr("工作空间"); px:12; color:Desk.muted; Layout.fillWidth:true }
            Btn {
                text:qsTr("示例数据"); visible:Desk.db.hasDemo; tip:qsTr("在设置中管理示例数据"); kind:"link"
                px:11; implicitHeight:24; onClicked:Desk.go(6)
            }
        }
        ColumnLayout {
            spacing:side.height<690?2:5; Layout.fillWidth:true
            Repeater { model:6; NavItem { required property int index; route:index } }
        }
        Rectangle { height:1; color:Desk.edge; Layout.fillWidth:true; Layout.leftMargin:10; Layout.rightMargin:10; Layout.topMargin:side.height<690?14:24 }
        RowLayout {
            visible: !side.compact && side.height>=585
            Layout.fillWidth:true; Layout.topMargin:13; Layout.bottomMargin:3
            Txt { text:qsTr("我的项目"); color:Desk.muted; px:12; Layout.fillWidth:true; Layout.leftMargin:15 }
            Btn { kind:"ghost"; glyph:"plus"; tip:qsTr("新建项目"); iconSize:16; implicitHeight:30; Layout.rightMargin:5; onClicked:Desk.edit("project",0,{}) }
        }
        ListView {
            id:quick
            visible:!side.compact && side.height>=585
            Layout.fillHeight:true; Layout.fillWidth:true; clip:true
            model: Desk.projects
            delegate:AbstractButton {
                id: link
                required property var modelData
                text:modelData.name; hoverEnabled:true
                width:quick.width; height:side.height<690?34:40
                onClicked:Desk.go(2,modelData.id)
                HoverHandler { cursorShape:Qt.PointingHandCursor }
                background: Rectangle {
                    radius:8; color:link.hovered || (Desk.page===2 && Desk.projectFilter===link.modelData.id)?Desk.hover:"transparent"
                }
                contentItem:RowLayout {
                    spacing:13
                    Rectangle { implicitWidth:9; implicitHeight:9; radius:4; color:link.modelData.color; Layout.leftMargin:19 }
                    Txt { text:link.text; color:Desk.secondary; Layout.fillWidth:true; Layout.rightMargin:8; px:14 }
                }
            }
            ScrollBar.vertical:ScrollBar {}
        }
        Item { visible:quick.visible===false; Layout.fillHeight:true }
        NavItem { route:6 }
        Rectangle { Layout.topMargin:10; Layout.fillWidth:true; height:1; color:Desk.edge }
        AbstractButton {
            id: profile
            objectName:"profile"; Layout.fillWidth:true; implicitHeight:side.height<690?66:80
            onClicked:Desk.chooseUser()
            background:Rectangle {
                radius:12; color:profile.hovered?Desk.hover:"transparent"
                border.color:profile.visualFocus?Desk.teal:"transparent"
            }
            Accessible.name:qsTr("个人资料与切换用户") + " · " + Desk.me.name
            ToolTip.text:Accessible.name
            ToolTip.visible:hovered
            ToolTip.delay:450
            hoverEnabled:true
            HoverHandler { cursorShape:Qt.PointingHandCursor }
            contentItem:RowLayout {
                spacing:11
                Avatar {
                    size:36; person:Desk.me; Layout.leftMargin:side.compact?0:9; Layout.alignment:Qt.AlignHCenter
                    Rectangle { anchors.bottom:parent.bottom; anchors.right:parent.right; width:11; height:11; radius:6; border.width:2; border.color:Desk.surface; color:"#16b584" }
                }
                ColumnLayout {
                    visible:!side.compact; Layout.fillWidth:true; spacing:3
                    Txt { Layout.fillWidth:true; text:Desk.me.name; strong:true }
                    Txt { Layout.fillWidth:true; text:Desk.me.role || qsTr("个人空间"); color:Desk.muted; px:11 }
                }
                Icon { visible:!side.compact; name:"chevron-down"; size:15; color:profile.hovered?Desk.teal:Desk.muted; Layout.rightMargin:8 }
            }
        }
    }
}
