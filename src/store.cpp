#include "language.h"
#include "store.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTemporaryFile>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace {
enum Table { Projects, Members, Tasks, Events, TableCount };
const std::array<QString, TableCount> tables = {"projects", "members", "tasks", "events"};

struct Failure {
    QString message;
};

struct Preferences {
    bool needsSetup = true;
    QString themeName = QStringLiteral("mist");
    bool motionEnabled = true;
    bool backgroundMotionEnabled = true;
};

bool knownTheme(const QString &theme)
{
    return theme == "mist" || theme == "sand" || theme == "midnight" || theme == "forest";
}

// Stable bit positions shared with the report draft keys. Append new flags
// without reordering these, so saved preferences retain their meaning.
const std::array<QString, 8> reportFlags = {
    "onlyCompleted", "showProgress", "showDates", "showNotes",
    "showProject", "showSummary", "showPlan", "showOverdue"
};

bool knownReportStyle(const QString &style)
{
    return style == "classic" || style == "progress" || style == "project" || style == "date";
}

bool validDraftKey(const QString &key)
{
    // Legacy keys were opaque. Keep them intact, including aggregate drafts
    // (member 0), while validating the new style/decimal-mask suffix.
    if (key.count('/') <= 2)
        return !key.isEmpty();
    const auto parts = key.split('/');
    if (parts.size() != 5 || (parts[0] != "day" && parts[0] != "week") ||
        parts[1].isEmpty() || QDate::fromString(parts[1], Qt::ISODate).toString(Qt::ISODate) != parts[1] ||
        !knownReportStyle(parts[3]))
        return false;
    bool validOwner, validMask;
    const uint owner = parts[2].toUInt(&validOwner);
    const uint mask = parts[4].toUInt(&validMask);
    return validOwner && QString::number(owner) == parts[2] && validMask &&
           mask <= 255 && QString::number(mask) == parts[4];
}

QString timestamp() { return QDateTime::currentDateTime().toString(Qt::ISODateWithMs); }

int number(const QVariant &value)
{
    bool ok;
    const double n = value.toDouble(&ok);
    if (!ok || n < 0 || n > std::numeric_limits<int>::max() || std::floor(n) != n)
        throw Failure{Language::tr("编号或进度值无效")};
    return int(n);
}

QString field(const QVariantMap &map, const QString &name, const QString &fallback = {})
{
    const QString text = map.value(name, fallback).toString().trimmed();
    // Bind an empty string rather than an SQL NULL for optional text fields.
    return text.isEmpty() ? QStringLiteral("") : text;
}

QString dueDate(const QVariantMap &map)
{
    const QString value = field(map, "dueDate");
    if (!value.isEmpty() && QDate::fromString(value, Qt::ISODate).toString(Qt::ISODate) != value)
        throw Failure{Language::tr("请输入有效日期，例如 2026-05-20")};
    return value;
}

QVariantMap readRow(const QSqlQuery &query)
{
    QVariantMap result;
    const QSqlRecord record = query.record();
    for (int i = 0; i < record.count(); ++i) {
        QVariant value = record.value(i);
        const QString key = record.fieldName(i);
        if (value.typeId() == QMetaType::LongLong || key == "projectId" || key == "assigneeId" || key == "predecessorId")
            value = value.toInt();
        result.insert(key, value);
    }
    return result;
}

QVariantMap taskFields(const QVariantMap &before, const QVariantMap &patch, const QString &at)
{
    QVariantMap input = before;
    input.insert(patch);
    const QString title = field(input, "title");
    if (title.isEmpty())
        throw Failure{Language::tr("请输入任务标题")};

    const QString priority = field(input, "priority", "medium");
    if (priority != "high" && priority != "medium" && priority != "low")
        throw Failure{Language::tr("请选择有效的优先级")};

    QString status = field(input, "status", "todo");
    int progress = number(input.value("progress", 0));
    if (progress > 100)
        throw Failure{Language::tr("进度应在 0 到 100 之间")};
    if (patch.contains("progress") && !patch.contains("status"))
        status = progress == 100 ? "done" : status == "waiting" ? "waiting" : progress == 0 ? "todo" : "doing";

    if (status == "done")
        progress = 100;
    else if (status == "todo")
        progress = 0;
    else if (status == "waiting") {
        if (progress == 100) throw Failure{Language::tr("等待反馈的任务进度须低于 100%")};
    } else if (status == "doing") {
        if (progress == 100)
            progress = patch.contains("progress") ? 99 : 50;
    } else {
        throw Failure{Language::tr("请选择有效的任务状态")};
    }

    QString completedAt = QStringLiteral("");
    const auto start = field(input, "startDate");
    const auto due = dueDate(input);
    if (!start.isEmpty() && (QDate::fromString(start, Qt::ISODate).toString(Qt::ISODate) != start ||
                             (!due.isEmpty() && start > due)))
        throw Failure{Language::tr("开始日期无效或晚于截止日期")};
    if (status == "done")
        completedAt = before.value("status") == "done" ? before.value("completedAt").toString() : at;
    return {
        {"title", title}, {"description", field(input, "description")},
        {"projectId", number(input.value("projectId", 0))},
        {"assigneeId", number(input.value("assigneeId", 1))},
        {"status", status}, {"priority", priority}, {"progress", progress},
        {"predecessorId", number(input.value("predecessorId",0))},
        {"startDate", start}, {"dueDate", due}, {"createdAt", before.value("createdAt", at)},
        {"completedAt", completedAt}, {"updatedAt", at}
    };
}

QVariantMap namedFields(Table table, const QVariantMap &before, const QVariantMap &patch)
{
    QVariantMap input = before;
    input.insert(patch);
    const QString name = field(input, "name");
    if (name.isEmpty())
        throw Failure{table == Members ? Language::tr("请输入成员姓名") : Language::tr("请输入项目名称")};
    const QString color = field(input, "color", table == Members ? "#D6EAE7" : "#0EAA90");
    static const QRegularExpression rgb("^#[0-9a-fA-F]{6}$");
    if (!rgb.match(color).hasMatch())
        throw Failure{Language::tr("颜色应使用六位十六进制色值")};

    QVariantMap result{{"name", name}, {"color", color}};
    if (table == Members) {
        result.insert("role", field(input, "role"));
    } else {
        result.insert("description", field(input, "description"));
        result.insert("dueDate", dueDate(input));
    }
    return result;
}

bool isProgressEntry(const QVariantMap &row, const QString &priorStatus)
{
    const auto kind = row.value("kind").toString();
    return kind != "deleted" && (!row.value("progressNote").toString().isEmpty()
        || kind == "progress" || kind == "completed" || kind == "reopened"
        || row.value("progress") != row.value("previousProgress")
        || row.value("status").toString() != priorStatus);
}

QString eventKind(const QVariantMap &before, const QVariantMap &after, const QString &note)
{
    if (after.value("status") == "done" && before.value("status") != "done")
        return "completed";
    if (before.isEmpty())
        return "created";
    if (before.value("status") == "done" && after.value("status") != "done")
        return "reopened";
    if (!note.isEmpty())
        return "progress";
    return "updated";
}
} // namespace

struct Store::Database {
    QSqlDatabase sql = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    std::array<QVariantList, TableCount> rows;
    bool demo = false;
    Preferences preferences;
    std::array<QVariantMap, 2> reportPreferences;

