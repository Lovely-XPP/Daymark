#include "mcp_bridge.h"
#include "mcp_tools.h"
#include "profiles.h"
#include "store.h"

#include <QLockFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QSettings>
#include <QtTest>

using Object = QJsonObject;

class Client : public QProcess
{
public:
    bool startAt(const QString &dir, bool write, const QString &profile = {})
    {
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("DAYMARK_TEST_DIRECTORY",dir);
        setProcessEnvironment(env);
        QStringList args;
        if (!profile.isEmpty()) args << "--profile" << profile;
        if (write) args << "--allow-write";
        start(QCoreApplication::applicationDirPath()+"/DaymarkMcp",args);
        return waitForStarted();
    }

    Object receive()
    {
        if (!QTest::qWaitFor([this] { return canReadLine(); },5000)) {
            qWarning() << "No MCP response" << errorString() << readAllStandardError();
            return {};
        }
        return QJsonDocument::fromJson(readLine()).object();
    }

    Object request(const QString &method, const Object &params = {})
    {
        const Object msg{{"jsonrpc","2.0"},{"method",method},{"params",params},{"id","test"}};
        write(QJsonDocument(msg).toJson(QJsonDocument::Compact)+'\n');
        const auto response = receive();
        if (response.value("id") != "test") return {};
        return response;
    }

    bool initialize()
    {
        const auto result = request("initialize",{{"protocolVersion","2025-11-25"},{"capabilities",Object{}},
            {"clientInfo",Object{{"name","test"},{"version","1"}}}}).value("result").toObject();
        write("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n");
        return result.value("protocolVersion") == "2025-11-25" && result.value("capabilities").toObject().contains("tools");
    }

    Object call(const QString &name, const Object &args = {})
    {
        const auto reply = request("tools/call",{{"name",name},{"arguments",args}});
        const auto result = reply.value("result").toObject();
        if (result.value("isError").toBool()) return {{"failure",result.value("content").toArray().first().toObject().value("text")}};
        return result.value("structuredContent").toObject();
    }

    ~Client()
    {
        closeWriteChannel();
        if (state() != NotRunning) waitForFinished(2000);
    }
};

