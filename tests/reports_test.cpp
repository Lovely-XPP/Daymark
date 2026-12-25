#include "reports.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QVariantMap eventRow(int id, int taskId, const QString &title, const QString &date,
                     const QString &kind, int before, int after, int member = 1,
                     const QString &note = {})
{
    return {{"id", id}, {"taskId", taskId}, {"title", title}, {"projectId", 1},
            {"assigneeId", member}, {"kind", kind}, {"at", date + "T11:00:00"},
            {"progressNote", note},
            {"previousProgress", before}, {"progress", after},
            {"status", after == 100 ? "done" : after ? "doing" : "todo"}};
}
} // namespace

class ReportsTest : public QObject
{
    Q_OBJECT
    Reports reports;
    const QVariantList members{QVariantMap{{"id", 1}, {"name", "小青"}},
                               QVariantMap{{"id", 2}, {"name", "阿南"}}};
    const QVariantList projects{QVariantMap{{"id", 1}, {"name", "桌面端"}}};

private slots:
    void dailyConsolidatesChanges()
    {
        const auto date = QStringLiteral("2025-01-02");
        // Deliberately unordered with equal timestamps.
        const QVariantList events{
            eventRow(4, 1, "首页", date, "completed", 50, 100),
            eventRow(2, 1, "首页", date, "progress", 20, 50),
            eventRow(3, 2, "侧栏", date, "completed", 30, 100),
            eventRow(5, 2, "侧栏", date, "reopened", 100, 70),
            eventRow(6, 3, "只改标题", date, "updated", 100, 100),
            eventRow(7, 4, "新任务", date, "created", 0, 0)};
        const auto text = reports.generate({}, projects, members, events, date, false, 0);
        QVERIFY(text.startsWith("# 工作日报 · 2025-01-02"));
        QVERIFY(text.contains("完成 1 项"));
        QCOMPARE(text.count("首页"), 1);
        QVERIFY(text.contains("首页 · 桌面端 · 小青 · 20% → 100%"));
        QCOMPARE(text.count("侧栏"), 1);
        QVERIFY(text.contains("重新打开 · 30% → 70%"));
        QVERIFY(text.contains("新任务 · 桌面端 · 小青 · 新增 · 待开始"));
        QVERIFY(!text.contains("只改标题"));
    }

    void weekBoundariesAndMemberAttribution()
    {
        const QVariantList events{
            eventRow(1, 1, "上周", "2024-12-29", "completed", 50, 100),
            eventRow(2, 2, "原型", "2024-12-30", "progress", 20, 60),
            eventRow(3, 2, "原型", "2025-01-05", "completed", 60, 100, 2),
            eventRow(4, 3, "下周", "2025-01-06", "completed", 70, 100)};
        const auto week = [&](int member) {
            return reports.generate({}, projects, members, events, "2025-01-05", true, member);
        };
        const auto all = week(0);
        QVERIFY(all.contains("2024-12-30 至 2025-01-05"));
        QVERIFY(!all.contains("上周") && !all.contains("下周"));
        QCOMPARE(all.count("原型"), 1);
        QVERIFY(all.contains("阿南 · 20% → 100%"));
        QVERIFY(week(1).contains("20% → 60%"));
        QVERIFY(!week(1).contains("阿南"));
        QVERIFY(week(2).contains("60% → 100%"));
    }

    void snapshotsExcludeFutureEditsAndRemovedPlans()
    {
        auto old = eventRow(1, 1, "发布", "2025-01-01", "created", 0, 25);
        old["dueDate"] = "2025-01-03";
        old["projectName"] = "旧项目";
        old["assigneeName"] = "旧名字";
        const QVariantList events{
            old, eventRow(2, 2, "取消的工作", "2025-01-01", "deleted", 20, 20),
            eventRow(3, 1, "新标题", "2025-01-06", "completed", 25, 100)};
        const QVariantList tasks{
            QVariantMap{{"id", 1}, {"title", "新标题"}, {"updatedAt", "2025-01-06"}},
            QVariantMap{{"id", 3}, {"title", "未来任务"}, {"createdAt", "2025-01-06"},
                        {"status", "doing"}, {"dueDate", "2025-01-06"}}};
        const auto text = reports.generate(tasks, projects, members, events, "2025-01-05", false, 0);
        QVERIFY(text.contains("发布 · 旧项目 · 旧名字 · 进行中 25%"));
        QVERIFY(text.contains("逾期 2 天"));
        QVERIFY(!text.contains("取消的工作"));
        QVERIFY(!text.contains("新标题"));
        QVERIFY(!text.contains("未来任务"));
    }