    // Normal edits stage the affected rows only. Batch operations and deletions
    // replace the snapshot in one pass. Publish either result after COMMIT.
    std::array<QVariantList, TableCount> staged;
    bool reload = false;
    int displacedEvent = 0;

    ~Database()
    {
        const QString connection = sql.connectionName();
        sql.close();
        sql = {};
        QSqlDatabase::removeDatabase(connection);
    }

    QSqlQuery run(const QString &statement, const QVariantList &args = {})
    {
        QSqlQuery query(sql);
        if (args.isEmpty()) {
            if (!query.exec(statement))
                throw Failure{query.lastError().text()};
        } else {
            if (!query.prepare(statement))
                throw Failure{query.lastError().text()};
            for (const QVariant &arg : args)
                query.addBindValue(arg);
            if (!query.exec())
                throw Failure{query.lastError().text()};
        }
        return query;
    }

    void snapshotInto(QTemporaryFile &snapshot)
    {
        if (!snapshot.open())
            throw Failure{snapshot.errorString()};
        const QString path = snapshot.fileName();
        snapshot.close();
        run("VACUUM INTO ?", {path});
    }

    void backupBeforeUpgrade(const QString &filePath, int version)
    {
        const auto base = QFileInfo(filePath).absoluteFilePath() + ".v" + QString::number(version);
        QString destination = base + ".bak";
        for (int n = 1; QFileInfo::exists(destination) || QFileInfo(destination).isSymLink(); ++n)
            destination = base + "." + QString::number(n) + ".bak";
        try {
            // Finish the SQLite snapshot in the same directory first. rename
            // refuses an existing destination, including a concurrent backup.
            QTemporaryFile snapshot(base + "-XXXXXX");
            snapshotInto(snapshot);
            if (!snapshot.rename(destination))
                throw Failure{snapshot.errorString()};
            snapshot.setAutoRemove(false);
        } catch (const Failure &error) {
            throw Failure{Language::tr("无法创建升级前备份，数据尚未升级。请检查目录写入权限和磁盘空间后重试。\n%1\n%2")
                          .arg(QDir::toNativeSeparators(destination), error.message)};
        }
    }

