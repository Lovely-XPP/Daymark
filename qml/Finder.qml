import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Modal {
    id: finder
    width:620; height:470; padding:16
    closePolicy:Popup.CloseOnEscape | Popup.CloseOnPressOutside
    property string query
    readonly property bool searching:visible && !!query
    readonly property var notesByTask:{
        const notes={}
        if (!searching) return notes
        const history=Desk.db.events
        const ownTasks=Desk.taskIndex
        const me=Desk.me.id
        for (let i=history.length-1;i>=0;i--) {
            const event=history[i]
            if (!event.progressNote || event.assigneeId!==me || !ownTasks[event.taskId]) continue
            if (!notes[event.taskId]) notes[event.taskId]=[]
            const text=event.progressNote.replace(/\s+/g," ")
            notes[event.taskId].push({text:text,lower:text.toLowerCase()})
        }
        return notes
    }
    function showSearch() { input.clear(); query=""; open(); input.forceActiveFocus() }
    function noteMatch(id,q) {
        for (const note of notesByTask[id] || []) {
            const at=note.lower.indexOf(q)
            if (at<0) continue
            return at>8 ? "…"+note.text.slice(at-8) : note.text
        }
        return ""
    }
    function search(q) {
        const list=[]
        function match(s) { return s && s.toLowerCase().includes(q) }
        for (const p of Desk.projects)
            if (q && (match(p.name)||match(p.description))) list.push({title:p.name,type:3,id:p.id,hint:qsTr("项目")})
        for (let i=Desk.tasks.length-1;i>=0;i--) {
            const t=Desk.tasks[i]
            const direct=!q || match(t.title) || match(t.description)
            const note=direct?"":noteMatch(t.id,q)
            if (direct || note)
                list.push({title:t.title,type:2,id:t.id,note:note,hint:Desk.project(t.projectId).name+" · "+Desk.due(t.dueDate)})
            if (!q && list.length===20) break
        }
        return list
    }
    function choose(item) {
        if (!item) return
        close()
        if (item.type===3) Desk.go(2,item.id)
        else if (item.note) Desk.logProgress(Desk.taskIndex[item.id])
        else Desk.edit("task",item.id,{})
    }
    Timer { id:debounce; interval:100; onTriggered:finder.query=input.text.trim().toLowerCase() }
    contentItem:ColumnLayout {
        spacing:9
        RowLayout {
            Field {
                id: input; objectName:"findInput"; Layout.fillWidth:true
                leftPadding:38
                Icon {
                    x:12; anchors.verticalCenter:parent.verticalCenter
                    name:"search"; size:17; color:input.activeFocus?Desk.teal:Desk.muted
                }
                placeholderText:qsTr("搜索任务、项目、说明或进度记录…")
                onTextChanged:debounce.restart()
                onAccepted:{
                    debounce.stop()
                    finder.query=input.text.trim().toLowerCase()
                    finder.choose(results.model[Math.max(0,results.currentIndex)])
                }
                Keys.onUpPressed:results.decrementCurrentIndex()
                Keys.onDownPressed:results.incrementCurrentIndex()
            }
            Btn { glyph:"close"; kind:"ghost"; tip:qsTr("关闭搜索"); onClicked:finder.close() }
        }
        RowLayout {
            Layout.fillWidth:true; Layout.leftMargin:8; Layout.rightMargin:8
            Txt { Layout.fillWidth:true; text:finder.query?qsTr("匹配结果  ")+results.count:qsTr("最近创建的任务"); px:12; color:Desk.muted }
            Txt { visible:results.count>0; text:qsTr("↑ ↓ 选择     Enter 打开"); px:12; color:Desk.muted }
        }
        ListView {
            id:results; Layout.fillHeight:true; Layout.fillWidth:true; clip:true
            model:finder.visible?finder.search(finder.query):[]
            onModelChanged:currentIndex=0
            delegate:AbstractButton {
                id:r
                required property var modelData
                width:results.width; height:modelData.note?64:48; hoverEnabled:true
                HoverHandler { cursorShape:Qt.PointingHandCursor }
                background:Rectangle {
                    color:r.ListView.isCurrentItem || r.visualFocus ? Desk.soft : r.hovered ? Desk.hover : "transparent"
                    radius:9
                    Behavior on color { enabled:Desk.motion; ColorAnimation { duration:100 } }
                }
                contentItem:RowLayout {
                    spacing:12
                    Icon { name:Desk.icons[r.modelData.type]; color:Desk.teal; Layout.leftMargin:12 }
                    ColumnLayout {
                        Layout.fillWidth:true; Layout.preferredWidth:1; spacing:3
                        Txt { text:r.modelData.title; Layout.fillWidth:true; maximumLineCount:1 }
                        Txt {
                            visible:!!r.modelData.note
                            text:qsTr("进度记录 · ")+(r.modelData.note || "")
                            color:Desk.muted; px:12; Layout.fillWidth:true; maximumLineCount:1
                        }
                    }
                    Txt { text:r.modelData.hint; color:Desk.muted; px:12; Layout.maximumWidth:175; Layout.rightMargin:14 }
                }
                onClicked:finder.choose(modelData)
            }
            ScrollBar.vertical:ScrollBar {}
            EmptyState { visible:!results.count; anchors.fill:parent; message:qsTr("没有找到匹配的内容"); glyph:"search" }
        }
    }
}
