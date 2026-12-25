// Detection and confirmation are deliberately read-only. Only the component
// commit hook can invoke the old maintenance tool.
var dmController;
function Controller() {
    dmController = this;
    this.record = null;
    this.blocked = "";
    if (!installer.isInstaller() || installer.isCommandLineInstance()) return;
    installer.setValue("DaymarkConfirmed","");
    installer.setValue("DaymarkBlocked","");
    installer.setDefaultPageVisible(QInstaller.ComponentSelection, false);
    // The sole offline component has no license page. IFW otherwise lists a skipped step.
    installer.setDefaultPageVisible(QInstaller.LicenseCheck, false);
    if (systemInfo.productType === "windows") {
        var local = installer.environmentVariable("LOCALAPPDATA");
        if (local) installer.setValue("TargetDir", dmPath(local)+"/Programs/Daymark");
    }
    try {
        var record=dmInspect("discover",installer.value("TargetDir"));
        if (record.state==="installed") this.adopt(record);
    } catch(e) {
        this.blocked=String(e);
        installer.setValue("DaymarkBlocked",this.blocked);
        console.log("[Daymark] "+this.blocked);
    }
}
Controller.prototype.adopt=function(record) {
    this.record=record;
    installer.setValue("TargetDir",record.path);
    installer.setDefaultPageVisible(QInstaller.TargetDirectory,false);
    installer.setDefaultPageVisible(QInstaller.StartMenuSelection,false);
};

function dmEscape(text) {
    return String(text).replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;");
}

function dmPathText(path, compact) {
    var text = installer.toNativeSeparators(path);
    // The welcome label is fixed to the page. The scrollable confirmation always
    // shows the complete path, including long folder names without spaces.
    if (compact && text.length > 80) text = text.slice(0, 27) + "…" + text.slice(-29);
    return dmEscape(text.replace(/([\\/]|[^\\/\s]{24})/gu,"$1\u200b")).replace(/ /g,"&nbsp;");
}

function dmTitle(page, title) {
    if (!page) return;
    page.title = "<span style='font-size:21px; color:#123e42'>" + title + "</span>";
    page.subTitle = "";
}

function dmSection(heading, text) {
    return "<p style='margin:14px 0 4px; color:#047762'><b>" + heading + "</b></p>"
        + "<p style='margin:0'>" + text + "</p>";
}

function dmWelcome(old) {
    var log = installer.readFile(":/daymark/CHANGELOG","UTF-8").replace(/\r/g,"");
    var match = log.split("\n日序 Daymark ")[0].match(/^- (.+)$/m);
    var summary = match ? match[1] : "";
    if (summary.length > 54) summary = summary.slice(0, 53) + "…";
    var update = summary ? dmSection("本版更新", dmEscape(summary)) : "";
    var version = old && old.action === "升级" ? old.version + " → " + dmPackageVersion : dmPackageVersion;
    var brand = "<table cellspacing='0' cellpadding='0'><tr>"
        + "<td valign='middle'><img src=':/daymark/mark@2x.png' width='40' height='40'/></td>"
        + "<td valign='middle' style='padding-left:12px'><span style='font-size:20px; color:#192f3f'>"
        + "<b>日序 Daymark</b></span>　<span style='color:#596f7d'>" + version + "</span></td></tr></table>";
    if (old) {
        return brand + dmSection("原安装目录", dmPathText(old.path, true))
            + dmSection(old.action + "前请保存工作", "请退出日序并断开 MCP 客户端。确认后会先移除原程序，再安装 "
                        + dmPackageVersion + "。个人工作区、报告草稿和偏好设置都会保留。")
            + update;
    }
    return brand
        + dmSection("从今天的任务开始", "用甘特图安排任务，记录进展，再按日期或项目生成日报和周报。")
        + update
        + dmSection("离线安装", "个人工作区保存在本机，卸载日序时仍会保留。");
}

