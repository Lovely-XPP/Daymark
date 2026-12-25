function Component() {
    if (!installer.isCommandLineInstance() && installer.isInstaller() && systemInfo.productType === "windows") {
        component.loaded.connect(function() {
            installer.addWizardPageItem(component, "Shortcuts", QInstaller.TargetDirectory);
        });
    }
}

function dmProgress(busy) {
    var page=gui.pageWidgetByObjectName("PerformInstallationPage");
    if (!page) return;
    var label=gui.findChild(page,"ProgressLabel");
    if (label) {
        label.wordWrap=true;
        label.text=busy ? "正在移除原程序，个人工作区会保留在原位置。" : "正在向原目录写入日序 "+dmPackageVersion+"。";
    }
    var bar=gui.findChild(page,"ProgressBar");
    if (bar) {
        bar.minimum=0;
        bar.maximum=busy ? 0 : 100;
        bar.textVisible=!busy;
    }
    page.repaint();
}

Component.prototype.beginInstallation = function() {
    if (!installer.isInstaller()) { component.beginInstallation(); return; }
    try {
        var reason=installer.value("DaymarkBlocked","");
        if (reason) throw new Error(reason);
        var target=installer.value("TargetDir");
        var current=dmInspect("probe",target);
        var expected=installer.value("DaymarkConfirmed","");
        installer.setValue("DaymarkLinks","null");
        if (current.state==="installed") {
            if (installer.isCommandLineInstance() || !expected)
                throw new Error("请通过图形安装向导确认原目录更新。");
            var agreed=JSON.parse(expected);
            if (!dmSamePath(current.path,agreed.path) || current.version!==agreed.version ||
                current.identity!==agreed.identity) throw new Error("原安装已改变，请重新启动安装程序。");
            console.log("[Daymark] Committed "+current.action+" "+current.version+" -> "+dmPackageVersion);
            var cancelled=false, result;
            var onCancel=function() { cancelled=true; };
            installer.installationInterrupted.connect(onCancel);
            try {
                dmProgress(true);
                if (installer.status===QInstaller.Canceled || cancelled) return;
                result=dmInspect("replace",target,current);
            } finally {
                installer.installationInterrupted.disconnect(onCancel);
            }
            if (installer.status===QInstaller.Canceled || cancelled) {
                installer.interrupt();
                return;
            }
            dmProgress(false);
            if (result.links) installer.setValue("DaymarkLinks",JSON.stringify(result.links));
            installer.setValue("TargetDir",current.path);
        } else if (expected) {
            throw new Error("原安装已消失，已停止更新。");
        }
    } catch(e) {
        console.log("[Daymark] BLOCKED: "+String(e));
        if (!installer.isCommandLineInstance())
            QMessageBox.critical("daymark.update","已停止安装",String(e),QMessageBox.Ok);
        installer.interrupt();
        throw e;
    }
    component.beginInstallation();
};

Component.prototype.createOperations = function() {
    component.createOperations();
    // Undo while the program and its runtime are still installed. An in-place
    // replacement carries its login entry forward through the maintenance tool.
    component.addOperation("Execute", dmProgram, "--ifw-installed",
                           "UNDOEXECUTE", dmProgram, "--ifw-uninstall");
    if (systemInfo.productType !== "windows")
        return;

    // An unattended install can omit shortcuts without touching the desktop.
    if (installer.value("DaymarkShortcuts", "true") === "false")
        return;
    var app = "@TargetDir@/Daymark.exe";
    var restored=JSON.parse(installer.value("DaymarkLinks","null"));
    var menu = installer.fromNativeSeparators(restored ? restored.menu : installer.value("StartMenuDir"));
    if (menu) {
        if (!/^([a-z]:\/|\/\/)/i.test(menu))
            menu = installer.fromNativeSeparators(installer.value("UserStartMenuProgramsPath")) + "/" + menu;
        component.addOperation("CreateShortcut", app, menu + "/日序 Daymark.lnk",
                               "workingDirectory=@TargetDir@", "description=打开日序个人工作台");
        component.addOperation("CreateShortcut", "@TargetDir@/DaymarkMaintenance.exe",
                               menu + "/维护与卸载日序.lnk", "workingDirectory=@TargetDir@",
                               "description=维护与卸载日序", "iconPath=" + app);
    }
    var choices = installer.isCommandLineInstance() ? null : component.userInterface("Shortcuts");
    if (restored ? restored.desktop : choices ? choices.DesktopShortcut.checked : installer.value("DaymarkDesktop", "false") === "true")
        component.addOperation("CreateShortcut", app, "@DesktopDir@/日序 Daymark.lnk",
                               "workingDirectory=@TargetDir@", "description=打开日序个人工作台");
};
