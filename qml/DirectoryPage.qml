pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    readonly property int ungrouped: Desk.info(Desk.stats.projects, 0).count
    readonly property bool compact: height < 610

    RowLayout {
        id: summaryRow
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: page.width < 970 ? 18 : 26 }
        spacing: 15
        Txt {
            text: qsTr("%n 个项目", "", Desk.projects.length)
            strong: true
            px: 17
        }
        Rectangle { implicitWidth: 1; implicitHeight: 16; color: Desk.edge }
        Txt {
            Layout.fillWidth: true
            color: Desk.muted
            text: qsTr("已关联 %n 项任务", "", Desk.tasks.length - page.ungrouped)
        }
        Btn {
            visible: page.ungrouped > 0
            glyph: "inbox"
            kind: "ghost"
            text: qsTr("无项目  ") + page.ungrouped
            onClicked: Desk.go(2, 0)
        }
        Btn {
            objectName: "newProject"
            glyph: "plus"
            kind: "primary"
            text: qsTr("新建项目")
            onClicked: Desk.edit("project", 0, {})
        }
    }

    EmptyState {
        anchors.fill: grid
        visible: !Desk.projects.length
        glyph: "folder"
        message: qsTr("创建第一个项目，集中管理相关任务")
    }

    GridView {
        id: grid
        anchors {
            top: summaryRow.bottom; topMargin: page.compact ? 14 : 20
            left: summaryRow.left; right: summaryRow.right; rightMargin: -16
            bottom: parent.bottom; bottomMargin: 10
        }
        readonly property int columns: Math.max(1, Math.floor(width / 368))
        cellWidth: Math.max(1, Math.floor(width / (columns === 3 && count === 4 ? 2 : columns)))
        cellHeight: page.compact ? 224 : 258
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: Desk.projects
        reuseItems: true
        delegate: Card {
            id: card
            required property var modelData
            readonly property var counts: Desk.info(Desk.stats.projects, modelData.id)
            readonly property string due: modelData.dueDate || ""
            readonly property bool isLate: !!due && due < Desk.today && counts.done < counts.count
            readonly property color accent: Desk.readable(modelData.color)
            readonly property bool highlighted: openTasks.visualFocus || openTasks.hovered
            width: grid.cellWidth - 16
            height: grid.cellHeight - 16
            border.color: openTasks.visualFocus ? Desk.teal : openTasks.hovered ? Desk.tint(accent, .65) : Desk.edge
            Behavior on border.color { enabled: Desk.motion; ColorAnimation { duration: 140 } }

            AbstractButton {
                id: openTasks
                anchors.fill: parent
                hoverEnabled: true
                Accessible.name: qsTr("查看%1的任务").arg(card.modelData.name)
                onClicked: Desk.go(2, card.modelData.id)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }

            ColumnLayout {
                anchors {
                    fill: parent; margins: 20
                    topMargin: page.compact ? 14 : 20
                    bottomMargin: page.compact ? 10 : 13
                }
                spacing: page.compact ? 7 : 11

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 13
                    Rectangle {
                        implicitWidth: 46; implicitHeight: 46; radius: 13
                        color: Desk.tint(card.modelData.color, card.highlighted ? .2 : .12)
                        Behavior on color { enabled: Desk.motion; ColorAnimation { duration: 140 } }
                        Icon {
                            anchors.centerIn: parent
                            name: Desk.projectIcon(card.modelData.id)
                            color: card.accent
                            size: 23
                            scale: card.highlighted ? 1.08 : 1
                            Behavior on scale { enabled: Desk.motion; NumberAnimation { duration: 155; easing.type: Easing.OutCubic } }
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        Txt {
                            Layout.fillWidth: true
                            px: 17
                            strong: true
                            text: card.modelData.name
                        }
                        RowLayout {
                            spacing: 5
                            Layout.fillWidth: true
                            Icon { name: "calendar"; size: 14; color: subtitle.color }
                            Txt {
                                id: subtitle
                                Layout.fillWidth: true
                                px: 13
                                color: card.isLate ? Desk.danger : Desk.muted
                                text: card.due ? qsTr("%1 截止").arg(Desk.due(card.due)) : qsTr("未设截止日期")
                            }
                        }
                    }
                    Btn {
                        glyph: "edit"
                        kind: "ghost"
                        tip: qsTr("编辑项目")
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        onClicked: Desk.edit("project", card.modelData.id, {})
                    }
                }

                Txt {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: card.modelData.description || qsTr("暂无项目描述")
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    px: 13
                    color: Desk.secondary
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    RowLayout {
                        Layout.fillWidth: true
                        Txt { Layout.fillWidth: true; text: qsTr("项目进度"); px: 13; color: Desk.muted }
                        Txt { text: Math.round(progress.value) + "%"; strong: true; color: card.accent }
                    }
                    Meter {
                        id: progress
                        Layout.fillWidth: true
                        value: Desk.percent(card.counts)
                        tone: Desk.dark ? card.accent : card.modelData.color
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Txt {
                        px: 13
                        color: Desk.muted
                        text: qsTr("已完成 %1 / %2 项任务").arg(card.counts.done).arg(card.counts.count)
                    }
                    Txt {
                        Layout.fillWidth: true
                        color: Desk.danger
                        px: 13
                        text: card.counts.late ? card.counts.late + qsTr(" 项逾期") : ""
                    }
                    Btn {
                        Layout.preferredHeight: 30
                        kind: "link"
                        px: 13
                        glyph: "plus"
                        iconSize: 15
                        text: qsTr("新建任务")
                        onClicked: Desk.edit("task", 0, {
                            dueDate: Desk.today,
                            projectId: card.modelData.id,
                            status: "todo"
                        })
                    }
                }
            }
        }
    }
}
