import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore

Flickable {
    id:page; objectName:"settingsPage"
    contentWidth:width; contentHeight:column.implicitHeight+52; clip:true
    boundsBehavior:Flickable.StopAtBounds
    ScrollBar.vertical:ScrollBar {}
    Component.onCompleted:startupService.refresh()
    function chooseStartup(mode) {
        function apply(replace) {
            if (!startupService.setMode(mode,replace)) Desk.notify(startupService.error)
            else Desk.notify([qsTr("已关闭开机自启动"),qsTr("登录后将打开主窗口"),qsTr("登录后将在后台运行，不弹出主窗口")][mode])
        }
        startupService.refresh()
        if (startupService.otherCopy) {
            if (mode) Desk.confirm(qsTr("切换自启动版本"),qsTr("当前用户已有其他日序启动项。是否改为启动当前目录中的日序？"),qsTr("切换版本"),()=>apply(true))
            else Desk.notify(qsTr("其他版本的启动项未修改"))
        } else apply(false)
    }
    function setHttp(level) {
        const port = externalApi.access ? externalApi.port : Number(apiPort.text)
        if (!externalApi.configure(level,port)) Desk.notify(externalApi.error)
        else Desk.notify(level ? qsTr("已生成新令牌，请复制给可信脚本") : qsTr("HTTP 服务已关闭，旧令牌已失效"))
    }
    function changeAccess(level) {
        if (!mcpBridge.setAccess(level)) Desk.notify(qsTr("无法保存 MCP 权限，请检查工作区写入权限"))
        else if (level && !mcpBridge.available) Desk.notify(qsTr("本地连接不可用，请重新开启 MCP"))
        else Desk.notify(level ? qsTr("权限已更新，请在客户端重新连接") : qsTr("已关闭 MCP 访问"))
    }
    function copyConfig() {
        const args = profileId === "default" ? [] : ["--profile",profileId]
        if (mcpBridge.appImage) args.unshift("--mcp")
        if (mcpBridge.access === 2) args.push("--allow-write")
        const config = {mcpServers:{daymark:{command:mcpBridge.command, args:args}}}
        Desk.reports.copy(JSON.stringify(config,null,2))
        Desk.notify(qsTr("已复制 MCP 配置，请在客户端中添加并连接"))
    }
    ColumnLayout {
        id:column; width:parent.width-52; x:26; y:26; spacing:18
        Card {
            Layout.fillWidth:true; implicitHeight:profileRow.height+passwordRow.implicitHeight+66
            RowLayout {
                id:profileRow
                anchors { left:parent.left; right:parent.right; top:parent.top; margins:21 }
                height:52; spacing:12
                Avatar { person:Desk.me; size:52 }
                ColumnLayout {
                    Layout.fillWidth:true; spacing:6
                    Txt { text:Desk.me.name; strong:true; px:18; Layout.fillWidth:true }
                    Txt { text:Desk.me.role||qsTr("个人空间"); color:Desk.muted; Layout.fillWidth:true }
                }
                LanguagePicker {}
                Btn { text:qsTr("编辑个人资料"); glyph:"edit"; onClicked:Desk.edit("profile",Desk.me.id,{}) }
                Btn { text:qsTr("切换用户"); objectName:"switchUser"; glyph:"members"; onClicked:Desk.chooseUser() }
            }
            Rectangle {
                anchors { left:profileRow.left; right:profileRow.right; top:profileRow.bottom; topMargin:14 }
                height:1; color:Desk.edge
            }
            RowLayout {
                id:passwordRow
                anchors { left:profileRow.left; right:profileRow.right; top:profileRow.bottom; topMargin:28 }
                spacing:12
                Icon { name:"lock"; color:profileService.hasPassword ? Desk.teal : Desk.muted; size:19 }
                ColumnLayout {
                    Layout.fillWidth:true; Layout.preferredWidth:1; spacing:4
                    Txt { text:profileService.hasPassword ? qsTr("已设置切换密码") : qsTr("未设置切换密码"); strong:true }
                    Txt {
                        Layout.fillWidth:true; wrapMode:Text.Wrap; px:12; color:Desk.muted
                        text:qsTr("仅在切换到此用户时验证。重启日序后直接进入上次使用的用户。")
                    }
                }
                Btn {
                    visible:profileService.hasPassword; objectName:"removePassword"
                    text:qsTr("移除密码"); tone:Desk.danger; kind:"ghost"; onClicked:Desk.managePassword(true)
                }
                Btn {
                    objectName:"managePassword"; text:profileService.hasPassword ? qsTr("修改密码") : qsTr("设置密码")
                    onClicked:Desk.managePassword(false)
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:appearance.implicitHeight+40
            ColumnLayout {
                id:appearance
                anchors.fill:parent; anchors.margins:20; spacing:15
                RowLayout {
                    Layout.fillWidth:true; spacing:9
                    Icon { name:"palette"; color:Desk.teal; size:21 }
                    Txt { text:qsTr("外观与动效"); strong:true; px:17; Layout.fillWidth:true }
                    Txt { text:Desk.theme.name+(Desk.dark?qsTr("   ·   深色"):qsTr("   ·   浅色")); color:Desk.muted; px:13 }
                }
                ThemePicker {
                    Layout.fillWidth:true; large:true
                    onPicked:key=>Desk.appearance(key,Desk.motion,Desk.backgroundMotion)
                }
                Rectangle { implicitHeight:1; Layout.fillWidth:true; color:Desk.edge }
                RowLayout {
                    Layout.fillWidth:true; spacing:20
                    ColumnLayout {
                        spacing:5; Layout.fillWidth:true; Layout.preferredWidth:1
                        Txt { text:qsTr("界面动效"); strong:true }
                        Txt { text:qsTr("页面切换、按钮和进度条过渡"); color:Desk.muted; px:12 }
                    }
                    Toggle {
                        text:qsTr("界面动效"); objectName:"toggleMotion"; value:Desk.motion
                        onClicked:Desk.appearance(Desk.theme.key,!Desk.motion,Desk.backgroundMotion)
                    }
                    Rectangle { implicitWidth:1; implicitHeight:36; color:Desk.edge }
                    ColumnLayout {
                        spacing:5; Layout.fillWidth:true; Layout.preferredWidth:1
                        Txt { text:qsTr("背景动效"); strong:true }
                        Txt { text:qsTr("首页云影、帆船和水面微光"); color:Desk.muted; px:12 }
                    }
                    Toggle {
                        text:qsTr("背景动效"); objectName:"toggleBackground"; value:Desk.backgroundMotion
                        onClicked:Desk.appearance(Desk.theme.key,Desk.motion,!Desk.backgroundMotion)
                    }
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:httpPanel.implicitHeight+44
            ColumnLayout {
                id:httpPanel; anchors.fill:parent; anchors.margins:22; spacing:14
                RowLayout {
                    Layout.fillWidth:true; spacing:12
                    Txt { text:qsTr("外部控制 · HTTP API"); strong:true; px:17; Layout.fillWidth:true }
                    Txt {
                        text:!externalApi.access ? qsTr("已关闭") : externalApi.access===2 ? qsTr("可读写") : qsTr("只读")
                        color:!externalApi.access ? Desk.muted : Desk.teal
                    }
                    Toggle {
                        text:qsTr("启用 HTTP 接口"); objectName:"toggleHttp"; value:externalApi.access>0
                        onClicked:page.setHttp(value ? 0 : 1)
                    }
                }
                Txt {
                    Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted
                    text:qsTr("默认仅本机可用。后台运行时仍可调用接口，退出日序后服务停止。HTTP 与 MCP 分开授权。")
                }
                Txt {
                    visible:externalApi.error!==""; text:externalApi.error; color:Desk.danger
                    Layout.fillWidth:true; wrapMode:Text.Wrap
                }
                Btn {
                    visible:externalApi.pending; text:qsTr("取消等待并关闭未就绪的接口")
                    onClicked:externalApi.cancelRestore()
                }
                RowLayout {
                    Layout.fillWidth:true; spacing:10
                    Txt { visible:!externalApi.access; text:qsTr("本机端口"); strong:true }
                    Field {
                        id:apiPort; objectName:"apiPort"; visible:!externalApi.access
                        text:String(externalApi.port); Layout.preferredWidth:96; maximumLength:5
                        validator:IntValidator { bottom:1024; top:65535; locale:"C" }
                        Accessible.name:qsTr("本机端口")
                    }
                    Txt {
                        visible:!externalApi.access; Layout.fillWidth:true; color:Desk.muted; px:13
                        text:qsTr("开启后仅监听 127.0.0.1")
                    }
                    Field {
                        visible:externalApi.access>0; readOnly:true; text:externalApi.baseUrl
                        Layout.fillWidth:true; font.pixelSize:13
                    }
                    Btn {
                        visible:externalApi.access>0; text:qsTr("复制本机地址"); glyph:"copy"
                        onClicked:{ Desk.reports.copy(externalApi.baseUrl); Desk.notify(qsTr("已复制 HTTP 地址")) }
                    }
                    Btn {
                        visible:externalApi.access>0; text:qsTr("复制本机令牌"); glyph:"copy"; kind:"primary"
                        onClicked:{ Desk.reports.copy(externalApi.token()); Desk.notify(qsTr("已复制访问令牌，请勿公开分享")) }
                    }
                    Btn { text:qsTr("接口文档"); objectName:"apiHelp"; onClicked:apiHelpDialog.open() }
                }
                RowLayout {
                    visible:externalApi.access>0; Layout.fillWidth:true; spacing:12
                    Txt { text:qsTr("允许写入"); strong:true }
                    Toggle {
                        text:qsTr("允许 HTTP 写入"); objectName:"toggleHttpWrite"; value:externalApi.access===2
                        onClicked:{
                            if (value) page.setHttp(1)
                            else Desk.confirm(qsTr("允许 HTTP 写入"),qsTr("持有新令牌的客户端可创建项目、修改任务和更新进度。操作会直接保存。")+(externalApi.lanUrl?qsTr("局域网客户端也将获得写入权限，两种令牌都会更换。"):qsTr("旧令牌将失效。")),qsTr("允许写入"),()=>page.setHttp(2))
                        }
                    }
                    Txt {
                        Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted; px:13
                        text:qsTr("切换权限或重置后，请为脚本更新令牌。")
                    }
                    Btn {
                        text:qsTr("重置令牌"); objectName:"resetApiToken"
                        onClicked:Desk.confirm(qsTr("重置访问令牌"),qsTr("本机和局域网旧令牌立即失效。已连接的脚本需要使用新令牌。"),qsTr("重置"),()=>page.setHttp(externalApi.access))
                    }
                }
                Rectangle { visible:externalApi.access>0; Layout.fillWidth:true; implicitHeight:1; color:Desk.edge }
                RowLayout {
                    visible:externalApi.access>0; Layout.fillWidth:true; spacing:12
                    Txt { text:qsTr("局域网访问"); strong:true }
                    Toggle {
                        objectName:"toggleLan"; text:qsTr("允许局域网访问"); value:externalApi.lanUrl!==""
                        onClicked:{
                            if (value) {
                                if (externalApi.setLan("")) Desk.notify(qsTr("局域网访问已关闭，局域网令牌已失效"))
                                else Desk.notify(externalApi.error)
                            } else {
                                lanDialog.networks=externalApi.lanInterfaces()
                                networkChoice.currentIndex=lanDialog.networks.length ? 0 : -1
                                lanDialog.open()
                            }
                        }
                    }
                    Txt {
                        Layout.fillWidth:true; wrapMode:Text.Wrap; px:13; color:externalApi.lanUrl ? Desk.teal : Desk.muted
                        text:externalApi.lanUrl ? qsTr("同一子网可访问，局域网令牌仅供可信设备使用。") : qsTr("关闭时仅本机可访问。开启后可供同一子网内的电脑调用。")
                    }
                }
                RowLayout {
                    visible:externalApi.lanUrl!==""; Layout.fillWidth:true; spacing:10
                    Field { readOnly:true; text:externalApi.lanUrl; Layout.fillWidth:true; font.pixelSize:13 }
                    Btn {
                        text:qsTr("复制局域网地址"); glyph:"copy"
                        onClicked:{ Desk.reports.copy(externalApi.lanUrl); Desk.notify(qsTr("已复制局域网地址")) }
                    }
                    Btn {
                        text:qsTr("复制局域网令牌"); glyph:"copy"; kind:"primary"
                        onClicked:{ Desk.reports.copy(externalApi.lanToken()); Desk.notify(qsTr("已复制局域网令牌，请勿公开分享")) }
                    }
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:mcp.implicitHeight+44
            ColumnLayout {
                id:mcp; anchors.fill:parent; anchors.margins:22; spacing:14
                RowLayout {
                    Layout.fillWidth:true; spacing:12
                    Txt { text:qsTr("本地 MCP 接口"); strong:true; px:17; Layout.fillWidth:true }
                    Txt {
                        text:!mcpBridge.access ? qsTr("已关闭") : !mcpBridge.available ? qsTr("连接异常") : mcpBridge.access===2 ? qsTr("可读写") : qsTr("只读")
                        color:!mcpBridge.access ? Desk.muted : !mcpBridge.available ? Desk.danger : Desk.teal
                    }
                    Toggle {
                        text:qsTr("启用本地 MCP"); objectName:"toggleMcp"; value:mcpBridge.access>0
                        onClicked:page.changeAccess(value ? 0 : 1)
                    }
                }
                Txt {
                    Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted
                    text:qsTr("允许本机客户端查询个人项目、任务和日志，生成日报和周报。退出日序后仍可访问，请只连接可信客户端。")
                }
                RowLayout {
                    visible:mcpBridge.access>0; Layout.fillWidth:true; spacing:14
                    Txt { text:qsTr("允许写入"); strong:true }
                    Toggle {
                        text:qsTr("允许 MCP 写入"); objectName:"toggleMcpWrite"; value:mcpBridge.access===2
                        onClicked:{
                            if (value) page.changeAccess(1)
                            else Desk.confirm(qsTr("允许 MCP 写入"),qsTr("使用读写配置的客户端可以新建项目、新建或修改任务、追加和补录进度日志。修改会直接保存。"),qsTr("允许写入"),()=>page.changeAccess(2))
                        }
                    }
                    Txt { Layout.fillWidth:true; wrapMode:Text.Wrap; text:qsTr("修改写入权限后，请重新复制配置并连接。"); color:Desk.muted; px:13 }
                }
                RowLayout {
                    visible:mcpBridge.access>0; Layout.fillWidth:true
                    Field { readOnly:true; text:mcpBridge.command; Layout.fillWidth:true; font.pixelSize:13 }
                    Btn {
                        text:qsTr("复制 MCP 配置"); kind:"primary"; glyph:"copy"; objectName:"copyMcp"
                        onClicked:page.copyConfig()
                    }
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:closePanel.implicitHeight+44
            ColumnLayout {
                id:closePanel; anchors.fill:parent; anchors.margins:22; spacing:12
                RowLayout {
                    Layout.fillWidth:true; spacing:12
                    Txt { text:qsTr("开机自启动"); strong:true; px:17; Layout.fillWidth:true }
                    Segments {
                        labels:[qsTr("已关闭"),qsTr("显示主窗口"),qsTr("后台运行")]; itemWidth:Desk.english?116:92
                        testIds:["startupOff","startupWindow","startupTray"]
                        selected:startupService.mode
                        onPicked:position=>page.chooseStartup(position)
                    }
                }
                Txt {
                    Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted
                    text:startupService.otherCopy ? qsTr("已有其他版本的自启动项。选择启动方式可切换到当前版本。")
                        : startupService.mode===2 ? qsTr("登录后直接驻留托盘，不弹出窗口。已开启的接口会自动恢复。再次打开日序可显示主窗口。")
                        : qsTr("仅对当前系统用户生效。选择后台运行可在登录后启动已开启的接口，不弹出主窗口。")
                }
                Rectangle { Layout.fillWidth:true; implicitHeight:1; color:Desk.edge }
                RowLayout {
                    Layout.fillWidth:true
                    Txt { text:qsTr("关闭主窗口时"); strong:true; px:17; Layout.fillWidth:true }
                    Segments {
                        labels:[qsTr("每次询问"),qsTr("后台运行"),qsTr("退出日序")]; itemWidth:Desk.english?116:92
                        testIds:["closeAsk","closeBackground","closeExit"]
                        selected:desktopService.closeAction
                        onPicked:position=>{ if (!desktopService.setCloseAction(position)) Desk.notify(qsTr("无法保存关闭偏好")) }
                    }
                }
                Txt {
                    Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted
                    text:desktopService.hasTray ? qsTr("后台运行时，点击任务栏通知区域的日序图标可恢复窗口。右键菜单可退出程序。")
                                               : qsTr("当前系统托盘不可用，后台运行会最小化到任务栏。")
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:data.implicitHeight+44
            ColumnLayout {
                id:data; anchors.fill:parent; anchors.margins:22; spacing:17
                Txt { text:qsTr("本地数据"); strong:true; px:17 }
                Txt { text:qsTr("备份包含当前用户工作区的全部项目、任务、历史记录和报告草稿。其他用户请分别备份。"); Layout.fillWidth:true; wrapMode:Text.Wrap; color:Desk.muted }
                RowLayout {
                    Layout.fillWidth:true
                    Field { readOnly:true; text:databasePath; Layout.fillWidth:true; font.pixelSize:13 }
                    Btn { text:qsTr("复制路径"); glyph:"copy"; onClicked:{ Desk.reports.copy(databasePath); Desk.notify(qsTr("已复制数据库路径")) } }
                    Btn {
                        text:qsTr("备份数据库"); kind:"primary"; glyph:"data"
                        onClicked:{
                            if (!Desk.flushDrafts()) return
                            const name = encodeURIComponent(Desk.me.name.replace(/[\\/<>:"|?*]/g, "_"))
                            backup.selectedFile=StandardPaths.writableLocation(StandardPaths.DocumentsLocation)+qsTr("/日序-")+name+"-"+Desk.today+".sqlite"
                            backup.open()
                        }
                    }
                }
                Rectangle { Layout.fillWidth:true; implicitHeight:1; color:Desk.edge }
                RowLayout {
                    Layout.fillWidth:true; spacing:12
                    ColumnLayout {
                        Layout.fillWidth:true; spacing:6
                        Txt { text:qsTr("示例数据"); strong:true }
                        Txt { text:Desk.db.hasDemo?qsTr("清除示例项目和任务后，仍会保留自建内容。"):qsTr("添加示例项目和任务以试用工作台。"); color:Desk.muted; px:13; Layout.fillWidth:true }
                    }
                    Btn {
                        text:Desk.db.hasDemo?qsTr("清除示例数据"):qsTr("添加示例数据"); objectName:"demoAction"
                        onClicked:{
                            if (Desk.db.hasDemo) {
                                Desk.confirm(qsTr("清除示例数据"),qsTr("将删除整个工作区的示例数据及其进度日志，包括编辑过的示例。自建内容、个人资料和手动报告草稿会保留，自建任务与示例数据的关联将解除。"),qsTr("清除"),()=>{
                                    if (Desk.db.clearDemo()) Desk.notify(qsTr("已清除示例数据"))
                                    else Desk.notify(Desk.db.lastError)
                                })
                            } else if (!Desk.db.seedDemo()) Desk.notify(Desk.db.lastError)
                            else Desk.notify(qsTr("已添加示例数据"))
                        }
                    }
                }
            }
        }
        Card {
            Layout.fillWidth:true; implicitHeight:112
            ColumnLayout {
                anchors.fill:parent; anchors.margins:22; spacing:10
                Txt { text:qsTr("日序  Daymark   ·   ")+Qt.application.version; px:16; strong:true }
                Txt { text:Qt.platform.os==="osx"?qsTr("⌘ N   新建任务       ⌘ K   全局搜索       Esc   关闭弹窗"):qsTr("Ctrl + N   新建任务       Ctrl + K   全局搜索       Esc   关闭弹窗"); color:Desk.muted; Layout.fillWidth:true }
            }
        }
    }
    Modal {
        id:lanDialog; width:496; property var networks:[]
        contentItem:ColumnLayout {
            spacing:16
            Txt { text:qsTr("开启局域网访问"); strong:true; px:20 }
            Txt {
                Layout.fillWidth:true; wrapMode:Text.Wrap; lineHeight:1.35; color:Desk.secondary
                text:lanDialog.networks.length ? qsTr("请选择可信的家庭或办公网络。仅允许同一子网内持有局域网令牌的电脑访问。")
                                              : qsTr("找不到可用的私有 IPv4 地址。请连接 Wi-Fi 或有线局域网后重试。")
            }
            Choice {
                id:networkChoice; visible:lanDialog.networks.length>0
                Layout.fillWidth:true; textRole:"label"; model:lanDialog.networks
            }
            Txt {
                Layout.fillWidth:true; wrapMode:Text.Wrap; lineHeight:1.35; color:Desk.danger
                text:qsTr("HTTP 不加密令牌和工作数据，请勿用于公共网络或公网端口映射。")+(externalApi.access===2?qsTr("当前允许读写，其他电脑也能修改任务和进度。"):qsTr("当前只允许读取。"))
            }
            RowLayout {
                Layout.alignment:Qt.AlignRight; spacing:10
                Btn { text:qsTr("取消"); objectName:"cancelLan"; onClicked:lanDialog.close() }
                Btn {
                    text:qsTr("确认开启"); kind:"primary"; objectName:"confirmLan"; enabled:networkChoice.currentIndex>=0
                    onClicked:{
                        const network=lanDialog.networks[networkChoice.currentIndex]
                        lanDialog.close()
                        if (network && externalApi.setLan(network.address)) Desk.notify(qsTr("局域网访问已开启，请复制专用地址和令牌"))
                        else Desk.notify(externalApi.error)
                    }
                }
            }
        }
    }
    Modal {
        id:apiHelpDialog
        width:Math.min(840,parent.width-48); height:Math.min(760,parent.height-68)
        contentItem:ColumnLayout {
            spacing:14
            RowLayout {
                Layout.fillWidth:true
                Txt { text:qsTr("HTTP API  ·  接口文档"); strong:true; px:18; Layout.fillWidth:true }
                Btn { text:qsTr("复制 Markdown"); glyph:"copy"; onClicked:{ Desk.reports.copy(externalApi.documentation()); Desk.notify(qsTr("已复制接口文档")) } }
                Btn { text:qsTr("关闭"); objectName:"closeApiHelp"; onClicked:apiHelpDialog.close() }
            }
            Rectangle { Layout.fillWidth:true; implicitHeight:1; color:Desk.edge }
            Flickable {
                id:apiScroll; Layout.fillWidth:true; Layout.fillHeight:true; clip:true
                boundsBehavior:Flickable.StopAtBounds; contentWidth:width; contentHeight:apiText.implicitHeight+16
                ScrollBar.vertical:ScrollBar {}
                TextEdit {
                    font.family: Desk.fontFamily
                    id:apiText; objectName:"apiReference"; width:apiScroll.width-18
                    text:apiHelpDialog.visible ? externalApi.documentation() : ""
                    textFormat:TextEdit.MarkdownText; readOnly:true; selectByMouse:true
                    wrapMode:TextEdit.Wrap; font.pixelSize:14; color:Desk.ink
                    selectionColor:Desk.soft; selectedTextColor:Desk.ink
                }
            }
        }
    }
    FileDialog {
        id:backup; title:qsTr("备份工作台"); fileMode:FileDialog.SaveFile
        defaultSuffix:"sqlite"; nameFilters:[qsTr("SQLite 数据库 (*.sqlite)")]
        onAccepted: {
            if (Desk.canExport(selectedFile))
                Desk.notify(Desk.db.backup(selectedFile.toString())?qsTr("备份已保存"):Desk.db.lastError)
        }
    }
}