    QString selectRows(int table) const
    {
        if (table != Tasks)
            return "SELECT * FROM " + tables[table];
        // Keep the display value distinct from progressNote, which is input
        // for a single update only. Reassignment must not reveal another
        // person's last log in the task list.
        return R"(SELECT tasks.*, COALESCE((
            SELECT progressNote FROM events
            WHERE taskId=tasks.id AND assigneeId=COALESCE(tasks.assigneeId,0)
              AND progressNote<>''
            ORDER BY at DESC,id DESC LIMIT 1
        ),'') AS latestProgressNote FROM tasks)";
    }

    QVariantMap get(Table table, int id)
    {
        auto query = run(selectRows(table) + " WHERE id=?", {id});
        if (!query.next())
            throw Failure{Language::tr("记录不存在或已被移除")};
        return readRow(query);
    }

    void transaction(const std::function<void(Database &)> &operation, bool snapshot = false)
    {
        staged = {};
        displacedEvent = 0;
        reload = false;
        bool hasDemo = demo;
        run(snapshot ? "BEGIN" : "BEGIN IMMEDIATE");
        try {
            operation(*this);
            if (reload) {
                hasDemo = false;
                for (int t = 0; t < TableCount; ++t) {
                    staged[t].clear();
                    auto query = run(selectRows(t) +
                                     (t == Events ? " ORDER BY at,id" : " ORDER BY id"));
                    while (query.next()) {
                        auto row = readRow(query);
                        hasDemo |= row.value("isDemo").toBool();
                        staged[t].append(std::move(row));
                    }
                    if (query.lastError().isValid())
                        throw Failure{query.lastError().text()};
                }
            }
            run("COMMIT");
        } catch (...) {
            sql.rollback();
            throw;
        }

        if (reload) {
            rows = std::move(staged);
            demo = hasDemo;
            return;
        }
        // A date edit changes the event's sort key. Remove its old position
        // only after the transaction commits, then merge the affected rows.
        if (displacedEvent)
            rows[Events].removeIf([this](const QVariant &v) {
                return v.toMap().value("id").toInt() == displacedEvent;
            });
        for (int t = 0; t < TableCount; ++t) {
            auto &cached = rows[t];
            for (const QVariant &row : std::as_const(staged[t])) {
                const auto key = row.toMap();
                auto pos = std::lower_bound(cached.cbegin(), cached.cend(), key,
                    [t](const QVariant &item, const QVariantMap &key) {
                        const auto other = item.toMap();
                        if (t == Events && other.value("at") != key.value("at"))
                            return other.value("at").toString() < key.value("at").toString();
                        return other.value("id").toInt() < key.value("id").toInt();
                    });
                if (pos == cached.cend())
                    cached.append(row);
                else if (t == Events && pos->toMap().value("id") != key.value("id"))
                    cached.insert(pos - cached.cbegin(), row);
                else
                    cached[pos - cached.cbegin()] = row;
            }
        }
    }

    void initializePreferences(bool newWorkspace)
    {
        // Two independent rows. Older workspaces have no choices yet, so the
        // report page uses its classic layout and the original draft key.
        run(R"(CREATE TABLE IF NOT EXISTS report_preferences (
            weekly INTEGER PRIMARY KEY CHECK(weekly IN (0,1)),
            style TEXT NOT NULL, mask INTEGER NOT NULL CHECK(mask BETWEEN 0 AND 255)
        ))");
        // A missing row on a v1/v2 workspace means the existing profile is ready.
        run(R"(CREATE TABLE IF NOT EXISTS workspace_preferences (
            id INTEGER PRIMARY KEY CHECK(id=1), needsSetup INTEGER NOT NULL,
            themeName TEXT NOT NULL, motionEnabled INTEGER NOT NULL,
            backgroundMotionEnabled INTEGER NOT NULL
        ))");
        run(R"(INSERT OR IGNORE INTO workspace_preferences
               (id,needsSetup,themeName,motionEnabled,backgroundMotionEnabled) VALUES(1,?,?,1,1))",
            {int(newWorkspace), preferences.themeName});
        loadPreferences();
    }

    void loadPreferences()
    {
        auto reports = run("SELECT weekly,style,mask FROM report_preferences");
        while (reports.next()) {
            const auto style = reports.value(1).toString();
            const auto mask = reports.value(2).toInt();
            if (!knownReportStyle(style) || mask < 0 || mask > 255)
                continue;
            auto &options = reportPreferences[reports.value(0).toBool()];
            options.insert("style", style);
            for (size_t i = 0; i < reportFlags.size(); ++i)
                options.insert(reportFlags[i], bool(mask & (1 << i)));
        }
        if (reports.lastError().isValid())
            throw Failure{reports.lastError().text()};

        auto query = run(R"(SELECT needsSetup,themeName,motionEnabled,backgroundMotionEnabled
                            FROM workspace_preferences WHERE id=1)");
        if (!query.next())
            throw Failure{Language::tr("无法读取工作台设置")};
        preferences.needsSetup = query.value(0).toBool();
        const auto theme = query.value(1).toString();
        if (knownTheme(theme))
            preferences.themeName = theme;
        preferences.motionEnabled = query.value(2).toBool();
        preferences.backgroundMotionEnabled = query.value(3).toBool();
    }

    void storePreferences(const Preferences &next)
    {
        if (!knownTheme(next.themeName))
            throw Failure{Language::tr("请选择有效的主题")};
        const auto query = run(R"(UPDATE workspace_preferences SET needsSetup=?,themeName=?,
                                  motionEnabled=?,backgroundMotionEnabled=?
                                  WHERE id=1 AND needsSetup=?)",
            {int(next.needsSetup), next.themeName, int(next.motionEnabled),
             int(next.backgroundMotionEnabled), int(preferences.needsSetup)});
        if (query.numRowsAffected() != 1)
            throw Failure{Language::tr("工作台设置已变更，请重新打开应用")};
    }

    void initialize(const QString &filePath, OpenMode mode)
    {
        if (mode != OpenMode::Desktop && !QFileInfo(filePath).isFile())
            throw Failure{Language::tr("请先打开日序，完成个人设置")};
        if (filePath.isEmpty() || (filePath != ":memory:" && !QDir().mkpath(QFileInfo(filePath).absolutePath())))
            throw Failure{Language::tr("无法创建数据目录")};
        sql.setDatabaseName(filePath);
        sql.setConnectOptions(mode == OpenMode::ExistingReadOnly
            ? "QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000" : "QSQLITE_BUSY_TIMEOUT=5000");
        if (!sql.open())
            throw Failure{sql.lastError().text()};
        int schemaVersion;
        {
            auto version = run("PRAGMA user_version");
            if (!version.next() || version.value(0).toInt() > 3)
                throw Failure{Language::tr("数据版本过高，请升级应用后再打开")};
            schemaVersion = version.value(0).toInt();
        }
        // Only the desktop may initialize or upgrade a workspace.
        if (mode != OpenMode::Desktop) {
            if (schemaVersion != 3) throw Failure{Language::tr("请先打开日序，完成数据升级")};
            run("PRAGMA foreign_keys=ON");
            transaction([this](Database &) { loadPreferences(); reload = true; }, true);
            return;
        }
        if (schemaVersion == 1 || schemaVersion == 2)
            backupBeforeUpgrade(filePath, schemaVersion);
        run("PRAGMA foreign_keys=ON");
        run("PRAGMA journal_mode=WAL");
        transaction([this, schemaVersion](Database &) {
            run(R"(CREATE TABLE IF NOT EXISTS report_drafts (
                reportKey TEXT PRIMARY KEY, original TEXT NOT NULL, text TEXT NOT NULL
            ))");
            run(R"(CREATE TABLE IF NOT EXISTS projects (
                id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, color TEXT NOT NULL,
                description TEXT NOT NULL, dueDate TEXT NOT NULL, isDemo INTEGER NOT NULL DEFAULT 0
            ))");
            run(R"(CREATE TABLE IF NOT EXISTS members (
                id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, color TEXT NOT NULL,
                role TEXT NOT NULL, isDemo INTEGER NOT NULL DEFAULT 0
            ))");
            // SQLite cannot widen a CHECK in place. Rebuild inside the same
            // transaction and retain IDs, including the high-water mark of deleted tasks.
            const bool upgrade = schemaVersion == 1 || schemaVersion == 2;
            if (upgrade) {
                if (!sql.record("tasks").contains("startDate"))
                    run("ALTER TABLE tasks ADD COLUMN startDate TEXT NOT NULL DEFAULT ''");
                run("ALTER TABLE tasks RENAME TO tasks_legacy");
            }
            run(R"(CREATE TABLE IF NOT EXISTS tasks (
                id INTEGER PRIMARY KEY AUTOINCREMENT, title TEXT NOT NULL, description TEXT NOT NULL,
                projectId INTEGER REFERENCES projects(id), assigneeId INTEGER REFERENCES members(id),
                status TEXT NOT NULL, priority TEXT NOT NULL, progress INTEGER NOT NULL,
                dueDate TEXT NOT NULL, createdAt TEXT NOT NULL, updatedAt TEXT NOT NULL,
                completedAt TEXT NOT NULL, isDemo INTEGER NOT NULL DEFAULT 0,
                startDate TEXT NOT NULL DEFAULT '',
                predecessorId INTEGER REFERENCES tasks(id) ON DELETE SET NULL,
                CHECK ((status='todo' AND progress=0) OR (status IN ('doing','waiting') AND progress BETWEEN 0 AND 99)
                    OR (status='done' AND progress=100))
            ))");
            if (upgrade) {
                run(R"(INSERT INTO tasks(id,title,description,projectId,assigneeId,status,priority,progress,
                      dueDate,createdAt,updatedAt,completedAt,isDemo,startDate)
                    SELECT id,title,COALESCE(description,''),NULLIF(projectId,0),NULLIF(assigneeId,0),
                      status,priority,progress,COALESCE(dueDate,''),createdAt,updatedAt,
                      COALESCE(completedAt,''),isDemo,startDate FROM tasks_legacy)");
                run(R"(INSERT INTO sqlite_sequence(name,seq) SELECT 'tasks',0
                    WHERE NOT EXISTS(SELECT 1 FROM sqlite_sequence WHERE name='tasks'))");
                run(R"(UPDATE sqlite_sequence SET seq=MAX(seq,
                    COALESCE((SELECT seq FROM sqlite_sequence WHERE name='tasks_legacy'),0),
                    COALESCE((SELECT MAX(taskId) FROM events),0)) WHERE name='tasks')");
                run("DROP TABLE tasks_legacy");
            }
            // Snapshots remain valid after their task, project or assignee is removed.
            run(R"(CREATE TABLE IF NOT EXISTS events (
                id INTEGER PRIMARY KEY AUTOINCREMENT, taskId INTEGER NOT NULL, title TEXT NOT NULL,
                projectId INTEGER NOT NULL, assigneeId INTEGER NOT NULL, kind TEXT NOT NULL,
                projectName TEXT NOT NULL, assigneeName TEXT NOT NULL, status TEXT NOT NULL,
                dueDate TEXT NOT NULL, progress INTEGER NOT NULL, previousProgress INTEGER NOT NULL,
                at TEXT NOT NULL, isDemo INTEGER NOT NULL DEFAULT 0
            ))");
            // New and v1 workspaces share the same migration. Retain every
            // existing event and leave its previously unrecorded note empty.
            if (schemaVersion < 2)
                run("ALTER TABLE events ADD COLUMN progressNote TEXT NOT NULL DEFAULT ''");
            run(R"(CREATE INDEX IF NOT EXISTS event_notes
                   ON events(taskId,assigneeId,at DESC,id DESC) WHERE progressNote<>'')");
            run("CREATE INDEX IF NOT EXISTS event_timeline ON events(taskId,at,id)");
            run("CREATE INDEX IF NOT EXISTS task_project ON tasks(projectId)");
            run("CREATE INDEX IF NOT EXISTS task_assignee ON tasks(assigneeId)");
            run("INSERT OR IGNORE INTO members(id,name,color,role) VALUES(1,'','#D6EAE7','')");
            initializePreferences(schemaVersion == 0);
            run("PRAGMA user_version=3");
            reload = true;
        });
    }

    void recordEvent(int taskId, const QString &kind, int previous, const QString &at,
                     const QString &note = QStringLiteral(""))
    {
        auto query = run(R"(INSERT INTO events
            (taskId,title,projectId,assigneeId,kind,projectName,assigneeName,status,
             dueDate,progress,previousProgress,at,isDemo,progressNote)
            SELECT t.id,t.title,COALESCE(t.projectId,0),COALESCE(t.assigneeId,0),?,
                COALESCE(p.name,''),COALESCE(m.name,''),t.status,t.dueDate,t.progress,?,?,t.isDemo,?
            FROM tasks t LEFT JOIN projects p ON p.id=t.projectId
                         LEFT JOIN members m ON m.id=t.assigneeId WHERE t.id=?)",
            {kind, previous, at, note, taskId});
        if (query.numRowsAffected() != 1)
            throw Failure{Language::tr("任务历史写入失败，已撤销本次更改")};
        if (!reload)
            staged[Events].append(get(Events, query.lastInsertId().toInt()));
    }

    int save(Table table, const QVariantMap &patch, bool sample = false, const QString &at = timestamp())
    {
        int id = number(patch.value("id", 0));
        const QVariantMap before = id ? get(table, id) : QVariantMap{};
        // The field builders whitelist editable columns. A QML form can send an
        // entire object without overwriting its timestamps or demo ownership.
        QVariantMap fields = table == Tasks ? taskFields(before, patch, at)
                                            : namedFields(table, before, patch);
        if (table == Tasks) {
            const int source = fields.value("predecessorId").toInt();
            if (id && source != before.value("predecessorId").toInt())
                throw Failure{Language::tr("接续关系仅可在新建任务时设置")};
            if (source && !id) {
                const auto parent = get(Tasks,source);
                if (parent.value("status") != "done" || parent.value("assigneeId").toInt() != 1
                    || fields.value("assigneeId").toInt() != 1)
                    throw Failure{Language::tr("请选择本人已完成的任务作为前序任务")};
            }
        }
        const auto note = table == Tasks ? field(patch, "progressNote") : QString();
        if (table == Tasks && note.isEmpty() &&
            (fields.value("status") != before.value("status", "todo") ||
             fields.value("progress") != before.value("progress", 0)))
            throw Failure{Language::tr("更新任务进度或状态时，请填写进度日志")};
        if (id) {
            bool different = !note.isEmpty();
            for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
                if (it.key() != "updatedAt" && it.value() != before.value(it.key())) {
                    different = true;
                    break;
                }
            }
            if (!different)
                return id;
        } else {
            fields.insert("isDemo", int(sample));
        }

        QStringList columns;
        QStringList placeholders;
        QVariantList values;
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
            const QString key = it.key();
            const QString param = key == "projectId" || key == "assigneeId" || key == "predecessorId" ? "NULLIF(?,0)" : "?";
            columns.append(key);
            placeholders.append(id ? key + "=" + param : param);
            values.append(it.value());
        }
        if (!id) {
            auto insert = run("INSERT INTO " + tables[table] + "(" + columns.join(',') +
                              ") VALUES (" + placeholders.join(',') + ")", values);
            id = insert.lastInsertId().toInt();
        } else {
            values.append(id);
            run("UPDATE " + tables[table] + " SET " + placeholders.join(',') + " WHERE id=?", values);
        }
        if (table == Tasks)
            recordEvent(id, eventKind(before, fields, note), before.value("progress").toInt(), at, note);
        if (!reload)
            staged[table].append(get(table, id));
        return id;
    }

    int saveDatedTask(QVariantMap patch)
    {
        const auto date = patch.take("logDate").toString();
        const auto now = timestamp();
        if (date.isEmpty() || date == now.left(10))
            return save(Tasks, patch, false, now);
        if (QDate::fromString(date, Qt::ISODate).toString(Qt::ISODate) != date || date > now.left(10))
            throw Failure{Language::tr("请选择今天或更早的有效日期")};
        if (field(patch,"progressNote").isEmpty())
            throw Failure{Language::tr("补录时请填写进度说明")};
        const int taskId = number(patch.value("id",0));
        if (patch.value("assigneeId",1).toInt() != 1 ||
            (taskId && get(Tasks,taskId).value("assigneeId").toInt() != 1))
            throw Failure{Language::tr("只能补录本人的任务")};

        // Append after other records for the selected day. IDs break timestamp ties.
        auto when = date + now.mid(10);
        auto previous = run(R"(SELECT at,status,progress,assigneeId FROM events
            WHERE taskId=? AND at<? ORDER BY at DESC,id DESC LIMIT 1)", {taskId,date+"T24"});
        const bool found = previous.next();
        if (previous.lastError().isValid()) throw Failure{previous.lastError().text()};
        if (found && previous.value(3).toInt() != 1)
            throw Failure{Language::tr("请选择本人负责期间的日期")};
        if (found) when = std::max(when,previous.value(0).toString());
        if (!patch.contains("progress") && !patch.contains("status")) {
            patch["progress"] = found ? previous.value(2).toInt() : 0;
            patch["status"] = found ? previous.value(1).toString() : QStringLiteral("todo");
        }
        previous.finish();

        // Use the ordinary validation and snapshot writer. Only publish the
        // replayed result, keeping any task metadata changes on their real date.
        const int id = save(Tasks,patch,false,now);
        const auto entry = staged[Events].takeLast().toMap();
        staged[Tasks].removeLast();
        rewriteHistory(entry,when,entry.value("progress").toInt(),entry.value("progressNote").toString(),false);
        return id;
    }

    // Classify logs before moving them. "updated" rows in v1 could represent a
    // status change. Ordinary metadata saves must never become progress entries.
    void rewriteHistory(const QVariantMap &target, const QString &at, int percent,
                        const QString &note, bool remove)
    {
        const int taskId = target.value("taskId").toInt();
        const int eventId = target.value("id").toInt();
        const auto oldAt = target.value("at").toString();
        const bool moving = !remove && at != oldAt;
        auto task = run("SELECT createdAt,assigneeId FROM tasks WHERE id=?", {taskId});
        const bool live = task.next();
        if (task.lastError().isValid()) throw Failure{task.lastError().text()};
        const bool ownTask = live && task.value(1).toInt() == 1;
        const QString createdAt = live ? task.value(0).toString() : QString();
        task.finish();
        QSet<int> logs;
        QVariantMap prior;
        bool preserve = false;
        auto old = run("SELECT * FROM events WHERE taskId=? ORDER BY at,id", {taskId});
        while (old.next()) {
            const auto row = readRow(old);
            const int id = row.value("id").toInt();
            if (isProgressEntry(row, prior.value("status", "todo").toString())) logs.insert(id);
            if (id == eventId) {
                // A single save may have created/renamed a task and logged work.
                // Those independent changes stay at their original date.
                // Backdating an entry can put it before the actual creation.
                // Moving it back must not invent a task on the temporary date.
                preserve = (createdAt.isEmpty() && prior.isEmpty()) ||
                           (oldAt == createdAt && prior.value("at").toString() < createdAt);
                if (!prior.isEmpty()) {
                    for (const auto &key : {"title","projectId","projectName","assigneeId","assigneeName","dueDate"})
                        preserve |= row.value(key) != prior.value(key);
                }
            }
            const auto time = row.value("at").toString();
            if (moving && row.value("kind") == "deleted" && at >= time)
                throw Failure{Language::tr("日志日期不能晚于任务删除时间")};
            if (moving && !prior.isEmpty() && row.value("assigneeId") != prior.value("assigneeId") &&
                ((oldAt >= time && at < time) || (oldAt < time && at >= time)))
                throw Failure{Language::tr("该日期跨越了任务转交时间，请选择本人负责期间的日期")};
            prior = row;
        }
        if (old.lastError().isValid()) throw Failure{old.lastError().text()};
        if (!logs.contains(eventId)) throw Failure{Language::tr("这条记录不是进度日志")};
        auto requireOne = [](const QSqlQuery &query) {
            if (query.numRowsAffected() != 1) throw Failure{Language::tr("未能更新日志，已撤销本次操作")};
        };
        int snapshot = 0;
        if ((remove || moving) && preserve) {
            auto insert = run(R"(INSERT INTO events(taskId,title,projectId,assigneeId,kind,projectName,
                assigneeName,status,dueDate,progress,previousProgress,at,isDemo,progressNote)
                SELECT taskId,title,projectId,assigneeId,'updated',projectName,assigneeName,
                'todo',dueDate,0,0,at,isDemo,'' FROM events WHERE id=?)", {eventId});
            requireOne(insert);
            snapshot = insert.lastInsertId().toInt();
        }
        if (remove) {
            requireOne(run("DELETE FROM events WHERE id=?", {eventId}));
        } else {
            const auto status = percent == target.value("progress").toInt() ? target.value("status").toString()
                              : percent == 100 ? QStringLiteral("done")
                              : target.value("status") == "waiting" ? QStringLiteral("waiting")
                              : percent ? QStringLiteral("doing")
                                                                                 : QStringLiteral("todo");
            requireOne(run("UPDATE events SET at=?,progress=?,status=?,progressNote=? WHERE id=?",
                           {at, percent, status, note, eventId}));
        }
        if (moving || remove) displacedEvent = eventId;

        auto query = run("SELECT * FROM events WHERE taskId=? ORDER BY at,id", {taskId});
        QList<QVariantMap> history;
        while (query.next()) history.append(readRow(query));
        if (query.lastError().isValid()) throw Failure{query.lastError().text()};
        int progress = 0;
        QString status = "todo", completedAt = QStringLiteral("");
        QVariantMap previous;
        for (const auto &before : std::as_const(history)) {
            auto row = before;
            const int id = row.value("id").toInt();
            const auto time = row.value("at").toString();
            if (row.value("assigneeId").toInt() != 1) {
                // Preserve the other assignee's snapshots across handoffs.
                progress = row.value("progress").toInt();
                status = row.value("status").toString();
                if (status != "done") completedAt = QStringLiteral("");
                else if (completedAt.isEmpty()) completedAt = time;
                previous = row;
                continue;
            }
            if (moving && id == eventId && !previous.isEmpty()) {
                if (previous.value("assigneeId").toInt() != 1)
                    throw Failure{Language::tr("请选择本人负责期间的日期")};
                for (const auto &key : {"title","projectId","projectName","dueDate"})
                    row[key] = previous.value(key);
            }
            row["previousProgress"] = progress;
            if (logs.contains(id)) {
                const auto next = row.value("status").toString();
                if (next == "done" && status != "done") {
                    row["kind"] = "completed";
                    completedAt = time;
                } else {
                    row["kind"] = status == "done" && next != "done" ? "reopened"
                                : previous.isEmpty() ? "created" : "progress";
                    if (next != "done") completedAt = QStringLiteral("");
                }
                status = next;
                progress = row.value("progress").toInt();
            } else {
                if (row.value("kind") != "deleted")
                    row["kind"] = previous.isEmpty() ? "created" : "updated";
                row["progress"] = progress;
                row["status"] = status;
            }
            if (row != before) {
                requireOne(run(R"(UPDATE events SET kind=?,status=?,progress=?,previousProgress=?,
                    title=?,projectId=?,projectName=?,dueDate=? WHERE id=?)",
                    {row.value("kind"), status, progress, row.value("previousProgress"), row.value("title"),
                     row.value("projectId"), row.value("projectName"), row.value("dueDate"), id}));
            }
            if (row != before || id == eventId || id == snapshot) staged[Events].append(row);
            previous = row;
        }
        if (ownTask) {
            requireOne(run("UPDATE tasks SET progress=?,status=?,completedAt=?,updatedAt=? WHERE id=? AND assigneeId=1",
                           {progress, status, completedAt, timestamp(), taskId}));
            staged[Tasks].append(get(Tasks, taskId));
        }
    }

    void remove(Table table, int id)
    {
        if (table == Members && id == 1)
            throw Failure{Language::tr("无法移除工作台管理员")};
        const auto row = get(table, id);
        reload = true;
        if (table == Tasks) {
            recordEvent(id, "deleted", row.value("progress").toInt(), timestamp());
        } else {
            const QString column = table == Projects ? "projectId" : "assigneeId";
            auto query = run("SELECT id FROM tasks WHERE " + column + "=?", {id});
            QList<int> ids;
            while (query.next())
                ids.append(query.value(0).toInt());
            for (int taskId : ids)
                save(Tasks, {{"id", taskId}, {column, 0}});
        }
        run("DELETE FROM " + tables[table] + " WHERE id=?", {id});
    }

    void clearDemo()
    {
        reload = true;
        run("DELETE FROM events WHERE isDemo=1");
        run("DELETE FROM tasks WHERE isDemo=1");
        // User tasks may reference sample projects and people. Retain the tasks
        // and record the changed assignment once, even if both links disappear.
        auto query = run(R"(SELECT t.id,p.isDemo,m.isDemo FROM tasks t
            LEFT JOIN projects p ON p.id=t.projectId LEFT JOIN members m ON m.id=t.assigneeId
            WHERE p.isDemo=1 OR m.isDemo=1)");
        QList<QVariantMap> updates;
        while (query.next()) {
            QVariantMap update{{"id", query.value(0)}};
            if (query.value(1).toBool())
                update.insert("projectId", 0);
            if (query.value(2).toBool())
                update.insert("assigneeId", 0);
            updates.append(update);
        }
        for (const auto &update : std::as_const(updates))
            save(Tasks, update);
        run("DELETE FROM projects WHERE isDemo=1");
        run("DELETE FROM members WHERE isDemo=1 AND id<>1");
    }

    void seedDemo()
    {
        if (demo)
            return;
        reload = true;
        const QDateTime now = QDateTime::currentDateTime();
        const auto date = [&now](int day) { return now.date().addDays(day).toString(Qt::ISODate); };
        const auto at = [&now](int day, int minute) {
            QDateTime dt = now.addDays(day);
            dt.setTime(QTime(8, 0).addSecs(60 * minute));
            return std::min(dt, now).toString(Qt::ISODateWithMs);
        };
        const auto member = [this](const QString &name, const QString &color, const QString &role) {
            return save(Members, {{"name", name}, {"color", color}, {"role", role}}, true);
        };
        member(Language::tr("陆晨"), "#DEE6FF", Language::tr("交互设计师"));
        member(Language::tr("许知夏"), "#FBE5D2", Language::tr("视觉设计师"));
        member(Language::tr("陈屿"), "#EADEFB", Language::tr("开发工程师"));
        const auto project = [&](const QString &name, const QString &color,
                                 const QString &description, int end) {
            return save(Projects, {{"name", name}, {"color", color}, {"description", description},
                                  {"dueDate", date(end)}}, true);
        };
        const std::array<int, 4> projects = {
            project(Language::tr("产品官网改版"), "#0EAA90", Language::tr("优化首页信息层级，完善产品介绍与移动端体验。"), 5),
            project(Language::tr("移动端 2.0"), "#6379DE", Language::tr("围绕核心使用流程重新设计移动端交互，完成第二版发布。"), 12),
            project(Language::tr("品牌视觉升级"), "#EC9955", Language::tr("统一线上线下品牌视觉，交付设计规范与素材库。"), 18),
            project(Language::tr("用户增长计划"), "#B17BD7", Language::tr("结合用户访谈与转化数据，验证新用户引导方案。"), 9)
        };

        struct Sample {
            QString title;
            int project;
            const char *priority;
            int due;
            int progress;
            int changed;
            QString description;
            QString latestNote = "";
            QString firstNote = "";
            bool waiting = false;
        };
        const Sample samples[] = {
            {Language::tr("完成首页高保真设计稿"), 0, "high", 0, 80, 0, Language::tr("整理首屏、功能亮点和客户案例，补齐窄屏适配方案。"),
             Language::tr("首屏和案例区已定稿，还需调整窄屏下的功能卡片。"),
             Language::tr("完成首屏布局，确定主按钮和标题层级。")},
            {Language::tr("整理第二轮用户访谈反馈"), 3, "medium", 0, 40, -1, Language::tr("按用户目标归类访谈内容，提炼三个优先改进点。"),
             Language::tr("已归纳首次使用和搜索两个主题，剩余反馈待交叉核对。"),
             Language::tr("整理录音转写，标注用户首次操作时的停顿。")},
            {Language::tr("确认新版品牌色与字体规范"), 2, "high", 0, 20, -2, Language::tr("检查浅色与深色背景的文字对比度。"),
             Language::tr("已提交深浅色对比度检查结果，等待设计反馈。"),"",true},
            {Language::tr("评审移动端交互原型"), 1, "medium", 0, 0, 0, Language::tr("与研发确认搜索、空状态和离线重试流程。")},
            {Language::tr("同步官网改版排期"), 0, "low", 0, 100, 0, Language::tr("同步设计验收与上线时间。"),
             Language::tr("已确认验收和上线日期，并更新项目日历。"),
             Language::tr("核对开发排期，标出图片素材的交付节点。")},
            {Language::tr("更新本周转化数据"), 3, "medium", 0, 100, 0, Language::tr("补充注册到首次使用各环节的转化率。"),
             Language::tr("已补齐首次使用数据，并与注册明细核对一致。"),
             Language::tr("汇总本周注册人数，排除重复账号。")},
            {Language::tr("修复登录页键盘遮挡问题"), 1, "high", -1, 60, -1, Language::tr("验证小屏手机和横屏布局。"),
             Language::tr("竖屏遮挡已解决，横屏切换时仍需检查焦点位置。"),
             Language::tr("在小屏设备上复现问题，定位到输入区高度计算。")},
            {Language::tr("梳理移动端核心流程"), 1, "medium", -6, 100, -6, Language::tr("覆盖首次打开、登录和搜索流程。"),
             Language::tr("登录和搜索流程图已整理完毕，补齐首次打开的分支。"),
             Language::tr("绘制首次启动到登录的主流程。")},
            {Language::tr("确定用户访谈提纲"), 3, "medium", -6, 100, -5, Language::tr("重点关注新用户第一次完成操作时遇到的困难。"),
             Language::tr("已定稿访谈提纲，增加首次操作受阻时的追问。"),
             Language::tr("根据试访记录整理开放式问题。")},
            {Language::tr("收集现有品牌应用素材"), 2, "low", -5, 100, -3, Language::tr("按使用场景和文件格式归档。"),
             Language::tr("完成素材归档，并标记需要补充矢量原稿的文件。"),
             Language::tr("收集官网、海报和演示稿中的标志版本。")},
            {Language::tr("校对产品功能页文案"), 0, "medium", -4, 100, -2, Language::tr("核对产品功能描述与实际界面。"),
             Language::tr("页面文案已逐项核对，统一了按钮和菜单名称。"),
             Language::tr("标注功能页中与实际界面不一致的术语。")},
            {Language::tr("定稿首页信息架构"), 0, "high", -4, 100, -1, Language::tr("确认导航层级和主操作位置。"),
             Language::tr("确定导航层级，主按钮统一放在首屏。"),
             Language::tr("整理现有栏目，合并重复入口。")},
            {Language::tr("适配官网移动端布局"), 0, "high", 1, 70, 0, Language::tr("检查图片裁切、卡片换行和导航折叠。"),
             Language::tr("完成导航折叠和卡片换行，下一步核对横屏图片裁切。"),
             Language::tr("整理三个常用屏宽下的布局问题。")},
            {Language::tr("组织上线前体验走查"), 0, "medium", 4, 0, 0, Language::tr("汇总各端验收结果与遗留问题。")},
            {Language::tr("优化消息中心加载速度"), 1, "high", 2, 85, -1, Language::tr("缩短首次进入消息列表的等待时间。"),
             Language::tr("首屏消息已改为分批加载，待验证弱网下的滚动体验。"),
             Language::tr("定位到图片和消息列表同时加载引起的延迟。"),true},
            {Language::tr("完善组件库交互状态"), 1, "medium", 3, 65, -3, Language::tr("覆盖禁用、加载和错误状态。"),
             Language::tr("禁用和加载状态已补齐，错误提示还需统一样式。"),
             Language::tr("清点按钮和输入框缺少的交互状态。")},
            {Language::tr("发布内部体验版本"), 1, "high", 8, 0, 0, Language::tr("附上体验范围、已知问题和反馈入口。")},
            {Language::tr("设计品牌图标套件"), 2, "medium", 5, 20, -1, Language::tr("先统一常用图标的尺寸与线宽。"),
             Language::tr("完成图标网格和线宽规范，绘制了首批导航图标。")},
            {Language::tr("更新演示文稿模板"), 2, "low", 7, 10, -2, Language::tr("完善封面、章节和数据页模板。"),
             Language::tr("已确认封面和章节页的版式方向。")},
            {Language::tr("整理品牌使用手册"), 2, "low", 14, 0, 0, Language::tr("补充标志留白、最小尺寸和错误示例。")},
            {Language::tr("设计新用户引导实验"), 3, "high", 1, 70, 0, Language::tr("确定主要指标、对照组与观察周期。"),
             Language::tr("已确定对照组和观察周期，待复核首次使用指标。"),
             Language::tr("整理新手流程中的流失节点，选定实验入口。")},
            {Language::tr("复盘首次使用转化率"), 3, "medium", 6, 0, 0, Language::tr("对照访谈结果分析各环节流失原因。")}
        };

        QList<int> ids;
        for (const auto &item : samples) {
            // Give the sample plan realistic, staggered starts on the timeline.
            const int lead = 2 + int(ids.size() % 4);
            const int start = item.progress ? std::min(item.changed - 1, item.due - lead) : item.due - lead;
            ids.append(save(Tasks, {{"startDate", date(start)}, {"title", item.title}, {"description", item.description},
                                   {"projectId", projects[item.project]}, {"assigneeId", 1},
                                   {"priority", item.priority}, {"dueDate", date(item.due)}},
                            true, at(-9, ids.size() * 13)));
        }
        for (int day = -7; day <= 0; ++day) {
            for (int i = 0; i < ids.size(); ++i) {
                const auto &item = samples[i];
                int progress = 0;
                if (item.changed == day)
                    progress = item.progress;
                else if (item.progress >= 40 && item.changed - 1 == day)
                    progress = item.progress / 2;
                if (progress) {
                    const auto note = day == item.changed ? item.latestNote : item.firstNote;
                    QVariantMap patch{{"id", ids[i]}, {"progress", progress}, {"progressNote", note}};
                    if (item.waiting && day == item.changed) patch["status"]="waiting";
                    save(Tasks, patch, true, at(day, 15 + i * 21));
                }
            }
        }
    }
};

