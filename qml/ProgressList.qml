pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: timeline
    property bool compact: false
    property string emptyText: qsTr("还没有进度日志")
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    reuseItems: true
    cacheBuffer: 0
    displayMarginBeginning: 90
    displayMarginEnd: 90
    ScrollBar.vertical: ScrollBar {}
    Connections {
        target: Desk
        function onLogEdited(eventId) {
            if (!timeline.visible) return
            Qt.callLater(timeline.revealEntry,eventId)
        }
    }
    function revealEntry(eventId) {
        const at=model.findIndex(row=>row.id===eventId)
        if (at>=0) positionViewAtIndex(at,ListView.Contain)
    }
    EmptyState {
        anchors.fill: parent
        visible: !timeline.count
        glyph: "journal"
        message: timeline.emptyText
    }
    delegate: Item {
        id: entry
        required property var modelData
        required property int index
        readonly property var task: Desk.taskIndex[modelData.taskId]
        readonly property string day: modelData.at.slice(0,10)
        readonly property string stamp: (day===Desk.today ? qsTr("今天") : day) + "  " + modelData.at.slice(11,16)
        readonly property bool changed: modelData.previousProgress!==modelData.progress
        readonly property color tone: modelData.status==="done"?Desk.teal:modelData.status==="todo"?Desk.secondary:modelData.status==="waiting"?Desk.warning:Desk.blue
        readonly property string statusLabel: Desk.statusNames[Desk.statuses.indexOf(modelData.status)] || ""
        width: timeline.width
        height: details.implicitHeight + (timeline.compact ? 24 : 33)
        objectName: "logEntry"+modelData.id
        HoverHandler { id: hover }
        Rectangle {
            color: Desk.track
            x: 10; width: 2
            y: entry.index===0 ? point.y+5 : 0
            height: (entry.index+1===timeline.count ? point.y+5 : parent.height)-y
        }
        Rectangle {
            id: point
            x: 5; y: timeline.compact ? 17 : 23
            width:12; height:12; radius:6
            color:Desk.surface; border.width:3; border.color:entry.tone
            Rectangle {
                anchors.centerIn:parent
                width:22; height:22; radius:11
                color:Desk.tint(entry.tone,.14); opacity:hover.hovered ? 1 : 0
                Behavior on opacity { enabled:Desk.motion; NumberAnimation { duration:135 } }
            }
        }
        ColumnLayout {
            id: details
            anchors { left:parent.left; leftMargin:30; right:parent.right; rightMargin:12; verticalCenter:parent.verticalCenter }
            spacing: timeline.compact ? 5 : 8
            RowLayout {
                spacing:10; Layout.fillWidth:true
                Txt {
                    visible: !timeline.compact; text:entry.modelData.title
                    Layout.fillWidth:true; strong:true; px:15
                }
                Txt {
                    visible: !timeline.compact && !!entry.modelData.projectName
                    text:entry.modelData.projectName || ""; px:12; color:Desk.muted
                    Layout.maximumWidth:timeline.width*.19
                }
                Txt { text:entry.stamp; color:Desk.muted; px:12; Layout.fillWidth:timeline.compact }
                Rectangle {
                    color:Desk.tint(entry.tone,Desk.dark ? .12 : .08); radius:7
                    implicitWidth:badge.implicitWidth+16; implicitHeight:23
                    Txt {
                        id:badge; anchors.centerIn:parent
                        text:entry.statusLabel+"  "+(entry.changed?entry.modelData.previousProgress+"% → ":"")+entry.modelData.progress+"%"
                        color:entry.tone; px:12; strong:true
                    }
                }
                Btn {
                    objectName:(timeline.compact?"editHistoryLog":"editLog")+entry.modelData.id
                    text:timeline.compact?qsTr("修改"):qsTr("修改日志"); glyph:"edit"; kind:"link"
                    tip:entry.modelData.progressNote?qsTr("修改这条日志"):qsTr("补充进度说明")
                    px:13; iconSize:15; implicitHeight:29
                    onClicked:Desk.editLog(entry.modelData)
                }
                Btn {
                    visible:!timeline.compact && !!entry.task
                    glyph:"plus"; kind:"ghost"; tip:qsTr("新增进度日志"); iconSize:17
                    implicitHeight:29; onClicked:Desk.logProgress(entry.task)
                }
                Btn {
                    objectName:(timeline.compact?"deleteHistoryLog":"deleteLog")+entry.modelData.id
                    glyph:"trash"; kind:"ghost"; tip:qsTr("删除这条日志"); iconSize:16
                    tone:hovered?Desk.danger:Desk.muted; implicitHeight:29
                    onClicked:Desk.confirmLogDeletion(entry.modelData)
                }
            }
            TextEdit {
                font.family:Desk.fontFamily
                Layout.fillWidth:true; Layout.preferredHeight:contentHeight
                text:entry.modelData.progressNote || qsTr("历史记录未填写说明")
                color:entry.modelData.progressNote?Desk.secondary:Desk.muted
                font.pixelSize:timeline.compact ? 13 : 14
                readOnly:true; selectByMouse:true; textFormat:TextEdit.PlainText
                wrapMode:TextEdit.Wrap; selectionColor:Desk.soft; selectedTextColor:Desk.ink
            }
        }
        Rectangle { x:30; width:parent.width-42; height:1; color:Desk.edge; anchors.bottom:parent.bottom }
    }
}
