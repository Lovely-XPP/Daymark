#include "store.h"
#include "reports.h"

#include <QFileInfo>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUrl>
#include <QUuid>
#include <QtTest>

class StoreTest : public QObject
{
    Q_OBJECT

private slots:
    void setupAndAppearanceSurviveRestart()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("首次打开.sqlite");
        {
            Store store;
            QVERIFY(store.open(path));
            QVERIFY(store.needsSetup());
            QCOMPARE(store.themeName(), "mist");
            QVERIFY(store.motionEnabled() && store.backgroundMotionEnabled());
            QCOMPARE(store.members().size(), 1);
            const auto owner = store.members().first().toMap();
            QCOMPARE(owner.value("id").toInt(), 1);
            QVERIFY(owner.value("name").toString().isEmpty());
            QVERIFY(owner.value("role").toString().isEmpty());
            QVERIFY(!store.finishSetup(" \t　", "", "#D6EAE7", "mist", true));
            QVERIFY(!store.finishSetup("名字", "", "invalid", "mist", true));
            QVERIFY(!store.finishSetup("名字", "", "#D6EAE7", "invalid", true));
            QCOMPARE(store.members().first().toMap(), owner);
            QVERIFY(store.needsSetup() && !store.hasDemo());
        }

        Store store;
        QVERIFY(store.open(path));
        QVERIFY(store.needsSetup());
        QSignalSpy data(&store, &Store::changed);
        QSignalSpy setup(&store, &Store::setupChanged);
        QSignalSpy appearance(&store, &Store::appearanceChanged);
        QVERIFY(store.finishSetup("  阿青  ", {}, "#FFEEAA", "midnight", false));
        QVERIFY(!store.needsSetup() && !store.hasDemo());
        QVERIFY(store.tasks().isEmpty() && store.projects().isEmpty());
        QCOMPARE(store.themeName(), "midnight");
        QCOMPARE(setup.count(), 1);
        QCOMPARE(appearance.count(), 1);
        QCOMPARE(data.count(), 1);
        const auto owner = store.members().first().toMap();
        QCOMPARE(owner.value("name").toString(), "阿青");
        QCOMPARE(owner.value("role").toString(), "");
        QCOMPARE(owner.value("color").toString(), "#FFEEAA");
        QVERIFY(!store.finishSetup("冒名", "", "#AABBCC", "sand", true));
        QVERIFY(!store.setAppearance("missing", false, false));
        QCOMPARE(store.themeName(), "midnight");
        QVERIFY(store.motionEnabled() && store.backgroundMotionEnabled());
        QCOMPARE(appearance.count(), 1);

