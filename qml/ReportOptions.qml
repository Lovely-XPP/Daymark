pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Card {
    id: panel

    required property var options
    required property bool isDefault
    signal selected(string key, var value)
    signal reset()

    readonly property bool dense: height < 510
    readonly property bool tight: height < 435
    readonly property var templates: [
        {style: "classic", testId: "reportClassic", title: qsTr("经典模板"), glyph: "list",
         description: qsTr("分段展示完成事项、工作进展和计划")},
        {style: "progress", testId: "reportProgress", title: qsTr("按进度"), glyph: "trend",
         description: qsTr("按状态分组，组内按进度从高到低排列")},
        {style: "project", testId: "reportProject", title: qsTr("按项目"), glyph: "folder",
         description: qsTr("按项目归类，未分配项目的任务单列")},
        {style: "date", testId: "reportDateStyle", title: qsTr("按日期"), glyph: "calendar",
         description: qsTr("逐日汇总任务变更与进度日志")}
    ]
    readonly property var fields: [
        {key: "onlyCompleted", title: qsTr("仅显示完成")},
        {key: "showSummary", title: qsTr("统计摘要")},
        {key: "showProgress", title: qsTr("显示进度")},
        {key: "showDates", title: qsTr("显示日期")},
        {key: "showNotes", title: qsTr("进度说明")},
        {key: "showProject", title: qsTr("显示项目")},
        {key: "showPlan", title: qsTr("后续计划")},
        {key: "showOverdue", title: qsTr("逾期事项")}
    ]

    ColumnLayout {
        anchors { fill: parent; margins: panel.dense ? 16 : 18 }
        spacing: panel.tight ? 8 : panel.dense ? 10 : 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Icon { name: "layers"; size: 18; color: Desk.teal }
            Txt { text: qsTr("报告模板"); strong: true; px: 16; Layout.fillWidth: true }
            Btn {
                objectName: "reportReset"
                kind: "link"
                text: qsTr("恢复默认")
                px: 12
                implicitHeight: 28
                enabled: !panel.isDefault
                onClicked: panel.reset()
            }
        }

        GridLayout {
            columns: 2
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: panel.dense ? 100 : Math.min(202, Math.round(panel.height * .30))
            rowSpacing: 8
            columnSpacing: 8
            Repeater {
                model: panel.templates
                AbstractButton {
                    id: tile
                    required property var modelData
                    readonly property bool value: panel.options.style === modelData.style
                    objectName: modelData.testId
                    text: modelData.title
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    padding: 0
                    hoverEnabled: true
                    Accessible.role: Accessible.RadioButton
                    Accessible.checked: value
                    Accessible.description: modelData.description
                    onClicked: if (!value) panel.selected("style", modelData.style)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    scale: down && Desk.motion ? .97 : 1
                    Behavior on scale {
                        enabled: Desk.motion
                        ScaleAnimator { duration: 95; easing.type: Easing.OutCubic }
                    }
                    background: Rectangle {
                        radius: 10
                        color: tile.value ? Desk.soft : tile.hovered ? Desk.hover : Desk.surface
                        border.color: tile.value || tile.visualFocus ? Desk.teal : tile.hovered ? Desk.outline : Desk.edge
                        border.width: tile.visualFocus ? 2 : 1
                        Behavior on color { enabled: Desk.motion; ColorAnimation { duration: 125 } }
                        Behavior on border.color { enabled: Desk.motion; ColorAnimation { duration: 125 } }
                        Rectangle {
                            visible: !panel.dense
                            anchors { top: parent.top; right: parent.right; margins: 7 }
                            width: 15
                            height: 15
                            radius: 8
                            color: Desk.primary
                            opacity: tile.value ? 1 : 0
                            Behavior on opacity { enabled: Desk.motion; OpacityAnimator { duration: 110 } }
                            Icon { anchors.centerIn: parent; name: "check"; size: 12; color: Desk.primaryText }
                        }
                    }
                    contentItem: Item {
                        GridLayout {
                            anchors.centerIn: parent
                            columns: panel.dense ? 2 : 1
                            rowSpacing: 6
                            columnSpacing: 6
                            Icon {
                                Layout.alignment: Qt.AlignCenter
                                name: tile.modelData.glyph
                                size: panel.dense ? 17 : 22
                                color: tile.value || tile.hovered ? Desk.teal : Desk.secondary
                            }
                            Txt {
                                Layout.alignment: Qt.AlignCenter
                                text: tile.text
                                px: 13
                                strong: tile.value
                                color: tile.value ? Desk.teal : Desk.ink
                            }
                        }
                    }
                }
            }
        }
        Txt {
            Layout.fillWidth: true
            color: Desk.muted
            px: 12
            wrapMode: Text.Wrap
            text: panel.templates.find(t => t.style === panel.options.style).description
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Desk.edge }
        Txt { text: qsTr("显示内容"); strong: true; px: 15 }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: panel.dense ? 136 : Math.min(188, Math.round(panel.height * .29))
            columns: 2
            columnSpacing: 8
            rowSpacing: 2
            Repeater {
                model: panel.fields
                AbstractButton {
                    id: field
                    required property var modelData
                    readonly property string key: modelData.key
                    // A disabled choice retains its preference for when the filter is removed.
                    readonly property bool fixedProject: key === "showProject" && panel.options.style === "project"
                    readonly property bool filtered: panel.options.onlyCompleted
                                                     && (key === "showPlan" || key === "showOverdue")
                    readonly property bool value: fixedProject || (!filtered && panel.options[key])
                    objectName: "report" + key[0].toUpperCase() + key.slice(1)
                    text: modelData.title
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    padding: 0
                    hoverEnabled: true
                    enabled: !fixedProject && !filtered
                    opacity: enabled ? 1 : .52
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: value
                    onClicked: panel.selected(key, !value)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle {
                        radius: 8
                        color: field.hovered ? Desk.hover : "transparent"
                        border.color: field.visualFocus ? Desk.teal : "transparent"
                        Behavior on color { enabled: Desk.motion; ColorAnimation { duration: 100 } }
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        Rectangle {
                            Layout.leftMargin: 5
                            implicitWidth: 17
                            implicitHeight: 17
                            radius: 5
                            color: field.value ? Desk.primary : Desk.surface
                            border.color: field.value ? Desk.primary : field.hovered ? Desk.teal : Desk.outline
                            Behavior on color { enabled: Desk.motion; ColorAnimation { duration: 100 } }
                            Icon {
                                anchors.centerIn: parent
                                name: "check"
                                size: 14
                                color: Desk.primaryText
                                scale: field.value ? 1 : 0
                                Behavior on scale {
                                    enabled: Desk.motion
                                    ScaleAnimator { duration: 130; easing.type: Easing.OutCubic }
                                }
                            }
                        }
                        Txt { Layout.fillWidth: true; text: field.text; px: 13 }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
        Txt {
            visible: !panel.tight
            Layout.fillWidth: true
            color: Desk.muted
            px: 12
            wrapMode: Text.Wrap
            text: panel.options.onlyCompleted ? qsTr("仅保留本期完成且期末仍完成的任务")
                : panel.options.style === "project" ? qsTr("按项目分组时，项目名称始终显示")
                : panel.options.style === "date" && !panel.options.showDates ? qsTr("日期已隐藏，分组标题仅显示星期")
                : qsTr("日报和周报分别记住模板和勾选项")
        }
    }
}
