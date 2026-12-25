import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: setup
    objectName:"firstRun"
    property int avatar:0
    property bool examples:false
    property string errorMessage:""
    Connections {
        target: languageService
        function onChanged() { setup.errorMessage = "" }
    }
    function finish() {
        errorMessage=""
        if (!nickname.text.trim().length) {
            errorMessage=qsTr("请填写姓名或昵称")
            nickname.forceActiveFocus()
            return
        }
        if (!Desk.db.finishSetup(nickname.text,role.text,Desk.peopleColors[avatar],Desk.theme.key,examples))
            errorMessage=Desk.db.lastError
        else Desk.preview=""
    }
    Component.onCompleted:nickname.forceActiveFocus()
    Card {
        id: panel
        anchors.centerIn:parent
        width:Math.min(1030,parent.width-90)
        height:Math.min(642,parent.height-36)
        radius:22
        Landscape {
            id:cover
            anchors { left:parent.left; top:parent.top; bottom:parent.bottom; margins:10 }
            width:Math.floor(parent.width*.435)
            tall:true
            Column {
                x:32; y:parent.height*.22; spacing:14
                Txt { text:qsTr("从今天开始"); color:Desk.theme.hero; strong:true; px:32; font.letterSpacing:1 }
                Txt { text:qsTr("安排每天的任务，记录每一步进展。"); color:Desk.theme.detail; px:15 }
            }
        }
        ColumnLayout {
            id: form
            spacing:panel.height<600?13:18
            anchors { left:cover.right; right:parent.right; verticalCenter:parent.verticalCenter }
            anchors.leftMargin:panel.width<960?34:52; anchors.rightMargin:anchors.leftMargin
            ColumnLayout {
                spacing:7; Layout.fillWidth:true
                Txt { text:qsTr("设置个人工作台"); px:26; strong:true }
                Txt { text:qsTr("资料保存在本机，稍后可在设置中修改。"); color:Desk.muted; px:13 }
            }
            RowLayout {
                spacing:14; Layout.fillWidth:true
                ColumnLayout {
                    spacing:7; Layout.preferredWidth:1; Layout.fillWidth:true
                    Txt { text:qsTr("姓名或昵称"); px:13; strong:true }
                    Field {
                        id:nickname; objectName:"setupName"; Layout.fillWidth:true
                        placeholderText:qsTr("怎么称呼你？"); maximumLength:60; Accessible.name:qsTr("姓名或昵称")
                        onTextChanged:setup.errorMessage=""
                        onAccepted:role.forceActiveFocus()
                    }
                }
                ColumnLayout {
                    spacing:7; Layout.preferredWidth:1; Layout.fillWidth:true
                    Txt { text:qsTr("角色（选填）"); px:13; strong:true }
                    Field {
                        id:role; objectName:"setupRole"; Layout.fillWidth:true
                        placeholderText:qsTr("例如，研发工程师"); maximumLength:80; Accessible.name:qsTr("角色")
                        onAccepted:setup.finish()
                    }
                }
            }
            RowLayout {
                Layout.fillWidth:true; spacing:13
                Avatar { person:({ id:nickname.text.trim()?1:0, name:nickname.text.trim(), color:Desk.peopleColors[setup.avatar] }); size:46 }
                ColumnLayout {
                    spacing:5
                    Txt { text:qsTr("头像颜色"); strong:true; px:13 }
                    Row {
                        spacing:10
                        Repeater {
                            model:Desk.peopleColors
                            AbstractButton {
                                id:dot
                                required property string modelData
                                required property int index
                                objectName:"setupColor"+index; width:25; height:25
                                Accessible.name:qsTr("头像颜色 ")+(index+1)
                                hoverEnabled:true; HoverHandler {cursorShape:Qt.PointingHandCursor}
                                onClicked:setup.avatar=index
                                background:Rectangle {
                                    color:dot.modelData; radius:13
                                    border.color:dot.visualFocus || dot.hovered?Desk.teal:"transparent"
                                    Icon { visible:dot.index===setup.avatar; name:"check"; size:17; anchors.centerIn:parent; color:"#234359" }
                                }
                            }
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth:true; spacing:8
                Txt { text:qsTr("选择主题"); px:13; strong:true }
                ThemePicker { Layout.fillWidth:true; prefix:"setup"; onPicked:key=>Desk.preview=key }
            }
            RowLayout {
                Layout.fillWidth:true; spacing:10
                ColumnLayout {
                    spacing:3; Layout.fillWidth:true
                    Txt { text:qsTr("加入示例项目和任务"); px:14; strong:true }
                    Txt { text:qsTr("关闭后从空白工作台开始"); px:12; color:Desk.muted }
                }
                Toggle { text:qsTr("加入示例项目和任务"); objectName:"setupDemo"; value:setup.examples; onClicked:setup.examples=!setup.examples }
            }
            ColumnLayout {
                Layout.fillWidth:true; spacing:6
                Txt {
                    visible:!!setup.errorMessage; text:setup.errorMessage; objectName:"setupError"
                    Layout.fillWidth:true; wrapMode:Text.Wrap; maximumLineCount:2; color:Desk.danger; px:13
                }
                Btn {
                    text:qsTr("进入工作台"); glyph:"arrow"; kind:"primary"; objectName:"setupSubmit"
                    Layout.fillWidth:true; implicitHeight:44; onClicked:setup.finish()
                }
            }
        }
    }
}