        QVERIFY(store.setAppearance("sand", false, true));
        QVERIFY(store.setAppearance("sand", false, true));
        QCOMPARE(appearance.count(), 2);
        QCOMPARE(data.count(), 1);
        QCOMPARE(setup.count(), 1);
        QVERIFY(store.open(path));
        QVERIFY(!store.needsSetup() && !store.hasDemo());
        QCOMPARE(store.members().first().toMap(), owner);
        QCOMPARE(store.themeName(), "sand");
        QVERIFY(!store.motionEnabled() && store.backgroundMotionEnabled());
        QVERIFY(store.setAppearance("forest", true, false));
        const auto backup = dir.filePath("副本.sqlite");
        QVERIFY(store.backup(backup));
        Store copy;
        QVERIFY(copy.open(backup));
        QCOMPARE(copy.themeName(), "forest");
        QVERIFY(copy.motionEnabled() && !copy.backgroundMotionEnabled());
        QVERIFY(!copy.needsSetup());
        QCOMPARE(copy.members().first().toMap(), owner);
    }

    void demoSetupIsAtomicAndKeepsOwner()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("demo.sqlite");
        Store store;
        QVERIFY(store.open(path));
        const auto original = store.members();
        const auto connection = QUuid::createUuid().toString();
        const auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(path);
        QVERIFY(db.open());
        QSqlQuery query(db);
        QVERIFY(query.exec("CREATE TRIGGER fail_demo BEFORE INSERT ON events "
                           "BEGIN SELECT RAISE(ABORT, 'demo failure'); END"));
        QSignalSpy data(&store, &Store::changed);
        QSignalSpy setup(&store, &Store::setupChanged);
        QSignalSpy appearance(&store, &Store::appearanceChanged);
        const auto finish = [&] { return store.finishSetup("小满", " 设计师 ", "#DDEEFF", "forest", true); };
        QVERIFY(!finish());
        QCOMPARE(data.count(), 0);
        QCOMPARE(setup.count(), 0);
        QCOMPARE(appearance.count(), 0);
        QCOMPARE(store.members(), original);
        QCOMPARE(store.themeName(), "mist");
        QVERIFY(store.needsSetup() && !store.hasDemo());
        QVERIFY(query.exec("DROP TRIGGER fail_demo"));
        QVERIFY(store.open(path));
        QCOMPARE(store.members(), original);
        QCOMPARE(store.themeName(), "mist");
        QVERIFY(store.needsSetup() && !store.hasDemo());
        QVERIFY(store.tasks().isEmpty() && store.projects().isEmpty() && store.events().isEmpty());
        QVERIFY2(finish(), qPrintable(store.lastError()));
        QVERIFY(!store.needsSetup() && store.hasDemo());
        QCOMPARE(store.themeName(), "forest");
        const auto owner = store.members().first().toMap();
        QCOMPARE(owner.value("name").toString(), "小满");
        QCOMPARE(owner.value("role").toString(), "设计师");
        QVERIFY(!store.events().isEmpty());
        for (const auto &event : store.events())
            QCOMPARE(event.toMap().value("assigneeName").toString(), "小满");
        QVERIFY(store.clearDemo());
        QVERIFY(store.seedDemo());
        QCOMPARE(store.members().first().toMap(), owner);
        QVERIFY(store.clearDemo());
        QVERIFY(store.open(path));
        QVERIFY(!store.needsSetup() && !store.hasDemo());
        QCOMPARE(store.members().first().toMap(), owner);
        QCOMPARE(store.themeName(), "forest");
    }

    void v2WorkspaceKeepsExistingProfile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("v2.sqlite");
        {
            Store previous;
            QVERIFY(previous.open(path));
            QVERIFY(previous.saveMember({{"id", 1}, {"name", "已有用户"}, {"role", "编辑"}}));
            QVERIFY(previous.saveTask({{"title", "保留任务"}}));
        }
        const auto connection = QUuid::createUuid().toString();
        const auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(path);
        QVERIFY(db.open());
        QSqlQuery query(db);
        QVERIFY(query.exec("PRAGMA user_version=2"));
        QVERIFY(query.exec("DROP TABLE workspace_preferences"));
        QVERIFY(query.exec("DROP TABLE report_preferences"));
        Store store;
        QVERIFY(store.open(path));
        QVERIFY(!store.needsSetup());
        QCOMPARE(store.themeName(), "mist");
        QVERIFY(store.reportOptions(false).isEmpty());
        QVERIFY(store.reportOptions(true).isEmpty());
        QVERIFY(!store.finishSetup("替换原档案", "", "#D6EAE7", "sand", true));
        QCOMPARE(store.members().first().toMap().value("name").toString(), "已有用户");
        QCOMPARE(store.members().first().toMap().value("role").toString(), "编辑");
        QCOMPARE(store.tasks().first().toMap().value("title").toString(), "保留任务");
        QVERIFY(query.exec("PRAGMA user_version") && query.next());
        QCOMPARE(query.value(0).toInt(), 3);
    }

    void upgradeKeepsAssignmentsHistoryDraftsAndBackup()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("工作台.sqlite");
        const auto connection = QUuid::createUuid().toString();
        const auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(path);
        QVERIFY(db.open());
        {
            QSqlQuery query(db);
            const QStringList legacy = {
                "PRAGMA user_version=1",
                "CREATE TABLE report_drafts(reportKey TEXT PRIMARY KEY, original TEXT NOT NULL, text TEXT NOT NULL)",
                "INSERT INTO report_drafts VALUES('day/2026-01-01/2','原文','未发布的草稿')",
                R"(CREATE TABLE members(id INTEGER PRIMARY KEY, name TEXT, color TEXT, role TEXT,
                                       isDemo INTEGER DEFAULT 0))",
                "INSERT INTO members VALUES(1,'我的名字','#D6EAE7','管理员',0),(2,'小夏','#DDEEFF','设计师',1)",
                R"(CREATE TABLE projects(id INTEGER PRIMARY KEY,name TEXT,color TEXT,description TEXT,
                                        dueDate TEXT,isDemo INTEGER DEFAULT 0))",
                "INSERT INTO projects VALUES(5,'历史项目','#AADDEE','','',0)",
                R"(CREATE TABLE tasks(id INTEGER PRIMARY KEY,title TEXT,description TEXT,projectId INTEGER,
                                     assigneeId INTEGER,status TEXT,priority TEXT,progress INTEGER,dueDate TEXT,
                                     createdAt TEXT,updatedAt TEXT,completedAt TEXT,isDemo INTEGER DEFAULT 0))",
                R"(INSERT INTO tasks VALUES(7,'设计稿','',5,2,'doing','medium',30,'',
                     '2026-01-01T09:00:00','2026-01-01T10:00:00','',1))",
                R"(CREATE TABLE events(id INTEGER PRIMARY KEY AUTOINCREMENT,taskId INTEGER,title TEXT,
                                      projectId INTEGER,assigneeId INTEGER,kind TEXT,projectName TEXT,
                                      assigneeName TEXT,status TEXT,dueDate TEXT,progress INTEGER,
                                      previousProgress INTEGER,at TEXT,isDemo INTEGER DEFAULT 0))",
                R"(INSERT INTO events VALUES
                   (1,7,'初稿',5,2,'created','历史项目','小夏','todo','',0,0,'2026-01-01T09:00:00',1),
                   (2,7,'初稿',5,2,'updated','历史项目','小夏','doing','',0,0,'2026-01-01T09:01:00',1),
                   (3,7,'设计稿',5,2,'updated','历史项目','小夏','doing','',0,0,'2026-01-01T09:02:00',1),
                   (4,7,'设计稿',5,2,'progress','历史项目','小夏','doing','',30,0,'2026-01-01T10:00:00',1))",
                // A name collision simulates an error after the ALTER TABLE.
                "CREATE TABLE event_notes(legacy INTEGER)"
            };
            for (const auto &sql : legacy)
                QVERIFY2(query.exec(sql), qPrintable(query.lastError().text()));
        }
        db.close();

        Store store;
        QVERIFY(!store.open(path));
        QVERIFY(QFileInfo::exists(path + ".v1.bak"));
        QVERIFY(db.open());
        {
            QSqlQuery query(db);
            QVERIFY(query.exec("PRAGMA user_version") && query.next());
            QCOMPARE(query.value(0).toInt(), 1);
            QVERIFY(!query.exec("SELECT progressNote FROM events"));
            QVERIFY(query.exec("DROP TABLE event_notes"));
        }
        db.close();

        QVERIFY2(store.open(path), qPrintable(store.lastError()));
        QVERIFY(!store.needsSetup());
        QCOMPARE(store.members().first().toMap().value("name").toString(), "我的名字");
        QCOMPARE(store.tasks().first().toMap().value("assigneeId").toInt(), 2);
        QCOMPARE(store.tasks().first().toMap().value("projectId").toInt(), 5);
        QCOMPARE(store.tasks().first().toMap().value("progress").toInt(), 30);
        QVERIFY(store.hasDemo());
        QCOMPARE(store.events().size(), 4);
        QCOMPARE(store.reportDraft("day/2026-01-01/2").value("text").toString(), "未发布的草稿");
        QVERIFY(store.reportOptions(false).isEmpty());
        QVERIFY(store.reportOptions(true).isEmpty());
        QVERIFY(store.progressHistory(7, 1).isEmpty());
        const auto history = store.progressHistory(7, 2);
        QCOMPARE(history.size(), 2);
        QCOMPARE(history.first().toMap().value("id").toInt(), 4);
        QCOMPARE(history.last().toMap().value("id").toInt(), 2);
        QVERIFY(history.first().toMap().contains("progressNote"));
        QCOMPARE(history.first().toMap().value("progressNote").toString(), "");
        QVERIFY(store.saveTask({{"id", 7}, {"progress", 60}, {"progressNote", "补上插图"}}));
        QVERIFY(store.open(path));
        QCOMPARE(store.tasks().first().toMap().value("latestProgressNote").toString(), "补上插图");
        QCOMPARE(store.progressHistory(7, 2).size(), 3);
        QVERIFY(!QFileInfo::exists(path + ".v1.2.bak"));
        const QStringList backups{path + ".v1.bak", path + ".v1.1.bak"};
        for (const auto &backup : backups) {
            QVERIFY(QFileInfo::exists(backup));
            db.setDatabaseName(backup);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec("PRAGMA user_version") && query.next());
            QCOMPARE(query.value(0).toInt(), 1);
            QVERIFY(!query.exec("SELECT progressNote FROM events"));
            QVERIFY(query.exec("SELECT COUNT(*) FROM events") && query.next());
            QCOMPARE(query.value(0).toInt(), 4);
            QVERIFY(query.exec("SELECT text FROM report_drafts") && query.next());
            QCOMPARE(query.value(0).toString(), "未发布的草稿");
            QVERIFY(query.exec("SELECT COUNT(*) FROM sqlite_master WHERE name='event_notes'") && query.next());
            QCOMPARE(query.value(0).toInt(), backup == backups.first() ? 1 : 0);
            query.finish();
            db.close();
        }
    }

    void eventWriteFailureRollsBackTask()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("rollback.sqlite");
        Store store;
        QVERIFY(store.open(path));
        const int id = store.saveTask({{"title", "验收"}});
        QVERIFY(id);
        const auto before = store.tasks();
        const auto events = store.events();
        const auto connection = QUuid::createUuid().toString();
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec("CREATE TRIGGER skip_log BEFORE INSERT ON events BEGIN SELECT RAISE(IGNORE); END"));
        }
        QSqlDatabase::removeDatabase(connection);
        QSignalSpy changed(&store, &Store::changed);
        QVERIFY(!store.saveTask({{"id", id}, {"status", "done"}, {"progressNote", "验收通过"}}));
        QCOMPARE(changed.count(), 0);
        QCOMPARE(store.tasks(), before);
        QCOMPARE(store.events(), events);
        QVERIFY(store.open(path));
        QCOMPARE(store.tasks(), before);
        QCOMPARE(store.events(), events);
    }

    void progressRequiresAFreshNote()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        QVERIFY(!store.saveTask({{"title", "无日志"}, {"status", "doing"}}));
        QVERIFY(!store.saveTask({{"title", "无日志"}, {"status", "done"}}));
        QVERIFY(!store.saveTask({{"title", "无日志"}, {"progress", 20}}));
        QVERIFY(store.tasks().isEmpty() && store.events().isEmpty());
        const int id = store.saveTask({{"title", "初稿"}});
        QVERIFY(id);
        QVERIFY(store.progressHistory(id, 1).isEmpty());
        QVERIFY(!store.saveTask({{"id", id}, {"status", "doing"}, {"progressNote", "\t　\n "}}));
        QVERIFY(store.lastError().contains("日志"));
        QVERIFY(store.saveTask({{"id", id}, {"status", "doing"}, {"progressNote", "开始设计"}}));
        QCOMPARE(store.events().last().toMap().value("kind").toString(), "progress");
        QCOMPARE(store.tasks().first().toMap().value("progress").toInt(), 0);
        const auto previous = store.tasks();
        const auto previousEvents = store.events();
        QSignalSpy spy(&store, &Store::changed);
        auto patch = previous.first().toMap();
        patch.insert("progress", 30);
        patch.insert("title", "未批准的编辑");
        QVERIFY(!store.saveTask(patch));
        QVERIFY(!store.saveTask({{"id", id}, {"status", "todo"}}));
        QVERIFY(!store.saveTask({{"id", id}, {"status", "done"}}));
        QCOMPARE(spy.count(), 0);
        QCOMPARE(store.tasks(), previous);
        QCOMPARE(store.events(), previousEvents);
        QVERIFY(store.saveTask({{"id", id}, {"status", "done"}, {"progressNote", "已交付"}}));
        QVERIFY(!store.saveTask({{"id", id}, {"progress", 80}}));
        QCOMPARE(store.tasks().first().toMap().value("status").toString(), "done");
    }

    void noteOnlyUpdatesAndPersonalHistory()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        const int member = store.saveMember({{"name", "小夏"}});
        const int id = store.saveTask({{"title", "首页"}, {"progress", 20}, {"progressNote", "已完成首屏"}});
        QVERIFY(id && member);
        QVERIFY(store.saveTask({{"id", id}, {"progressNote", "  等待确认\n明日回访  "}}));
        const auto note = store.events().last().toMap();
        QCOMPARE(note.value("progressNote").toString(), "等待确认\n明日回访");
        QCOMPARE(note.value("kind").toString(), "progress");
        QCOMPARE(note.value("progress").toInt(), 20);
        QCOMPARE(note.value("previousProgress").toInt(), 20);
        QVERIFY(store.saveTask({{"id", id}, {"assigneeId", member}}));
        QCOMPARE(store.tasks().first().toMap().value("latestProgressNote").toString(), "");
        QVERIFY(store.progressHistory(id, member).isEmpty());
        QVERIFY(store.saveTask({{"id", id}, {"progressNote", "客户已确认"}}));
        QCOMPARE(store.tasks().first().toMap().value("latestProgressNote").toString(), "客户已确认");
        QVERIFY(store.saveTask({{"id", id}, {"assigneeId", 1}}));
        QCOMPARE(store.tasks().first().toMap().value("latestProgressNote"), note.value("progressNote"));
        QVERIFY(store.deleteTask(id));
        const int other = store.saveTask({{"title", "后续工作"}, {"progressNote", "等待安排"}});
        QVERIFY(other);
        const auto all = store.progressHistory(0, 1);
        QCOMPARE(all.size(), 3);
        QCOMPARE(all.first().toMap().value("taskId").toInt(), other);
        QCOMPARE(all.at(1).toMap(), note);
        QCOMPARE(all.last().toMap().value("progressNote").toString(), "已完成首屏");
        QCOMPARE(store.progressHistory(id, 1).size(), 2);
        QCOMPARE(store.progressHistory(0, member).size(), 1);
        QCOMPARE(store.progressHistory(id, member).first().toMap().value("progressNote").toString(), "客户已确认");
    }

    void fillLegacyLogAndRollbackFailedEdit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("历史日志.sqlite");
        Store store;
        QVERIFY(store.open(file));
        const int task = store.saveTask({{"title", "排期"}});
        QVERIFY(store.saveTask({{"id", task}, {"status", "doing"}, {"progressNote", "开始"}}));
        const auto event = store.events().last().toMap().value("id").toInt();
        const auto connection = QUuid::createUuid().toString();
        const auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(file);
        QVERIFY(db.open());
        QSqlQuery query(db);
        // Simulate the status-only entries brought across by a v1 migration.
        QVERIFY(query.exec("UPDATE events SET progressNote='',kind='updated' WHERE status='doing'"));
        QVERIFY(store.open(file));
        QVERIFY(store.updateProgressNote(event, "", "补充原进度说明"));
        QCOMPARE(store.tasks().first().toMap().value("latestProgressNote").toString(), "补充原进度说明");
        const auto before = store.events();
        QVERIFY(query.exec("CREATE TRIGGER skip_change BEFORE UPDATE ON events BEGIN SELECT RAISE(IGNORE); END"));
        QVERIFY(!store.updateProgressNote(event, "补充原进度说明", "写入失败"));
        QCOMPARE(store.events(), before);
        QVERIFY(store.open(file));
        QCOMPARE(store.events(), before);
    }

    void upgradeWithoutStartDate()
    {
        QTemporaryDir dir;
        const auto path=dir.filePath("v2.sqlite");
        QVariantList events;
        {
            Store before;
            QVERIFY(before.open(path));
            QVERIFY(before.finishSetup("旧工作区",{},"#FFEEAA","midnight",false));
            QVERIFY(before.saveTask({{"title","已有记录"},{"progress",72},{"progressNote","升级前的日志"}}));
            events=before.events();
        }
        {
            const auto connection=QUuid::createUuid().toString();
            const auto cleanup=qScopeGuard([&]{QSqlDatabase::removeDatabase(connection);});
            auto db=QSqlDatabase::addDatabase("QSQLITE",connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec("ALTER TABLE tasks DROP COLUMN startDate"));
            QVERIFY(query.exec("PRAGMA user_version=2"));
            QVERIFY(query.exec("UPDATE sqlite_sequence SET seq=91 WHERE name='tasks'"));
        }
        Store after;
        QVERIFY(after.open(path));
        QVERIFY(QFileInfo::exists(path+".v2.bak"));
        const auto task=after.tasks().first().toMap();
        QVERIFY(task.contains("startDate") && task.value("startDate").toString().isEmpty());
        QCOMPARE(task.value("progress").toInt(),72);
        QCOMPARE(after.themeName(),"midnight");
        QCOMPARE(after.events(),events);
        QVERIFY(after.saveTask({{"id",task.value("id")},{"startDate","2024-02-29"}}));
        QVERIFY(after.open(path));
        QCOMPARE(after.tasks().first().toMap().value("startDate").toString(),"2024-02-29");
        QCOMPARE(after.progressHistory(0,1).size(),1);
        QVERIFY(!QFileInfo::exists(path+".v2.1.bak"));
        QVERIFY(after.saveTask({{"title","新编号"}})>91);
        QVERIFY(after.saveTask({{"id",task.value("id")},{"status","waiting"},{"progressNote","等待回应"}}));
    }

    void waitingFeedbackAndFollowUp()
    {
        QTemporaryDir dir;
        const auto path=dir.filePath("等待与接续.sqlite");
        Store store;
        QVERIFY(store.open(path));
        const auto day=QDate::currentDate().toString(Qt::ISODate);
        const int source=store.saveTask({{"title","首轮审查"}});
        auto follow=[&](int parent){
            return store.saveTask({{"title","补充材料"},{"predecessorId",parent}});
        };
        QVERIFY(source && !follow(source));
        const int other=store.saveMember({{"name","其他成员"}});
        const int foreign=store.saveTask({{"title","他人已完成"},{"assigneeId",other},{"progress",100},{"progressNote","完成"}});
        QVERIFY(foreign && !follow(foreign));
        QVERIFY(store.saveTask({{"id",source},{"progress",100},{"progressNote","首轮已完成"}}));
        const auto first=store.tasks().first().toMap();
        const auto original=store.progressHistory(source,1);
        const int child=follow(source);
        QVERIFY(child && child!=source);
        auto task=[&]{return store.tasks().last().toMap();};
        auto history=[&]{return store.progressHistory(child,1);};
        QCOMPARE(task().value("predecessorId").toInt(),source);
        QCOMPARE(task().value("progress").toInt(),0);
        QVERIFY(history().isEmpty());
        QVERIFY(!store.saveTask({{"id",child},{"predecessorId",child}}));
        QVERIFY(!store.saveTask({{"id",child},{"status","waiting"}}));
        QVERIFY(!store.saveTask({{"id",child},{"status","waiting"},{"progress",100},{"progressNote","错误状态"}}));
        QVERIFY(store.saveTask({{"id",child},{"status","waiting"},{"progress",60},{"progressNote","等待审核"}}));
        QCOMPARE(task().value("status").toString(),"waiting");
        QVERIFY(store.editProgressLog(history().first().toMap(),day,65,"等待外部确认"));
        QCOMPARE(task().value("progress").toInt(),65);
        QCOMPARE(task().value("status").toString(),"waiting");
        QVERIFY(store.open(path));
        QCOMPARE(store.tasks().first().toMap(),first);
        QCOMPARE(store.progressHistory(source,1),original);
        QCOMPARE(task().value("predecessorId").toInt(),source);
        QCOMPARE(task().value("status").toString(),"waiting");
        for (const auto &style : {"classic","progress","project","date"}) {
            for (const bool weekly : {false,true}) {
                auto report=[&](bool only,bool show) {
                    return Reports().generateWithOptions(store.tasks(),store.projects(),store.members(),store.events(),
                        day,weekly,1,{{"style",style},{"onlyCompleted",only},{"showProgress",show}});
                };
                const auto current=report(false,true);
                QVERIFY(current.contains("等待反馈") && current.contains("65%") && current.contains("等待外部确认"));
                QVERIFY(report(false,false).contains("等待反馈"));
                const auto completed=report(true,true);
                QVERIFY(completed.contains("首轮已完成") && !completed.contains("补充材料"));
            }
        }
        QVERIFY(store.saveTask({{"id",child},{"status","doing"},{"progressNote","反馈已回"}}));
        QCOMPARE(task().value("progress").toInt(),65);
        QVERIFY(store.deleteProgressLog(history().first().toMap()));
        QCOMPARE(task().value("status").toString(),"waiting");
        QVERIFY(store.saveTask({{"id",child},{"progress",100},{"progressNote","再次完成"}}));
        QCOMPARE(task().value("status").toString(),"done");
        QVERIFY(store.deleteTask(source));
        QCOMPARE(task().value("predecessorId").toInt(),0);
        QCOMPARE(task().value("progress").toInt(),100);
        QCOMPARE(history().size(),2);
    }

    void addHistoricalProgressAndSchedule()
    {
        QTemporaryDir dir;
        const auto path=dir.filePath("补录.sqlite");
        Store store;
        QVERIFY(store.open(path));
        const auto date=[](int n){return QDate::currentDate().addDays(n).toString(Qt::ISODate);};
        QVERIFY(!store.saveTask({{"title","倒排"},{"startDate",date(1)},{"dueDate",date(0)}}));
        QVERIFY(!store.saveTask({{"title","非法日期"},{"startDate","2025-02-29"}}));
        const int id=store.saveTask({{"title","排期"},{"startDate",date(-9)},{"dueDate",date(1)}});
        QVERIFY(id);
        auto history=[&]{return store.progressHistory(id,1);};
        auto task=[&]{return store.tasks().first().toMap();};
        auto log=[&](int n,int percent,const QString &note) {
            return store.saveTask({{"id",id},{"logDate",date(n)},{"progress",percent},{"progressNote",note}});
        };
        QVERIFY(!log(1,20,"未来"));
        QVERIFY(!log(-7,20,"  "));
        QVERIFY(!store.saveTask({{"id",id},{"logDate","2025-02-29"},{"progressNote","日期错误"}}));
        QVERIFY(history().isEmpty());
        QVERIFY(log(-7,40,"上周初稿"));
        QCOMPARE(task().value("progress").toInt(),40);
        QCOMPARE(task().value("status").toString(),"doing");
        QCOMPARE(task().value("latestProgressNote").toString(),"上周初稿");
        QVERIFY(log(0,100,"本日验收"));
        const auto completion=task().value("completedAt");
        QVERIFY(log(-7,65,"上周修订"));
        QVERIFY(store.saveTask({{"id",id},{"logDate",date(-7)},{"progressNote","补充说明"}}));
        QCOMPARE(task().value("startDate"),date(-9));
        QCOMPARE(task().value("progress").toInt(),100);
        QCOMPARE(task().value("latestProgressNote").toString(),"本日验收");
        QCOMPARE(task().value("completedAt"),completion);
        QCOMPARE(history().size(),4);
        QCOMPARE(history().at(0).toMap().value("previousProgress").toInt(),65);
        QCOMPARE(history().at(1).toMap().value("progress").toInt(),65);
        QCOMPARE(history().at(2).toMap().value("previousProgress").toInt(),40);
        QCOMPARE(history().at(3).toMap().value("at").toString().left(10),date(-7));
        for (const auto &style : {"classic","progress","project","date"}) {
            for (const bool weekly : {false,true}) {
                auto report=[&](int offset,bool onlyDone=false) {
                    return Reports().generateWithOptions(store.tasks(),store.projects(),store.members(),store.events(),
                        date(offset),weekly,1,{{"style",style},{"onlyCompleted",onlyDone}});
                };
                const auto earlier=report(-7);
                QVERIFY(earlier.contains("上周修订") && earlier.contains("补充说明") && earlier.contains("65%"));
                QVERIFY(!earlier.contains("本日验收") && !report(-7,true).contains("上周初稿"));
                QVERIFY(report(0,true).contains("本日验收") && !report(0).contains("上周修订"));
            }
        }
        const auto events=store.events();
        QVERIFY(store.open(path));
        QCOMPARE(store.events(),events);
        QCOMPARE(task().value("startDate"),date(-9));
        QVERIFY(store.deleteProgressLog(history().first().toMap()));
        QCOMPARE(task().value("progress").toInt(),65);
        const int other=store.saveMember({{"name","他人"}});
        const int foreign=store.saveTask({{"title","其他任务"},{"assigneeId",other}});
        QVERIFY(foreign && !store.saveTask({{"id",foreign},{"logDate",date(-3)},{"progressNote","无权补录"}}));
        const int fresh=store.saveTask({{"title","新任务"},{"logDate",date(-5)},{"progress",100},{"progressNote","此前完成"}});
        QVERIFY(fresh);
        QCOMPARE(store.tasks().last().toMap().value("completedAt").toString().left(10),date(-5));
        QCOMPARE(store.progressHistory(fresh,1).size(),1);
        QVERIFY(store.deleteProgressLog(store.progressHistory(fresh,1).first().toMap()));
        QCOMPARE(store.tasks().last().toMap().value("progress").toInt(),0);
    }

    void logDatesReorderAndDriveReports()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("时间线.sqlite");
        Store store;
        QVERIFY(store.open(path));
        const int id = store.saveTask({{"title","初始任务"},{"progress",30},{"progressNote","第一步"}});
        QVERIFY(id);
        QTest::qWait(5);
        QVERIFY(store.saveTask({{"id",id},{"progress",70},{"progressNote","第二步"}}));
        QVERIFY(store.saveTask({{"id",id},{"title","任务已改名"}}));
        const auto today = QDate::currentDate().toString(Qt::ISODate);
        const auto lastWeek = QDate::currentDate().addDays(-7).toString(Qt::ISODate);
        auto history = [&] { return store.progressHistory(id,1); };
        auto latest = [&] { return history().first().toMap(); };
        auto task = [&] { return store.tasks().first().toMap(); };
        auto report = [&](QString date, bool weekly, QString style, bool doneOnly=false) {
            return Reports().generateWithOptions(store.tasks(),store.projects(),store.members(),store.events(),
                date,weekly,1,{{"style",style},{"onlyCompleted",doneOnly}});
        };
        const auto second = latest();
        QVERIFY(!store.editProgressLog(second,today,101,"越界"));
        QVERIFY(!store.editProgressLog(second,"2025-02-29",80,"无效日期"));
        QVERIFY(!store.editProgressLog(second,"9999-01-01",80,"未来"));
        QVERIFY(!store.editProgressLog(second,today,30,"  "));
        QVERIFY(store.editProgressLog(second,lastWeek,100,"上周完成"));
        QVERIFY(!store.deleteProgressLog(second));
        QCOMPARE(history().size(),2);
        QCOMPARE(task().value("title").toString(),"任务已改名");
        QCOMPARE(task().value("progress").toInt(),30);
        QCOMPARE(task().value("completedAt").toString(),"");
        QCOMPARE(latest().value("previousProgress").toInt(),100);
        QCOMPARE(latest().value("kind").toString(),"reopened");
        for (const auto &style : {"classic","progress","project","date"}) {
            for (const bool weekly : {false,true}) {
                QVERIFY(report(lastWeek,weekly,style,true).contains("上周完成"));
                QVERIFY(!report(today,weekly,style).contains("上周完成"));
                QVERIFY(report(today,weekly,style).contains("第一步"));
                QVERIFY(!report(today,weekly,style,true).contains("第一步"));
            }
        }
        QVERIFY(store.editProgressLog(history().last().toMap(),today,100,"今天完成"));
        QCOMPARE(store.events().size(),3);
        QCOMPARE(latest().value("id"),second.value("id"));
        QCOMPARE(latest().value("previousProgress").toInt(),30);
        QCOMPARE(task().value("progress").toInt(),100);
        QCOMPARE(task().value("completedAt"),latest().value("at"));
        QCOMPARE(task().value("latestProgressNote").toString(),"今天完成");
        QVERIFY(!report(lastWeek,true,"date").contains("初始任务"));
        QVERIFY(report(today,true,"date",true).contains("今天完成"));
        const auto ordered = store.events();
        QVERIFY(store.open(path));
        QCOMPARE(store.events(),ordered);
        QVERIFY(store.deleteProgressLog(latest()));
        QCOMPARE(task().value("progress").toInt(),30);
        QCOMPARE(task().value("status").toString(),"doing");
        QCOMPARE(task().value("latestProgressNote").toString(),"第一步");
        QVERIFY(!report(today,true,"classic").contains("今天完成"));
        QVERIFY(store.deleteProgressLog(latest()));
        QVERIFY(history().isEmpty());
        QCOMPARE(task().value("progress").toInt(),0);
        QCOMPARE(task().value("status").toString(),"todo");
        QCOMPARE(task().value("latestProgressNote").toString(),"");
        QCOMPARE(task().value("title").toString(),"任务已改名");
        const auto cleared = store.events();
        QVERIFY(store.open(path));
        QCOMPARE(store.events(),cleared);
        QVERIFY(history().isEmpty());
    }

    void deleteCreationLogAfterBackdating()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        const int id = store.saveTask({{"title","建任务时记录进度"},{"progress",25},{"progressNote","起步"}});
        QVERIFY(id);
        QTest::qWait(5);
        QVERIFY(store.saveTask({{"id",id},{"progress",60},{"progressNote","后续"}}));
        const auto weekAgo = QDate::currentDate().addDays(-7).toString(Qt::ISODate);
        auto latest = [&]{ return store.progressHistory(id,1).first().toMap(); };
        QVERIFY(store.editProgressLog(latest(),weekAgo,60,"补记"));
        QCOMPARE(latest().value("progress").toInt(),25);
        QVERIFY(store.deleteProgressLog(latest()));
        QCOMPARE(store.tasks().first().toMap().value("progress").toInt(),60);
        QVERIFY(store.deleteProgressLog(latest()));
        QVERIFY(store.progressHistory(id,1).isEmpty());
        QCOMPARE(store.events().size(),1);
        QCOMPARE(store.events().first().toMap().value("kind").toString(),"created");
        const auto task = store.tasks().first().toMap();
        QCOMPARE(task.value("progress").toInt(),0);
        QCOMPARE(task.value("status").toString(),"todo");
        QCOMPARE(task.value("latestProgressNote").toString(),"");
    }

    void removeLogRollbackAndOwnership()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Store store;
        const auto path = dir.filePath("撤销.sqlite");
        QVERIFY(store.open(path));
        const int task = store.saveTask({{"title","自有任务"},{"progress",55},{"progressNote","原始说明"}});
        QVERIFY(task);
        const auto record = store.progressHistory(task,1).first().toMap();
        const auto connection = QUuid::createUuid().toString();
        const auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(path);
        QVERIFY(db.open());
        QSqlQuery query(db);
        QVERIFY(query.exec("CREATE TRIGGER block_sync BEFORE UPDATE ON tasks BEGIN SELECT RAISE(IGNORE); END"));
        const auto events = store.events();
        QVERIFY(!store.deleteProgressLog(record));
        QVERIFY(!store.editProgressLog(record,QDate::currentDate().toString(Qt::ISODate),90,"修改"));
        QCOMPARE(store.events(),events);
        QVERIFY(store.open(path));
        QCOMPARE(store.events(),events);
        QVERIFY(query.exec("DROP TRIGGER block_sync"));
        const int other = store.saveMember({{"name","同事"}});
        QVERIFY(store.saveTask({{"id",task},{"assigneeId",other},{"progress",90},{"progressNote","其他人记录"}}));
        const auto otherLog = store.progressHistory(task,other).first().toMap();
        QVERIFY(!store.deleteProgressLog(otherLog));
        QVERIFY(!store.editProgressLog(otherLog,QDate::currentDate().toString(Qt::ISODate),10,"越权"));
        QVERIFY(store.deleteProgressLog(record));
        QCOMPARE(store.tasks().first().toMap().value("progress").toInt(),90);
        QVERIFY(store.progressHistory(task,1).isEmpty());
        QCOMPARE(store.progressHistory(task,other).first().toMap(),otherLog);
    }

    void editPersonalLogInPlace()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto file = dir.filePath("更正日志.sqlite");
        QVariantList expected;
        {
            Store store;
            QVERIFY(store.open(file));
            const int id = store.saveTask({{"title", "验收"}});
            QVERIFY(id);
            const auto created = store.events().last().toMap().value("id").toInt();
            QVERIFY(!store.updateProgressNote(created, "", "普通创建记录"));
            QVERIFY(store.saveTask({{"id", id}, {"progress", 50}, {"progressNote", "第一稿"}}));
            QVERIFY(store.saveTask({{"id", id}, {"progress", 100}, {"progressNote", "第二稿"}}));
            auto first = store.events().at(1).toMap();
            auto second = store.events().last().toMap();
            const int older = first.value("id").toInt(), newer = second.value("id").toInt();
            auto task = store.tasks().first().toMap();
            QSignalSpy changed(&store, &Store::changed);
            QVERIFY(!store.updateProgressNote(newer, "第二稿", " \n "));
            QVERIFY(!store.updateProgressNote(-1, "", "无效编号"));
            QCOMPARE(changed.size(), 0);
            QVERIFY(store.updateProgressNote(older, "第一稿", "  首版\n已复核  "));
            first["progressNote"] = "首版\n已复核";
            QCOMPARE(store.tasks().first().toMap(), task);
            QVERIFY(!store.updateProgressNote(older, "第一稿", "过期的修改"));
            QVERIFY(store.updateProgressNote(newer, "第二稿", "终稿"));
            second["progressNote"] = "终稿";
            task["latestProgressNote"] = "终稿";
            QCOMPARE(changed.size(), 2);
            QCOMPARE(store.tasks().first().toMap(), task);
            QCOMPARE(store.events().size(), 3);
            QCOMPARE(store.progressHistory(id, 1), QVariantList({second, first}));

            const auto other = store.saveMember({{"name", "同事"}});
            QVERIFY(store.saveTask({{"id", id}, {"assigneeId", other}, {"progressNote", "其他人的说明"}}));
            const auto foreign = store.events().last().toMap().value("id").toInt();
            QVERIFY(!store.updateProgressNote(foreign, "其他人的说明", "覆盖"));
            QVERIFY(store.updateProgressNote(newer, "终稿", "已移交"));
            QCOMPARE(store.tasks().first().toMap().value("latestProgressNote").toString(), "其他人的说明");
            QVERIFY(store.deleteTask(id));
            QVERIFY(!store.updateProgressNote(store.events().last().toMap().value("id").toInt(), "", "删除事件"));
            QVERIFY(store.updateProgressNote(newer, "已移交", "已归档"));
            QVERIFY(store.tasks().isEmpty());
            expected = store.events();
            QCOMPARE(store.progressHistory(id, 1).size(), 2);
        }
        Store reopened;
        QVERIFY(reopened.open(file));
        QCOMPARE(reopened.events(), expected);
        QCOMPARE(reopened.progressHistory(0, 1).first().toMap().value("progressNote").toString(), "已归档");
    }

    void reportOptionsPersistIndependently()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("报告设置.sqlite");
        const QVariantMap day = {
            {"style", "project"}, {"onlyCompleted", true}, {"showProgress", false},
            {"showDates", true}, {"showNotes", false}, {"showProject", true},
            {"showSummary", false}, {"showPlan", true}, {"showOverdue", false}
        };
        const QVariantMap week = {
            {"style", "date"}, {"onlyCompleted", false}, {"showProgress", true},
            {"showDates", false}, {"showNotes", true}, {"showProject", false},
            {"showSummary", true}, {"showPlan", false}, {"showOverdue", true}
        };
        Store store;
        QVERIFY(!store.setReportOptions(false, day));
        QVERIFY(store.open(path));
        QVERIFY(store.reportOptions(false).isEmpty());
        QVERIFY(store.reportOptions(true).isEmpty());
        QSignalSpy changes(&store, &Store::changed);
        QSignalSpy appearance(&store, &Store::appearanceChanged);
        QVERIFY(store.setReportOptions(false, day));
        QVERIFY(store.reportOptions(true).isEmpty());
        QVERIFY(store.setReportOptions(true, week));
        auto bad = day;
        bad.remove("showNotes");
        QVERIFY(!store.setReportOptions(false, bad));
        bad.insert("unknown", true);
        QVERIFY(!store.setReportOptions(false, bad));
        bad = day;
        bad.insert("extra", false);
        QVERIFY(!store.setReportOptions(false, bad));
        bad = day;
        bad["style"] = "unknown";
        QVERIFY(!store.setReportOptions(false, bad));
        bad = day;
        bad["showProgress"] = "false";
        QVERIFY(!store.setReportOptions(false, bad));
        bad["showProgress"] = 0;
        QVERIFY(!store.setReportOptions(false, bad));
        QCOMPARE(store.reportOptions(false), day);
        QCOMPARE(store.reportOptions(true), week);
        QVERIFY(store.setReportOptions(false, day));
        QVERIFY(store.lastError().isEmpty());
        QCOMPARE(changes.size(), 0);
        QCOMPARE(appearance.size(), 0);

        QVERIFY(store.open(path));
        QCOMPARE(store.reportOptions(false), day);
        QCOMPARE(store.reportOptions(true), week);
        const auto backup = dir.filePath("报告设置备份.sqlite");
        QVERIFY(store.backup(backup));
        auto updated = day;
        updated["style"] = "progress";
        QVERIFY(store.setReportOptions(false, updated));
        QVERIFY(store.open(path));
        QCOMPARE(store.reportOptions(false), updated);
        QCOMPARE(store.reportOptions(true), week);
        Store restored;
        QVERIFY(restored.open(backup));
        QCOMPARE(restored.reportOptions(false), day);
        QCOMPARE(restored.reportOptions(true), week);
    }

    void reportDraftsPersistIndependently()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("reports.sqlite");
        Store store;
        QVERIFY(store.open(path));
        QSignalSpy changes(&store, &Store::changed);
        const QString key = "day/2026-12-24/1";
        QVERIFY(store.saveDraft(key, "自动生成", "确认交付\n安排验收"));
        QVERIFY(store.saveDraft(key + "/project/0", "原文", "精简项目"));
        QVERIFY(store.saveDraft(key + "/project/255", "原文", "全部项目"));
        QVERIFY(store.saveDraft(key + "/date/255", "原文", "按日期"));
        QVERIFY(store.saveDraft(key + "/classic/64", "原文", "仅计划"));
        QVERIFY(store.saveDraft("week/2026-12-21/1/progress/7", "原文", "周进度"));
        for (const auto suffix : {"/invalid/2", "/classic/-1", "/project/256", "/date/05", "/date/"}) {
            QVERIFY(!store.saveDraft(key + suffix, "原文", "无效草稿"));
            QVERIFY(store.reportDraft(key + suffix).isEmpty());
        }
        QCOMPARE(changes.size(), 0);
        QVERIFY(store.open(path));
        QCOMPARE(store.reportDraft(key).value("text").toString(), "确认交付\n安排验收");
        QCOMPARE(store.reportDraft(key + "/project/0").value("text").toString(), "精简项目");
        QCOMPARE(store.reportDraft(key + "/project/255").value("text").toString(), "全部项目");
        QCOMPARE(store.reportDraft(key + "/date/255").value("text").toString(), "按日期");
        QCOMPARE(store.reportDraft(key + "/classic/64").value("text").toString(), "仅计划");
        QCOMPARE(store.reportDraft("week/2026-12-21/1/progress/7").value("text").toString(), "周进度");
        QVERIFY(store.reportDraft("day/2026-12-24/0").isEmpty());
        QVERIFY(store.saveDraft(key, "自动生成", ""));
        QVERIFY(store.reportDraft(key).contains("text"));
        QVERIFY(store.saveDraft(key, "自动生成", "自动生成"));
        QVERIFY(store.reportDraft(key).isEmpty());
        QCOMPARE(store.reportDraft(key + "/project/0").value("text").toString(), "精简项目");
    }

    void editsPersistAndProtectTimestamps()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("日序/工作台.sqlite");
        Store store;
        QVERIFY2(store.open(path), qPrintable(store.lastError()));
        QVERIFY(store.projects().isEmpty());
        QCOMPARE(store.members().size(), 1);
        QVERIFY(!store.hasDemo());
        const int project = store.saveProject({{"name", "  客户端  "}, {"dueDate", "2028-02-29"}});
        const int member = store.saveMember({{"name", "林予"}, {"role", "设计师"}});
        const int task = store.saveTask({{"title", "Bob's 原型"}, {"projectId", project},
                                         {"assigneeId", member}, {"priority", "high"}});
        QVERIFY(project && member && task);
        QCOMPARE(store.projects().first().toMap().value("name").toString(), "客户端");
        const QString created = store.tasks().first().toMap().value("createdAt").toString();
        QVERIFY(QDateTime::fromString(created, Qt::ISODateWithMs).isValid());
        QCOMPARE(store.saveTask({{"id", task}, {"description", "交互评审"}, {"createdAt", "2000-01-01"},
                                 {"isDemo", 1}}), task);
        QCOMPARE(store.saveProject({{"id", project}, {"description", "发布准备"}}), project);
        QCOMPARE(store.saveMember({{"id", member}, {"color", "#FAEEAA"}}), member);
        const QVariantList saved = store.tasks();
        QVERIFY(store.open(path));
        QCOMPARE(store.tasks(), saved);
        const auto row = store.tasks().first().toMap();
        QCOMPARE(row.value("title").toString(), "Bob's 原型");
        QCOMPARE(row.value("description").toString(), "交互评审");
        QCOMPARE(row.value("projectId").toInt(), project);
        QCOMPARE(row.value("assigneeId").toInt(), member);
        QCOMPARE(row.value("createdAt").toString(), created);
        QCOMPARE(row.value("priority").toString(), "high");
        QCOMPARE(row.value("dueDate").toString(), "");
        QVERIFY(!store.hasDemo());
        QCOMPARE(store.projects().first().toMap().value("dueDate").toString(), "2028-02-29");
        QCOMPARE(store.members().last().toMap().value("role").toString(), "设计师");
    }

    void statusProgressAndEvents()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        const int id = store.saveTask({{"title", "设计稿"}});
        QVERIFY(id);
        const auto task = [&] { return store.tasks().first().toMap(); };
        const auto event = [&] { return store.events().last().toMap(); };
        QCOMPARE(task().value("assigneeId").toInt(), 1);
        QCOMPARE(task().value("status").toString(), "todo");
        QCOMPARE(event().value("kind").toString(), "created");
        QVERIFY(store.saveTask({{"id", id}, {"progress", 30}, {"progressNote", "  确认布局  "}}));
        QCOMPARE(task().value("status").toString(), "doing");
        QCOMPARE(task().value("latestProgressNote").toString(), "确认布局");
        QCOMPARE(event().value("progressNote").toString(), "确认布局");
        QCOMPARE(event().value("kind").toString(), "progress");
        QCOMPARE(event().value("previousProgress").toInt(), 0);
        QVERIFY(store.saveTask({{"id", id}, {"status", "done"}, {"progressNote", "交付终稿"}}));
        QCOMPARE(task().value("progress").toInt(), 100);
        QCOMPARE(event().value("previousProgress").toInt(), 30);
        QCOMPARE(event().value("kind").toString(), "completed");
        const auto completed = task().value("completedAt").toString();
        QVERIFY(!completed.isEmpty());
        QVERIFY(store.saveTask({{"id", id}, {"title", "新设计稿"}}));
        QCOMPARE(task().value("completedAt").toString(), completed);
        QCOMPARE(event().value("kind").toString(), "updated");
        QCOMPARE(event().value("progressNote").toString(), "");
        QCOMPARE(task().value("latestProgressNote").toString(), "交付终稿");
        QVERIFY(store.saveTask(task()));
        QCOMPARE(store.events().size(), 4);
        QVERIFY(store.saveTask({{"id", id}, {"progress", 60}, {"progressNote", "补充动画"}}));
        QCOMPARE(event().value("kind").toString(), "reopened");
        QCOMPARE(task().value("completedAt").toString(), "");
        QCOMPARE(task().value("status").toString(), "doing");
        QVERIFY(store.saveTask({{"id", id}, {"status", "todo"}, {"progressNote", "方案重做"}}));
        QCOMPARE(task().value("progress").toInt(), 0);
        QVERIFY(store.saveTask({{"id", id}, {"progress", 100}, {"progressNote", "再次交付"}}));
        QCOMPARE(task().value("status").toString(), "done");
        QCOMPARE(store.progressHistory(id, 1).size(), 5);
    }

    void invalidWritesAreAtomic()
    {
        Store store;
        QVERIFY(!store.seedDemo());
        QVERIFY(store.open(":memory:"));
        const int id = store.saveTask({{"title", "代码评审"}});
        QVERIFY(id);
        QSignalSpy spy(&store, &Store::changed);
        QVERIFY(!store.saveProject({{"name", "新项目"}, {"color", "green"}}));
        QVERIFY(!store.saveMember({{"name", " "}}));
        QVERIFY(!store.saveTask({{"title", " "}}));
        QVERIFY(!store.saveTask({{"id", id}, {"status", "unknown"}}));
        QVERIFY(!store.saveTask({{"id", id}, {"priority", "critical"}}));
        QVERIFY(!store.saveTask({{"id", id}, {"dueDate", "2026-02-29"}}));
        QVERIFY(!store.saveTask({{"id", id}, {"progress", 101}}));
        QVERIFY(!store.saveTask({{"id", id}, {"progress", 12.34}}));
        QVERIFY(!store.saveTask({{"id", id}, {"title", "失败"}, {"projectId", 99}}));
        QVERIFY(!store.saveTask({{"id", id}, {"assigneeId", 99}}));
        QVERIFY(!store.deleteMember(1));
        QVERIFY(!store.deleteTask(999));
        QVERIFY(!store.lastError().isEmpty());
        QCOMPARE(spy.count(), 0);
        QCOMPARE(store.events().size(), 1);
        QCOMPARE(store.tasks().first().toMap().value("title").toString(), "代码评审");
        QVERIFY(store.saveTask({{"id", id}, {"assigneeId", 0}}));
        QVERIFY(store.lastError().isEmpty());
        QCOMPARE(spy.count(), 1);
    }

    void deletePreservesHistoryAndDetachesTasks()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        const int project = store.saveProject({{"name", "官网"}});
        const int member = store.saveMember({{"name", "小夏"}});
        const int id = store.saveTask({{"title", "评审"}, {"projectId", project},
                                       {"assigneeId", member}, {"status", "done"}, {"progressNote", "评审通过"}});
        QVERIFY(store.deleteProject(project));
        QCOMPARE(store.tasks().first().toMap().value("projectId").toInt(), 0);
        QCOMPARE(store.tasks().first().toMap().value("assigneeId").toInt(), member);
        QVERIFY(store.deleteMember(member));
        QCOMPARE(store.tasks().first().toMap().value("assigneeId").toInt(), 0);
        QVERIFY(store.deleteTask(id));
        QVERIFY(store.tasks().isEmpty());
        QCOMPARE(store.events().size(), 4);
        const auto first = store.events().first().toMap();
        QCOMPARE(first.value("projectName").toString(), "官网");
        QCOMPARE(first.value("assigneeName").toString(), "小夏");
        QCOMPARE(first.value("kind").toString(), "completed");
        QCOMPARE(store.events().last().toMap().value("kind").toString(), "deleted");
        QVERIFY(store.saveTask({{"title", "复盘"}}) > id);
    }

    void clearSampleKeepsRealWork()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        QVERIFY2(store.seedDemo(), qPrintable(store.lastError()));
        QVERIFY(store.hasDemo());
        QVERIFY(store.seedDemo());
        QCOMPARE(store.tasks().size(), 22);
        QCOMPARE(store.projects().size(), 4);
        QCOMPARE(store.members().size(), 4);
        for (const auto &row : store.tasks())
            QCOMPARE(row.toMap().value("assigneeId").toInt(), 1);
        const auto timeline = store.progressHistory(0, 1);
        QVERIFY(!timeline.isEmpty());
        for (const auto &row : timeline)
            QVERIFY(!row.toMap().value("progressNote").toString().isEmpty());
        int completed = 0;
        for (const auto &row : store.events())
            completed += row.toMap().value("kind") == "completed";
        QCOMPARE(completed, 7);
        const int project = store.projects().first().toMap().value("id").toInt();
        const int member = store.members().last().toMap().value("id").toInt();
        const int id = store.saveTask({{"title", "用户任务"}, {"assigneeId", member}, {"projectId", project}});
        QVERIFY(id);
        QVERIFY(store.saveProject({{"name", "用户项目"}}));
        QVERIFY(store.saveMember({{"id", 1}, {"name", "我"}}));
        QVERIFY(store.saveMember({{"name", "用户同事"}}));
        QVERIFY(store.clearDemo());
        QVERIFY(!store.hasDemo());
        QCOMPARE(store.tasks().size(), 1);
        const auto task = store.tasks().first().toMap();
        QCOMPARE(task.value("id").toInt(), id);
        QCOMPARE(task.value("projectId").toInt(), 0);
        QCOMPARE(task.value("assigneeId").toInt(), 0);
        QCOMPARE(store.events().size(), 2);
        QCOMPARE(store.members().size(), 2);
        QCOMPARE(store.members().first().toMap().value("name").toString(), "我");
        QCOMPARE(store.projects().size(), 1);

        // Reinstalling a historical example must not break trend replay.
        QVERIFY(store.seedDemo());
        QVERIFY(store.saveTask({{"id", id}, {"progress", 10}, {"progressNote", "已收到资料"}}));
        QString previous;
        for (const auto &row : store.events()) {
            const auto at = row.toMap().value("at").toString();
            QVERIFY(previous <= at);
            previous = at;
        }
        QVERIFY(store.clearDemo());
        QCOMPARE(store.events().size(), 3);
    }

    void backupContainsCommittedState()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("db.sqlite");
        const auto copy = dir.filePath("数据 备份.sqlite");
        Store store;
        QVERIFY(store.open(path));
        QVERIFY(store.seedDemo());
        QVERIFY(!store.backup(path));
        QVERIFY(!store.backup(path + "-wal"));
        QVERIFY(!store.backup(path + ".lock"));
        QVERIFY(!store.backup(dir.path()));
        QVERIFY2(store.backup(copy), qPrintable(store.lastError()));
        QVERIFY(store.saveTask({{"title", "最后一项"}}));
        QVERIFY2(store.backup(QUrl::fromLocalFile(copy).toString()), qPrintable(store.lastError()));
        Store restored;
        QVERIFY(restored.open(copy));
        QCOMPARE(restored.tasks(), store.tasks());
        QCOMPARE(restored.events(), store.events());
        QVERIFY(restored.hasDemo());
        QVERIFY(store.clearDemo());
        QCOMPARE(restored.tasks().size(), 23);
    }
};

QTEST_GUILESS_MAIN(StoreTest)
#include "store_test.moc"
