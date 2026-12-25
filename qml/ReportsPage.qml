pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: page
    objectName: "reportsPage"

    property bool weekly: false
    property string selectedDate: Desk.today
    readonly property bool compact: width < 850 || height < 480
    readonly property var defaults: ({
        style: "classic", onlyCompleted: false, showProgress: false, showDates: false,
        showNotes: true, showProject: false, showSummary: false, showPlan: false, showOverdue: false
    })
    property var dailyOptions: defaults
    property var weeklyOptions: defaults
    readonly property var options: weekly ? weeklyOptions : dailyOptions
    readonly property string styleTitle: ({
        classic: qsTr("经典模板"), progress: qsTr("按进度"), project: qsTr("按项目"), date: qsTr("按日期")
    })[options.style]
    // Keep in sync with the flag order in Store. Existing classic drafts keep their original keys.
    readonly property int mask: (options.onlyCompleted ? 1 : 0) | (options.showProgress ? 2 : 0)
        | (options.showDates ? 4 : 0) | (options.showNotes ? 8 : 0) | (options.showProject ? 16 : 0)
        | (options.showSummary ? 32 : 0) | (options.showPlan ? 64 : 0) | (options.showOverdue ? 128 : 0)
    readonly property bool isDefault: options.style === "classic" && mask === 8
    // Draft identity is independent from which combination is the current default.
    readonly property bool legacyDraftKey: options.style === "classic" && mask === 254
    // Zero selects a workspace-wide report in the service. Never use it for personal drafts.
    readonly property int memberId: Desk.me.id || 1
    readonly property string periodStart: weekly ? Desk.monday(selectedDate) : selectedDate
    readonly property string periodEnd: weekly ? Desk.offset(periodStart, 6) : selectedDate
    readonly property string reportKey: (weekly ? "week/" : "day/") + periodStart + "/" + memberId
        + (legacyDraftKey ? "" : "/" + options.style + "/" + mask)
    readonly property string reportTitle: weekly ? qsTr("工作周报") : qsTr("工作日报")
    readonly property string period: Desk.fmt(periodStart, qsTr("yyyy年M月d日"))
        + (weekly ? qsTr(" 至 ") + Desk.fmt(periodEnd, periodStart.slice(0, 4) === periodEnd.slice(0, 4)
                                       ? qsTr("M月d日") : qsTr("yyyy年M月d日"))
                  : "  " + Desk.weekday(selectedDate))
    property bool ready: false
    property bool loading: false
    property string loadedKey
    property string original
    property bool edited: false
    property bool sourceChanged: false
    property bool editing: false

    function changeOptions(next) {
        if (!Desk.db.setReportOptions(weekly, next)) {
            Desk.notify(Desk.db.lastError)
            return
        }
        if (weekly) weeklyOptions = next
        else dailyOptions = next
    }

    function loadReport(force) {
        if (!ready) return
        const key = reportKey
        const saved = force ? undefined : Desk.loadDraft(key)
        const generated = Desk.reports.generateWithOptions(
            Desk.tasks, Desk.projects, Desk.db.members, Desk.db.events, selectedDate, weekly, memberId, options)
        sourceChanged = !!saved && saved.original !== generated
        if (saved && loadedKey === key) return
        loading = true
        original = saved ? saved.original : generated
        editor.text = saved ? saved.text : original
        editor.cursorPosition = 0
        if (force) Desk.updateDraft(key, original, original)
        edited = !!saved
        loadedKey = key
        loading = false
    }

    function refresh() {
        loadReport(false)
    }

    function regenerate() {
        loadReport(true)
        Desk.notify(qsTr("已按最新任务记录生成") + reportTitle)
    }

    Component.onCompleted: {
        dailyOptions = Object.assign({}, defaults, Desk.db.reportOptions(false))
        weeklyOptions = Object.assign({}, defaults, Desk.db.reportOptions(true))
        const previous = Desk.drafts.reportSelection
        if (previous) {
            weekly = previous.weekly
            if (previous.date !== Desk.today) selectedDate = previous.date
        }
        ready = true
        loadReport(false)
    }
    // Period, template and flags can change together when switching between day and week.
    onReportKeyChanged: if (ready) Qt.callLater(page.refresh)
    onCompactChanged: if (!compact) settingsPopup.close()
    onSelectedDateChanged: if (ready) rememberSelection()
    onWeeklyChanged: if (ready) rememberSelection()
    function rememberSelection() {
        Desk.drafts.reportSelection = {weekly: weekly, date: selectedDate}
    }
    Connections {
        target: Desk.db
        function onChanged() { Qt.callLater(page.refresh) }
    }
    Connections {
        target: Desk
        function onEnglishChanged() { Qt.callLater(page.refresh) }
        function onTodayChanged() { Qt.callLater(page.refresh) }
    }

    ColumnLayout {
        anchors { fill: parent; margins: page.width < 970 || page.height < 560 ? 16 : 22 }
        spacing: page.height < 560 ? 14 : 18

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Segments {
                Layout.preferredHeight: 40
                labels: [qsTr("日报"), qsTr("周报")]
                testIds: ["reportDaily", "reportWeekly"]
                selected: page.weekly ? 1 : 0
                onPicked: position => page.weekly = position === 1
            }
            DateField {
                objectName: "reportDate"
                // Keep a full date visible even with full-width fallback digits.
                implicitWidth: Desk.english && page.width < 900 ? 174 : 214
                allowEmpty: false
                today: Desk.today
                value: page.selectedDate
                onPicked: iso => page.selectedDate = iso
            }
            Item { Layout.fillWidth: true }
            Btn {
                objectName: "reportRegenerate"
                glyph: "refresh"
                text: qsTr("重新生成")
                onClicked: {
                    if (page.edited)
                        Desk.confirm(qsTr("重新生成%1").arg(page.reportTitle),
                                     qsTr("重新生成会覆盖当前模板和选项下的手动修改。需要保留时，请先导出当前内容。"),
                                     qsTr("重新生成"), page.regenerate)
                    else
                        page.regenerate()
                }
            }
            Btn {
                objectName: "reportCopy"
                glyph: "copy"
                text: page.width < (Desk.english ? 865 : 800) ? qsTr("复制") : qsTr("复制全文")
                tip: page.width < (Desk.english ? 865 : 800) ? qsTr("复制全文") : ""
                enabled: editor.length > 0
                onClicked: {
                    Desk.reports.copy(editor.text)
                    Desk.notify(qsTr("报告已复制"))
                }
            }
            Btn {
                objectName: "reportExport"
                kind: "primary"
                glyph: "download"
                text: page.width < (Desk.english ? 960 : 885) ? qsTr("导出") : qsTr("导出 Markdown")
                tip: page.width < (Desk.english ? 960 : 885) ? qsTr("导出 Markdown") : ""
                enabled: editor.length > 0
                onClicked: {
                    const folder = StandardPaths.writableLocation(StandardPaths.DocumentsLocation)
                    const name = "-" + encodeURIComponent(Desk.me.name.replace(/[\\/<>:"|?*]/g, "_"))
                    const suffix = page.isDefault ? "" : "-" + page.styleTitle
                                 + (page.options.onlyCompleted ? qsTr("-仅完成") : "")
                    saveDialog.contents = editor.text
                    saveDialog.selectedFile = folder + "/" + page.reportTitle + name + "-" + page.periodStart + suffix + ".md"
                    saveDialog.open()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            Card {
                id: documentCard
                Layout.fillWidth: true
                Layout.fillHeight: true

                RowLayout {
                    id: heading
                    anchors { top: parent.top; left: parent.left; right: parent.right; margins: 22; topMargin: 18 }
                    spacing: 12
                    Rectangle {
                        implicitWidth: 42
                        implicitHeight: 42
                        radius: 11
                        color: Desk.soft
                        Icon { anchors.centerIn: parent; name: "report"; color: Desk.teal; size: 22 }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        RowLayout {
                            spacing: 10
                            Txt { text: page.reportTitle; strong: true; px: 16 }
                            Rectangle {
                                implicitWidth: templateLabel.implicitWidth + 16
                                implicitHeight: 22
                                radius: 6
                                color: Desk.soft
                                Txt {
                                    id: templateLabel
                                    anchors.centerIn: parent
                                    text: page.styleTitle + (page.options.onlyCompleted ? qsTr(" · 仅完成") : "")
                                    px: 12
                                    color: Desk.teal
                                }
                            }
                        }
                        Txt { Layout.fillWidth:true; text: page.period; color: Desk.muted; px: 13 }
                    }
                    Btn {
                        objectName: "reportSettings"
                        visible: page.compact
                        glyph: "layers"
                        text: qsTr("模板与内容")
                        onClicked: settingsPopup.open()
                    }
                    Btn {
                        objectName: "toggleEditing"
                        glyph: page.editing ? "report" : "edit"
                        text: page.editing ? qsTr("预览") : qsTr("编辑")
                        onClicked: {
                            page.editing = !page.editing
                            if (page.editing) editor.forceActiveFocus()
                        }
                    }
                }
                Rectangle {
                    id: topLine
                    anchors { left: parent.left; right: parent.right; top: heading.bottom; topMargin: 18 }
                    height: 1
                    color: Desk.edge
                }
                Flickable {
                    id: preview
                    visible: !page.editing
                    anchors.fill: scroll
                    contentWidth: width
                    contentHeight: formatted.implicitHeight + 42
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    ScrollBar.vertical: ScrollBar {}
                    onVisibleChanged: if (visible) contentY = 0
                    Text {
                        id: formatted
                        font.family: Desk.fontFamily
                        // Long paragraphs are easier to scan when the reading column is bounded.
                        x: Math.round((preview.width - width) / 2)
                        y: 14; width: Math.min(920, preview.width - 52)
                        font.pixelSize: 15
                        color: Desk.ink
                        linkColor: Desk.teal
                        lineHeight: 1.44
                        wrapMode: Text.Wrap
                        textFormat: Text.MarkdownText
                        text: preview.visible ? editor.text : ""
                        onTextChanged: preview.contentY = 0
                    }
                }
                ScrollView {
                    id: scroll
                    visible: page.editing
                    anchors {
                        left: parent.left; right: parent.right; top: topLine.bottom; bottom: bottomLine.top
                        leftMargin: 2; rightMargin: 2
                    }
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                    TextArea {
                        id: editor
                        objectName: "reportEditor"
                        Accessible.name: qsTr("可编辑的报告正文")
                        implicitWidth: 1
                        width: scroll.availableWidth
                        padding: 20
                        font.pixelSize: 15
                        color: Desk.ink
                        selectionColor: Desk.soft
                        selectedTextColor: Desk.ink
                        wrapMode: TextEdit.Wrap
                        textFormat: TextEdit.PlainText
                        selectByMouse: true
                        Txt {
                            x: 20; y: 20; visible: editor.length === 0
                            color: Desk.muted
                            text: qsTr("输入报告正文，或点击「重新生成」从任务记录生成报告")
                        }
                        background: null
                        onTextChanged: {
                            if (!page.ready || page.loading) return
                            page.edited = text !== page.original
                            Desk.updateDraft(page.loadedKey, page.original, text)
                        }
                    }
                }
                Rectangle {
                    id: bottomLine
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: 48 }
                    height: 1
                    color: Desk.edge
                }
                RowLayout {
                    anchors {
                        left: parent.left; leftMargin: 22; right: parent.right; rightMargin: 22
                        top: bottomLine.bottom; bottom: parent.bottom
                    }
                    spacing: 8
                    Icon { name: "edit"; color: page.edited ? Desk.teal : Desk.muted; size: 15 }
                    Txt {
                        Layout.fillWidth: true
                        text: page.sourceChanged ? qsTr("数据已变化 · 保留手写草稿，点击「重新生成」更新")
                            : page.edited ? qsTr("手动草稿 · 按模板和选项自动保存到本地") : qsTr("根据我的任务和进展记录自动生成")
                        color: page.sourceChanged ? Desk.warning : page.edited ? Desk.teal : Desk.muted
                        px: 13
                    }
                    Txt {
                        text: (documentCard.width < 620 ? "" : "Markdown  ·  ") + editor.length + qsTr(" 字符")
                        color: Desk.muted
                        px: 13
                    }
                }
            }

            Loader {
                active: !page.compact
                visible: active
                Layout.preferredWidth: page.width < 1040 ? 278 : 308
                Layout.fillHeight: true
                sourceComponent: optionsComponent
            }
        }
    }

    Component {
        id: optionsComponent
        ReportOptions {
            options: page.options
            isDefault: page.isDefault
            border.color: page.compact ? Desk.outline : Desk.edge
            onSelected: (key, value) => {
                const next = Object.assign({}, page.options)
                next[key] = value
                page.changeOptions(next)
            }
            onReset: page.changeOptions(page.defaults)
        }
    }

    Popup {
        id: settingsPopup
        // Anchor to the report area so the window controls remain reachable.
        parent: page
        x: page.width - width - 16
        y: 16
        width: 320
        height: Math.min(564, page.height - 32)
        padding: 0
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: null
        contentItem: Loader {
            active: settingsPopup.visible
            sourceComponent: optionsComponent
        }
    }

    FileDialog {
        id: saveDialog
        objectName: "reportDialog"
        property string contents
        title: qsTr("导出%1").arg(page.reportTitle)
        fileMode: FileDialog.SaveFile
        defaultSuffix: "md"
        nameFilters: [qsTr("Markdown 文档 (*.md)")]
        onAccepted: {
            if (Desk.canExport(selectedFile))
                Desk.notify(Desk.reports.save(selectedFile, contents)
                            ? qsTr("报告已导出") : qsTr("导出失败，请检查文件名和目录写入权限"))
        }
    }
}
