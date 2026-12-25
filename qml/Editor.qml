import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Modal {
    id: edit
    objectName: "editor"
    width: Desk.english ? 674 : 588
    padding: 22
    property string kind: "task"
    readonly property bool logging: kind==="progress"
    readonly property bool task: kind==="task" || logging
    readonly property bool profile: kind==="profile"
    readonly property string noun: task?qsTr("任务"):profile?qsTr("个人资料"):qsTr("项目")
    property int key
    property bool sample
    property string colorValue
    property string deadline
    property string plannedStart
    property string logDate
    property bool manualProgress: false
    readonly property bool backdating: !!logDate && logDate<Desk.today
    property string warning
    property int previous: 0
    property string previousStatus: "todo"
    property bool showingHistory: false
    property bool pickingTask: false
    property var selectable: []
    property var history: []
    property var completedTasks: []
    property int predecessorId: 0
    property var originalDefaults: ({})
    readonly property var sourceTask: Desk.taskIndex[predecessorId]
    readonly property var related: {
        if (!showingHistory || !key) return []
        const links=[]
        if (sourceTask) links.push(qsTr("接续自 · ")+sourceTask.title)
        for (const t of Desk.tasks) {
            if (t.predecessorId===key) links.push(qsTr("后续 · ")+t.title+"  "+t.progress+"%")
        }
        return links
    }
    function pickSource(index) {
        const chosen=completedTasks[index]
        const base=chosen || originalDefaults
        const suggested=t=>t ? (qsTr("接续 · ")+t.title.replace(/^(接续|Follow-up) · /,"")).slice(0,180) : ""
        if (!name.text || name.text===suggested(sourceTask)) name.text=suggested(chosen)
        if (!details.text || details.text===sourceTask?.description) details.text=base.description||""
        projectSelect.currentIndex=Math.max(0,projects.findIndex(p=>p.id===base.projectId))
        prioritySelect.currentIndex=Desk.priorities.indexOf(base.priority||"medium")
        predecessorId=chosen?.id || 0
        sourceChoice.currentIndex=index
        warning=""
    }
    readonly property bool form: !showingHistory && !logging
    readonly property int percent: number.acceptableInput ? Number(number.text) : -1
    readonly property bool needsNote: logging || backdating || percent!==previous || Desk.statuses[statusSelect.currentIndex]!==previousStatus
    // Editing a historical note refreshes the task cache. Keep the form's
    // project choices stable so that refresh cannot reset a pending selection.
    property var projects: []
    readonly property var paletteList: profile?Desk.peopleColors:Desk.projectColors
    readonly property bool compact: parent && parent.height<700

    function loadTask(row, target) {
        key=row.id || 0
        logDate=Desk.today
        manualProgress=!!target
        sample=!!row.isDemo
        previous=key ? row.progress : 0
        previousStatus=key ? row.status : "todo"
        const status=target || row.status || "todo"
        statusSelect.currentIndex=Desk.statuses.indexOf(status)
        number.text=String(status==="done" ? 100 : status==="todo" || previous===100 ? 0 : previous)
        name.text=row.title || ""
        history=key ? Desk.db.progressHistory(key,Desk.me.id) : []
        note.clear()
        warning=""
    }
    function chooseLogDate(iso) {
        logDate=iso
        warning=""
        if (manualProgress) return
        const prior=backdating ? history.find(e=>e.at.slice(0,10)<=iso) : null
        number.text=String(backdating ? (prior ? prior.progress : 0) : previous)
        statusSelect.currentIndex=Desk.statuses.indexOf(backdating ? (prior ? prior.status : "todo") : previousStatus)
    }
    function showEditor(type,id,defaults) {
        if (type==="profile" && id!==Desk.me.id) return
        kind=type
        showingHistory=false
        pickingTask=logging && !id
        key=id
        predecessorId=0
        completedTasks=[]
        const row=id ? (task?Desk.taskIndex[id]:profile?Desk.me:Desk.projectIndex[id]) : defaults
        if (!row) return
        warning=""
        sample=!!row.isDemo
        if (task) {
            if (pickingTask) {
                selectable=[{id:0,title:qsTr("选择要更新的任务")},...Desk.tasks.slice().sort(Desk.sortTasks)]
                taskPicker.currentIndex=0
            }
            loadTask(row,defaults.target)
        } else {
            name.text=row.name||""
            role.text=row.role||""
            colorValue=row.color||paletteList[Desk.projects.length%paletteList.length]
        }
        if (!logging) {
            projects=Desk.options(Desk.projects,qsTr("无项目"),"")
            details.text=row.description||""
            deadline=row.dueDate||""
            plannedStart=row.startDate||""
            projectSelect.currentIndex=Math.max(0,projects.findIndex(p=>p.id===row.projectId))
            prioritySelect.currentIndex=Desk.priorities.indexOf(row.priority||"medium")
            if (task && !id) {
                originalDefaults=defaults
                const done=Desk.tasks.filter(t=>t.status==="done")
                done.sort((a,b)=>a.completedAt===b.completedAt ? b.id-a.id : a.completedAt>b.completedAt ? -1 : 1)
                completedTasks=[null,...done]
                pickSource(Math.max(0,completedTasks.findIndex(t=>t?.id===defaults.predecessorId)))
            } else if (task) predecessorId=row.predecessorId||0
        }
        open()
        if (pickingTask) taskPicker.forceActiveFocus()
        else if (logging) note.forceActiveFocus()
        else { name.forceActiveFocus(); name.cursorPosition=name.length }
    }
    function selectStatus(index) {
        manualProgress=true
        statusSelect.currentIndex=index
        if (index===0 || percent<0) number.text="0"
        if (Desk.statuses[index]==="done") number.text="100"
        if ((index===1 || index===2) && percent===100) number.text=String(previous<100?previous:0)
        warning=""
    }
    function syncPercent() {
        manualProgress=true
        if (percent===100) statusSelect.currentIndex=Desk.statuses.indexOf("done")
        else if (percent>=0 && Desk.statuses[statusSelect.currentIndex]!=="waiting")
            statusSelect.currentIndex=percent===0 ? 0 : 1
        warning=""
    }
    function save() {
        if (showingHistory) return
        if (logging && !key) { warning=qsTr("请选择任务"); taskPicker.forceActiveFocus();return }
        if (!logging && !name.text.trim()) {
            warning=profile?qsTr("请填写姓名"):task?qsTr("请填写任务名称"):qsTr("请填写项目名称")
            name.forceActiveFocus()
            return
        }
        const data = {id:key}
        let saved = 0
        if (task) {
            if (percent<0) { warning=qsTr("请输入 0 至 100 的整数"); number.forceActiveFocus();return }
            if (needsNote && !note.text.trim()) {
                warning=qsTr("请填写本次进度说明")
                note.forceActiveFocus()
                return
            }
            if (!logging) {
                data.title=name.text
                data.projectId=projects[projectSelect.currentIndex].id
                if (!key) {
                    data.assigneeId=Desk.me.id
                    data.predecessorId=predecessorId
                }
                data.priority=Desk.priorities[prioritySelect.currentIndex]
                data.startDate=plannedStart
                data.dueDate=deadline
                data.description=details.text
            }
            data.progress=percent
            data.status=Desk.statuses[statusSelect.currentIndex]
            data.progressNote=note.text.trim()
            if (data.progressNote) data.logDate=logDate
            saved=Desk.db.saveTask(data)
        } else if (profile) {
            warning=profileService.editUser(name.text,role.text,colorValue)
            if (warning) return
            saved=Desk.me.id
        } else {
            saved=Desk.db.saveProject({id:key,name:name.text,color:colorValue,dueDate:deadline,description:details.text})
        }
        if (!saved) { warning=Desk.db.lastError; return }
        close()
        Desk.notify(task && backdating ? qsTr("已补录 %1 的进度日志").arg(logDate) : logging?qsTr("进度日志已保存"):key ? qsTr("%1已保存").arg(noun) : qsTr("%1已创建").arg(noun))
    }
    function removeRecord() {
        if (profile || !key || logging) return
        if (!task && Desk.personal.shared[key]) {
            Desk.notify(qsTr("项目中还有个人视图以外的任务，无法删除"))
            return
        }
        const explain=task?qsTr("进度日志和历史报告仍会保留。"):qsTr("项目内的任务将保留，并移至无项目分组。")
        Desk.confirm(qsTr("删除%1").arg(noun),qsTr("确定删除「%1」？").arg(name.text.slice(0,46))+explain,qsTr("删除"),()=>{
            const ok=task?Desk.db.deleteTask(key):Desk.db.deleteProject(key)
            if (ok) {
                if (!task && Desk.projectFilter===key) Desk.projectFilter=-1
                edit.close();Desk.notify(qsTr("%1已删除").arg(noun))
            } else warning=Desk.db.lastError
        })
    }
    onClosed: { history=[]; selectable=[]; completedTasks=[] }
    Connections {
        target: Desk
        function onLogEdited(eventId) {
            if (!edit.visible || !edit.task || !edit.key) return
            edit.history=Desk.db.progressHistory(edit.key,Desk.me.id)
            const current=Desk.taskIndex[edit.key]
            if (!current) return
            // Do not save the former percentage back over a corrected history.
            const untouched=edit.percent===edit.previous &&
                Desk.statuses[statusSelect.currentIndex]===edit.previousStatus
            edit.previous=current.progress
            edit.previousStatus=current.status
            if (edit.backdating) edit.chooseLogDate(edit.logDate)
            else if (untouched) {
                number.text=String(current.progress)
                statusSelect.currentIndex=Desk.statuses.indexOf(current.status)
            }
        }
    }

    contentItem:ColumnLayout {
        spacing:edit.compact?5:10
        RowLayout {
            Layout.fillWidth:true; spacing:9
            Txt { text:edit.showingHistory?qsTr("进度日志"):edit.logging?qsTr("更新进度"):edit.key?qsTr("编辑%1").arg(edit.noun):qsTr("新建%1").arg(edit.noun); px:20; strong:true }
            Txt { visible:edit.sample; text:qsTr("示例数据"); color:Desk.muted; px:12 }
            Item { Layout.fillWidth:true }
            Choice {
                id:sourceChoice; objectName:"predecessorChoice"
                visible:edit.task && edit.form && !edit.key && edit.completedTasks.length>1
                Layout.preferredWidth:310; Layout.preferredHeight:34
                model:edit.completedTasks.map(t=>t?qsTr("接续 · ")+t.title+"  /  "+Desk.project(t.projectId).name:qsTr("独立任务 · 可选择接续已完成任务"))
                onActivated:i=>edit.pickSource(i)
                Accessible.name:qsTr("选择要接续的已完成任务")
            }
            Btn {
                visible:edit.task && edit.form && edit.key && edit.previousStatus==="done"
                objectName:"followUp"; kind:"link"; glyph:"plus"; px:13; implicitHeight:31
                text:qsTr("新建接续任务"); tip:qsTr("保留原任务的完成记录，另建一条关联任务")
                onClicked:{
                    const current=Desk.taskIndex[edit.key]
                    const changed=name.text!==current.title || details.text!==current.description ||
                        edit.deadline!==current.dueDate || edit.plannedStart!==current.startDate ||
                        current.projectId!==edit.projects[projectSelect.currentIndex].id ||
                        current.priority!==Desk.priorities[prioritySelect.currentIndex] ||
                        edit.needsNote || !!note.text.trim()
                    if (changed) Desk.confirm(qsTr("新建接续任务"),qsTr("将放弃当前未保存的修改，使用上次保存的任务信息。"),qsTr("继续"),()=>Desk.followUp(current))
                    else Desk.followUp(current)
                }
            }
            Btn {
                objectName:"viewHistory"
                visible:edit.task && edit.key && !edit.logging
                text:edit.showingHistory?qsTr("返回编辑"):qsTr("查看日志 (")+edit.history.length+")"
                glyph:edit.showingHistory?"chevron-left":"journal"; kind:"link"; px:13; implicitHeight:31
                onClicked:edit.showingHistory=!edit.showingHistory
            }
            Btn { glyph:"close"; tip:qsTr("关闭"); kind:"ghost"; implicitHeight:30; iconSize:21; onClicked:edit.close() }
        }
        RowLayout {
            visible:edit.logging || edit.showingHistory
            Layout.fillWidth:true; spacing:10
            Choice {
                id:taskPicker; objectName:"logTaskPicker"; visible:edit.pickingTask; Layout.fillWidth:true
                model:edit.selectable.map(t=>t.id ? t.title+" · "+Desk.project(t.projectId).name : t.title)
                onActivated:i=>{
                    if (i===currentIndex && edit.selectable[i].id===edit.key) return
                    const candidate=edit.selectable[i]
                    if (note.text.trim() && edit.key) {
                        currentIndex=edit.selectable.findIndex(t=>t.id===edit.key)
                        Desk.confirm(qsTr("切换任务"),qsTr("切换任务会放弃尚未保存的进度说明。"),qsTr("切换"),()=>{
                            taskPicker.currentIndex=i
                            edit.loadTask(candidate,"")
                        })
                    } else edit.loadTask(candidate,"")
                }
            }
            Txt {
                visible:!edit.pickingTask; Layout.fillWidth:true; strong:true; px:15
                text:name.text; color:Desk.secondary
            }
            Txt {
                visible:!!edit.key; color:Desk.teal; px:13
                text:qsTr("当前 ")+Desk.statusNames[Desk.statuses.indexOf(edit.previousStatus)]+"  "+edit.previous+"%"
            }
        }
        ColumnLayout {
            visible:edit.form; spacing:5
            RowLayout {
                Layout.fillWidth:true
                Txt { text:edit.task?qsTr("任务名称"):edit.profile?qsTr("姓名"):qsTr("项目名称"); px:13; strong:true }
                Txt {
                    visible:edit.task && !!edit.sourceTask
                    Layout.fillWidth:true; color:Desk.teal; px:12; horizontalAlignment:Text.AlignRight
                    text:edit.key ? qsTr("接续自 · ")+(edit.sourceTask?.title||"") : qsTr("原任务保留完成记录，接续任务独立计进度")
                }
            }
            Field {
                id:name; objectName:"editName"; Layout.fillWidth:true
                placeholderText:edit.task?qsTr("下一步需要做什么？"):edit.profile?qsTr("输入姓名"):qsTr("为项目命名")
                maximumLength:edit.task?180:60
                onAccepted:edit.save()
            }
        }
        ColumnLayout {
            visible:edit.profile; spacing:6
            Txt { text:qsTr("角色或职位"); px:13; strong:true }
            Field { id:role; Layout.fillWidth:true; maximumLength:80; placeholderText:qsTr("如产品经理、设计师"); onAccepted:edit.save() }
        }
        RowLayout {
            visible:edit.form && !edit.profile; Layout.fillWidth:true; spacing:12
            ColumnLayout {
                visible:edit.task; spacing:5; Layout.fillWidth:true; Layout.preferredWidth:200
                Txt { text:qsTr("所属项目"); px:13; strong:true }
                Choice { id:projectSelect; objectName:"editProject"; model:edit.projects.map(p=>p.name); Layout.fillWidth:true }
            }
            ColumnLayout {
                visible:!edit.task; spacing:5; Layout.fillWidth:true; Layout.preferredWidth:190
                Txt { text:qsTr("截止日期"); px:13; strong:true }
                DateField { objectName:"projectDue"; Layout.fillWidth:true; value:edit.deadline; today:Desk.today; onPicked:iso=>edit.deadline=iso }
            }
            ColumnLayout {
                visible:edit.task; spacing:5; Layout.fillWidth:true; Layout.preferredWidth:130
                Txt { text:qsTr("优先级"); px:13; strong:true }
                Choice { id:prioritySelect; objectName:"editPriority"; model:[qsTr("高优先级"),qsTr("中优先级"),qsTr("低优先级")]; Layout.fillWidth:true }
            }
        }
        RowLayout {
            visible:edit.form && edit.task; spacing:12; Layout.fillWidth:true
            ColumnLayout {
                Layout.fillWidth:true; spacing:4
                Txt { text:qsTr("开始日期"); px:13; strong:true }
                DateField {
                    objectName:"editStartDate"; Layout.fillWidth:true; value:edit.plannedStart
                    text:value ? Desk.fmt(value,qsTr("yyyy年M月d日")) : qsTr("自动 · 创建日")
                    onPicked:iso=>edit.plannedStart=iso
                }
            }
            ColumnLayout {
                Layout.fillWidth:true; spacing:4
                Txt { text:qsTr("截止日期"); px:13; strong:true }
                DateField { objectName:"editDate"; Layout.fillWidth:true; value:edit.deadline; onPicked:iso=>edit.deadline=iso }
            }
        }
        ColumnLayout {
            visible:!edit.task; spacing:9
            Txt { text:edit.profile?qsTr("头像颜色"):qsTr("项目颜色"); px:13; strong:true }
            Row {
                spacing:14
                Repeater {
                    model:edit.paletteList
                    AbstractButton {
                        id:swatch
                        required property string modelData
                        readonly property bool selected:edit.colorValue.toUpperCase()===modelData.toUpperCase()
                        implicitWidth:31; implicitHeight:31
                        hoverEnabled:true
                        Accessible.name:modelData; Accessible.checked:selected
                        HoverHandler { cursorShape:Qt.PointingHandCursor }
                        onClicked:edit.colorValue=modelData
                        background:Rectangle {
                            radius:16; color:swatch.modelData
                            scale:swatch.down ? .95 : swatch.hovered ? 1.08 : 1
                            Behavior on scale { enabled:Desk.motion; NumberAnimation { duration:110; easing.type:Easing.OutCubic } }
                            Rectangle {
                                anchors.fill:parent; anchors.margins:-4; radius:20
                                color:"transparent"; border.color:Desk.teal
                                visible:swatch.visualFocus || swatch.selected
                            }
                            Rectangle {
                                anchors.centerIn:parent; width:20; height:20; radius:10
                                color:Desk.surface; visible:swatch.selected
                                Icon { anchors.centerIn:parent; size:15; name:"check"; color:Desk.ink }
                            }
                        }
                    }
                }
            }
        }
        ColumnLayout {
            visible:edit.form && !edit.profile; spacing:5
            Txt { text:edit.task?qsTr("任务说明"):qsTr("项目描述"); px:13; strong:true }
            ScrollView {
                id:descBox
                Layout.fillWidth:true; Layout.preferredHeight:edit.compact?39:54; clip:true
                contentWidth:availableWidth; ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
                background:Rectangle {
                    radius:8; border.color:details.activeFocus?Desk.teal:Desk.outline; color:Desk.surface
                    Behavior on border.color { enabled:Desk.motion; ColorAnimation { duration:110 } }
                }
                TextArea {
                    id:details; objectName:"taskDescription"; implicitWidth:1; width:descBox.availableWidth; padding:10
                    textFormat:TextEdit.PlainText; wrapMode:TextEdit.Wrap; font.pixelSize:13; selectByMouse:true
                    color:Desk.ink; background:null
                    selectionColor:Desk.soft; selectedTextColor:Desk.ink
                    Txt {
                        x:10; y:10; px:13; text:qsTr("补充目标或备注（选填）")
                        color:Desk.muted; visible:!details.length && !details.preeditText
                    }
                }
            }
        }
        RowLayout {
            visible:edit.task && !edit.showingHistory
            enabled:!edit.logging || !!edit.key
            Layout.fillWidth:true; spacing:16
            ColumnLayout {
                spacing:5; Layout.fillWidth:false; Layout.preferredWidth:170
                Txt { text:qsTr("状态"); px:13; strong:true }
                Choice {
                    id:statusSelect; objectName:"editStatus"; model:Desk.statusNames; Layout.fillWidth:true
                    onActivated:i=>edit.selectStatus(i)
                }
            }
            ColumnLayout {
                spacing:5; Layout.fillWidth:true
                RowLayout {
                    Layout.fillWidth:true
                    Txt { text:edit.backdating?qsTr("当日进度"):qsTr("任务进度"); px:13; strong:true; Layout.fillWidth:true }
                    Txt { visible:!edit.backdating && edit.key && edit.percent>=0 && edit.previous!==edit.percent
                          text:edit.previous+"% → "+edit.percent+"%"; px:13; strong:true; color:Desk.teal }
                }
                RowLayout {
                    spacing:12; Layout.fillWidth:true
                    Slider {
                        id:progress; objectName:"editProgress"; Layout.fillWidth:true; implicitHeight:40
                        readonly property int thumbSize:18
                        hoverEnabled:true; Accessible.name:qsTr("调整任务进度")
                        from:0; to:100; stepSize:1; value:Math.max(0,edit.percent)
                        onMoved:{ number.text=String(Math.round(value)); edit.syncPercent() }
                        // Keep the fill locked to the thumb during manual updates.
                        background:Rectangle {
                            x:progress.leftPadding+progress.thumbSize/2
                            y:(progress.height-height)/2; width:Math.max(0,progress.availableWidth-progress.thumbSize)
                            height:6; radius:3; color:Desk.track
                            Rectangle {
                                height:parent.height; radius:parent.radius; width:progress.position*parent.width
                                x:progress.mirrored ? parent.width-width : 0
                                color:Desk.teal
                            }
                        }
                        handle:Rectangle {
                            width:progress.thumbSize; height:width; radius:width/2; color:Desk.surface; border.color:Desk.teal; border.width:3
                            x:progress.leftPadding+progress.visualPosition*(progress.availableWidth-width); y:(progress.height-height)/2
                            Rectangle {
                                anchors.centerIn:parent; width:32; height:32; radius:16
                                color:Desk.teal
                                opacity:progress.pressed ? .24 : progress.hovered || progress.visualFocus ? .14 : 0
                                Behavior on opacity { enabled:Desk.motion; NumberAnimation { duration:110 } }
                            }
                        }
                    }
                    Field {
                        id:number; objectName:"progressNumber"; Layout.preferredWidth:72
                        horizontalAlignment:TextInput.AlignHCenter; leftPadding:5; rightPadding:22
                        inputMethodHints:Qt.ImhDigitsOnly; validator:IntValidator { bottom:0; top:100; locale:"C" }
                        Accessible.name:qsTr("进度百分比")
                        onTextEdited:edit.syncPercent()
                        onAccepted:note.forceActiveFocus()
                        Txt { anchors.right:parent.right; anchors.rightMargin:10; anchors.verticalCenter:parent.verticalCenter; text:"%"; px:13; color:Desk.muted }
                    }
                }
            }
        }
        ColumnLayout {
            visible:edit.task && !edit.showingHistory
            enabled:!edit.logging || !!edit.key
            spacing:5; Layout.fillWidth:true
            RowLayout {
                spacing:7; Layout.fillWidth:true
                Txt { text:qsTr("本次进度说明"); px:13; strong:true }
                Txt { text:edit.needsNote?qsTr("必填"):qsTr("更新状态或百分比时必填"); color:edit.needsNote?Desk.danger:Desk.muted; px:12 }
                Item { Layout.fillWidth:true }
                Txt { text:edit.backdating?qsTr("补录日期"):qsTr("日志日期"); color:edit.backdating?Desk.teal:Desk.secondary; px:13 }
                DateField {
                    objectName:"newLogDate"; allowEmpty:false; latestDate:Desk.today; value:edit.logDate
                    Layout.preferredHeight:32; Layout.preferredWidth:192
                    onPicked:iso=>edit.chooseLogDate(iso)
                }
            }
            ScrollView {
                id:notes
                Layout.fillWidth:true; Layout.preferredHeight:edit.compact?53:76; clip:true
                contentWidth:availableWidth; ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
                background:Rectangle {
                    radius:8; color:Desk.surface
                    border.color:edit.warning && edit.needsNote && !note.text.trim()?Desk.danger:note.activeFocus?Desk.teal:Desk.outline
                    Behavior on border.color { enabled:Desk.motion; ColorAnimation { duration:110 } }
                }
                TextArea {
                    id:note; objectName:"progressNote"; implicitWidth:1; width:notes.availableWidth; padding:10
                    textFormat:TextEdit.PlainText; wrapMode:TextEdit.Wrap; font.pixelSize:14; selectByMouse:true
                    Accessible.name:qsTr("本次进度说明")
                    color:Desk.ink; background:null
                    onTextChanged:if (text.trim()) edit.warning=""
                    selectionColor:Desk.soft; selectedTextColor:Desk.ink
                    Txt {
                        x:10; y:10; text:qsTr("记录完成的工作、遇到的问题或下一步计划…")
                        color:Desk.muted; visible:!note.length && !note.preeditText
                    }
                }
            }
        }
        ColumnLayout {
            visible:edit.showingHistory || (edit.logging && !!edit.key)
            spacing:3; Layout.fillWidth:true
            Txt { text:qsTr("历史记录  ·  ")+edit.history.length; strong:true; px:13; visible:edit.logging }
            ListView {
                visible:edit.showingHistory && count>0
                objectName:"relatedTasks"; clip:true; model:edit.related
                Layout.fillWidth:true; Layout.preferredHeight:Math.min(count,2)*24
                ScrollBar.vertical:ScrollBar {}
                delegate:Txt {
                    required property string modelData
                    width:ListView.view.width-12; height:24; color:Desk.teal; px:13; text:modelData
                }
            }
            ProgressList {
                id:historyList; compact:true; model:edit.history
                objectName:"taskHistory"; Layout.fillWidth:true
                Layout.preferredHeight:edit.showingHistory?370:edit.compact?150:166
                onModelChanged:positionViewAtBeginning()
            }
        }
        RowLayout {
            visible:!edit.showingHistory
            Layout.fillWidth:true; Layout.topMargin:3; spacing:10
            Btn { visible:edit.key && edit.form && !edit.profile; objectName:"removeRecord"; glyph:"trash"; text:qsTr("删除"); kind:"ghost"; tone:Desk.danger; onClicked:edit.removeRecord() }
            Txt { objectName:"editWarning"; Layout.fillWidth:true; color:Desk.danger; text:edit.warning; px:12 }
            Btn { text:qsTr("取消"); objectName:"cancelEdit"; onClicked:edit.close() }
            Btn {
                text:edit.logging?qsTr("保存日志"):edit.key?qsTr("保存修改"):edit.predecessorId?qsTr("创建接续任务"):qsTr("创建%1").arg(edit.noun)
                kind:"primary"; objectName:"saveEdit"; onClicked:edit.save()
            }
        }
    }
}
