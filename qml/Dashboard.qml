import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Flickable {
    id: page
    objectName:"dashboard"
    property bool small:height<690
    property int gap:small?14:20
    property int marginX:width<980?20:26
    property int marginY:small?16:23
    property int bannerHeight:Math.max(112,Math.min(152,height*.18))
    property int statsHeight:Math.max(88,Math.min(116,height*.14))
    contentWidth:width
    contentHeight:Math.max(height,marginY*2+bannerHeight+statsHeight+gap*2+304)
    boundsBehavior:Flickable.StopAtBounds
    clip:true
    ScrollBar.vertical:ScrollBar {}
    ColumnLayout {
        anchors.fill:parent; anchors.leftMargin:page.marginX; anchors.rightMargin:page.marginX
        anchors.topMargin:page.marginY; anchors.bottomMargin:page.marginY
        spacing:page.gap
        Item {
            Layout.fillWidth:true; Layout.preferredHeight:page.bannerHeight
            Landscape { anchors.fill:parent; objectName:"homeLandscape" }
            Column {
                anchors { verticalCenter:parent.verticalCenter; left:parent.left; leftMargin:page.small?24:31 }
                spacing:page.small?9:13
                Txt {
                    property int hour:Desk.now.getHours()
                    text:(hour<6?qsTr("夜深了"):hour<12?qsTr("上午好"):hour<14?qsTr("中午好"):hour<18?qsTr("下午好"):qsTr("晚上好"))+qsTr("，")+Desk.me.name
                    width:page.width*.44; px:page.small?25:28; strong:true; color:Desk.theme.hero; font.letterSpacing:.4
                }
                Row {
                    spacing:9
                    Icon { name:"calendar"; size:16; color:Desk.theme.detail; anchors.verticalCenter:parent.verticalCenter }
                    Txt { text:Desk.fmt(Desk.today,qsTr("yyyy年M月d日"))+"  "+Desk.weekday(Desk.today); color:Desk.theme.detail; px:page.small?13:14 }
                    Rectangle { height:13; width:1; color:Desk.tint(Desk.theme.detail,.4); anchors.verticalCenter:parent.verticalCenter }
                    Txt { text:Desk.stats.todayTasks.length+Desk.stats.notStarted.length ? qsTr("还有 %n 项待办", "", Desk.stats.todayTasks.length+Desk.stats.notStarted.length):qsTr("所有任务已完成"); color:Desk.theme.detail; px:page.small?13:14 }
                }
            }
        }
        RowLayout {
            Layout.fillWidth:true; Layout.fillHeight:false; Layout.preferredHeight:page.statsHeight
            spacing:page.gap
            Repeater {
                model:5
                AbstractButton {
                    id: stat
                    required property int index
                    readonly property color tone:[Desk.teal,Desk.blue,Desk.warning,Desk.violet,Desk.danger][index]
                    readonly property int metric:[Desk.stats.notStarted.length,Desk.stats.doing,Desk.stats.waiting,Desk.stats.done,Desk.stats.late.length][index]
                    readonly property string glyph:["today","clock","journal","completed","alert"][index]
                    text:[qsTr("待开始"),qsTr("进行中"),qsTr("等待反馈"),qsTr("已完成"),qsTr("已逾期")][index]
                    Layout.fillWidth:true; Layout.preferredWidth:1; Layout.fillHeight:true
                    objectName:"metric"+index
                    hoverEnabled:true
                    Accessible.name:text+" "+metric
                    onClicked:Desk.go(2,-1,[1,2,3,4,6][index])
                    HoverHandler { cursorShape:Qt.PointingHandCursor }
                    transform:Translate {
                        y:stat.hovered && !stat.down && Desk.motion ? -3 : 0
                        Behavior on y { enabled:Desk.motion; NumberAnimation { duration:145; easing.type:Easing.OutQuad } }
                    }
                    background:Card {
                        border.color:stat.hovered || stat.visualFocus?Desk.tint(stat.tone,.55):Desk.edge
                        Behavior on border.color { enabled:Desk.motion; ColorAnimation {duration:125} }
                    }
                    contentItem:Item {
                        Column {
                            anchors.left:parent.left; anchors.leftMargin:page.width<980?16:21; anchors.verticalCenter:parent.verticalCenter
                            spacing:page.small?4:7
                            Row {
                                spacing:8
                                Rectangle {
                                    width:28; height:28; radius:8; color:Desk.tint(stat.tone,.105)
                                    Icon { name:stat.glyph; color:stat.tone; anchors.centerIn:parent; size:17 }
                                }
                                Txt { text:stat.text; px:14; color:Desk.secondary; anchors.verticalCenter:parent.verticalCenter }
                            }
                            Txt { text:stat.metric; strong:true; px:page.small?28:32; leftPadding:2; font.family:Qt.platform.os==="windows"?"Segoe UI":Qt.application.font.family }
                        }
                        Spark {
                            width:Math.max(44,parent.width*.32); height:parent.height*.37
                            anchors { right:parent.right; rightMargin:18; bottom:parent.bottom; bottomMargin:17 }
                            points:Desk.trends[stat.index]; tone:stat.tone
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillHeight:true; Layout.preferredHeight:420; Layout.fillWidth:true; spacing:page.gap
            Card {
                id: todayCard
                Layout.fillHeight:true; Layout.fillWidth:true; Layout.preferredWidth:62
                ColumnLayout {
                    anchors.fill:parent; anchors.margins:1; spacing:0
                    RowLayout {
                        Layout.leftMargin:22; Layout.rightMargin:17; Layout.fillWidth:true; Layout.fillHeight:false; Layout.preferredHeight:page.small?56:66; spacing:10
                        Txt { text:qsTr("今日任务"); strong:true; px:17 }
                        Rectangle {
                            implicitWidth:summary.implicitWidth+17; implicitHeight:23; color:Desk.soft; radius:11
                            Txt { id:summary; text:qsTr("%n 项", "", Desk.stats.todayTasks.length); px:12; strong:true; anchors.centerIn:parent; color:Desk.teal }
                        }
                        Item { Layout.fillWidth:true }
                        Btn { kind:"link"; text:qsTr("查看全部"); glyph:"arrow"; px:13; iconSize:15; objectName:"allToday"; onClicked:Desk.go(2,-1,8) }
                    }
                    Rectangle { color:Desk.edge; implicitHeight:1; Layout.fillWidth:true; Layout.leftMargin:22; Layout.rightMargin:22 }
                    ListView {
                        id: todayList; objectName:"homeOpenTasks"; cacheBuffer:0
                        Layout.fillWidth:true; Layout.fillHeight:true; Layout.bottomMargin:10; clip:true
                        model:Desk.stats.todayTasks
                        boundsBehavior:Flickable.StopAtBounds
                        ScrollBar.vertical:ScrollBar {}
                        delegate: AbstractButton {
                            id: row
                            required property var modelData
                            required property int index
                            readonly property bool done:modelData.status==="done"
                            width:todayList.width; height:Math.max(42,Math.min(85,Math.floor(todayList.height/6))); hoverEnabled:true
                            objectName:"todayTask"+modelData.id
                            text:modelData.title; onClicked:Desk.edit("task",modelData.id,{})
                            background:Rectangle { color:row.hovered || row.visualFocus?Desk.hover:"transparent" }
                            HoverHandler { cursorShape:Qt.PointingHandCursor }
                            contentItem:RowLayout {
                                spacing:row.width>610?15:9
                                TaskCheck { task:row.modelData; Layout.leftMargin:17 }
                                ColumnLayout {
                                    Layout.fillWidth:true; spacing:3
                                    Txt {
                                        text:(row.modelData.status==="waiting"?qsTr("[等待反馈]  "):"")+row.text; Layout.fillWidth:true; color:row.done?Desk.muted:Desk.ink
                                        font.strikeout:row.done; px:row.width>650?15:14
                                    }
                                    Txt {
                                        text:row.modelData.latestProgressNote || ""
                                        visible:row.height>57 && !!text && !row.done
                                        maximumLineCount:1; px:12; Layout.fillWidth:true; color:Desk.muted
                                    }
                                }
                                Item { visible:row.width>=615; Layout.preferredWidth:104
                                    ProjectTag { anchors.left:parent.left; anchors.verticalCenter:parent.verticalCenter; project:Desk.project(row.modelData.projectId); limit:103; opacity:row.done ? 0.65:1 }
                                }
                                Priority { level:row.modelData.priority }
                                Txt {
                                    text:Desk.due(row.modelData.dueDate)
                                    color:Desk.overdue(row.modelData)?Desk.danger:row.modelData.dueDate===Desk.today?Desk.teal:Desk.muted
                                    px:12; Layout.preferredWidth:Desk.english?83:65; horizontalAlignment:Text.AlignRight
                                }
                                Btn {
                                    objectName:"homeProgress"+row.modelData.id
                                    text:row.modelData.progress+"%"
                                    Accessible.name:qsTr("更新进度和记录日志，当前 ")+row.modelData.progress+"%"
                                    kind:"link"; px:13; tone:row.modelData.status==="waiting"?Desk.warning:row.done ? Desk.muted : Desk.teal
                                    Layout.preferredWidth:52; Layout.preferredHeight:32; Layout.rightMargin:15
                                    onClicked:Desk.logProgress(row.modelData)
                                }
                            }
                            Rectangle { visible:row.index<todayList.count-1; anchors { bottom:parent.bottom; left:parent.left; right:parent.right; leftMargin:22; rightMargin:22 } height:1; color:Desk.edge }
                        }
                        EmptyState { anchors.fill:parent; visible:todayList.count===0; message:qsTr("暂无进行中或等待反馈的任务"); action:qsTr("新建进行中任务"); onCreate:Desk.newTask("doing") }
                    }
                }
            }
            ColumnLayout {
                Layout.fillHeight:true; Layout.fillWidth:true; Layout.preferredWidth:38
                spacing:page.small?12:16
                Card {
                    Layout.fillWidth:true
                    Layout.fillHeight:Desk.stats.notStarted.length>0
                    Layout.preferredHeight:Desk.stats.notStarted.length ? 208 : 96
                    Layout.maximumHeight:Desk.stats.notStarted.length ? 316 : 96
                    ColumnLayout {
                        anchors.fill:parent; anchors.margins:1; spacing:0
                        RowLayout {
                            Layout.leftMargin:18; Layout.rightMargin:14; Layout.fillWidth:true
                            Layout.preferredHeight:page.small?44:52; spacing:9
                            Txt { text:qsTr("待开始"); strong:true; px:17 }
                            Rectangle {
                                implicitWidth:todoCount.implicitWidth+16; implicitHeight:22
                                radius:11; color:Desk.soft
                                Txt { id:todoCount; anchors.centerIn:parent; text:todoList.count; strong:true; px:12; color:Desk.teal }
                            }
                            Item { Layout.fillWidth:true }
                            Btn { objectName:"allNotStarted"; kind:"link"; text:qsTr("查看全部"); glyph:"arrow"; px:13; iconSize:15; onClicked:Desk.go(2,-1,1) }
                        }
                        Rectangle { Layout.fillWidth:true; Layout.leftMargin:18; Layout.rightMargin:18; implicitHeight:1; color:Desk.edge }
                        ListView {
                            id:todoList; objectName:"homeNotStarted"; model:Desk.stats.notStarted
                            readonly property int rowsShown:Math.max(1,Math.min(5,Math.floor(height/46)))
                            Layout.fillHeight:true; Layout.fillWidth:true; Layout.bottomMargin:5
                            clip:true; reuseItems:true; boundsBehavior:Flickable.StopAtBounds
                            ScrollBar.vertical:ScrollBar {}
                            delegate:AbstractButton {
                                id:planned
                                required property var modelData
                                required property int index
                                objectName:"notStartedTask"+modelData.id
                                width:todoList.width; height:Math.max(43,Math.floor(todoList.height/todoList.rowsShown))
                                text:modelData.title; hoverEnabled:true
                                onClicked:Desk.edit("task",modelData.id,{})
                                HoverHandler { cursorShape:Qt.PointingHandCursor }
                                background:Rectangle { color:planned.hovered || planned.visualFocus ? Desk.hover : "transparent" }
                                contentItem:RowLayout {
                                    spacing:9
                                    Rectangle {
                                        Layout.leftMargin:18; implicitWidth:7; implicitHeight:7; radius:4
                                        color:Desk.prioColors[Desk.priorities.indexOf(planned.modelData.priority)]
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth:true; spacing:1
                                        Txt { Layout.fillWidth:true; text:planned.text; px:14 }
                                        Txt {
                                            Layout.fillWidth:true; px:12
                                            text:Desk.prioNames[Desk.priorities.indexOf(planned.modelData.priority)]+qsTr("优先级  ·  ")+
                                                 (planned.modelData.dueDate ? qsTr("%1到期").arg(Desk.due(planned.modelData.dueDate)) : qsTr("无截止日期"))
                                            color:Desk.overdue(planned.modelData)?Desk.danger:Desk.muted
                                        }
                                    }
                                    Btn {
                                        objectName:"startTask"+planned.modelData.id
                                        text:qsTr("开始"); kind:"link"; px:13; Layout.rightMargin:15; Layout.preferredHeight:32
                                        onClicked:Desk.logProgress(planned.modelData,"doing")
                                    }
                                }
                                Rectangle { visible:planned.index<todoList.count-1; anchors.bottom:parent.bottom; x:18; width:parent.width-36; height:1; color:Desk.edge }
                            }
                            Txt { anchors.centerIn:parent; visible:!todoList.count; text:qsTr("暂无待开始任务"); color:Desk.muted; px:13 }
                        }
                    }
                }
                Card {
                    Layout.fillHeight:true; Layout.fillWidth:true; Layout.preferredHeight:212
                    ColumnLayout {
                        anchors.fill:parent; anchors.margins:1; spacing:0
                        RowLayout {
                            Layout.leftMargin:22; Layout.rightMargin:17; Layout.fillWidth:true; Layout.fillHeight:false; Layout.preferredHeight:page.small?44:52
                            Txt { text:qsTr("项目进度"); strong:true; px:17; Layout.fillWidth:true }
                            Btn { kind:"link"; text:qsTr("全部项目"); glyph:"arrow"; px:13; iconSize:15; onClicked:Desk.go(3) }
                        }
                        Rectangle { color:Desk.edge; implicitHeight:1; Layout.fillWidth:true; Layout.leftMargin:22; Layout.rightMargin:22 }
                        ListView {
                            id:projectsList; cacheBuffer:0
                            readonly property int rowsShown:Math.max(1,Math.min(4,Math.floor(height/48)))
                            boundsBehavior:Flickable.StopAtBounds
                            Layout.fillWidth:true; Layout.fillHeight:true; Layout.bottomMargin:10; clip:true
                            model:Desk.projects
                            ScrollBar.vertical:ScrollBar {}
                            delegate:AbstractButton {
                                id: tile
                                required property var modelData
                                readonly property var dataSummary:Desk.info(Desk.stats.projects,modelData.id)
                                readonly property int percent:Desk.percent(dataSummary)
                                text:modelData.name
                                height:Math.max(43,Math.min(92,Math.floor(projectsList.height/projectsList.rowsShown))); width:projectsList.width; hoverEnabled:true
                                onClicked:Desk.go(2,modelData.id)
                                objectName:"progress"+modelData.id
                                HoverHandler {cursorShape:Qt.PointingHandCursor}
                                background:Rectangle { color:tile.hovered||tile.visualFocus?Desk.hover:"transparent" }
                                contentItem:RowLayout {
                                    spacing:13
                                    Rectangle {
                                        Layout.leftMargin:22; implicitWidth:40; implicitHeight:40; radius:11; color:Desk.tint(tile.modelData.color,.115)
                                        Icon { anchors.centerIn:parent; name:Desk.projectIcon(tile.modelData.id); color:Desk.readable(tile.modelData.color); size:21 }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth:true; Layout.rightMargin:22; spacing:6
                                        RowLayout {
                                            Layout.fillWidth:true; spacing:8
                                            Txt { text:tile.text; Layout.fillWidth:true; strong:true; px:14 }
                                            Txt { text:tile.percent+"%"; strong:true; color:Desk.secondary }
                                        }
                                        Meter { Layout.fillWidth:true; value:tile.percent; tone:tile.modelData.color; implicitHeight:7 }
                                    }
                                }
                            }
                            EmptyState { anchors.fill:parent; visible:!projectsList.count && height>=145; glyph:"folder"; message:qsTr("还没有项目"); action:qsTr("新建项目"); onCreate:Desk.edit("project",0,{}) }
                            Btn { anchors.centerIn:parent; visible:!projectsList.count && parent.height<145; glyph:"plus"; text:qsTr("新建项目"); kind:"link"; onClicked:Desk.edit("project",0,{}) }
                        }
                    }
                }
            }
        }
    }
}