    void reassignmentKeepsCreditAndChangesPlan()
    {
        const auto date = QStringLiteral("2025-01-02");
        auto reassigned = eventRow(5, 2, "联调", date, "updated", 25, 25, 1);
        reassigned["dueDate"] = "2025-01-03";
        const QVariantList events{
            eventRow(1, 1, "发布", date, "progress", 0, 40, 1),
            eventRow(2, 1, "发布", date, "completed", 40, 100, 2),
            eventRow(3, 1, "发布", date, "updated", 100, 100, 1),
            eventRow(4, 2, "联调", date, "progress", 0, 25, 2), reassigned};
        const auto report = [&](int id) {
            return reports.generate({}, projects, members, events, date, false, id);
        };
        const auto all = report(0);
        QVERIFY(all.contains("发布 · 桌面端 · 阿南 · 0% → 100%"));
        QVERIFY(all.contains("联调 · 桌面端 · 阿南 · 当前负责人 小青"));
        QVERIFY(report(1).contains("0% → 40%"));
        QVERIFY(report(1).contains("完成 0 项"));
        QVERIFY(report(1).contains("明日计划"));
        QVERIFY(report(2).contains("40% → 100%"));
        QVERIFY(!report(2).contains("明日计划"));
    }

    void plansAndMarkdown()
    {
        const QVariantList tasks{
            QVariantMap{{"id", 1}, {"title", "接口 [评审]\n<例会>"}, {"dueDate", "2025-01-06"},
                        {"status", "todo"}, {"assigneeId", 1}},
            QVariantMap{{"id", 2}, {"title", "远期"}, {"dueDate", "2025-01-15"}, {"status", "todo"}},
            QVariantMap{{"id", 3}, {"title", "进行事项"}, {"status", "doing"}, {"progress", 35}}};
        const auto text = reports.generate(tasks, {}, members, {}, "2025-01-05", false, 0);
        QVERIFY(text.contains("## 明日计划"));
        QVERIFY(text.contains("接口 \\[评审\\] \\<例会\\>"));
        QVERIFY(text.contains("进行事项 · 未分配 · 进行中 35%"));
        QVERIFY(!text.contains("远期"));
        const auto week = reports.generate(tasks, {}, members, {}, "2025-01-05", true, 1);
        QVERIFY(week.contains("## 下周计划"));
        QVERIFY(!week.contains("进行事项"));
    }

    void notesFollowCalendarAndEventOrder()
    {
        const QVariantList events{
            eventRow(6, 1, "验收", "2025-01-05", "reopened", 100, 80, 1, "退回复核"),
            eventRow(3, 1, "验收", "2025-01-04", "progress", 15, 15, 1, "补充样例"),
            eventRow(5, 1, "验收", "2025-01-05", "completed", 70, 100, 1, "提交成稿"),
            eventRow(1, 1, "验收", "2024-12-29", "created", 0, 0, 1, "上期录入"),
            eventRow(2, 1, "验收", "2024-12-30", "progress", 0, 15, 1, "完成首轮"),
            eventRow(4, 1, "验收", "2025-01-04", "progress", 15, 70, 1, "评审通过"),
            eventRow(7, 1, "验收", "2025-01-06", "completed", 80, 100, 1, "下期归档"),
            eventRow(8, 2, "文档", "2025-01-05", "created", 0, 35, 1, "初稿已完成"),
            eventRow(9, 2, "文档", "2025-01-05", "updated", 35, 35, 1, "修正格式")};
        const auto week = reports.generate({}, projects, members, events, "2025-01-05", true, 1);
        QCOMPARE(week.count("验收"), 1);
        QCOMPARE(week.count("文档"), 1);
        QVERIFY(!week.contains("上期录入"));
        QVERIFY(!week.contains("下期归档"));
        qsizetype previous = -1;
        for (const auto note : {"完成首轮", "补充样例", "评审通过", "提交成稿", "退回复核"}) {
            QCOMPARE(week.count(note), 1);
            QVERIFY(week.indexOf(note) > previous);
            previous = week.indexOf(note);
        }
        QVERIFY(week.contains("初稿已完成"));
        QVERIFY(week.contains("修正格式"));
        QVERIFY(week.contains("完成 0 项"));
        const auto daily = reports.generate({}, projects, members, events, "2025-01-04", false, 1);
        QVERIFY(daily.contains("补充样例") && daily.contains("评审通过"));
        QVERIFY(!daily.contains("完成首轮") && !daily.contains("提交成稿"));
    }

