import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Item {
    id: page
    objectName:"tasksPage"
    readonly property bool board:Desk.board
    readonly property var projects:Desk.options(Desk.projects,qsTr("无项目"),qsTr("全部项目"))
    readonly property var filtered: {
        let rows=[]
        for (const t of Desk.tasks) {
            if (Desk.projectFilter!==-1 && t.projectId!==Desk.projectFilter) continue
            if (Desk.priorityFilter!==-1 && t.priority!==Desk.priorities[Desk.priorityFilter]) continue
            const s=Desk.statusFilter
            if (!board && s>0 && s<=4 && t.status!==Desk.statuses[s-1]) continue
            if (!board && s===5 && t.status==="done") continue
            if (!board && s===6 && !Desk.overdue(t)) continue
            if (!board && s===7 && (t.dueDate!==Desk.today || t.status==="done")) continue
            if (!board && s===8 && !Desk.inToday(t)) continue
            rows.push(t)
        }
        return rows.sort([1,5,8].includes(Desk.statusFilter) ? Desk.sortOpen : Desk.sortTasks)
    }
    function resetFilters() {
        Desk.projectFilter=-1;Desk.priorityFilter=-1;Desk.statusFilter=0
    }

    component ProgressAction: AbstractButton {
        id: action
        required property var task
        property color tone: task.status === "done" ? Desk.teal : task.status==="waiting"?Desk.warning:Desk.blue
        readonly property bool highlighted: hovered || visualFocus
        objectName: "progressTask" + task.id
        implicitWidth: 170
        implicitHeight: 34
        horizontalPadding: 8
        hoverEnabled: true
        Accessible.name: qsTr("记录进度，") + task.title + qsTr("，当前 ") + task.progress + "%"
        ToolTip.text: qsTr("更新进度并记录进展")
        ToolTip.visible: hovered
        ToolTip.delay: 500
        onClicked: Desk.logProgress(task)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle {
            radius: 8
            color: action.down ? Desk.tint(Desk.teal, 0.18) : action.highlighted ? Desk.soft : "transparent"
            border.color: action.visualFocus ? Desk.teal : "transparent"
            Behavior on color { enabled: Desk.motion; ColorAnimation { duration: 115 } }
        }
        contentItem: RowLayout {
            spacing: 7
            Meter {
                Layout.fillWidth: true
                value: action.task.progress
                tone: action.tone
                color: action.highlighted ? Desk.tint(Desk.teal, 0.16) : Desk.track
            }
            Txt {
                text: action.task.progress + "%"
                Layout.preferredWidth: 37
                horizontalAlignment: Text.AlignRight
                px: 12
                color: action.highlighted ? Desk.teal : Desk.secondary
            }
            Icon { name: "edit"; size: 14; color: action.highlighted ? Desk.teal : Desk.muted }
        }
    }

    ColumnLayout {
        anchors.fill:parent; anchors.margins:page.width<970?18:26; spacing:16
        RowLayout {
            Layout.fillWidth:true; spacing:10
            Choice {
                Layout.preferredWidth:Math.min(190,page.width*.18); objectName:"filterProject"
                model:page.projects.map(v=>v.name)
                currentIndex:page.projects.findIndex(v=>v.id===Desk.projectFilter)
                onActivated:i=>Desk.projectFilter=page.projects[i].id
            }
            Choice {
                objectName:"filterStatus"; visible:!page.board
                Layout.preferredWidth:126
                model:[qsTr("全部状态"),qsTr("待开始"),qsTr("进行中"),qsTr("等待反馈"),qsTr("已完成"),qsTr("未完成"),qsTr("已逾期"),qsTr("今天到期"),qsTr("今日任务")]
                currentIndex:Desk.statusFilter
                onActivated:i=>Desk.statusFilter=i
            }
            Choice {
                Layout.preferredWidth:Desk.english?156:122; objectName:"filterPriority"
                model:[qsTr("全部优先级"),qsTr("高优先级"),qsTr("中优先级"),qsTr("低优先级")]
                currentIndex:Desk.priorityFilter+1
                onActivated:i=>Desk.priorityFilter=i-1
            }
            Btn { kind:"ghost"; text:qsTr("重置"); implicitHeight:36; px:13; onClicked:page.resetFilters() }
            Item { Layout.fillWidth:true }
            Segments {
                labels:[qsTr("列表"),qsTr("看板")]; testIds:["showList","showBoard"]; itemWidth:63
                selected:page.board?1:0; onPicked:i=>{Desk.board=i===1; Desk.statusFilter=0}
            }
        }
        Loader {
            Layout.fillWidth:true; Layout.fillHeight:true
            sourceComponent:page.board?kanban:table
        }
    }
    Component {
        id: table
        Card {
            id: sheet
            readonly property int projectWidth:Math.min(190,width*.17)
            readonly property int priorityWidth:Desk.english?72:60
            readonly property int dueWidth:Desk.english?98:88
            readonly property int progressWidth:Math.min(208,width*.20)
            ColumnLayout {
                anchors.fill:parent; anchors.margins:1; spacing:0
                RowLayout {
                    Layout.fillHeight:false; Layout.preferredHeight:49; Layout.fillWidth:true; Layout.leftMargin:23; Layout.rightMargin:22; spacing:14
                    Txt { text:qsTr("任务名称  (")+page.filtered.length+")"; color:Desk.muted; px:13; Layout.fillWidth:true }
                    Txt { text:qsTr("项目"); color:Desk.muted; px:13; Layout.preferredWidth:sheet.projectWidth }
                    Txt { text:qsTr("优先级"); color:Desk.muted; px:13; Layout.preferredWidth:sheet.priorityWidth }
                    Txt { text:qsTr("截止日期"); color:Desk.muted; px:13; Layout.preferredWidth:sheet.dueWidth }
                    Txt { text:qsTr("任务进度"); color:Desk.muted; px:13; leftPadding:8; Layout.preferredWidth:sheet.progressWidth }
                }
                Rectangle { implicitHeight:1; Layout.fillWidth:true; color:Desk.edge }
                ListView {
                    id: taskList
                    objectName:"taskList"; model:page.filtered; clip:true; reuseItems:true
                    cacheBuffer:0; displayMarginBeginning:64; displayMarginEnd:64
                    boundsBehavior:Flickable.StopAtBounds
                    Layout.fillWidth:true; Layout.fillHeight:true; Layout.bottomMargin:8
                    ScrollBar.vertical:ScrollBar {}
                    EmptyState { anchors.fill:parent; visible:!taskList.count; message:qsTr("没有匹配任务，试试重置筛选或新建任务") }
                    delegate:AbstractButton {
                        id: line
                        required property var modelData
                        readonly property bool done:modelData.status==="done"
                        readonly property string note:(Desk.latestNote(modelData.id)||"").replace(/\s+/g, " ")
                        width:taskList.width; height:66; hoverEnabled:true
                        objectName:"taskRow"+modelData.id
                        onClicked:Desk.edit("task",modelData.id,{})
                        HoverHandler {cursorShape:Qt.PointingHandCursor}
                        background:Rectangle {
                            color:line.hovered || line.visualFocus?Desk.hover:"transparent"
                            Behavior on color { enabled:Desk.motion; ColorAnimation { duration:105 } }
                            Rectangle {
                                visible:line.visualFocus
                                anchors.verticalCenter:parent.verticalCenter
                                width:3; height:30; radius:1.5; color:Desk.teal
                            }
                        }
                        contentItem:RowLayout {
                            spacing:14
                            RowLayout {
                                Layout.leftMargin:18; Layout.fillWidth:true; Layout.preferredWidth:1; spacing:9
                                TaskCheck { task:line.modelData }
                                ColumnLayout {
                                    Layout.fillWidth:true; spacing:3
                                    Txt {
                                        Layout.fillWidth:true; maximumLineCount:1
                                        text:(line.modelData.status==="waiting"?qsTr("[等待反馈]  "):"") + line.modelData.title
                                        font.strikeout:line.done; color:line.done?Desk.muted:Desk.ink
                                    }
                                    Txt {
                                        readonly property var source:Desk.taskIndex[line.modelData.predecessorId]
                                        visible:!!text; text:source ? qsTr("接续自 · ")+source.title : line.note
                                        Layout.fillWidth:true; maximumLineCount:1
                                        color:Desk.muted; px:12
                                    }
                                }
                            }
                            Item {
                                Layout.preferredWidth:sheet.projectWidth
                                ProjectTag { project:Desk.project(line.modelData.projectId); anchors.verticalCenter:parent.verticalCenter; limit:sheet.projectWidth }
                            }
                            Item { Layout.preferredWidth:sheet.priorityWidth
                                Priority { level:line.modelData.priority; anchors.verticalCenter:parent.verticalCenter }
                            }
                            Txt { Layout.preferredWidth:sheet.dueWidth; text:Desk.due(line.modelData.dueDate); color:Desk.overdue(line.modelData)?Desk.danger:Desk.muted; px:13 }
                            ProgressAction {
                                task:line.modelData
                                Layout.preferredWidth:sheet.progressWidth; Layout.rightMargin:22
                            }
                        }
                        Rectangle { anchors.bottom:parent.bottom; x:22; width:parent.width-44; height:1; color:Desk.edge }
                    }
                }
            }
        }
    }
    Component {
        id:kanban
        RowLayout {
            spacing:page.width<1060?8:13
            Repeater {
                model:Desk.statuses.length
                Rectangle {
                    id: lane
                    required property int index
                    readonly property color tone:[Desk.secondary,Desk.blue,Desk.warning,Desk.teal][index]
                    radius:16; color:Desk.tint(tone,Desk.dark ? .08 : .055)
                    border.color:Desk.tint(tone,.12)
                    Layout.fillWidth:true; Layout.preferredWidth:1; Layout.fillHeight:true
                    ColumnLayout {
                        anchors.fill:parent; anchors.margins:10; spacing:8
                        RowLayout {
                            Layout.fillWidth:true; spacing:8
                            Rectangle { implicitWidth:9; implicitHeight:9; radius:5; color:lane.tone; Layout.leftMargin:8 }
                            Txt { text:Desk.statusNames[lane.index]; strong:true; px:Desk.english && lane.width<220?13:15 }
                            Rectangle {
                                radius:11; color:Desk.tint(lane.tone,.12)
                                implicitWidth:Math.max(23,laneCount.implicitWidth+13); implicitHeight:22
                                Txt { id:laneCount; anchors.centerIn:parent; text:tiles.count; strong:true; px:12; color:lane.tone }
                            }
                            Item { Layout.fillWidth:true }
                            Btn { kind:"ghost"; glyph:"plus"; implicitHeight:Desk.english && lane.width<220?28:38; tip:qsTr("新建任务"); onClicked:Desk.newTask(Desk.statuses[lane.index]) }
                        }
                        ListView {
                            id:tiles; objectName:"lane"+lane.index
                            cacheBuffer:0; displayMarginBeginning:100; displayMarginEnd:100
                            Layout.fillWidth:true; Layout.fillHeight:true; clip:true; spacing:10; reuseItems:true
                            model:page.filtered.filter(t=>t.status===Desk.statuses[lane.index])
                            ScrollBar.vertical:ScrollBar {}
                            EmptyState { anchors.fill:parent; visible:!tiles.count; message:qsTr("暂无任务") }
                            delegate:AbstractButton {
                                id:tile
                                required property var modelData
                                readonly property string note:(Desk.latestNote(modelData.id)||"").replace(/\s+/g, " ")
                                width:tiles.width; height:note?178:158; hoverEnabled:true; padding:width<205?8:14
                                objectName:"tile"+modelData.id
                                onClicked:Desk.edit("task",modelData.id,{})
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                background:Card {
                                    border.color:tile.hovered || tile.visualFocus?lane.tone:Desk.edge; radius:12
                                    Behavior on border.color { enabled:Desk.motion; ColorAnimation { duration:130 } }
                                }
                                contentItem:ColumnLayout {
                                    spacing:5
                                    RowLayout {
                                        Layout.fillWidth:true
                                        ProjectTag { project:Desk.project(tile.modelData.projectId); limit:tile.width-94 }
                                        Item { Layout.fillWidth:true }
                                        Priority { level:tile.modelData.priority }
                                    }
                                    Txt { text:tile.modelData.title; Layout.fillWidth:true; maximumLineCount:1; strong:true; Layout.fillHeight:true }
                                    Txt { text:tile.note; visible:!!tile.note; Layout.fillWidth:true; maximumLineCount:1; px:12; color:Desk.muted }
                                    ProgressAction {
                                        Layout.fillWidth:true; Layout.leftMargin:-8; Layout.rightMargin:-8
                                        task:tile.modelData; tone:lane.tone
                                    }
                                    RowLayout {
                                        Layout.fillWidth:true; spacing:7
                                        Icon { name:"calendar"; color:Desk.overdue(tile.modelData)?Desk.danger:Desk.muted; size:14 }
                                        Txt { text:Desk.due(tile.modelData.dueDate); px:12; color:Desk.overdue(tile.modelData)?Desk.danger:Desk.muted; Layout.fillWidth:true }
                                        Btn {
                                            objectName:"advance"+tile.modelData.id
                                            text:[qsTr("开始"),qsTr("完成"),qsTr("继续"),qsTr("重开")][lane.index]; kind:"link"; px:13; implicitHeight:30
                                            onClicked:Desk.logProgress(tile.modelData,["doing","done","doing","todo"][lane.index])
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
