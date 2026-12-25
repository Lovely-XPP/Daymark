pragma Singleton
import QtQuick

QtObject {
    id: desk
    readonly property bool english: languageService.english
    readonly property string fontFamily: english ? englishFamily : uiFamily
    readonly property var locale: Qt.locale(english ? "en_US" : "zh_CN")
    readonly property var db: workspaceStore
    // During first run previews belong to the form. The database changes only on submission.
    property string preview: ""
    readonly property var themes: [
        { key:"mist", name:qsTr("青岚"), dark:false,
          canvas:"#f1f5f7", surface:"#ffffff", subtle:"#f4f7f9", edge:"#dfe8ec", track:"#e7eef2",
          ink:"#192f3f", secondary:"#435e6c", muted:"#596f7d", teal:"#047762", primary:"#07826f",
          soft:"#ddf4ed", hover:"#edf7f5", sky:"#d9f4ec", hero:"#123e42", detail:"#38625f" },
        { key:"sand", name:qsTr("杏霞"), dark:false,
          canvas:"#f8f3ec", surface:"#fffcf7", subtle:"#f8f1e9", edge:"#ece0d4", track:"#f1e7dc",
          ink:"#392a28", secondary:"#694e44", muted:"#7b6256", teal:"#a94720", primary:"#b64c26",
          soft:"#fce4d3", hover:"#faede1", sky:"#ffebd5", hero:"#622f23", detail:"#784235" },
        { key:"midnight", name:qsTr("星夜"), dark:true,
          canvas:"#101624", surface:"#1b2436", subtle:"#222e45", edge:"#30405a", track:"#334158",
          ink:"#edf2ff", secondary:"#c1cde3", muted:"#9cacc8", teal:"#acbdff", primary:"#a4baff",
          soft:"#303f66", hover:"#263654", sky:"#202e51", hero:"#f2f4ff", detail:"#c1d3fa" },
        { key:"forest", name:qsTr("松影"), dark:true,
          canvas:"#0e1c1d", surface:"#172b2d", subtle:"#203638", edge:"#2a4346", track:"#2e4949",
          ink:"#e7f5ef", secondary:"#b8d3ca", muted:"#97b6b0", teal:"#78dfbd", primary:"#77dab8",
          soft:"#21493f", hover:"#203d3a", sky:"#153e3c", hero:"#effffc", detail:"#abd9cf" }
    ]
    readonly property var theme: themes.find(t=>t.key===(preview || db.themeName)) || themes[0]
    readonly property bool dark: theme.dark
    readonly property bool motion: db.motionEnabled
    readonly property bool backgroundMotion: db.backgroundMotionEnabled
    readonly property color ink: theme.ink
    readonly property color secondary: theme.secondary
    readonly property color muted: theme.muted
    readonly property color edge: theme.edge
    readonly property color teal: theme.teal
    readonly property color canvas: theme.canvas
    readonly property color surface: theme.surface
    readonly property color subtle: theme.subtle
    readonly property color hover: theme.hover
    readonly property color soft: theme.soft
    readonly property color primary: theme.primary
    readonly property color primaryText: dark ? canvas : "#ffffff"
    readonly property color track: theme.track
    readonly property color outline: Qt.tint(surface,tint(muted,.37))
    readonly property color danger: dark ? "#ff978a" : "#bd403c"
    readonly property color warning: dark ? "#ffc580" : "#9d5b08"
    readonly property color blue: dark ? "#89c4ff" : "#3b69c4"
    readonly property color violet: dark ? "#cdadff" : "#7652b6"
    function readable(c: color): color {
        // User-selected project colors are also used as labels over tinted chips.
        const y = .2126*c.r + .7152*c.g + .0722*c.b
        if (dark && y<.73) return Qt.tint(c,tint("#ffffff",(.73-y)/(1-y)))
        if (!dark && y>.40) return Qt.tint(c,tint("#000000",1-.4/y))
        return c
    }
    function appearance(key, animate, scenery) {
        if (db.setAppearance(key,animate,scenery)) return true
        notify(db.lastError)
        return false
    }
    readonly property var reports: reportService
    // This desktop workspace's owner is the original built-in profile.
    readonly property var me: db.members.find(m => m.id === 1)
    readonly property var personal: {
        const rows = [], shared = {}, owned = {}
        for (const task of db.tasks) {
            if (task.assigneeId === me.id) {
                rows.push(task)
                owned[task.projectId] = true
            } else shared[task.projectId] = true
        }
        // Projects in the original schema have no owner. Keep empty projects
        // available, but hide projects with tasks assigned exclusively elsewhere.
        return { tasks:rows, shared:shared, projects:db.projects.filter(p => !shared[p.id] || owned[p.id]) }
    }
    readonly property var projects: personal.projects
    readonly property var tasks: personal.tasks
    readonly property var projectIndex: indexById(projects)
    readonly property var taskIndex: indexById(tasks)
    readonly property var stats: groupTasks(tasks)
    readonly property var trends: { const data = tasks; return db.trends(today,me.id) }
    readonly property var titles: [qsTr("工作台"), qsTr("任务甘特图"), qsTr("任务管理"), qsTr("项目管理"), qsTr("进度日志"), qsTr("工作报告"), qsTr("设置")]
    readonly property var icons: ["grid", "gantt", "tasks", "folder", "journal", "report", "settings"]
    readonly property var statuses: ["todo", "doing", "waiting", "done"]
    readonly property var statusNames: [qsTr("待开始"), qsTr("进行中"), qsTr("等待反馈"), qsTr("已完成")]
    readonly property var priorities: ["high", "medium", "low"]
    readonly property var prioNames: [qsTr("高"), qsTr("中"), qsTr("低")]
    readonly property var prioColors: [danger,warning,blue]
    readonly property var projectColors: ["#0EAA90","#6379DE","#EC9955","#B17BD7","#EE7181","#559EBF","#859342","#417593"]
    readonly property var peopleColors: ["#D6EAE7","#DBE5FF","#F9E4CC","#F2DEF8","#FADADC","#D3EEF8","#E8EFCE","#D6E0E6"]
    property date now: new Date()
    readonly property string today: iso(now)
    property Timer clock: Timer { interval: 30000; running: true; repeat: true; onTriggered: desk.now = new Date() }
    property int page: 0
    property int projectFilter: -1
    property int statusFilter: 0
    property int priorityFilter: -1
    property bool board: false
    property var drafts: ({})
    property var pendingDrafts: ({})
    property Timer draftTimer: Timer { interval:400; onTriggered:desk.flushDrafts() }
    function updateDraft(key, original, text) {
        pendingDrafts[key]={original:original,text:text}
        draftTimer.restart()
    }
    function loadDraft(key) {
        const value=pendingDrafts[key] || db.reportDraft(key)
        return value.text!==undefined && value.text!==value.original ? value : undefined
    }
    function flushDrafts() {
        for (const key of Object.keys(pendingDrafts)) {
            const value=pendingDrafts[key]
            if (db.saveDraft(key,value.original,value.text)) delete pendingDrafts[key]
            else { notify(qsTr("报告草稿未保存，")+db.lastError); return false }
        }
        return true
    }
    function canExport(url) {
        if (!profileService.isWorkspaceFile(url)) return true
        notify(qsTr("不能覆盖用户的工作区文件，请另选保存位置。"))
        return false
    }
    signal edit(string kind, int key, var defaults)
    signal chooseUser()
    signal managePassword(bool remove)
    signal confirm(string title, string message, string action, var callback)
    signal notify(string message)
    signal editLog(var record)
    signal logEdited(int eventId)
    function confirmLogDeletion(entry, after) {
        // Keep a copy, as the timeline delegate can be recycled before confirmation.
        const record=Object.assign({},entry)
        const title=record.title.length>36 ? record.title.slice(0,36)+"…" : record.title
        const snippet=(record.progressNote || qsTr("历史记录未填写说明")).replace(/\s+/g," ")
        const summary=record.at.slice(0,16).replace("T","  ")+"  ·  "+record.progress+"%\n"
            +title+"\n"+(snippet.length>60 ? snippet.slice(0,60)+"…" : snippet)
        confirm(qsTr("删除这条进度日志？"),summary+qsTr("\n\n删除后将重新计算任务进度和日报、周报。此操作无法撤销。"),qsTr("确认删除"),()=>{
            if (!db.deleteProgressLog(record)) { notify(db.lastError); return }
            if (after) after()
            logEdited(record.id)
            notify(qsTr("已删除这条日志，任务进度已重新计算"))
        })
    }
    signal find()
    function indexById(rows) {
        const index = {}
        for (const row of rows) index[row.id] = row
        return index
    }
    function inToday(t) { return t.status==="doing" || t.status==="waiting" }
    function groupTasks(rows) {
        const out = {projects:{},todayTasks:[],notStarted:[],pending:[],late:[],doing:0,waiting:0,done:0}
        function count(map,key,t) {
            let entry = map[key] || (map[key] = {count:0,done:0,sum:0,active:0,late:0})
            entry.count++; entry.sum += t.progress
            if (t.status === "done") entry.done++
            if (t.status === "doing") entry.active++
            if (overdue(t)) entry.late++
        }
        for (const t of rows) {
            count(out.projects,t.projectId,t)
            if (t.status!=="done") {
                if (inToday(t)) out.todayTasks.push(t)
                else if (t.status==="todo") out.notStarted.push(t)
                if (t.dueDate===today) out.pending.push(t)
            }
            if (overdue(t)) out.late.push(t)
            if (t.status === "doing") out.doing++
            if (t.status === "waiting") out.waiting++
            if (t.status === "done") out.done++
        }
        out.todayTasks.sort(sortOpen)
        out.notStarted.sort(sortOpen)
        out.pending.sort(sortOpen)
        out.late.sort(sortTasks)
        return out
    }
    function info(map,key) { return map[key] || {count:0,done:0,sum:0,active:0,late:0} }
    function percent(entry) { return entry.count ? Math.round(entry.sum / entry.count) : 0 }
    function project(id) { return projectIndex[id] || {id:0,name:qsTr("无项目"),color:"#8694a6"} }
    function latestNote(id) { return taskIndex[id]?.latestProgressNote || "" }
    function logProgress(t, targetStatus="") {
        if (t && taskIndex[t.id]) edit("progress", t.id, {target:targetStatus})
    }
    function projectIcon(id) { return ["layers","phone","pen","trend","folder"][(id-1)%5] || "folder" }
    function tint(v: color,alpha: real): color { return Qt.rgba(v.r,v.g,v.b,alpha) }
    function iso(d) { return Qt.formatDate(d,"yyyy-MM-dd") }
    function date(isoDate) { return new Date(isoDate+"T12:00:00") }
    function offset(d,n) { const v=date(d); v.setDate(v.getDate()+n); return iso(v) }
    function monday(d) { return offset(d,-((date(d).getDay()+6)%7)) }
    function fmt(d,pattern) { return d ? date(d).toLocaleDateString(locale, pattern || qsTr("M月d日")) : qsTr("无日期") }
    function weekday(d) { return date(d).toLocaleDateString(locale, "dddd") }
    function due(d) { return !d ? qsTr("无日期") : d===today ? qsTr("今天") : d===offset(today,1) ? qsTr("明天") : fmt(d,d.substring(0,4)===today.substring(0,4)?qsTr("M月d日"):english?"MMM d, yyyy":"yy/MM/dd") }
    function overdue(t) { return !!t.dueDate && t.dueDate<today && t.status!=="done" }
    function sortOpen(a,b) {
        const rank=priorities.indexOf(a.priority)-priorities.indexOf(b.priority)
        if (rank) return rank
        const first=a.dueDate || "9999-12-32", second=b.dueDate || "9999-12-32"
        return first===second ? b.id-a.id : (first<second?-1:1)
    }
    function sortTasks(a,b) {
        const closed = Number(a.status==="done")-Number(b.status==="done")
        if (closed) return closed
        const d1=a.dueDate||"9999", d2=b.dueDate||"9999"
        return d1===d2 ? priorities.indexOf(a.priority)-priorities.indexOf(b.priority) || b.id-a.id : (d1<d2?-1:1)
    }
    function go(p, projectId=-1, filter=0) {
        projectFilter=projectId; statusFilter=filter; priorityFilter=-1
        if (p===2 && (filter || projectId>=0)) board=false
        page=p
    }
    function newTask(state="todo") {
        edit("task",0,{dueDate:today,projectId:(page===1 || page===2) && projectFilter>=0?projectFilter:0,status:state})
    }
    function followUp(t) {
        if (t && t.status==="done") edit("task",0,{predecessorId:t.id,status:"todo",dueDate:today})
    }
    function toggle(t) {
        logProgress(t,t.status==="done"?"todo":"done")
    }
    function options(rows,empty,all) {
        let list = []
        if (all) list.push({id:-1,name:all})
        if (empty) list.push({id:0,name:empty})
        for (const item of rows) list.push({id:item.id,name:item.name})
        return list
    }
}