Controller.prototype.IntroductionPageCallback = function() {
    if (!installer.isInstaller()) return;
    var controller=dmController, old=controller.record;
    if (controller.blocked) {
        if (controller.notified) return;
        controller.notified=true;
        QMessageBox.critical("daymark.blocked","无法继续安装",controller.blocked,QMessageBox.Ok);
        installer.setCanceled();
        installer.setMessageBoxAutomaticAnswer("cancelInstallation",QMessageBox.Yes);
        gui.clickButton(buttons.CancelButton,0);
        return;
    }
    installer.setValue("DaymarkConfirmed","");
    var page=gui.pageWidgetByObjectName("IntroductionPage");
    dmTitle(page, old ? "准备" + old.action + "日序" : "欢迎安装日序");
    // IFW 4.11 inserts a space after the first callback. Clear it after initialization
    // so ClassicStyle keeps the title next to the step list on every page.
    Promise.resolve().then(function() { page.subTitle=""; });
    // IFW reads upcoming titles before their callbacks run.
    gui.setWizardPageButtonText(QInstaller.Introduction, buttons.NextButton, "下一步(&N)");
    gui.setWizardPageButtonText(QInstaller.ReadyForInstallation, buttons.BackButton, "上一步(&B)");
    if (!old) {
        dmTitle(gui.pageWidgetByObjectName("TargetDirectoryPage"), "选择安装位置");
        var steps = [QInstaller.TargetDirectory];
        if (systemInfo.productType === "windows") {
            dmTitle(gui.pageWidgetByObjectName("StartMenuDirectoryPage"), "开始菜单文件夹");
            steps.push(QInstaller.StartMenuSelection);
        }
        steps.forEach(function(step) {
            gui.setWizardPageButtonText(step, buttons.BackButton, "上一步(&B)");
            gui.setWizardPageButtonText(step, buttons.NextButton, "下一步(&N)");
        });
    }
    dmTitle(gui.pageWidgetByObjectName("ReadyForInstallationPage"), "确认" + (old ? old.action : "安装"));
    var label=gui.findChild(page,"MessageLabel");
    if (label) {
        label.wordWrap=true;
        label.text=dmWelcome(old);
        if (old) label.toolTip="<qt>" + dmEscape(installer.toNativeSeparators(old.path)) + "</qt>";
    }
};
Controller.prototype.TargetDirectoryPageCallback = function() {
    var page=gui.pageWidgetByObjectName("TargetDirectoryPage");
    page.subTitle="";
    var label=gui.findChild(page,"MessageLabel");
    if (label) {
        label.wordWrap=true;
        label.text="<b>程序文件夹</b><p style='margin:6px 0 0'>请选择空文件夹。请勿选择免安装版目录或个人工作区。</p>";
    }
};
Controller.prototype.StartMenuDirectoryPageCallback = function() {
    var page=gui.pageWidgetByObjectName("StartMenuDirectoryPage");
    if (!page) return;
    page.subTitle="";
    // IFW's built-in start menu hint has no object name.
    var children = gui.findChildren(page,"");
    for (var i=0; i<children.length; ++i) {
        var hint = children[i];
        if (hint.wordWrap && hint.text && hint.text.indexOf("开始菜单文件夹") !== -1) {
            hint.text="日序和维护工具的快捷方式将放在这里。可输入新名称或选择已有文件夹。";
            break;
        }
    }
};

function dmSummary(page, old) {
    var label = gui.findChild(page,"InstallMsgLabel");
    if (!label) return;
    var details = dmSection("安装位置", dmPathText(installer.value("TargetDir")));
    if (old) {
        var action = old.action === "升级" ? "从 " + old.version + " 升级到 " + dmPackageVersion
                                          : "重新安装 " + dmPackageVersion;
        details += dmSection(action, "先移除原程序，再在原目录安装。个人工作区和偏好设置会保留。");
    } else if (systemInfo.productType === "windows" && installer.value("DaymarkShortcuts", "true") !== "false") {
        var desktop = gui.findChild(gui.pageWidgetByObjectName("TargetDirectoryPage"),"DesktopShortcut");
        var menu = gui.pageWidgetByObjectName("StartMenuDirectoryPage");
        var folder = menu && gui.findChild(menu,"StartMenuPathLineEdit");
        if (folder) details += dmSection("开始菜单", folder.text ? dmPathText(folder.text) : "开始菜单根目录");
        if (desktop) details += dmSection("桌面快捷方式", desktop.checked ? "创建" : "不创建");
    }
    label.wordWrap=true;
    label.text="<div style='font-size:14px'>" + details
        + "<p style='margin:14px 0 0; color:#192f3f'><b>安装内容</b></p></div>";
}

Controller.prototype.ReadyForInstallationPageCallback = function() {
    if (!installer.isInstaller()) return;
    var old=dmController.record;
    try {
        var page=gui.pageWidgetByObjectName("ReadyForInstallationPage");
        page.subTitle="";
        if (!old) {
            var selected=dmInspect("probe",installer.value("TargetDir"));
            if (selected.state!=="installed") {
                dmSummary(page, null);
                return;
            }
            old=selected;
            dmController.adopt(old);
        }
        if (!dmSamePath(old.path,installer.value("TargetDir"))) throw new Error("原安装目录已改变，请重新启动安装器。");
        dmTitle(page, "确认" + old.action);
        dmSummary(page, old);
        gui.setWizardPageButtonText(QInstaller.ReadyForInstallation,buttons.CommitButton,"确认"+old.action+"(&I)");
        gui.setWizardPageButtonText(QInstaller.ReadyForInstallation,buttons.NextButton,"确认"+old.action+"(&I)");
        installer.setValue("DaymarkConfirmed",JSON.stringify(old));
        installer.setMessageBoxAutomaticAnswer("OverwriteTargetDirectory",QMessageBox.Yes);
        console.log("[Daymark] Ready "+old.action+" "+old.version+" -> "+dmPackageVersion+" "+old.path);
    } catch(e) {
        installer.setValue("DaymarkBlocked",String(e));
        QMessageBox.critical("daymark.target","无法确认安装目录",String(e),QMessageBox.Ok);
        installer.setCanceled();
        gui.rejectWithoutPrompt();
    }
};

Controller.prototype.PerformInstallationPageCallback = function() {
    if (!installer.isInstaller()) return;
    dmTitle(gui.pageWidgetByObjectName("PerformInstallationPage"), "正在安装日序");
};

Controller.prototype.FinishedPageCallback = function() {
    if (!installer.isInstaller() || installer.status !== QInstaller.Success) return;
    var old = dmController.record;
    var page = gui.pageWidgetByObjectName("FinishedPage");
    dmTitle(page, (old ? old.action : "安装") + "完成");
    var message = gui.findChild(page,"MessageLabel");
    if (message) {
        message.wordWrap = true;
        message.text = "日序 " + dmPackageVersion + " 已安装。" + (old
            ? "打开日序即可继续使用原来的工作区。"
            : "首次使用时，请按提示设置个人工作台。");
    }
};