    void personalNotesExcludeOtherMembersAndUnassignedWork()
    {
        const auto date = QStringLiteral("2025-01-02");
        const QVariantList events{
            eventRow(1, 1, "需求评审", date, "progress", 15, 40, 1, "整理我的问题"),
            eventRow(2, 1, "他人交付件", date, "completed", 40, 100, 2, "仅他人可见"),
            eventRow(3, 1, "他人交付件", date, "deleted", 100, 100, 2),
            eventRow(4, 2, "团队任务", date, "created", 0, 15, 0, "未指派记录"),
            eventRow(5, 3, "临时任务", date, "progress", 5, 15, 2, "其他成员记录")};
        const auto mine = reports.generate({}, projects, members, events, date, false, 1);
        QVERIFY(mine.contains("整理我的问题"));
        QVERIFY(mine.contains("15% → 40%"));
        QVERIFY(mine.contains("完成 0 项"));
        for (const auto other : {"他人交付件", "仅他人可见", "已删除", "团队任务", "未指派记录",
                                 "临时任务", "其他成员记录", "阿南", "100%"})
            QVERIFY(!mine.contains(other));
        const auto theirs = reports.generate({}, projects, members, events, date, false, 2);
        QVERIFY(theirs.contains("仅他人可见"));
        QVERIFY(!theirs.contains("整理我的问题"));
        const auto all = reports.generate({}, projects, members, events, date, false, 0);
        QVERIFY(all.contains("整理我的问题") && all.contains("仅他人可见") && all.contains("未指派记录"));
    }

    void notesOnFinishedTasksDoNotCountAsCompletions()
    {
        const auto date = QStringLiteral("2025-01-02");
        const QVariantList events{
            eventRow(1, 1, "归档", "2025-01-01", "completed", 80, 100, 1, "昨天提交"),
            eventRow(2, 1, "归档", date, "progress", 100, 100, 1, "确认回执"),
            eventRow(3, 2, "签收", date, "completed", 0, 100, 1, "收到签字"),
            eventRow(4, 2, "签收", date, "progress", 100, 100, 1, "补充附件")};
        const auto text = reports.generate({}, projects, members, events, date, false, 1);
        QVERIFY(text.contains("完成 1 项"));
        QVERIFY(!text.contains("昨天提交"));
        QCOMPARE(text.count("确认回执"), 1);
        QCOMPARE(text.count("收到签字"), 1);
        QCOMPARE(text.count("补充附件"), 1);
        QVERIFY(text.indexOf("确认回执") > text.indexOf("## 进展与新增"));
    }

    void multilineNotesStayLiteralInMarkdown()
    {
        const auto date = QStringLiteral("2025-01-02");
        auto statusOnly = eventRow(1, 1, "布置环境", date, "progress", 0, 0, 1,
                                   "准备就绪\r\n# 标题\n1. 序号\n- 任务\n![图](link)\n<b>风险</b>");
        statusOnly["status"] = "doing";
        const QVariantList events{statusOnly,
            eventRow(2, 2, "无备注", date, "updated", 0, 0, 1, " \n\t  ")};
        const auto text = reports.generate({}, projects, members, events, date, false, 1);
        QVERIFY(text.contains("布置环境"));
        QVERIFY(text.contains("  - 准备就绪  \n    \\# 标题  \n    1\\. 序号  \n    \\- 任务"));
        QVERIFY(text.contains("!\\[图\\](link)"));
        QVERIFY(text.contains("\\<b\\>风险\\</b\\>"));
        QVERIFY(!text.contains("无备注"));
    }

    void classicIsStillTheDefault()
    {
        const auto date = QStringLiteral("2025-01-05");
        const QVariantList events{eventRow(1, 1, "验收", date, "completed", 20, 100, 1, "已签字")};
        const auto expected = QStringLiteral(
            "# 工作周报 · 2024-12-30 至 2025-01-05\n\n"
            "小青 · 截至 2025-01-05 · 完成 1 项 · 进展及新增 0 项 · 逾期 0 项\n\n"
            "## 本周完成\n\n- 01-05 · 验收 · 桌面端 · 20% → 100%\n  - 已签字\n");
        QCOMPARE(reports.generate({}, projects, members, events, date, true, 1), expected);
        for (const auto &options : {QVariantMap{}, QVariantMap{{"style", "classic"}},
                                    QVariantMap{{"style", "unknown"}}})
            QCOMPARE(reports.generateWithOptions({}, projects, members, events, date, true, 1, options),
                     expected);
    }

