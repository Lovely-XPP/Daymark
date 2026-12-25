import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: Math.min(1440, Math.max(960,Screen.desktopAvailableWidth-110))
    height: Math.min(930, Math.max(630,Screen.desktopAvailableHeight-100))
    minimumWidth: 960
    minimumHeight: 610
    visible: true
    title: qsTr("日序  ·  个人工作台")
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinMaxButtonsHint | Qt.WindowSystemMenuHint | Qt.WindowCloseButtonHint
    color:"transparent"
    readonly property int corner:visibility===Window.Maximized || visibility===Window.FullScreen ? 0 : 13
    background:Rectangle {
        radius:win.corner
        gradient:Gradient {
            GradientStop { position:0; color:win.settingUp ? Desk.soft : Desk.canvas }
            GradientStop { position:.78; color:Desk.canvas }
        }
    }
    font.family: Desk.fontFamily
    palette.window:Desk.canvas
    palette.windowText:Desk.ink
    palette.base:Desk.surface
    palette.alternateBase:Desk.subtle
    palette.text:Desk.ink
    palette.button:Desk.surface
    palette.buttonText:Desk.ink
    palette.highlight:Desk.primary
    palette.highlightedText:Desk.primaryText
    palette.placeholderText:Desk.muted
    palette.light:Desk.edge
    palette.mid:Desk.outline
    palette.dark:Desk.muted
    palette.toolTipBase:Desk.surface
    palette.toolTipText:Desk.ink
    readonly property bool settingUp: Desk.db.needsSetup
    function applyClose(action,remember) {
        closeDialog.close()
        if (!Desk.flushDrafts()) {
            desktopService.restore()
            if (action===2)
                Desk.confirm(qsTr("报告草稿保存失败"),qsTr("本地写入失败。建议先复制或导出报告，直接退出将丢失未保存的修改。"),qsTr("直接退出"),()=>desktopService.exitApplication())
            return
        }
        if (remember && !desktopService.setCloseAction(action)) {
            Desk.notify(qsTr("无法保存关闭偏好，请检查工作区写入权限"))
            return
        }
        if (action===1) desktopService.background()
        else desktopService.exitApplication()
    }
    function askClose() {
        if (closeDialog.visible) return
        rememberClose.value=false
        closeDialog.open()
    }
    onClosing: event => {
        event.accepted=false
        const action=settingUp ? 2 : desktopService.closeAction
        if (!action || (action===2 && (editor.visible || logEditor.visible))) askClose()
        else Qt.callLater(()=>win.applyClose(action,false))
    }
    Connections {
        target:desktopService
        function onBackgroundRequested() { win.applyClose(1,false) }
        function onExitRequested() {
            if (editor.visible || logEditor.visible) {
                desktopService.restore()
                win.askClose()
            } else win.applyClose(2,false)
        }
    }
    property bool systemMoving:false
    readonly property rect captionLeft:header.captionLeft
    readonly property rect captionCenter:header.captionCenter
    readonly property bool captionReady:!header.menuOpen && !editor.visible && !logEditor.visible && !finder.visible && !confirmDialog.visible && !closeDialog.visible && !users.visible
    function openCaptionMenu(x,y) { header.openMenu(x,y) }
    property bool collapsed: width<1090
    readonly property int barHeight: height < 735 ? 52 : 60

    TitleBar {
        id:header
        anchors { left:parent.left; right:parent.right; top:parent.top }
        shell:win; height:win.barHeight; brandWidth:win.settingUp?215:side.width
    }
    Sidebar {
        id:side; visible:!win.settingUp; compact:win.collapsed; corner:win.corner
        width:compact?72:(win.width<1250?201:224)
        anchors { top:header.bottom; bottom:parent.bottom; left:parent.left }
    }
    Item {
        anchors { left:side.right; right:parent.right; top:header.bottom; bottom:parent.bottom }
        clip:true
        Loader {
            id:pageLoader
            width:parent.width; height:parent.height; active:!win.settingUp
            sourceComponent:[home,gantt,tasks,projects,journal,reports,settings][Desk.page]
            onLoaded:{
                pageEnter.stop()
                y=0
                opacity=1
                if (Desk.motion) pageEnter.start()
            }
            ParallelAnimation {
                id:pageEnter
                OpacityAnimator { target:pageLoader; from:.54; to:1; duration:145; easing.type:Easing.OutCubic }
                YAnimator { target:pageLoader; from:7; to:0; duration:185; easing.type:Easing.OutCubic }
            }
        }
    }
    Loader {
        anchors { top:header.bottom; bottom:parent.bottom; left:parent.left; right:parent.right }
        active:win.settingUp; sourceComponent:Component { Setup {} }
    }
    WindowFrame { anchors.fill:parent; shell:win; z:1000 }
    Component { id:home; Dashboard {} }
    Component { id:gantt; GanttPage {} }
    Component { id:tasks; TasksPage {} }
    Component { id:projects; DirectoryPage {} }
    Component { id:journal; ProgressPage {} }
    Component { id:reports; ReportsPage {} }
    Component { id:settings; SettingsPage {} }
    Editor { id: editor }
    UserSwitcher { id: users }
    LogEditor { id: logEditor }
    Finder { id: finder }

    Modal {
        id:closeDialog; z:80; width:Desk.english?526:482
        contentItem:ColumnLayout {
            spacing:17
            Txt { text:qsTr("关闭主窗口"); strong:true; px:20 }
            Txt {
                Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.secondary; lineHeight:1.35
                text:desktopService.hasTray
                     ? qsTr("后台运行会将窗口收起到系统托盘。点击托盘图标或重新打开日序即可恢复。")
                     : qsTr("当前系统托盘不可用。后台运行会将窗口最小化，可从任务栏恢复。")
            }
            Txt {
                Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.teal; lineHeight:1.3
                text:externalApi.access ? (externalApi.lanUrl ? qsTr("后台将继续接受本机和局域网请求。退出日序会停止 HTTP 服务。") : qsTr("后台将继续提供本机 HTTP 服务。退出日序会停止该服务。"))
                                         : qsTr("退出日序后程序将结束运行。")
            }
            Txt {
                visible:editor.visible || logEditor.visible
                Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.danger
                text:qsTr("退出后将丢失编辑框中尚未保存的内容。")
            }
            RowLayout {
                spacing:8
                Toggle { id:rememberClose; objectName:"rememberClose"; text:qsTr("记住我的选择"); onClicked:value=!value }
                Txt { text:qsTr("记住我的选择"); strong:true; px:13 }
                Txt { text:qsTr("可在设置中更改"); color:Desk.muted; px:12 }
            }
            RowLayout {
                Layout.fillWidth:true; Layout.topMargin:4; spacing:10
                Btn { text:qsTr("取消"); objectName:"cancelClose"; onClicked:closeDialog.close() }
                Item { Layout.fillWidth:true }
                Btn { text:qsTr("退出日序"); objectName:"exitApp"; onClicked:win.applyClose(2,rememberClose.value) }
                Btn { text:qsTr("后台运行"); kind:"primary"; objectName:"runInBackground"; onClicked:win.applyClose(1,rememberClose.value) }
            }
        }
    }

    Modal {
        id: confirmDialog
        z: 50
        property string heading
        property string message
        property string action
        property var callback
        width: 430
        contentItem:ColumnLayout {
            spacing:17
            Txt { text:confirmDialog.heading; strong:true; px:19 }
            Txt { Layout.fillWidth:true; text:confirmDialog.message; wrapMode:Text.Wrap; color:Desk.secondary; lineHeight:1.4 }
            RowLayout {
                Layout.alignment:Qt.AlignRight; spacing:10; Layout.topMargin:4
                Btn { objectName:"cancelConfirmation"; text:qsTr("取消"); onClicked:confirmDialog.close() }
                Btn {
                    objectName:"confirmAction"; text:confirmDialog.action; kind:text===qsTr("重新生成")?"primary":"danger"
                    onClicked:{ confirmDialog.close(); confirmDialog.callback() }
                }
            }
        }
    }
    Rectangle {
        id: toast
        parent:Overlay.overlay; z:10000
        anchors { bottom:parent.bottom; bottomMargin:30; horizontalCenter:parent.horizontalCenter }
        width:Math.min(parent.width-60,toastLabel.implicitWidth+44); height:toastLabel.height+23
        color:Desk.ink; radius:12
        opacity: toastLife.running?1:0; visible:opacity>0
        Behavior on opacity { enabled:Desk.motion; NumberAnimation { duration:140 } }
        Txt { id:toastLabel; width:parent.width-40; anchors.centerIn:parent; horizontalAlignment: Text.AlignHCenter; color:Desk.surface; wrapMode:Text.Wrap; px:13 }
        Timer { id:toastLife; interval:2500 }
    }
    Connections {
        target:Desk
        function onNotify(message) { toastLabel.text=message; toastLife.restart() }
        function onConfirm(title,message,action,callback) {
            confirmDialog.heading=title; confirmDialog.message=message; confirmDialog.callback=callback
            confirmDialog.action=action; confirmDialog.open()
        }
        function onFind() { finder.showSearch() }
        function onChooseUser() { users.showUsers() }
        function onManagePassword(remove) { users.managePassword(remove) }
        function onEditLog(record) { logEditor.showEntry(record) }
        function onEdit(kind,key,defaults) { toastLife.stop(); editor.showEditor(kind,key,defaults) }
    }
    readonly property bool shortcutsEnabled: !settingUp && !header.choosingTheme && !editor.visible && !logEditor.visible && !confirmDialog.visible && !closeDialog.visible && !users.visible
    Shortcut { sequence:"Ctrl+K"; enabled: win.shortcutsEnabled; onActivated:Desk.find() }
    Shortcut { sequences:[StandardKey.New]; enabled: win.shortcutsEnabled && !finder.visible; onActivated:Desk.newTask() }
}
