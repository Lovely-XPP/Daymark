import QtQuick

Segments {
    labels: [qsTr("跟随系统"), "简体中文", "English"]
    testIds: ["languageSystem", "languageChinese", "languageEnglish"]
    selected: languageService.followsSystem ? 0 : Desk.english ? 2 : 1
    itemWidth: 84
    onPicked: position => {
        const saved = position === 0 ? languageService.followSystem() : languageService.select(position === 2)
        if (!saved) Desk.notify(qsTr("无法保存语言设置，请检查工作区写入权限"))
    }
}
