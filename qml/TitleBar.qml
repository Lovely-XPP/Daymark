pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id:bar
    objectName:"titleBar"
    required property var shell
    required property int brandWidth
    readonly property bool choosingTheme:themePopup.visible
    readonly property bool tight:width-brandWidth<810
    readonly property bool maximized:shell.visibility===Window.Maximized
    readonly property int buttonSpan:width<1070?37:42
    readonly property int inset: maximized ? 0 : 13
    readonly property rect captionLeft: Qt.rect(inset,maximized?0:6,
        (shell.settingUp ? actions.x : brandWidth)-inset, height-(maximized?0:6))
    readonly property rect captionCenter: shell.settingUp ? Qt.rect(0,0,0,0) :
        Qt.rect(controls.x+collapse.x+collapse.width, maximized?0:6,
                searchButton.x-collapse.x-collapse.width, height-(maximized?0:6))
    readonly property bool menuOpen: themePopup.visible || reminderPopup.visible || systemPopup.visible
    function openMenu(x,y) {
        systemPopup.x=Math.max(4,Math.min(x,bar.width-systemPopup.width-4))
        systemPopup.y=y
        systemPopup.open()
    }
    function toggleMaximized() {
        if (maximized) shell.showNormal()
        else shell.showMaximized()
    }
    Item {
        anchors.fill:parent; clip:true
        Rectangle {
            width:parent.width; height:parent.height+radius
            radius:bar.shell.corner
            gradient:Gradient {
                orientation:Gradient.Horizontal
                GradientStop { position:0; color:Desk.soft }
                GradientStop { position:.38; color:Desk.surface }
                GradientStop { position:1; color:Qt.tint(Desk.surface,Desk.tint(Desk.primary,Desk.dark ? .09:.055)) }
            }
        }
        Rectangle { anchors.bottom:parent.bottom; width:parent.width; height:1; color:Desk.outline; opacity:.57 }
    }
    // The drag surface sits behind interactive controls so a button never moves the window.
    Item {
        anchors.fill:parent
        DragHandler {
            id:drag
            target:null
            dragThreshold:2
            acceptedButtons:Qt.LeftButton
            onActiveChanged:if (active) bar.shell.startSystemMove()
        }
        TapHandler {
            acceptedButtons:Qt.LeftButton
            onDoubleTapped:bar.toggleMaximized()
        }
        TapHandler {
            acceptedButtons:Qt.RightButton
            onTapped:point=>bar.openMenu(point.position.x,point.position.y)
        }
        Popup {
            id:systemPopup
            width:168; height:152; padding:7; margins:6; focus:true
            background:Card { border.color:Desk.outline }
            contentItem:Column {
                spacing:2
                Btn { width:parent.width; height:32; kind:"ghost"; text:qsTr("还原"); glyph:"restore"; enabled:bar.maximized
                    onClicked:{ systemPopup.close(); bar.shell.showNormal() } }
                Btn { width:parent.width; height:32; kind:"ghost"; text:qsTr("最小化"); glyph:"minimize"
                    onClicked:{ systemPopup.close(); bar.shell.showMinimized() } }
                Btn { width:parent.width; height:32; kind:"ghost"; objectName:"windowMenuMaximize"; text:qsTr("最大化"); glyph:"maximize"; enabled:!bar.maximized
                    onClicked:{ systemPopup.close(); bar.shell.showMaximized() } }
                Btn { width:parent.width; height:32; kind:"ghost"; text:qsTr("关闭"); glyph:"close"; tone:Desk.danger
                    onClicked:{ systemPopup.close(); bar.shell.close() } }
            }
        }
    }
    Row {
        id:brand
        anchors.verticalCenter:parent.verticalCenter
        x:bar.brandWidth<150 ? Math.round((bar.brandWidth-logo.width)/2) : 24
        spacing:10
        Rectangle {
            id:logo
            width:32; height:32; radius:10
            gradient:Gradient {
                GradientStop { position:0; color:Qt.lighter(Desk.primary,1.14) }
                GradientStop { position:1; color:Desk.primary }
            }
            Icon { name:"daymark"; size:26; color:Desk.primaryText; anchors.centerIn:parent }
        }
        Txt { visible:bar.brandWidth>=150; text:qsTr("日序"); strong:true; px:21; font.letterSpacing:1; anchors.verticalCenter:parent.verticalCenter }
        Txt { visible:bar.brandWidth>=150 && !Desk.english; text:"Daymark"; color:Desk.secondary; px:12; font.letterSpacing:.45; anchors.verticalCenter:parent.verticalCenter; anchors.verticalCenterOffset:2 }
    }
    Rectangle { visible:!bar.shell.settingUp; x:bar.brandWidth-1; width:1; height:22; color:Desk.outline; anchors.verticalCenter:parent.verticalCenter }
    RowLayout {
        id:controls
        anchors { left:parent.left; leftMargin:bar.brandWidth+12; right:actions.left; rightMargin:16; top:parent.top; bottom:parent.bottom }
        spacing:bar.tight?7:12
        visible:!bar.shell.settingUp
        Btn { id:collapse; objectName:"collapse"; glyph:"panel"; iconSize:20; kind:"ghost"; tip:bar.shell.collapsed?qsTr("展开侧栏"):qsTr("收起侧栏"); onClicked:bar.shell.collapsed=!bar.shell.collapsed }
        Rectangle { implicitWidth:1; implicitHeight:19; color:Desk.edge }
        Txt { text:Desk.titles[Desk.page]; px:18; strong:true; Layout.leftMargin:2 }
        Item { objectName:"dragZone"; Layout.fillWidth:true; Layout.minimumWidth:32; Layout.fillHeight:true }
        AbstractButton {
            id: searchButton
            objectName:"search"
            implicitWidth:Math.min(267,Math.max(160,bar.width*.208)); implicitHeight:36
            hoverEnabled:true
            Accessible.name:qsTr("搜索任务、项目或进度日志")
            background:Rectangle { radius:9; color:Desk.tint(Desk.surface,.84); border.color:searchButton.hovered?Desk.teal:Desk.edge }
            contentItem:RowLayout {
                spacing:8
                Icon { name:"search"; size:17; Layout.leftMargin:12; color:Desk.muted }
                Txt { text:qsTr("搜索任务、项目…"); color:Desk.muted; px:13; Layout.fillWidth:true }
                Rectangle {
                    visible:searchButton.width>216; radius:5; color:Desk.surface; border.color:Desk.edge; implicitWidth:49; implicitHeight:22; Layout.rightMargin:9
                    Txt { anchors.centerIn:parent; text:Qt.platform.os==="osx"?"⌘ K":"Ctrl K"; px:11; color:Desk.muted }
                }
            }
            onClicked:Desk.find()
            HoverHandler { cursorShape:Qt.PointingHandCursor }
        }
        Btn {
            id: appearance
            objectName:"quickTheme"; kind:"ghost"; glyph:"palette"; iconSize:22; tip:qsTr("切换主题")
            onClicked:themePopup.open()
            Popup {
                id:themePopup; padding:18; width:438; height:163; margins:10; focus:true
                x:parent.width-width; y:parent.height+9
                background:Card { border.color:Desk.outline }
                contentItem:ColumnLayout {
                    spacing:11
                    RowLayout {
                        Layout.fillWidth:true
                        Txt { text:qsTr("切换主题"); strong:true; px:16; Layout.fillWidth:true }
                        Btn { text:qsTr("外观设置"); kind:"link"; glyph:"settings"; iconSize:16; px:13; implicitHeight:26
                            onClicked:{ themePopup.close(); Desk.go(6) } }
                    }
                    ThemePicker {
                        Layout.fillWidth:true; prefix:"quick"
                        onPicked:key=>{ if (Desk.appearance(key,Desk.motion,Desk.backgroundMotion)) themePopup.close() }
                    }
                }
            }
        }
        Btn {
            id: reminders
            objectName:"bell"; kind:"ghost"; glyph:"bell"; iconSize:21; tip:qsTr("到期提醒")
            onClicked:reminderPopup.open()
            Rectangle {
                visible: Desk.stats.late.length>0
                anchors {top:parent.top;right:parent.right;topMargin:5;rightMargin:7}
                height:10; width:10; radius:5; color:Desk.danger; border.width:2; border.color:Desk.surface
            }
            Popup {
                id:reminderPopup
                x:parent.width-width; y:parent.height+9
                padding:12; width:350; height:Math.min(410,86+reminderList.count*56)
                focus:true; margins:12
                background: Card {}
                contentItem:ColumnLayout {
                    spacing:4
                    Txt { text:qsTr("到期提醒"); strong:true; px:16; Layout.leftMargin:8; Layout.preferredHeight:38 }
                    ListView {
                        id:reminderList; clip:true; Layout.fillWidth:true; Layout.fillHeight:true
                        model: Desk.stats.late.concat(Desk.stats.pending)
                        delegate: AbstractButton {
                            id:reminder
                            required property var modelData
                            width:ListView.view.width; height:56; hoverEnabled:true
                            background: Rectangle { radius:8; color:reminder.hovered?Desk.hover:"transparent" }
                            contentItem:Column {
                                leftPadding:8; topPadding:7; spacing:3
                                Txt { text:reminder.modelData.title; width:parent.width-16 }
                                Txt { text:Desk.overdue(reminder.modelData)?Desk.fmt(reminder.modelData.dueDate)+qsTr(" 已逾期"):qsTr("今天到期"); px:12; color:Desk.overdue(reminder.modelData)?Desk.danger:Desk.teal }
                            }
                            onClicked:{ reminderPopup.close(); Desk.edit("task",modelData.id,{}) }
                        }
                        ScrollBar.vertical:ScrollBar {}
                        Txt { anchors.centerIn:parent; visible:!reminderList.count; color:Desk.muted; text:qsTr("没有需要跟进的任务") }
                    }
                }
            }
        }
        Rectangle { implicitWidth:1; implicitHeight:22; color:Desk.edge; Layout.rightMargin:4 }
        Btn { objectName:"newTask"; text:bar.tight?"":qsTr("新建任务"); tip:bar.tight?qsTr("新建任务"):""; kind:"primary"; glyph:"plus"; iconSize:19; onClicked:Desk.newTask() }
    }
    component CaptionButton:AbstractButton {
        id:caption
        property string symbol
        property bool danger:false
        width:bar.buttonSpan; height:bar.height-10
        hoverEnabled:true; Accessible.name:text; Accessible.role:Accessible.Button
        ToolTip.text:text; ToolTip.visible:hovered; ToolTip.delay:650
        background:Item {
            Rectangle {
                anchors.fill:parent; anchors.leftMargin:2; anchors.rightMargin:2; anchors.topMargin:4; anchors.bottomMargin:4
                radius:9
                color:caption.danger ? "#cd3f4d" : Desk.teal
                opacity:caption.down ? (caption.danger ? .9:.22) : caption.hovered || caption.visualFocus ? (caption.danger?1:.12):0
                Behavior on opacity { enabled:Desk.motion; OpacityAnimator { duration:115; easing.type:Easing.OutCubic } }
            }
        }
        contentItem:Item {
            Icon {
                name:caption.symbol; size:caption.danger?18:16; anchors.centerIn:parent
                color:caption.danger && (caption.hovered || caption.visualFocus) ? "#ffffff" : Desk.secondary
                scale:caption.down && Desk.motion ? .9:1
                Behavior on scale { enabled:Desk.motion; ScaleAnimator {duration:110; easing.type:Easing.OutCubic} }
            }
        }
    }
    Row {
        id:actions
        anchors { right:parent.right; rightMargin:9; verticalCenter:parent.verticalCenter }
        Rectangle { width:1; height:20; color:Desk.outline; anchors.verticalCenter:parent.verticalCenter; visible:!bar.shell.settingUp }
        LanguagePicker { visible:bar.shell.settingUp; anchors.verticalCenter:parent.verticalCenter }
        Item { width:8; height:1 }
        CaptionButton { objectName:"windowMinimize"; text:qsTr("最小化"); symbol:"minimize"; onClicked:bar.shell.showMinimized() }
        CaptionButton { objectName:"windowMaximize"; text:bar.maximized?qsTr("还原"):qsTr("最大化"); symbol:bar.maximized?"restore":"maximize"; onClicked:bar.toggleMaximized() }
        CaptionButton { objectName:"windowClose"; text:qsTr("关闭"); symbol:"close"; danger:true; onClicked:bar.shell.close() }
    }
}