Store::Store(QObject *parent) : QObject(parent) {}
Store::~Store() = default;

QVariantList Store::projects() const { return m_db ? m_db->rows[Projects] : QVariantList{}; }
QVariantList Store::members() const { return m_db ? m_db->rows[Members] : QVariantList{}; }
QVariantList Store::tasks() const { return m_db ? m_db->rows[Tasks] : QVariantList{}; }
QVariantList Store::events() const { return m_db ? m_db->rows[Events] : QVariantList{}; }
bool Store::hasDemo() const { return m_db && m_db->demo; }
bool Store::needsSetup() const { return m_db && m_db->preferences.needsSetup; }
QString Store::themeName() const { return m_db ? m_db->preferences.themeName : Preferences{}.themeName; }
bool Store::motionEnabled() const { return !m_db || m_db->preferences.motionEnabled; }
bool Store::backgroundMotionEnabled() const { return !m_db || m_db->preferences.backgroundMotionEnabled; }
QString Store::lastError() const { return m_error; }

void Store::setError(const QString &message)
{
    if (m_error == message)
        return;
    m_error = message;
    emit errorChanged();
}

bool Store::open(const QString &filePath, OpenMode mode)
{
    try {
        auto db = std::make_unique<Database>();
        db->initialize(filePath, mode);
        m_db = std::move(db);
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
    setError({});
    emit changed();
    emit appearanceChanged();
    emit setupChanged();
    return true;
}

QVariantMap Store::readProfile(const QString &filePath)
{
    // The switcher needs only the owner. Never initialize, migrate or load history here.
    Database db;
    db.sql.setDatabaseName(filePath);
    db.sql.setConnectOptions("QSQLITE_OPEN_READONLY");
    if (!db.sql.open()) return {};
    QSqlQuery query(db.sql);
    if (!query.exec("SELECT name,role,color FROM members WHERE id=1") || !query.next()) return {};
    return readRow(query);
}

bool Store::finishSetup(const QString &name, const QString &role, const QString &color,
                        const QString &themeName, bool includeDemo)
{
    try {
        if (!m_db)
            throw Failure{Language::tr("请先打开工作台")};
        if (!needsSetup())
            throw Failure{Language::tr("已完成初始设置，请在个人资料中修改")};
        if (name.trimmed().isEmpty())
            throw Failure{Language::tr("请输入姓名或昵称")};
        auto next = m_db->preferences;
        next.themeName = themeName;
        next.needsSetup = false;
        m_db->transaction([&](Database &db) {
            db.save(Members, {{"id", 1}, {"name", name}, {"role", role}, {"color", color}});
            db.storePreferences(next);
            // Demo events capture the owner's name. Create them only after the
            // profile edit, rolling all three changes back on any failure.
            if (includeDemo)
                db.seedDemo();
        });
        m_db->preferences = next;
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
    setError({});
    emit changed();
    emit appearanceChanged();
    emit setupChanged();
    return true;
}

bool Store::setAppearance(const QString &themeName, bool motionEnabled, bool backgroundMotionEnabled)
{
    try {
        if (!m_db)
            throw Failure{Language::tr("请先打开工作台")};
        const auto &current = m_db->preferences;
        if (current.themeName == themeName && current.motionEnabled == motionEnabled &&
            current.backgroundMotionEnabled == backgroundMotionEnabled) {
            setError({});
            return true;
        }
        const Preferences next{needsSetup(), themeName, motionEnabled, backgroundMotionEnabled};
        m_db->storePreferences(next);
        m_db->preferences = next;
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
    // Keep task models intact while changing themes or animation options.
    setError({});
    emit appearanceChanged();
    return true;
}

bool Store::write(const std::function<void(Database &)> &operation)
{
    try {
        if (!m_db)
            throw Failure{Language::tr("请先打开工作台")};
        m_db->transaction(operation);
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
    setError({});
    emit changed();
    return true;
}

int Store::saveProject(const QVariantMap &fields)
{
    int id = 0;
    return write([&](Database &db) { id = db.save(Projects, fields); }) ? id : 0;
}

int Store::saveMember(const QVariantMap &fields)
{
    int id = 0;
    return write([&](Database &db) { id = db.save(Members, fields); }) ? id : 0;
}

int Store::saveTask(const QVariantMap &fields)
{
    int id = 0;
    return write([&](Database &db) { id = db.saveDatedTask(fields); }) ? id : 0;
}

// Replay a single ordered event stream, then sample each day at local midnight.
QVariantList Store::trends(const QString &today, int memberId) const
{
    struct State { QString due, status; };
    QHash<int, State> states;
    const auto history = events();
    int pos = 0;
    QVariantList pending, active, waiting, completed, late;
    for (int day = -6; day <= 0; ++day) {
        const auto date = QDate::fromString(today, Qt::ISODate).addDays(day).toString(Qt::ISODate);
        while (pos < history.size()) {
            const auto event = history.at(pos).toMap();
            if (event.value("at").toString().left(10) > date) break;
            const int id = event.value("taskId").toInt();
            if (event.value("kind") == "deleted" || event.value("assigneeId").toInt() != memberId)
                states.remove(id);
            else
                states[id] = {event.value("dueDate").toString(), event.value("status").toString()};
            ++pos;
        }
        int p = 0, a = 0, w = 0, c = 0, l = 0;
        for (const auto &t : std::as_const(states)) {
            if (t.status == "done") { ++c; continue; }
            if (t.status == "doing") ++a;
            if (t.status == "waiting") ++w;
            if (t.status == "todo") ++p;
            if (!t.due.isEmpty() && t.due < date) ++l;
        }
        pending << p; active << a; waiting << w; completed << c; late << l;
    }
    return {pending, active, waiting, completed, late};
}

QVariantList Store::progressHistory(int taskId, int memberId) const
{
    QVariantList result;
    if (!m_db)
        return result;
    // v1 recorded status-only changes at 0% as 'updated'. Compare successive
    // snapshots before filtering by assignee to avoid misreading a handoff.
    QHash<int, QString> previousStatus;
    for (const auto &event : std::as_const(m_db->rows[Events])) {
        const auto row = event.toMap();
        const int id = row.value("taskId").toInt();
        if (taskId && id != taskId)
            continue;
        const auto status = row.value("status").toString();
        const bool logged = isProgressEntry(row, previousStatus.value(id, "todo"));
        previousStatus.insert(id, status);
        if (logged && row.value("assigneeId").toInt() == memberId)
            result.append(event);
    }
    std::reverse(result.begin(), result.end());
    return result;
}

bool Store::updateProgressNote(int eventId, const QString &original, const QString &note)
{
    return reviseProgressLog({{"id", eventId}, {"progressNote", original}}, {}, -1, note, false);
}

bool Store::editProgressLog(const QVariantMap &original, const QString &date, int progress, const QString &note)
{
    if (!original.contains("at") || !original.contains("progress") || progress < 0 || progress > 100) {
        setError(Language::tr("请输入 0 至 100 的整数"));
        return false;
    }
    return reviseProgressLog(original, date, progress, note, false);
}

bool Store::deleteProgressLog(const QVariantMap &original)
{
    if (!original.contains("at") || !original.contains("progress")) {
        setError(Language::tr("请重新打开这条日志"));
        return false;
    }
    return reviseProgressLog(original, {}, -1, {}, true);
}

bool Store::reviseProgressLog(const QVariantMap &expected, const QString &date, int progress,
                              const QString &note, bool remove)
{
    const int eventId = expected.value("id").toInt();
    const auto original = expected.value("progressNote").toString();
    const auto text = note.trimmed();
    return write([&](Database &db) {
        if (!remove && text.isEmpty())
            throw Failure{Language::tr("请填写进度说明")};
        auto event = db.get(Events, eventId);
        const int taskId = event.value("taskId").toInt();
        // Ownership is determined at the time of the entry, even after a handoff or deletion.
        if (event.value("assigneeId").toInt() != 1 || event.value("kind") == "deleted")
            throw Failure{Language::tr("只能修改本人的进度日志")};
        if (event.value("progressNote").toString() != original ||
            (expected.contains("at") && event.value("at") != expected.value("at")) ||
            (expected.contains("progress") && event.value("progress").toInt() != expected.value("progress").toInt()))
            throw Failure{Language::tr("日志已发生变化，请重新打开后再修改")};
        // Older databases have blank notes. Only allow filling in actual progress
        // entries, including v1 status-only transitions shown in progressHistory.
        if (original.isEmpty()) {
            const auto records = progressHistory(taskId, 1);
            if (std::none_of(records.cbegin(), records.cend(), [eventId](const QVariant &record) {
                return record.toMap().value("id").toInt() == eventId;
            }))
                throw Failure{Language::tr("这条记录不是进度日志")};
        }
        const auto oldAt = event.value("at").toString();
        QString at = oldAt;
        if (!remove && progress >= 0) {
            const auto selected = QDate::fromString(date, Qt::ISODate);
            if (!selected.isValid() || selected.toString(Qt::ISODate) != date || selected > QDate::currentDate())
                throw Failure{Language::tr("请选择今天或更早的有效日期")};
            if (date != oldAt.left(10)) at = std::min(date + oldAt.mid(10), timestamp());
        }
        if (remove || at != oldAt || (progress >= 0 && progress != event.value("progress").toInt())) {
            db.rewriteHistory(event, at, progress, text, remove);
            return;
        }
        if (text == original) return;
        const auto update = db.run("UPDATE events SET progressNote=? WHERE id=?", {text, eventId});
        if (update.numRowsAffected() != 1)
            throw Failure{Language::tr("日志修改失败，请重新打开后再试")};
        event.insert("progressNote", text);
        db.staged[Events].append(event);
        // Refresh the derived latest note without touching the live task's updatedAt.
        auto task = db.run(db.selectRows(Tasks) + " WHERE id=? AND assigneeId=1", {taskId});
        if (task.next()) db.staged[Tasks].append(readRow(task));
        else if (task.lastError().isValid()) throw Failure{task.lastError().text()};
    });
}

bool Store::deleteTask(int id) { return write([=](Database &db) { db.remove(Tasks, id); }); }
bool Store::deleteProject(int id) { return write([=](Database &db) { db.remove(Projects, id); }); }
bool Store::deleteMember(int id) { return write([=](Database &db) { db.remove(Members, id); }); }
bool Store::seedDemo() { return write([](Database &db) { db.seedDemo(); }); }
bool Store::clearDemo() { return write([](Database &db) { db.clearDemo(); }); }

QVariantMap Store::reportOptions(bool weekly) const
{
    return m_db ? m_db->reportPreferences[weekly] : QVariantMap{};
}

bool Store::setReportOptions(bool weekly, const QVariantMap &options)
{
    try {
        if (!m_db) throw Failure{Language::tr("请先打开工作台")};
        const auto style = options.value("style");
        if (style.typeId() != QMetaType::QString || !knownReportStyle(style.toString()))
            throw Failure{Language::tr("请选择有效的报告模板")};
        if (options.size() != qsizetype(reportFlags.size()) + 1)
            throw Failure{Language::tr("报告显示选项无效")};
        int mask = 0;
        for (size_t i = 0; i < reportFlags.size(); ++i) {
            const auto value = options.value(reportFlags[i]);
            if (value.typeId() != QMetaType::Bool)
                throw Failure{Language::tr("报告显示选项无效")};
            if (value.toBool())
                mask |= 1 << i;
        }
        // Persist before publishing. Report preferences do not invalidate
        // the task model or trigger another report generation.
        auto &stored = m_db->reportPreferences[weekly];
        if (stored != options) {
            const auto query = m_db->run(
                "INSERT OR REPLACE INTO report_preferences(weekly,style,mask) VALUES(?,?,?)",
                {int(weekly), style, mask});
            if (query.numRowsAffected() != 1)
                throw Failure{Language::tr("报告设置未能保存")};
            stored = options;
        }
        setError({});
        return true;
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
}

QVariantMap Store::reportDraft(const QString &key)
{
    try {
        if (!m_db) throw Failure{Language::tr("请先打开工作台")};
        auto result = m_db->run("SELECT original,text FROM report_drafts WHERE reportKey=?", {key});
        setError({});
        if (result.next()) return readRow(result);
    } catch (const Failure &error) {
        setError(error.message);
    }
    return {};
}

// Draft writes are atomic single statements and do not invalidate task models.
bool Store::saveDraft(const QString &key, const QString &original, const QString &text)
{
    try {
        if (!m_db || !validDraftKey(key)) throw Failure{Language::tr("无效的报告编号")};
        if (original == text)
            m_db->run("DELETE FROM report_drafts WHERE reportKey=?", {key});
        else
            m_db->run("INSERT OR REPLACE INTO report_drafts(reportKey,original,text) VALUES(?,COALESCE(?,''),COALESCE(?,''))",
                      {key, original, text});
        setError({});
        return true;
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
}

bool Store::backup(const QString &path)
{
    try {
        if (!m_db)
            throw Failure{Language::tr("请先打开工作台")};
        const QUrl url(path);
        const QString file = url.isLocalFile() ? url.toLocalFile() : path;
        const QFileInfo destination(file);
        if (file.isEmpty() || destination.isDir())
            throw Failure{Language::tr("请选择备份文件")};
        const QFileInfo source(m_db->sql.databaseName());
        const QString target = destination.absoluteFilePath();
        const QString active = source.absoluteFilePath();
        const QStringList protectedPaths{active, active + "-wal", active + "-shm",
                                         active + "-journal", active + ".lock"};
        if (destination == source || protectedPaths.contains(target, Qt::CaseInsensitive) ||
            QFile::exists(target + "-wal") || QFile::exists(target + "-journal"))
            throw Failure{Language::tr("请选择与正在使用的数据库不同的文件")};

        // VACUUM INTO includes committed WAL pages. QSaveFile keeps an existing
        // backup intact until the entire snapshot has been written successfully.
        QTemporaryFile snapshot(destination.absolutePath() + "/.daymark-XXXXXX");
        m_db->snapshotInto(snapshot);

        QFile input(snapshot.fileName());
        QSaveFile output(target);
        if (!input.open(QIODevice::ReadOnly))
            throw Failure{input.errorString()};
        if (!output.open(QIODevice::WriteOnly))
            throw Failure{output.errorString()};
        while (!input.atEnd()) {
            const QByteArray chunk = input.read(1024 * 1024);
            if (chunk.isEmpty())
                throw Failure{input.errorString()};
            if (output.write(chunk) != chunk.size())
                throw Failure{output.errorString()};
        }
        if (!output.commit())
            throw Failure{output.errorString()};
    } catch (const Failure &error) {
        setError(error.message);
        return false;
    }
    setError({});
    return true;
}
