// Appended only to test copies of the release controller. The actual package
// code handles discovery and replacement. This driver only moves the wizard.
var daymarkWelcome = Controller.prototype.IntroductionPageCallback;
Controller.prototype.IntroductionPageCallback = function() {
    installer.setValue("RunProgram","");
    installer.setMessageBoxAutomaticAnswer("cancelInstallation",QMessageBox.Yes);
    installer.setMessageBoxAutomaticAnswer("daymark.blocked",QMessageBox.Ok);
    installer.setMessageBoxAutomaticAnswer("daymark.target",QMessageBox.Ok);
    installer.setMessageBoxAutomaticAnswer("daymark.update",QMessageBox.Ok);
    daymarkWelcome();
    var found = dmController.record;
    if (dmController.blocked || !found || !dmSamePath(found.path,testRoot) || found.version!==testOldVersion) {
        console.log("TEST: detection rejected");
        gui.clickButton(buttons.CancelButton,100);
        return;
    }
    console.log("TEST: detected "+found.version+" "+found.path);
    gui.clickButton(buttons.NextButton,150);
};
var daymarkReady=Controller.prototype.ReadyForInstallationPageCallback;
Controller.prototype.ReadyForInstallationPageCallback=function() {
    daymarkReady();
    var page=gui.pageWidgetByObjectName("ReadyForInstallationPage");
    var proceed=testCommit && dmSamePath(testRoot,installer.value("TargetDir"))
                 && !!installer.value("DaymarkConfirmed") && !installer.value("DaymarkBlocked");
    console.log("TEST: ready "+page.title+" commit="+proceed);
    if (proceed) {
        installer.installationFinished.connect(function(){
            console.log("TEST: commit complete");
            gui.clickButton(buttons.NextButton,500);
        });
    }
    gui.clickButton(proceed ? buttons.CommitButton : buttons.CancelButton,250);
};
Controller.prototype.FinishedPageCallback=function() {
    installer.setValue("RunProgram","");
    var page=gui.pageWidgetByObjectName("FinishedPage");
    if (page && page.RunItCheckBox) page.RunItCheckBox.checked=false;
    console.log("TEST: finished "+installer.status);
    gui.clickButton(buttons.FinishButton,180);
};
