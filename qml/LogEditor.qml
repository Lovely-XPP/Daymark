pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Modal {
    id: dialog
    width: 568
    z: 20
    property string logDate: ""
    readonly property int percent: number.acceptableInput ? Number(number.text) : -1
    readonly property bool compact: parent && parent.height < 720
    property var record: ({})
    property string warning: ""
    readonly property string original: record.progressNote || ""
    readonly property bool dirty: body.text.trim() !== original.trim()
        || logDate !== (record.at || "").slice(0,10) || percent !== record.progress
    function reset() {
        logDate = record.at.slice(0,10)
        number.text = String(record.progress)
        body.text = original
        body.cursorPosition = body.length
        warning = ""
    }

    function showEntry(entry) {
        record = Object.assign({},entry)
        reset()
        open()
        body.forceActiveFocus()
    }
    function save() {
        if (body.inputMethodComposing) Qt.inputMethod.commit()
        if (!body.text.trim()) {
            warning = qsTr("请填写进度说明")
            body.forceActiveFocus()
            return
        }
        if (percent < 0) {
            warning = qsTr("请输入 0 至 100 的整数")
            number.forceActiveFocus()
            return
        }
        if (!dirty) return
        const id = record.id
        if (!Desk.db.editProgressLog(record, logDate, percent, body.text)) {
            warning = Desk.db.lastError
            return
        }
        close()
        Desk.logEdited(id)
        Desk.notify(qsTr("进度日志已修改"))
    }
    onClosed: {
        body.clear()
        record = ({})
    }

    contentItem: ColumnLayout {
        spacing: dialog.compact ? 10 : 16
        RowLayout {
            spacing: 10
            Icon { name: "journal"; color: Desk.teal; size: 22 }
            Txt { text: dialog.original ? qsTr("修改进度日志") : qsTr("补充进度说明"); px: 20; strong: true; Layout.fillWidth: true }
            Btn { kind: "ghost"; glyph: "close"; tip: qsTr("关闭"); implicitHeight: 30; onClicked: dialog.close() }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: dialog.compact ? 70 : 78
            radius: 11
            color: Desk.subtle
            ColumnLayout {
                anchors { fill: parent; margins: 14 }
                spacing: 6
                Txt { text: dialog.record.title || ""; strong: true; px: 15; Layout.fillWidth: true }
                RowLayout {
                    spacing: 10
                    Layout.fillWidth: true
                    Txt { text: (dialog.record.at || "").slice(0,16).replace("T","  "); color: Desk.muted; px: 13 }
                    Txt { text: dialog.record.projectName || ""; color: Desk.muted; px: 13; Layout.fillWidth: true }
                    Txt {
                        text: !dialog.record.id ? "" : Desk.statusNames[Desk.statuses.indexOf(dialog.record.status)]
                              + "  " + (dialog.record.previousProgress === dialog.record.progress ? ""
                              : dialog.record.previousProgress + "% → ") + dialog.record.progress + "%"
                        strong: true; color: Desk.teal; px: 13
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 22
            ColumnLayout {
                spacing: 6
                Txt { text:qsTr("记录日期"); strong:true; px:13 }
                DateField {
                    objectName:"logEditDate"; allowEmpty:false; implicitWidth:202
                    value:dialog.logDate; today:Desk.today; latestDate:Desk.today
                    onPicked:iso=>{ dialog.logDate=iso; dialog.warning="" }
                }
            }
            ColumnLayout {
                Layout.fillWidth:true; spacing:6
                RowLayout {
                    Layout.fillWidth:true
                    Txt { text:qsTr("记录进度"); strong:true; px:13; Layout.fillWidth:true }
                    Txt {
                        color:Desk.teal; strong:true; px:13
                        text:dialog.percent<0 ? "" : dialog.percent===100 ? qsTr("已完成")
                            : dialog.record.status==="waiting" ? qsTr("等待反馈")
                            : dialog.percent===0 && !(dialog.record.progress===0 && dialog.record.status==="doing")
                              ? qsTr("待开始") : qsTr("进行中")
                    }
                }
                RowLayout {
                    Layout.fillWidth:true; spacing:10
                    Slider {
                        id:progress; objectName:"logEditSlider"; Layout.fillWidth:true; implicitHeight:40
                        readonly property int thumbSize:18
                        hoverEnabled:true; Accessible.name:qsTr("修改日志进度")
                        from:0; to:100; stepSize:1; value:Math.max(0,dialog.percent)
                        onMoved:{ number.text=String(Math.round(value)) }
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
                        id:number; objectName:"logEditNumber"; Layout.preferredWidth:72
                        horizontalAlignment:TextInput.AlignHCenter; leftPadding:5; rightPadding:22
                        inputMethodHints:Qt.ImhDigitsOnly; validator:IntValidator { bottom:0; top:100; locale:"C" }
                        Accessible.name:qsTr("日志进度百分比")
                        onTextChanged:dialog.warning=""
                        Txt { text:"%"; anchors.right:parent.right; anchors.rightMargin:9; anchors.verticalCenter:parent.verticalCenter; color:Desk.muted }
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Txt { text: qsTr("进度说明"); strong: true; Layout.fillWidth: true }
                Txt { text: body.length + qsTr(" 字符"); color: Desk.muted; px: 12 }
            }
            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.preferredHeight: dialog.compact ? 110 : 150
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                background: Rectangle {
                    radius: 9
                    color: Desk.surface
                    border.color: dialog.warning ? Desk.danger : body.activeFocus ? Desk.teal : Desk.outline
                }
                TextArea {
                    id: body
                    objectName: "logEditText"
                    implicitWidth: 1
                    width: scroll.availableWidth
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    padding: 12
                    selectByMouse: true
                    font.pixelSize: 15
                    Accessible.name: qsTr("修改进度说明")
                    placeholderText: qsTr("填写这条记录的进度说明")
                    placeholderTextColor: Desk.muted
                    color: Desk.ink
                    selectionColor: Desk.soft
                    selectedTextColor: Desk.ink
                    background: null
                    onTextChanged: dialog.warning = ""
                }
            }
            Txt {
                objectName: "logEditWarning"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                color: dialog.warning ? Desk.danger : Desk.muted
                text: dialog.warning || qsTr("保存后按日志日期重算进度，最新记录决定任务当前进度。")
                px: 13
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Btn {
                objectName:"removeLogEdit"; text:qsTr("删除日志"); glyph:"trash"; kind:"ghost"; tone:Desk.danger
                onClicked:Desk.confirmLogDeletion(dialog.record,()=>dialog.close())
            }
            Item { Layout.fillWidth: true }
            Btn {
                text: qsTr("还原修改"); kind: "link"; glyph: "refresh"; px: 13
                objectName: "resetLogEdit"
                enabled: dialog.dirty || body.text !== dialog.original
                onClicked: { dialog.reset(); body.forceActiveFocus() }
            }
            Btn { text: qsTr("取消"); objectName: "cancelLogEdit"; onClicked: dialog.close() }
            Btn {
                objectName: "saveLogEdit"; kind: "primary"; text: qsTr("保存修改")
                enabled: dialog.dirty || body.inputMethodComposing
                onClicked: dialog.save()
            }
        }
    }
}
