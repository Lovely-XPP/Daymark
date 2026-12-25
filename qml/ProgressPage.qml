import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    objectName:"journalPage"
    property int range:0
    property var history:[]
    property string query:""
    readonly property var filtered: {
        const start=range===1 ? Desk.today : Desk.monday(Desk.today)
        return history.filter(e => {
            if (range && (e.at.slice(0,10)<start || e.at.slice(0,10)>Desk.today)) return false
            return !query || [e.title,e.projectName,e.progressNote].some(s=>s && s.toLowerCase().includes(query))
        })
    }
    function refresh() { history=Desk.db.progressHistory(0, Desk.me.id) }
    Component.onCompleted:refresh()
    Connections {
        target:Desk.db
        function onChanged() { page.refresh() }
    }
    ColumnLayout {
        anchors.fill:parent; anchors.margins:page.width<970?18:26; spacing:18
        RowLayout {
            Layout.fillWidth:true; spacing:14
            Segments {
                labels:[qsTr("全部"),qsTr("今天"),qsTr("本周")]; selected:page.range
                itemWidth:Desk.english?82:66; testIds:["allLogs","todayLogs","weekLogs"]
                onPicked:i=>page.range=i
            }
            Field {
                id:search; objectName:"logSearch"
                placeholderText:qsTr("搜索任务、项目或进度说明")
                Layout.preferredWidth:Math.min(320,page.width*.33)
                leftPadding:36; rightPadding:30
                Icon { x:12; anchors.verticalCenter:parent.verticalCenter; name:"search"; size:16; color:search.activeFocus?Desk.teal:Desk.muted }
                Btn { visible:!!search.text; kind:"ghost"; glyph:"close"; tip:qsTr("清除"); width:26; height:26; x:parent.width-width-4; anchors.verticalCenter:parent.verticalCenter; onClicked:search.clear() }
                onTextChanged:pending.restart()
                Timer { id:pending; interval:100; onTriggered:page.query=search.text.trim().toLowerCase() }
            }
            Item { Layout.fillWidth:true }
            Btn {
                objectName:"newLog"; text:qsTr("更新进度"); kind:"primary"; glyph:"edit"
                enabled:Desk.tasks.length>0
                onClicked:Desk.edit("progress",0,{})
            }
        }
        Card {
            Layout.fillHeight:true; Layout.fillWidth:true
            ColumnLayout {
                anchors.fill:parent; anchors.margins:22; spacing:0
                RowLayout {
                    Layout.fillWidth:true; Layout.bottomMargin:16; spacing:10
                    Rectangle {
                        implicitWidth:36; implicitHeight:36; color:Desk.soft; radius:10
                        Icon { name:"journal"; color:Desk.teal; anchors.centerIn:parent; size:20 }
                    }
                    Txt { text:qsTr("我的进度记录"); px:17; strong:true }
                    Rectangle {
                        implicitWidth:total.implicitWidth+18; implicitHeight:24; radius:12; color:Desk.subtle
                        Txt { id:total; anchors.centerIn:parent; text:qsTr("共 %n 条", "", records.count); px:12; color:Desk.secondary }
                    }
                    Item { Layout.fillWidth:true }
                    Icon { name:"clock"; size:14; color:Desk.muted }
                    Txt { text:qsTr("按记录时间倒序"); color:Desk.muted; px:12 }
                }
                Rectangle { Layout.fillWidth:true; implicitHeight:1; color:Desk.edge }
                ProgressList {
                    id:records; objectName:"progressTimeline"
                    model:page.filtered; Layout.fillWidth:true; Layout.fillHeight:true
                    emptyText:!Desk.tasks.length && !page.history.length ? qsTr("新建任务后，即可记录进度") : !page.history.length ? qsTr("点击「更新进度」，写下第一条日志") : qsTr("没有匹配的记录")
                }
            }
        }
    }
}