    void projectAndProgressGroupDailyTasks()
    {
        const auto date = QStringLiteral("2025-01-05");
        auto mobile = eventRow(2, 2, "优化布局", date, "progress", 20, 80);
        mobile["projectId"] = 2;
        mobile["projectName"] = "移动[端]\n# 内测";
        auto unassigned = eventRow(3, 3, "收集反馈", date, "created", 0, 0);
        unassigned["projectId"] = 0;
        const QVariantList events{eventRow(1, 1, "修复缺陷", date, "progress", 0, 20),
                                  mobile, unassigned, eventRow(4, 4, "提交", date, "completed", 90, 100)};
        auto report = [&](const QString &style) {
            return reports.generateWithOptions({}, projects, members, events, date, false, 1,
                                               {{"style", style}, {"showProject", false}});
        };
        const auto progress = report("progress");
        qsizetype previous = -1;
        for (const auto part : {"## 已完成", "提交", "## 进行中", "优化布局", "修复缺陷",
                                "## 待开始", "收集反馈"}) {
            QVERIFY(progress.indexOf(part) > previous);
            previous = progress.indexOf(part);
        }
        QVERIFY(!progress.contains("桌面端") && !progress.contains("移动"));
        const auto project = report("project");
        QCOMPARE(project.count("桌面端"), 1);
        QVERIFY(project.contains("## 项目 · 桌面端\n\n- 修复缺陷 · 0% → 20%\n- 提交"));
        QVERIFY(project.contains("## 项目 · 移动\\[端\\] # 内测\n\n- 优化布局"));
        QVERIFY(project.contains("## 未归属项目\n\n- 收集反馈"));
    }

    void dateGroupsUseDailySnapshotsAndOnlyThatDaysNotes()
    {
        const QVariantList events{
            eventRow(5, 1, "终稿", "2025-01-05", "completed", 60, 100, 1, "签字"),
            eventRow(3, 1, "草稿", "2024-12-30", "progress", 35, 60, 1, "校对"),
            eventRow(2, 1, "草稿", "2024-12-30", "progress", 0, 35, 1, "拟稿"),
            eventRow(1, 1, "上期", "2024-12-29", "created", 0, 0, 1, "上期日志"),
            eventRow(4, 1, "他人修改", "2025-01-01", "updated", 60, 60, 2, "其他日志"),
            eventRow(6, 1, "下期", "2025-01-06", "reopened", 100, 70, 1, "下期日志")};
        const QVariantList tasks{QVariantMap{{"id", 2}, {"title", "准备会议"}, {"status", "todo"},
                                             {"assigneeId", 1}, {"dueDate", "2025-01-07"}}};
        const auto report = [&](bool dates) {
            return reports.generateWithOptions(tasks, projects, members, events, "2025-01-05", true, 1,
                                               {{"style", "date"}, {"showDates", dates}});
        };
        const auto week = report(true);
        QVERIFY(week.contains("完成 1 项 · 进展及新增 0 项"));
        QVERIFY(week.contains("## 2024-12-30 周一\n\n- 草稿 · 桌面端 · 0% → 60%\n"
                              "  - 11:00 · 拟稿\n  - 11:00 · 校对\n\n"
                              "## 2025-01-05 周日\n\n- 终稿 · 桌面端 · 60% → 100% · 已完成\n"
                              "  - 签字\n\n## 下周计划\n\n- 准备会议"));
        QVERIFY(!week.contains("日志"));
        QCOMPARE(week.count("拟稿"), 1);
        QCOMPARE(week.count("签字"), 1);
        const auto hidden = report(false);
        QVERIFY(hidden.contains("## 周一") && hidden.contains("## 周日"));
        QVERIFY(hidden.contains("拟稿") && hidden.contains("签字"));
        for (const auto part : {"2024", "2025", "12-30", "01-05", "01-07", "11:00", "截至", "到期"})
            QVERIFY(!hidden.contains(part));
    }

