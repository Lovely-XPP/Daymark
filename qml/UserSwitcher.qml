pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Modal {
    id: dialog
    width: 488
    property string mode: "list"
    readonly property bool adding: mode === "add"
    readonly property bool managing: mode === "set" || mode === "change" || mode === "remove"
    readonly property bool needsCurrent: mode === "switch" || mode === "change" || mode === "remove"
    readonly property bool needsNew: adding || mode === "set" || mode === "change"
    readonly property bool busy: profileService.passwordBusy
    property var targetUser
    property bool fromList: false
    property int avatar: 0
    property string errorMessage: ""
    closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
    onClosed: clearPasswords()

    component PasswordField: Field {
        Layout.fillWidth: true
        echoMode: TextInput.Password
        passwordMaskDelay: 0
        inputMethodHints: Qt.ImhSensitiveData | Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        onTextChanged: dialog.errorMessage = ""
    }
    function clearPasswords() {
        currentInput.text = ""
        password.text = ""
        confirmation.text = ""
    }
    function reset(next) {
        clearPasswords()
        errorMessage = ""
        mode = next
    }

    function showUsers() {
        reset("list")
        fromList = true
        list.model = profileService.users()
        list.positionViewAtBeginning()
        if (!visible) open()
    }
    function add() {
        nickname.clear()
        role.clear()
        avatar = list.count % Desk.peopleColors.length
        reset("add")
        nickname.forceActiveFocus()
    }
    function managePassword(remove) {
        fromList = visible
        targetUser = Desk.me
        reset(remove ? "remove" : profileService.hasPassword ? "change" : "set")
        if (!visible) open()
        if (needsCurrent) currentInput.forceActiveFocus()
        else password.forceActiveFocus()
    }
    function choose(user) {
        targetUser = user
        if (user.hasPassword) {
            reset("switch")
            currentInput.forceActiveFocus()
        } else submit()
    }
    function submit() {
        if (busy) return
        if (!managing && !Desk.flushDrafts()) return
        if (adding)
            errorMessage = profileService.createUser(nickname.text, role.text, Desk.peopleColors[avatar],
                                                     password.text, confirmation.text)
        else if (mode === "remove")
            errorMessage = profileService.removePassword(currentInput.text)
        else if (managing)
            errorMessage = profileService.setPassword(currentInput.text, password.text, confirmation.text)
        else
            errorMessage = profileService.switchTo(targetUser.id, currentInput.text)
        if (errorMessage && needsCurrent && !currentInput.text) currentInput.forceActiveFocus()
    }
    Connections {
        target: profileService
        function onPasswordFinished(error) {
            if (error) {
                currentInput.text = ""
                dialog.errorMessage = error
                if (dialog.needsCurrent) currentInput.forceActiveFocus()
                return
            }
            dialog.clearPasswords()
            if (dialog.managing) {
                dialog.close()
                Desk.notify(dialog.mode === "remove" ? qsTr("密码已移除") : qsTr("密码已保存"))
            }
        }
    }

    contentItem: ColumnLayout {
        enabled: !dialog.busy
        spacing: 15
        RowLayout {
            Layout.fillWidth: true
            Txt {
                Layout.fillWidth: true; strong: true; px: 20
                text: dialog.adding ? qsTr("添加用户") : dialog.mode === "set" ? qsTr("设置密码")
                    : dialog.mode === "change" ? qsTr("修改密码") : dialog.mode === "remove" ? qsTr("移除密码")
                    : qsTr("切换用户")
            }
            Btn {
                objectName: "closeUsers"; kind: "ghost"; glyph: "close"
                tip: qsTr("关闭"); implicitHeight: 32; onClicked: dialog.close()
            }
        }
        Txt {
            Layout.fillWidth: true; wrapMode: Text.Wrap; color: Desk.secondary; lineHeight: 1.3
            text: dialog.adding ? qsTr("新用户将从空白工作台开始，默认关闭 HTTP 和 MCP。")
                : dialog.mode === "remove" ? qsTr("请输入当前密码。移除后，任何人都可以直接切换到此用户。")
                : dialog.managing ? qsTr("密码只用于切换用户。重新启动日序时无需输入密码。")
                : dialog.mode === "switch" ? qsTr("请输入目标用户的密码。")
                : qsTr("工作区和偏好按用户保存。切换到带锁的用户需输入密码。")
        }
        RowLayout {
            visible: dialog.managing || dialog.mode === "switch"
            Layout.fillWidth: true; spacing: 12
            Avatar { person: dialog.targetUser; size: 40 }
            Txt { Layout.fillWidth: true; strong: true; px: 16; text: dialog.targetUser?.name || "" }
        }
        ListView {
            id: list
            visible: dialog.mode === "list"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(284, contentHeight)
            spacing: 6; clip: true; reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: AbstractButton {
                id: row
                required property var modelData
                required property int index
                readonly property bool current: modelData.current
                objectName: "userRow" + index
                width: list.width - (list.contentHeight > list.height ? 12 : 0)
                height: 66
                hoverEnabled: true
                Accessible.name: modelData.name + " · " + (current ? qsTr("编辑个人资料") : qsTr("切换用户"))
                                  + (modelData.hasPassword ? " · " + qsTr("已设置密码") : "")
                onClicked: {
                    if (current) {
                        dialog.close()
                        Desk.edit("profile", Desk.me.id, {})
                    } else dialog.choose(modelData)
                }
                Keys.onReturnPressed: clicked()
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle {
                    radius: 11
                    color: row.current ? Desk.soft : row.hovered ? Desk.hover : Desk.subtle
                    border.color: row.visualFocus || row.hovered ? Desk.teal : "transparent"
                }
                contentItem: RowLayout {
                    spacing: 12
                    Avatar { person: row.modelData; size: 38; Layout.leftMargin: 12 }
                    ColumnLayout {
                        spacing: 3; Layout.fillWidth: true; Layout.preferredWidth: 1
                        Txt { Layout.fillWidth: true; text: row.modelData.name; strong: true; px: 15 }
                        Txt {
                            Layout.fillWidth: true; color: row.current ? Desk.teal : Desk.muted; px: 12
                            text: row.current ? qsTr("当前用户") : row.modelData.role || qsTr("个人工作区")
                        }
                    }
                    Icon { visible: row.modelData.hasPassword; name: "lock"; size: 16; color: Desk.teal }
                    Txt { visible: row.current; text: qsTr("编辑个人资料"); color: Desk.teal; px: 13 }
                    Icon {
                        name: row.current ? "edit" : "arrow"; size: 17; Layout.rightMargin: 14
                        color: row.current || row.hovered ? Desk.teal : Desk.muted
                    }
                }
            }
        }
        ColumnLayout {
            visible: dialog.adding
            spacing: 12; Layout.fillWidth: true
            GridLayout {
                columns: 2; columnSpacing: 12; rowSpacing: 7; Layout.fillWidth: true
                Txt { text: qsTr("姓名或昵称"); strong: true; px: 13; Layout.fillWidth: true; Layout.preferredWidth: 1 }
                Txt { text: qsTr("角色（选填）"); strong: true; px: 13; Layout.fillWidth: true; Layout.preferredWidth: 1 }
                Field {
                    id: nickname; objectName: "userName"; Layout.fillWidth: true; Layout.preferredWidth: 1
                    maximumLength: 60; Accessible.name: qsTr("姓名或昵称")
                    placeholderText: qsTr("怎么称呼你？")
                    onTextChanged: dialog.errorMessage = ""
                    onAccepted: role.forceActiveFocus()
                }
                Field {
                    id: role; objectName: "userRole"; Layout.fillWidth: true; Layout.preferredWidth: 1
                    maximumLength: 80; Accessible.name: qsTr("角色（选填）")
                    onAccepted: password.forceActiveFocus()
                }
            }
            RowLayout {
                spacing: 18; Layout.topMargin: 4
                Avatar {
                    size: 48
                    person: ({id: nickname.text.trim().length, name: nickname.text.trim(), color: Desk.peopleColors[dialog.avatar]})
                }
                ColumnLayout {
                    spacing: 7
                    Txt { text: qsTr("头像颜色"); strong: true; px: 13 }
                    Row {
                        spacing: 12
                        Repeater {
                            model: Desk.peopleColors
                            AbstractButton {
                                id: dot
                                required property int index
                                required property string modelData
                                width: 28; height: 28
                                Accessible.name: qsTr("头像颜色 %1").arg(index + 1)
                                hoverEnabled: true
                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                onClicked: dialog.avatar = index
                                background: Rectangle {
                                    radius: 14; color: dot.modelData
                                    border.color: dot.visualFocus || dot.hovered ? Desk.teal : "transparent"
                                    Icon { anchors.centerIn: parent; visible: dot.index === dialog.avatar; name: "check"; size: 17; color: "#234359" }
                                }
                            }
                        }
                    }
                }
            }
        }
        ColumnLayout {
            visible: dialog.needsCurrent; Layout.fillWidth: true; spacing: 7
            Txt { id: currentLabel; text: dialog.mode === "switch" ? qsTr("密码") : qsTr("当前密码"); strong: true; px: 13 }
            PasswordField {
                id: currentInput; objectName: "currentPassword"; Accessible.name: currentLabel.text
                onAccepted: dialog.needsNew ? password.forceActiveFocus() : dialog.submit()
            }
        }
        GridLayout {
            visible: dialog.needsNew; Layout.fillWidth: true
            columns: 2; columnSpacing: 12; rowSpacing: 7
            Txt {
                id: newLabel; text: dialog.adding ? qsTr("密码（选填）") : qsTr("新密码")
                strong: true; px: 13; Layout.fillWidth: true; Layout.preferredWidth: 1
            }
            Txt { text: qsTr("确认密码"); strong: true; px: 13; Layout.fillWidth: true; Layout.preferredWidth: 1 }
            PasswordField {
                id: password; objectName: "newPassword"; Layout.preferredWidth: 1
                Accessible.name: newLabel.text; onAccepted: confirmation.forceActiveFocus()
            }
            PasswordField {
                id: confirmation; objectName: "confirmPassword"; Layout.preferredWidth: 1
                Accessible.name: qsTr("确认密码"); onAccepted: dialog.submit()
            }
        }
        Txt {
            objectName: "userError"; visible: !!text; text: dialog.errorMessage
            Layout.fillWidth: true; color: Desk.danger; px: 13; wrapMode: Text.WrapAnywhere; maximumLineCount: 3
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 12
            Btn {
                visible: dialog.mode === "list"; glyph: "lock"; objectName: "userPassword"
                text: profileService.hasPassword ? qsTr("修改密码") : qsTr("设置密码")
                onClicked: dialog.managePassword(false)
            }
            Btn {
                visible: dialog.mode !== "list"; objectName: "cancelPassword"
                text: dialog.fromList ? qsTr("返回") : qsTr("取消")
                onClicked: dialog.fromList ? dialog.showUsers() : dialog.close()
            }
            Btn {
                objectName: dialog.mode === "list" ? "addUser" : dialog.adding ? "createUser"
                          : dialog.managing ? "savePassword" : "unlockUser"
                Layout.fillWidth: true; kind: dialog.mode === "remove" ? "danger" : "primary"
                glyph: dialog.mode === "list" ? "plus" : dialog.managing ? "" : "arrow"
                text: dialog.busy ? qsTr("处理中…") : dialog.adding ? qsTr("创建并切换")
                    : dialog.mode === "remove" ? qsTr("确认移除") : dialog.managing ? qsTr("保存密码")
                    : dialog.mode === "switch" ? qsTr("切换用户") : qsTr("添加用户")
                onClicked: dialog.mode === "list" ? dialog.add() : dialog.submit()
            }
        }
    }
}
