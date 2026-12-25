pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    objectName: "ganttPage"
    property int zoom: 1
    property string focusDay: Desk.today
    property int filter: 0
    readonly property int span: [7,14,28][zoom]
    readonly property string start: Desk.offset(focusDay,-Math.floor((span-1)/2))
    readonly property string end: Desk.offset(start,span-1)
    readonly property var projects: Desk.options(Desk.projects,qsTr("无项目"),qsTr("全部项目"))
    readonly property bool narrow: width<940
    readonly property int labelWidth: narrow ? 236 : 308
    readonly property var items: Desk.tasks.filter(t=>
        t.status!=="todo" && (Desk.projectFilter===-1 || Desk.projectFilter===t.projectId)
        && (!filter || (filter===1 ? t.status!=="done" : filter===2 ? t.status==="waiting" : filter===3 ? t.status==="done" : Desk.overdue(t)))
    ).sort(Desk.sortTasks)

    // Compare calendar days without local daylight-saving offsets.
    function dayNumber(iso) { return Date.parse(iso+"T00:00:00Z")/86400000 }
    readonly property real origin: dayNumber(start)
    function firstDay(t) {
        const created=t.createdAt.slice(0,10)
        return t.startDate || (t.dueDate && t.dueDate<created ? t.dueDate : created)
    }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: page.narrow?18:26; spacing:16
        RowLayout {
            Layout.fillWidth:true; spacing: page.narrow?6:10
            Choice {
                Layout.preferredWidth:page.narrow?120:178
                model:page.projects.map(p=>p.name)
                currentIndex:page.projects.findIndex(p=>p.id===Desk.projectFilter)
                onActivated:i=>Desk.projectFilter=page.projects[i].id
            }
            Choice {
                objectName:"ganttFilter"; Layout.preferredWidth:115
                model:[qsTr("全部任务"),qsTr("未完成"),qsTr("等待反馈"),qsTr("已完成"),qsTr("已逾期")]
                currentIndex:page.filter; onActivated:i=>page.filter=i
            }
            Item { Layout.fillWidth:true }
            Btn { glyph:"chevron-left"; tip:qsTr("上一段"); objectName:"prevRange"; kind:"ghost"; implicitHeight:32; onClicked:page.focusDay=Desk.offset(page.focusDay,-page.span) }
            DateField {
                objectName:"ganttDate"; allowEmpty:false; value:page.focusDay
                Layout.preferredWidth:page.narrow?172:191; onPicked:iso=>page.focusDay=iso
            }
            Btn { glyph:"chevron-right"; tip:qsTr("下一段"); objectName:"nextRange"; kind:"ghost"; implicitHeight:32; onClicked:page.focusDay=Desk.offset(page.focusDay,page.span) }
            Btn { text:qsTr("今天"); px:13; kind:"link"; objectName:"backToday"; onClicked:page.focusDay=Qt.binding(()=>Desk.today) }
            Segments {
                labels:[qsTr("7天"),qsTr("14天"),qsTr("28天")]; testIds:["span7","span14","span28"]
                itemWidth:page.narrow?43:59; selected:page.zoom; onPicked:i=>page.zoom=i
            }
        }
        Card {
            id: chart
            Layout.fillHeight:true; Layout.fillWidth:true
            RowLayout {
                anchors { left:parent.left; right:parent.right; top:parent.top; leftMargin:18; rightMargin:18 }
                height:58; spacing:10
                Txt { text:Desk.fmt(page.start,qsTr("yyyy年M月d日"))+"  —  "+Desk.fmt(page.end,page.start.slice(0,4)===page.end.slice(0,4)?qsTr("M月d日"):qsTr("yyyy年M月d日")); strong:true; px:page.narrow?15:17 }
                Txt { text:qsTr("%n 项任务", "", page.items.length); color:Desk.muted; px:13 }
                Item { Layout.fillWidth:true }
                Repeater {
                    model:[Desk.blue,Desk.warning,Desk.danger,Desk.teal]
                    Row {
                        required property int index
                        required property color modelData
                        spacing:6
                        Rectangle { anchors.verticalCenter:parent.verticalCenter; width:9; height:9; radius:3; color:parent.modelData }
                        Txt { text:[qsTr("计划内"),qsTr("等待反馈"),qsTr("已逾期"),qsTr("已完成")][parent.index]; px:12; color:Desk.secondary }
                    }
                }
            }
            Item {
                id: grid
                anchors { left:parent.left; leftMargin:page.labelWidth; right:parent.right; rightMargin:1; top:parent.top; topMargin:58; bottom:parent.bottom; bottomMargin:11 }
                readonly property real step: width/page.span
                Repeater {
                    model:page.span
                    Rectangle {
                        id: cell
                        required property int index
                        readonly property string iso:Desk.offset(page.start,index)
                        readonly property bool today:iso===Desk.today
                        readonly property bool weekend:[0,6].includes(Desk.date(iso).getDay())
                        x:Math.round(index*grid.step); width:Math.round((index+1)*grid.step)-x; height:grid.height
                        color:today?Desk.tint(Desk.teal,.085):weekend?Desk.subtle:"transparent"
                        Rectangle { height:parent.height; width:1; color:Desk.edge }
                        Txt {
                            y:7; anchors.horizontalCenter:parent.horizontalCenter; text:Desk.english ? Desk.weekday(cell.iso).slice(0, grid.step<32?1:3) : Desk.weekday(cell.iso).slice(-1)
                            color:cell.today?Desk.teal:Desk.muted; px:grid.step<22?10:12
                        }
                        Rectangle {
                            anchors.horizontalCenter:parent.horizontalCenter; y:26; width:Math.min(26,cell.width-1); height:25; radius:7
                            color:cell.today?Desk.primary:"transparent"
                            Txt {
                                anchors.centerIn:parent; text:Number(cell.iso.slice(-2)); strong:true; px:grid.step<22?10:13
                                color:cell.today?Desk.primaryText:Desk.ink
                            }
                        }
                        Rectangle { visible:cell.today; anchors.horizontalCenter:parent.horizontalCenter; y:58; height:parent.height-y; width:1; color:Desk.tint(Desk.teal,.55) }
                    }
                }
            }
            Rectangle { x:1; y:58; height:1; width:parent.width-2; color:Desk.edge }
            Txt { x:18; y:77; text:qsTr("任务 / 项目"); px:13; strong:true; color:Desk.secondary }
            Txt { x:page.labelWidth-75; y:77; text:qsTr("进度"); px:13; strong:true; color:Desk.secondary }
            Rectangle { x:1; y:115; height:1; width:parent.width-2; color:Desk.edge }
            ListView {
                id: rows
                objectName:"ganttRows"
                anchors { fill:parent; topMargin:116; bottomMargin:11; leftMargin:1; rightMargin:1 }
                clip:true; reuseItems:true; boundsBehavior:Flickable.StopAtBounds
                model:page.items
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: line
                    required property var modelData
                    readonly property var task:modelData
                    readonly property var project:Desk.project(task.projectId)
                    readonly property color tone: task.status==="done"?Desk.teal:Desk.overdue(task)?Desk.danger:task.status==="waiting"?Desk.warning:Desk.blue
                    readonly property string first:page.firstDay(task)
                    readonly property bool scheduled:!!task.dueDate
                    readonly property bool past:scheduled && task.dueDate<page.start
                    readonly property bool future:scheduled && first>page.end
                    readonly property string summary: task.title+"  ·  "+task.progress+"%\n"+first+qsTr("  至  ")+(task.dueDate || qsTr("未设截止日期"))
                    width:rows.width; height:62
                    color:hoveredRow.hovered?Desk.tint(Desk.teal,.05):"transparent"
                    HoverHandler { id:hoveredRow }
                    Rectangle { anchors.bottom:parent.bottom; width:parent.width; height:1; color:Desk.edge }
                    AbstractButton {
                        id:titleButton
                        objectName:"taskRow"+line.task.id
                        width:page.labelWidth-83; height:parent.height
                        hoverEnabled:true; Accessible.name:line.task.title
                        ToolTip.visible:hovered; ToolTip.delay:450; ToolTip.text:line.summary
                        HoverHandler { cursorShape:Qt.PointingHandCursor }
                        onClicked:Desk.edit("task",line.task.id,{})
                        contentItem:Column {
                            leftPadding:17; topPadding:10; spacing:4
                            Txt { width:parent.width-20; text:(line.task.status==="waiting"?qsTr("[等待反馈] "):"")+line.task.title; px:14; strong:true; color:titleButton.hovered || titleButton.visualFocus?Desk.teal:Desk.ink }
                            RowLayout {
                                width:parent.width-20; spacing:6
                                Rectangle { width:7; height:7; radius:4; color:line.project.color }
                                Txt { text:line.project.name; px:12; color:Desk.muted; Layout.maximumWidth:parent.width-65 }
                                Txt { visible:line.scheduled; text:Desk.due(line.task.dueDate); px:12; color:Desk.overdue(line.task)?Desk.danger:Desk.muted }
                                Item { Layout.fillWidth:true }
                            }
                        }
                    }
                    Btn {
                        objectName:"progressTask"+line.task.id
                        x:page.labelWidth-81; width:75; anchors.verticalCenter:parent.verticalCenter
                        kind:"ghost"; tip:qsTr("记录进度"); glyph:"edit"; iconSize:14
                        text:line.task.progress+"%"; px:12; tone:line.tone
                        onClicked:Desk.logProgress(line.task)
                    }
                    Item {
                        x:page.labelWidth-1; width:grid.width; height:parent.height; clip:true
                        Btn {
                            visible:!line.scheduled || line.past || line.future
                            x:line.future ? parent.width-width-12 : 12
                            anchors.verticalCenter:parent.verticalCenter; kind:"link"; px:12; tone:Desk.muted
                            text:!line.scheduled?qsTr("设置截止日期"):line.past?qsTr("定位至 ")+Desk.fmt(line.task.dueDate):qsTr("定位至 ")+Desk.fmt(line.first)
                            glyph:!line.scheduled?"calendar":line.past?"chevron-left":"chevron-right"
                            onClicked: {
                                if (line.scheduled) page.focusDay=line.past?line.task.dueDate:line.first
                                else Desk.edit("task",line.task.id,{})
                            }
                        }
                        AbstractButton {
                            id:bar
                            visible:line.scheduled && !line.past && !line.future
                            readonly property real days:line.scheduled?page.dayNumber(line.task.dueDate)-page.dayNumber(line.first)+1:1
                            readonly property real from:page.dayNumber(line.first)-page.origin
                            readonly property real filled:Math.max(0,Math.min(width,
                                (days*grid.step-2*inset)*line.task.progress/100+Math.min(0,from*grid.step)))
                            readonly property real inset:Math.min(5,grid.step*.13)
                            x:Math.max(0,from*grid.step)+inset
                            width:Math.max(0,Math.min(page.span,from+days)*grid.step-x-inset)
                            anchors.verticalCenter:parent.verticalCenter; height:26
                            hoverEnabled:true; Accessible.name:line.summary
                            ToolTip.visible:hovered; ToolTip.text:line.summary; ToolTip.delay:300
                            HoverHandler { cursorShape:Qt.PointingHandCursor }
                            onClicked:Desk.edit("task",line.task.id,{})
                            background:Rectangle {
                                radius:7; color:Desk.tint(line.tone,bar.hovered?.30:.16)
                                border.color:bar.visualFocus || bar.hovered ? line.tone : Desk.tint(line.tone,.36)
                                Rectangle {
                                    width:bar.filled
                                    height:parent.height; radius:parent.radius; color:line.tone
                                }
                                Icon {
                                    visible:bar.from<0 && bar.width>=14
                                    anchors.left:parent.left; anchors.verticalCenter:parent.verticalCenter
                                    name:"chevron-left"; size:14; color:bar.filled>7?Desk.surface:line.tone
                                }
                                Icon {
                                    visible:bar.from+bar.days>page.span && bar.width>=14
                                    anchors.right:parent.right; anchors.verticalCenter:parent.verticalCenter
                                    name:"chevron-right"; size:14; color:bar.filled>bar.width-7?Desk.surface:line.tone
                                }
                            }
                        }
                    }
                }
            }
            EmptyState {
                visible:!rows.count; anchors.fill:rows; message:qsTr("暂无匹配任务，待开始任务请在工作台查看"); action:qsTr("新建进行中任务"); onCreate:Desk.newTask("doing")
            }
        }
        Txt {
            Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted; px:12
            text:qsTr("点击任务或时间条编辑排期，点击百分比记录进度。实色表示已完成部分，箭头表示排期超出视图。")
        }
    }
}