    void completedFilterChecksLastCompletionAndCutoff()
    {
        const QVariantList events{
            eventRow(1, 1, "归档", "2024-12-30", "progress", 0, 60, 1, "整理中"),
            eventRow(2, 1, "归档", "2025-01-05", "completed", 60, 100, 1, "已签收"),
            eventRow(3, 1, "归档", "2025-01-06", "reopened", 100, 70),
            eventRow(4, 2, "重开", "2025-01-02", "completed", 70, 100),
            eventRow(5, 2, "重开", "2025-01-03", "reopened", 100, 70),
            eventRow(6, 3, "转交", "2025-01-02", "completed", 70, 100),
            eventRow(7, 3, "转交", "2025-01-03", "reopened", 100, 50, 2),
            eventRow(8, 3, "转交", "2025-01-04", "completed", 50, 100, 2),
            eventRow(9, 4, "旧事", "2024-12-29", "completed", 70, 100),
            eventRow(10, 4, "旧事", "2025-01-03", "progress", 100, 100, 1, "补记"),
            eventRow(11, 5, "即时办结", "2025-01-04", "created", 0, 100)};
        const QVariantList tasks{QVariantMap{{"id", 6}, {"title", "待处理"}, {"assigneeId", 1},
                                             {"dueDate", "2025-01-06"}, {"status", "todo"}}};
        for (const auto &style : QStringList{"classic", "progress", "project", "date"}) {
            const QVariantMap options{{"style", style}, {"onlyCompleted", true}};
            const auto week = reports.generateWithOptions(tasks, projects, members, events,
                                                         "2025-01-05", true, 1, options);
            QVERIFY(week.contains("完成 2 项") && week.contains("即时办结") && week.contains("已签收"));
            QCOMPARE(week.count("归档"), 1);
            if (style == "date")
                QVERIFY(!week.contains("整理中") && !week.contains("## 2024-12-30"));
            for (const auto part : {"重开", "转交", "旧事", "补记", "待处理", "逾期", "计划", "进展及新增"})
                QVERIFY(!week.contains(part));
            const auto day = reports.generateWithOptions(tasks, projects, members, events,
                                                        "2025-01-03", false, 1, options);
            QVERIFY(day.contains("本期没有符合条件的已完成任务。"));
        }
    }

    void optionalFieldsAndReminders()
    {
        auto overdue = eventRow(1, 1, "排查", "2025-01-05", "progress", 20, 35, 1, "检查日志");
        overdue["dueDate"] = "2025-01-01";
        auto planned = eventRow(2, 2, "评审", "2025-01-05", "progress", 15, 30, 1, "接收材料");
        planned["dueDate"] = "2025-01-06";
        const QVariantList events{overdue, planned};
        const QVariantList tasks{
            QVariantMap{{"id", 3}, {"title", "旧计划"}, {"assigneeId", 1}, {"dueDate", "2025-01-01"}},
            QVariantMap{{"id", 4}, {"title", "新计划"}, {"assigneeId", 1}, {"dueDate", "2025-01-06"}}};
        for (const auto &style : QStringList{"classic", "progress", "project", "date"}) {
            const QVariantMap options{{"style", style}, {"showDates", false}, {"showProgress", false},
                                      {"showNotes", false}, {"showProject", false}, {"showSummary", false},
                                      {"showPlan", false}, {"showOverdue", false}};
            for (const bool weekly : {true, false}) {
                const auto text = reports.generateWithOptions(tasks, projects, members, events,
                                                             "2025-01-05", weekly, 1, options);
                QVERIFY(text.contains("排查") && text.contains("评审"));
                QCOMPARE(text.contains("桌面端"), style == "project");
                for (const auto part : {"%", "→", "01-05", "2025", "检查日志", "接收材料", "截至",
                                        "小青", "到期", "逾期", "计划", "进展及新增"})
                    QVERIFY(!text.contains(part));
            }
        }
        const auto noPlan = reports.generateWithOptions(tasks, projects, members, events,
                                                       "2025-01-05", false, 1, {{"showPlan", false}});
        QVERIFY(noPlan.contains("旧计划") && noPlan.contains("逾期 2 项") && !noPlan.contains("新计划"));
        const auto noOverdue = reports.generateWithOptions(tasks, projects, members, events,
                                                          "2025-01-05", false, 1, {{"showOverdue", false}});
        QVERIFY(noOverdue.contains("新计划") && !noOverdue.contains("旧计划") && !noOverdue.contains("逾期"));
    }

    void saveUtf8()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto url = QUrl::fromLocalFile(dir.filePath("工作日报.md"));
        const auto text = reports.generate({}, {}, {}, {}, "2025-01-05", false, 0);
        QVERIFY(text.contains("本期暂无"));
        QVERIFY(reports.save(url, "old"));
        QVERIFY(reports.save(url, text));
        QFile file(url.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), text.toUtf8());
        QVERIFY(!reports.save(QUrl("https://example.invalid/test.md"), text));
        QVERIFY(!reports.save(QUrl(), text));
    }
};

QTEST_GUILESS_MAIN(ReportsTest)
#include "reports_test.moc"
