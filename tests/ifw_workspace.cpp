#include "store.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>

#include <cstdio>
#include <filesystem>

namespace {
void require(bool condition, const QString &message)
{
    if (!condition)
        throw message;
}

// Never fall back to QStandardPaths or follow a junction into a real profile.
QString workspacePath(const QString &argument, bool seed)
{
    const QDir root(QDir::current().canonicalPath());
    require(root.exists("src/store.cpp") && root.exists("tests/ifw_workspace.cpp"),
            "请从日序项目根目录运行");
    require(QDir::isAbsolutePath(argument), "测试工作区必须使用绝对路径");
    const auto parts = root.relativeFilePath(QDir::cleanPath(argument)).split('/');
    require(parts.size() == 3 && parts[0] == "build" && parts[1].startsWith("ifw-e2e-")
            && parts[1].size() > 8 && !parts[1].contains(':') && parts[2] == "profile",
            "只允许使用当前项目的 build/ifw-e2e-*/profile");
    QDir dir(root);
    for (const auto &part : parts) {
        const QFileInfo next(dir.filePath(part));
        require(!next.isSymLink() && !next.isJunction(), "测试目录不能是链接或联接");
        if (!next.exists())
            require(seed && dir.mkdir(part), "无法创建或找到测试目录");
        require(dir.cd(part) && dir.canonicalPath() == dir.absolutePath(), "测试目录路径异常");
    }
    const auto path = dir.filePath("workspace.sqlite");
    const QFileInfo file(path);
    require(!file.isSymLink() && !file.isJunction(), "不能使用链接数据库");
    for (const auto suffix : {"-wal", "-shm", "-journal", ".lock"}) {
        const QFileInfo sidecar(path + suffix);
        require(!sidecar.exists() && !sidecar.isSymLink(), "请先完整关闭测试数据库");
    }
    if (seed) {
        require(!file.exists(), "目标数据库已存在，拒绝覆盖");
    } else {
        std::error_code error;
        require(file.isFile() && std::filesystem::hard_link_count(file.filesystemFilePath(), error) == 1
                && !error, "缺少独立的测试数据库");
    }
    return path;
}

const QString dayKey = "day/2026-12-24/1";
const QString weekKey = "week/2026-12-21/1";
const QString dayDraft = "# 工作日报\n\n提交首批样品，待确认颜色。";
const QString weekDraft = "# 工作周报\n\n- 与客户核对清单\n- 下周跟进第二批样品";

void seedWorkspace(const QString &path)
{
    Store store;
    require(store.open(path) && store.needsSetup(), "初始化测试库失败");
    require(store.finishSetup("林禾", "设计师", "#DBE5FF", "sand", false), "首次设置失败");
    require(store.setAppearance("midnight", false, false), "设置外观失败");
    const auto project = store.saveProject({{"name", "样品交付"}, {"color", "#6379DE"},
                                            {"description", "包装与印刷"}, {"dueDate", "2027-01-06"}});
    require(project > 0, "创建项目失败");
    const auto task = store.saveTask({{"title", "复核色样"}, {"description", "核对两批样品"},
                                     {"assigneeId", 1}, {"projectId", project},
                                     {"priority", "high"}, {"dueDate", "2026-12-24"}});
    require(task > 0, "创建任务失败");
    require(store.saveTask({{"id", task}, {"progress", 35}, {"progressNote", "收到色稿"}}) == task
            && store.saveTask({{"id", task}, {"progress", 72}, {"progressNote", "首批已提交"}}) == task,
            "记录进展失败");
    require(store.saveDraft(dayKey, "日报原文", dayDraft)
            && store.saveDraft(weekKey, "周报原文", weekDraft), "写入手动报告失败");
}

void checkDatabase(const QString &path)
{
    const auto cleanup = qScopeGuard([] { QSqlDatabase::removeDatabase("integrity"); });
    auto db = QSqlDatabase::addDatabase("QSQLITE", "integrity");
    db.setDatabaseName(path);
    db.setConnectOptions("QSQLITE_OPEN_READONLY");
    require(db.open(), "无法只读打开副本");
    QSqlQuery q(db);
    require(q.exec("PRAGMA integrity_check") && q.next() && q.value(0) == "ok" && !q.next(),
            "SQLite 完整性检查失败");
    require(q.exec("PRAGMA foreign_key_check") && !q.next() && !q.lastError().isValid(),
            "SQLite 外键检查失败");
    require(q.exec("SELECT count(*) FROM report_drafts") && q.next() && q.value(0).toInt() == 2,
            "报告草稿数量异常");
}

void verifyWorkspace(const QString &path)
{
    // Store::open initializes tables and WAL. Verify a copy so the byte-level
    // digest of the original can be compared across every IFW operation.
    QTemporaryDir copy(QFileInfo(path).absolutePath() + "/readback-XXXXXX");
    const auto replica = copy.filePath("workspace.sqlite");
    require(copy.isValid() && QFile::copy(path, replica), "复制测试数据库失败");
    checkDatabase(replica);
    Store store;
    require(store.open(replica), "Store 无法重开数据库");
    require(!store.needsSetup() && !store.hasDemo() && store.members().size() == 1,
            "首次启动状态或成员数量异常");
    const auto owner = store.members().first().toMap();
    require(owner["id"] == 1 && owner["name"] == "林禾" && owner["role"] == "设计师"
            && owner["color"] == "#DBE5FF", "个人资料被更改");
    require(store.themeName() == "midnight" && !store.motionEnabled() && !store.backgroundMotionEnabled(),
            "主题或动效设置被更改");
    require(store.projects().size() == 1 && store.tasks().size() == 1, "项目或任务数量异常");
    const auto project = store.projects().first().toMap();
    const auto task = store.tasks().first().toMap();
    require(project["name"] == "样品交付" && project["color"] == "#6379DE"
            && project["description"] == "包装与印刷" && project["dueDate"] == "2027-01-06",
            "项目内容被更改");
    require(task["title"] == "复核色样" && task["description"] == "核对两批样品"
            && task["projectId"] == project["id"] && task["assigneeId"] == 1
            && task["progress"] == 72 && task["priority"] == "high" && task["status"] == "doing"
            && task["dueDate"] == "2026-12-24", "任务内容或归属被更改");
    const auto log = store.progressHistory(task["id"].toInt(), 1);
    require(log.size() == 2 && log.first().toMap().value("progressNote") == "首批已提交"
            && log.first().toMap().value("previousProgress") == 35
            && log.last().toMap().value("progressNote") == "收到色稿"
            && log.last().toMap().value("previousProgress") == 0, "进度历史被更改");
    const auto day = store.reportDraft(dayKey);
    const auto week = store.reportDraft(weekKey);
    require(day["original"] == "日报原文" && day["text"] == dayDraft
            && week["original"] == "周报原文" && week["text"] == weekDraft, "报告原文或草稿被更改");
}
} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    try {
        require(args.size() == 3 && (args[1] == "seed" || args[1] == "verify"),
                "usage: ifw_workspace seed|verify <absolute profile directory>");
        const bool seed = args[1] == "seed";
        if (seed)
            seedWorkspace(workspacePath(args[2], true));
        const auto path = workspacePath(args[2], false);
        verifyWorkspace(path);
        QFile file(path);
        QCryptographicHash digest(QCryptographicHash::Sha256);
        require(file.open(QIODevice::ReadOnly) && digest.addData(&file), "计算文件摘要失败");
        std::printf("PASS %s owner=林禾 theme=midnight motion=off background=off projects=1 tasks=1 "
                    "progress=72 logs=2 drafts=2 integrity=ok foreign_keys=ok sha256=%s\n",
                    args[1].toUtf8().constData(), digest.result().toHex().constData());
        return 0;
    } catch (const QString &error) {
        std::fprintf(stderr, "FAIL %s\n", error.toUtf8().constData());
        return 1;
    }
}