class McpTest : public QObject
{
    Q_OBJECT
private slots:
    void protocol()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Client client;
        QVERIFY(client.startAt(dir.path(),false));
        client.write("broken\n");
        QCOMPARE(client.receive().value("error").toObject().value("code").toInt(),-32700);
        QVERIFY(client.request("tools/list").contains("error"));
        QVERIFY(client.initialize());
        QVERIFY(client.request("ping").contains("result"));
        QCOMPARE(client.request("tools/list").value("result").toObject().value("tools").toArray().size(),5);
        QVERIFY(client.request("tools/call",{{"name","create_task"}}).contains("error"));
        QVERIFY(client.request("tools/call",{{"name","delete_task"}}).contains("error"));
        QVERIFY(client.call("list_tasks").contains("failure"));
        QVERIFY(QDir(dir.path()).isEmpty());
        client.closeWriteChannel();
        QVERIFY(client.waitForFinished());
        QCOMPARE(client.exitCode(),0);
        QVERIFY(client.readAllStandardOutput().isEmpty());
    }

    void englishPreference()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath("desktop.ini"), QSettings::IniFormat);
        settings.setValue("language", "en");
        settings.sync();
        Client client;
        QVERIFY(client.startAt(dir.path(), false) && client.initialize());
        const auto tools = client.request("tools/list")["result"].toObject()["tools"].toArray();
        QVERIFY(!tools.isEmpty());
        QVERIFY(tools.first().toObject()["description"].toString().startsWith("List visible projects"));
        QVERIFY(client.call("list_tasks")["failure"].toString().startsWith("Open Daymark"));
    }

    void profileBinding()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        Client original, other;
        QString key;
        {
            Profiles profiles(root.path());
            QVERIFY(profiles.openLast(0).isEmpty());
            QVERIFY(profiles.store().finishSetup("A","","#D6EAE7","mist",false));
            {
                McpBridge first(profiles.store(),profiles.directory());
                QVERIFY(first.setAccess(2));
                QVERIFY(original.startAt(root.path(),true) && original.initialize());
                QCOMPARE(original.call("create_task",{{"title","A only"}})["id"].toInt(),1);
                QVERIFY(profiles.createUser("B","","#DBE5FF").isEmpty());
            }
            profiles.finishSwitch();
            key = profiles.id();
            McpBridge next(profiles.store(),profiles.directory());
            QCOMPARE(next.access(),0);
            QVERIFY(other.startAt(root.path(),true,key) && other.initialize());
            QVERIFY(other.call("list_tasks").contains("failure"));
            QVERIFY(next.setAccess(2));
            QCOMPARE(other.call("list_tasks")["total"].toInt(-1),0);
            QCOMPARE(other.call("create_task",{{"title","B only"}})["id"].toInt(),1);
            QCOMPARE(original.call("get_task",{{"taskId",1}})["title"].toString(),"A only");
        }
        QCOMPARE(other.call("get_task",{{"taskId",1}})["title"].toString(),"B only");
        Client legacy, invalid;
        QVERIFY(legacy.startAt(root.path(),false) && legacy.initialize());
        QCOMPARE(legacy.call("get_task",{{"taskId",1}})["title"].toString(),"A only");
        QVERIFY(invalid.startAt(root.path(),true,"../"+key));
        invalid.closeWriteChannel();
        QVERIFY(invalid.waitForFinished());
        QCOMPARE(invalid.exitCode(),2);
        QVERIFY(invalid.readAllStandardOutput().isEmpty());
    }

    void liveAndOffline()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("workspace.sqlite");
        Client client;
        QVERIFY(client.startAt(dir.path(),true));
        QVERIFY(client.initialize());
        QCOMPARE(client.request("tools/list").value("result").toObject().value("tools").toArray().size(),9);
        int id;
        const auto yesterday = QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        {
            QLockFile lock(path+".lock");
            QVERIFY(lock.tryLock());
            Store store;
            QVERIFY(store.open(path));
            McpBridge bridge(store,dir.path());
            QCOMPARE(bridge.access(),0);
            QVERIFY(!bridge.setAccess(1));
            QVERIFY(store.finishSetup("个人","","#0EAA90","mist",false));
            QVERIFY(client.call("list_projects").contains("failure"));
            QVERIFY(bridge.setAccess(1) && bridge.available());
            QCOMPARE(client.call("list_tasks").value("total").toInt(-1),0);
            QVERIFY(client.call("create_project",{{"name","禁止"}}).contains("failure"));
            QVERIFY(bridge.setAccess(2) && bridge.available());
            QSignalSpy changes(&store,&Store::changed);
            const int project = client.call("create_project",{{"name","日序"}}).value("id").toInt();
            QVERIFY(project > 0);
            auto task = client.call("create_task",{{"title","联调测试"},{"projectId",project}});
            id = task.value("id").toInt();
            QVERIFY(id > 0);
            QCOMPARE(changes.size(),2);
            QCOMPARE(client.call("list_tasks",{{"today",true}}).value("total").toInt(-1),0);
            QCOMPARE(client.call("update_task",{{"taskId",id},{"priority","high"}}).value("priority").toString(),"high");
            QVERIFY(client.call("log_progress",{{"taskId",id},{"progress",50},{"progressNote"," "}}).contains("failure"));
            QVERIFY(client.call("log_progress",{{"taskId",id},{"progress",7.1},{"progressNote","误差"}}).contains("failure"));
            QVERIFY(client.call("log_progress",{{"taskId",id},{"progress",80},{"status","waiting"},
                                {"progressNote","等待回复"}}).value("status") == "waiting");
            const auto backfill = client.call("log_progress",{{"taskId",id},{"progress",30},{"logDate",yesterday},
                                                 {"status","doing"},{"progressNote","昨日进度"}});
            QCOMPARE(backfill.value("progress").toInt(),80);
            QCOMPARE(store.tasks().first().toMap().value("status").toString(),"waiting");
            QCOMPARE(client.call("list_tasks",{{"today",true}}).value("total").toInt(-1),1);
            QCOMPARE(client.call("list_progress_logs",{{"from",yesterday},{"to",yesterday}}).value("total").toInt(-1),1);
            const auto report = client.call("generate_report",{{"period","daily"},{"date",yesterday}});
            QVERIFY(report.value("text").toString().contains("昨日进度"));
            QVERIFY(!report.value("text").toString().contains("等待回复"));
            QVERIFY(client.call("generate_report",{{"period","weekly"},{"style","project"}})
                    .value("text").toString().contains("等待回复"));
            QVERIFY(store.reportOptions(true).isEmpty());
        }
        QCOMPARE(client.call("get_task",{{"taskId",id}}).value("progress").toInt(),80);
        auto done = client.call("log_progress",{{"taskId",id},{"progress",100},{"progressNote","验收完成"}});
        QCOMPARE(done.value("status").toString(),"done");
        QCOMPARE(client.call("create_task",{{"title","二期"},{"predecessorId",id}}).value("predecessorId").toInt(),id);
        {
            QLockFile lock(path+".lock");
            QVERIFY(lock.tryLock());
            Store store;
            QVERIFY(store.open(path));
            McpBridge bridge(store,dir.path());
            QVERIFY(bridge.available());
            QCOMPARE(bridge.access(),2);
            QCOMPARE(store.tasks().size(),2);
            QCOMPARE(store.progressHistory(id,1).size(),3);
            QVERIFY(bridge.setAccess(0));
            QVERIFY(client.call("list_tasks").contains("failure"));
        }
        QVERIFY(client.call("list_tasks").contains("failure"));
    }

    void isolation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("workspace.sqlite");
        Store store;
        QVERIFY(!store.open(path,Store::OpenMode::ExistingReadOnly));
        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(store.open(path));
        QVERIFY(store.finishSetup("本人","","#0EAA90","mist",false));
        const int other = store.saveMember({{"name","其他成员"}});
        const int project = store.saveProject({{"name","不可见"}});
        const int id = store.saveTask({{"title","隐藏任务"},{"projectId",project},{"assigneeId",other},
                                       {"progress",100},{"progressNote","私密日志"}});
        QVERIFY(id && other > 1 && project);
        const auto run = [&](QString name, Object args = {}) { return Mcp::execute(store,true,name,args); };
        for (auto tool : {"list_projects","list_tasks","list_progress_logs"})
            QCOMPARE(run(tool).value("total").toInt(-1),0);
        QVERIFY(!run("generate_report",{{"period","daily"}}).value("text").toString().contains("私密日志"));
        QVERIFY(run("get_task",{{"taskId",id}}).contains("error"));
        QVERIFY(run("update_task",{{"taskId",id},{"title","错误"}}).contains("error"));
        QVERIFY(run("create_task",{{"title","越权"},{"projectId",project}}).contains("error"));
        QVERIFY(run("create_task",{{"title","越权"},{"assigneeId",other}}).contains("error"));
        QVERIFY(run("create_task",{{"title","越权"},{"predecessorId",id}}).contains("error"));
        QVERIFY(run("list_tasks",{{"limit",101}}).contains("error"));
        QVERIFY(run("create_task",{{"title","无效"},{"dueDate","2026-02-30"}}).contains("error"));
        QCOMPARE(store.tasks().size(),1);
        Store reader;
        QVERIFY(reader.open(path,Store::OpenMode::ExistingReadOnly));
        QVERIFY(!reader.saveProject({{"name","只读"}}));
    }

    void todayOrderAndPaging()
    {
        Store store;
        QVERIFY(store.open(":memory:"));
        QVERIFY(store.finishSetup("本人","","#0EAA90","mist",false));
        const auto add = [&](QString title, QString priority, QString due, QString status) {
            return store.saveTask({{"title",title},{"priority",priority},{"dueDate",due},
                                   {"status",status},{"progressNote","测试进度"}});
        };
        QVERIFY(add("待开始","high","2026-01-01","todo"));
        QVERIFY(add("已完成","high","2026-01-01","done"));
        QVERIFY(add("普通","medium","2026-02-01","doing"));
        QVERIFY(add("未定","high","","doing"));
        QVERIFY(add("稍晚","high","2026-04-01","doing"));
        QVERIFY(add("最先","high","2026-03-01","waiting"));
        const auto list = [&](int offset) {
            return Mcp::execute(store,false,"list_tasks",{{"today",true},{"limit",2},{"offset",offset},{"projectId",0}});
        };
        const auto first = list(0), next = list(2);
        QCOMPARE(first.value("total").toInt(),4);
        QVERIFY(first.value("hasMore").toBool());
        QVERIFY(!next.value("hasMore").toBool());
        const auto titles = [](Object data) {
            QStringList out;
            const auto rows = data.value("items").toArray();
            for (const auto &item : rows) out.append(item.toObject().value("title").toString());
            return out;
        };
        QCOMPARE(titles(first),QStringList({"最先","稍晚"}));
        QCOMPARE(titles(next),QStringList({"未定","普通"}));
    }

    void sdk()
    {
        const auto script = qEnvironmentVariable("DAYMARK_SDK_CHECK");
        if (script.isEmpty()) QSKIP("Optional external SDK interoperability test");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            Store store;
            QVERIFY(store.open(dir.filePath("workspace.sqlite")));
            QVERIFY(store.finishSetup("测试","","#0EAA90","mist",false));
            McpBridge bridge(store,dir.path());
            QVERIFY(bridge.setAccess(2));
        }
        QProcess node;
        node.setProcessChannelMode(QProcess::ForwardedChannels);
        node.start("node",{script,dir.path(),QCoreApplication::applicationDirPath()+"/DaymarkMcp"});
        QVERIFY(node.waitForFinished(20000));
        QCOMPARE(node.exitCode(),0);
    }
};

QTEST_GUILESS_MAIN(McpTest)
#include "mcp_test.moc"
