// Appended to a test copy of the controller. Exercise IFW's actual pages and
// controls without discovering an installed copy or committing any operations.
var revisiting = false;
var changed = false;
if (scenario === "fresh") previewRoot = previewRoot.replace(" & ", " ");
dmInspect = function(mode, target) {
    if (mode !== "discover" && mode !== "probe") throw new Error("Preview only");
    if (scenario === "fresh") return {state:"fresh", path:target};
    var version = scenario === "repair" ? dmPackageVersion : "1.0.0";
    return {state:"installed", path:previewRoot, version:version,
            action:dmCompare(version, dmPackageVersion), identity:"preview"};
};

function previewPage(name, check) {
    var callback = Controller.prototype[name + "Callback"];
    Controller.prototype[name + "Callback"] = function() {
        var button = buttons.CancelButton;
        try {
            installer.setMessageBoxAutomaticAnswer("cancelInstallation", QMessageBox.Yes);
            installer.setValue("RunProgram", "");
            callback();
            console.log("PREVIEW " + name);
            button = check(gui.pageWidgetByObjectName(name));
        } catch (error) {
            console.log("PREVIEW FAILED " + name + " " + error);
        }
        gui.clickButton(button, 150);
    };
}

previewPage("IntroductionPage", function(page) {
    var text = page.MessageLabel.text;
    if (text.indexOf(dmPackageVersion) < 0 || (text.indexOf("→") >= 0) !== (scenario === "upgrade"))
        throw new Error("Unexpected welcome version");
    installer.setValue("TargetDir", previewRoot);
    return buttons.NextButton;
});

previewPage("TargetDirectoryPage", function(page) {
    if (!gui.isButtonEnabled(buttons.NextButton)) throw new Error(page.WarningLabel.text);
    changed = revisiting;
    gui.findChild(page,"DesktopShortcut").checked = !changed;
    return buttons.NextButton;
});

previewPage("StartMenuDirectoryPage", function(page) {
    if (revisiting && !changed) return buttons.BackButton;
    page.StartMenuPathLineEdit.text = changed ? "Daymark-Updated" : "Daymark-First";
    return buttons.NextButton;
});

previewPage("ReadyForInstallationPage", function(page) {
    var summary = gui.findChild(page,"InstallMsgLabel").text;
    if ((scenario !== "fresh" && summary.indexOf("&amp;") < 0) || summary.indexOf("DaymarkApp") < 0)
        throw new Error("Missing or unescaped install path");
    if (scenario === "fresh") {
        if (summary.indexOf(changed ? "Daymark-Updated" : "Daymark-First") < 0 ||
                (summary.indexOf("不创建") >= 0) !== changed || installer.value("DaymarkConfirmed"))
            throw new Error("Stale shortcut settings");
        if (!revisiting) {
            revisiting = true;
            return buttons.BackButton;
        }
        if (!changed) throw new Error("Did not revisit the target page");
    } else {
        var record = JSON.parse(installer.value("DaymarkConfirmed"));
        if (page.title.indexOf(record.action) < 0 || summary.indexOf(record.version) < 0 ||
                summary.indexOf(dmPackageVersion) < 0 || summary.indexOf("桌面快捷方式") >= 0)
            throw new Error("Unexpected replacement summary");
    }
    console.log("PREVIEW PASSED " + scenario);
    return buttons.CancelButton;
});
