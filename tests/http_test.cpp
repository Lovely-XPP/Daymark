#include "external_api.h"
#include "store.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QTcpSocket>
#include <QtTest>

using Object = QJsonObject;

class HttpTest : public QObject
{
    Q_OBJECT

    QTemporaryDir dir;
    Store store;
    QNetworkAccessManager client;
    int port = 0;
    QString token;
    QString host = "127.0.0.1";
    Object response;

    int call(const QByteArray &method, const QString &path, Object args = {},
             QByteArray key = {}, QByteArray origin = {})
    {
        QNetworkRequest req(QUrl(QString("http://%1:%2/api/v1").arg(host).arg(port)+path));
        if (!token.isEmpty()) req.setRawHeader("Authorization","Bearer "+token.toLatin1());
        if (!key.isEmpty()) req.setRawHeader("Idempotency-Key",key);
        if (!origin.isEmpty()) req.setRawHeader("Origin",origin);
        QByteArray body;
        if (method == "POST" || method == "PATCH") {
            req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json; charset=utf-8");
            body = QJsonDocument(args).toJson(QJsonDocument::Compact);
        }
        auto *reply = client.sendCustomRequest(req,method,body);
        const auto cleanup = qScopeGuard([&] { reply->deleteLater(); });
        if (!QTest::qWaitFor([&]{ return reply->isFinished(); },3000)) return -1;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        response = QJsonDocument::fromJson(reply->readAll()).object();
        return status;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        QVERIFY(store.open(dir.filePath("workspace.sqlite")));
        client.setProxy(QNetworkProxy::NoProxy);
        QTcpServer busy;
        QVERIFY(busy.listen(QHostAddress::LocalHost));
        port = busy.serverPort();
        ExternalApi api(store,dir.path());
        QCOMPARE(api.access(),0);
        QVERIFY(!api.configure(1,port));
        QVERIFY(store.finishSetup("测试","","#0EAA90","mist",false));
        QVERIFY(!api.configure(1,port));
        QVERIFY(!api.error().isEmpty());
        QVERIFY(!api.configure(2,80));
    }

    void permissions()
    {
        {
            ExternalApi api(store,dir.path());
            QVERIFY(api.configure(1,port));
            QVERIFY(api.lanUrl().isEmpty() && api.lanToken().isEmpty());
            QVERIFY(!api.setLan("0.0.0.0"));
            QVERIFY(!api.setLan("127.0.0.1"));
            QVERIFY(!api.setLan("203.0.113.10"));
            QCOMPARE(call("GET","/tasks"),401);
            token = api.token();
            QCOMPARE(token.size(),64);
            QCOMPARE(call("GET","/tasks"),200);
            QCOMPARE(call("GET","/projects",{},{},"https://example.org"),403);
            QCOMPARE(call("POST","/tasks",{{"title","禁止写入"}}),403);
            QVERIFY(store.tasks().isEmpty());
            QCOMPARE(call("GET","/openapi.json"),200);
            const auto paths = response.value("paths").toObject();
            QVERIFY(paths.contains("/tasks/{taskId}/progress"));
            const auto json = QJsonDocument(response).toJson();
            QVERIFY(!json.contains(token.toLatin1()));
            auto schema = paths.value("/tasks/{taskId}/progress").toObject().value("post").toObject()
                .value("requestBody").toObject().value("content").toObject().value("application/json")
                .toObject().value("schema").toObject();
            QCOMPARE(schema.value("required").toArray(),QJsonArray({"progress","progressNote"}));
            QVERIFY(!schema.value("properties").toObject().contains("taskId"));
        }
        ExternalApi api(store,dir.path());
        QCOMPARE(api.access(),1);
        QCOMPARE(api.port(),port);
        QCOMPARE(api.token(),token);
        QVERIFY(api.configure(2,port));
        QCOMPARE(call("GET","/tasks"),401);
        token = api.token();
        QCOMPARE(call("GET","/tasks"),200);
        QVERIFY(api.configure(2,port));
        QCOMPARE(call("GET","/tasks"),401);
        token = api.token();
        QVERIFY(api.configure(0,port));
        QVERIFY(api.token().isEmpty());
        QTcpServer available;
        QVERIFY(available.listen(QHostAddress::LocalHost,port));
    }

    void delayedPortAtLogin()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        {
            ExternalApi api(store,folder.path());
            QVERIFY(api.configure(2,port));
            token = api.token();
        }
        QTcpServer busy;
        QVERIFY(busy.listen(QHostAddress::LocalHost,port));
        {
            ExternalApi restarting(store,folder.path());
            QVERIFY(restarting.pending());
            QCOMPARE(restarting.access(),0);
            busy.close();
            QTRY_COMPARE_WITH_TIMEOUT(restarting.access(),2,6500);
            QVERIFY(!restarting.pending());
            QCOMPARE(restarting.token(),token);
            QCOMPARE(call("GET","/tasks"),200);
        }
        QVERIFY(busy.listen(QHostAddress::LocalHost,port));
        ExternalApi cancelled(store,folder.path());
        QVERIFY(cancelled.pending());
        cancelled.cancelRestore();
        QVERIFY(!cancelled.pending());
        busy.close();
        ExternalApi next(store,folder.path());
        QCOMPARE(next.access(),0);
    }

    void lan()
    {
        if (!qEnvironmentVariableIsSet("DAYMARK_TEST_LAN")) QSKIP("Optional private interface test");
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        Store sample;
        QVERIFY(sample.open(":memory:"));
        QVERIFY(sample.finishSetup("测试","","#0EAA90","mist",false));
        const int id = sample.saveTask({{"title","局域网测试"}});
        QVERIFY(id);
        const auto path = "/tasks/" + QString::number(id) + "/progress";
        const Object log{{"progress",66},{"progressNote","其他电脑提交"},{"status","waiting"}};
        const auto restore = qScopeGuard([this]{ host = "127.0.0.1"; });
        QString ip, localKey, remoteKey;
        {
            ExternalApi api(sample,folder.path());
            const auto nets = api.lanInterfaces();
            if (nets.isEmpty()) QSKIP("No active private IPv4 address");
            ip = nets.first().toMap().value("address").toString();
            QVERIFY(api.configure(1,port));
            localKey = api.token();
            QTcpServer probe;
            QVERIFY(probe.listen(QHostAddress(ip),port)); // default loopback only
            QVERIFY(!api.setLan(ip));
            QCOMPARE(api.token(),localKey);
            probe.close();
            QVERIFY(api.setLan(ip));
            QCOMPARE(api.token(),localKey);
            host = ip;
            token = localKey;
            QCOMPARE(call("GET","/tasks"),401);
            token = api.lanToken();
            QCOMPARE(call("GET","/openapi.json"),200);
            QCOMPARE(response.value("servers").toArray().first().toObject().value("url").toString(),api.lanUrl());
            QCOMPARE(call("POST",path,log),403);
            QVERIFY(api.configure(2,port));
            QCOMPARE(call("GET","/tasks"),401);
            remoteKey = api.lanToken();
            localKey = api.token();
            QVERIFY(remoteKey != localKey);
        }
        QTcpServer delay;
        QVERIFY(delay.listen(QHostAddress(ip),port));
        ExternalApi api(sample,folder.path());
        QVERIFY(api.pending() && api.lanUrl().isEmpty());
        QCOMPARE(api.access(),2);
        QCOMPARE(api.token(),localKey);
        delay.close();
        QTRY_VERIFY_WITH_TIMEOUT(!api.pending(),6500);
        QCOMPARE(api.lanToken(),remoteKey);
        token = remoteKey;
        QCOMPARE(call("POST",path,log,"lan-test"),200);
        QCOMPARE(call("POST",path,log,"lan-test"),200);
        QCOMPARE(sample.progressHistory(id,1).size(),1);
        host = "127.0.0.1";
        QCOMPARE(call("GET","/tasks"),401);
        token = localKey;
        QCOMPARE(call("GET","/tasks/"+QString::number(id)),200);
        QCOMPARE(response.value("progress").toInt(),66);
        QVERIFY(api.setLan(""));
        QVERIFY(api.lanUrl().isEmpty() && api.lanToken().isEmpty());
        QCOMPARE(call("GET","/tasks"),200);
        QTcpServer released;
        QVERIFY(released.listen(QHostAddress(ip),port));
    }

#ifdef Q_OS_WIN
    void linuxClient()
    {
        const auto distro = qEnvironmentVariable("DAYMARK_TEST_WSL");
        if (distro.isEmpty()) QSKIP("Optional WSL guest client");
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        Store sample;
        QVERIFY(sample.open(":memory:"));
        QVERIFY(sample.finishSetup("测试","","#0EAA90","mist",false));
        const int id = sample.saveTask({{"title","跨主机测试"}});
        QVERIFY(id);
        ExternalApi api(sample,folder.path());
        const auto networks = api.lanInterfaces();
        QString ip;
        for (const auto &item : networks)
            if (item.toMap().value("label").toString().contains("WSL",Qt::CaseInsensitive))
                ip = item.toMap().value("address").toString();
        if (ip.isEmpty()) QSKIP("No WSL network adapter");
        QVERIFY(api.configure(2,port));
        QVERIFY(api.setLan(ip));
        QProcess linuxClient;
        linuxClient.start("wsl.exe",{"--distribution",distro,"--exec","python3","-"});
        QVERIFY(linuxClient.waitForStarted());
        const Object config{{"host",ip},{"port",port},{"token",api.lanToken()},{"task",id}};
        linuxClient.write("cfg=" + QJsonDocument(config).toJson(QJsonDocument::Compact));
        linuxClient.write(R"py(
import http.client, json
client = http.client.HTTPConnection(cfg["host"],cfg["port"],timeout=8)
client.connect()
assert client.sock.getsockname()[0] != cfg["host"]
headers = {"Authorization":"Bearer " + cfg["token"],"Content-Type":"application/json"}
body = json.dumps({"progress":73,"progressNote":"WSL client","status":"waiting"})
client.request("POST","/api/v1/tasks/%d/progress"%cfg["task"],body,headers)
reply = client.getresponse()
assert reply.status == 200 and json.load(reply)["progress"] == 73
)py");
        linuxClient.closeWriteChannel();
        QTRY_VERIFY_WITH_TIMEOUT(linuxClient.state() == QProcess::NotRunning,25000);
        QVERIFY2(linuxClient.exitCode() == 0,linuxClient.readAllStandardError().constData());
        QCOMPARE(sample.progressHistory(id,1).size(),1);
        QCOMPARE(sample.tasks().first().toMap().value("progress").toInt(),73);
    }
#endif

    void workflow()
    {
        ExternalApi api(store,dir.path());
        QCOMPARE(api.access(),0);
        QVERIFY(api.configure(2,port));
        token = api.token();
        QSignalSpy changed(&store,&Store::changed);
        QCOMPARE(call("POST","/projects",{{"name","外部控制"}}),200);
        const int project = response.value("id").toInt();
        QVERIFY(project);
        QCOMPARE(call("POST","/tasks",{{"title","接口测试"},{"projectId",project}}),200);
        const int id = response.value("id").toInt();
        QVERIFY(id);
        const auto path = "/tasks/" + QString::number(id);
        const auto progress = path + "/progress";
        QCOMPARE(call("PATCH",path,{{"priority","high"}}),200);
        QCOMPARE(call("GET","/tasks?today=true"),200);
        QCOMPARE(response.value("total").toInt(-1),0);
        const Object log{{"progress",65},{"progressNote","等待评审"},{"status","waiting"}};
        QCOMPARE(call("POST",progress,log,"first"),200);
        QCOMPARE(call("POST",progress,log,"first"),200);
        QCOMPARE(changed.size(),4);
        QCOMPARE(store.progressHistory(id,1).size(),1);
        QCOMPARE(call("POST",progress,{{"progress",55},{"progressNote","冲突"}},"first"),409);
        QCOMPARE(call("GET","/tasks?today=true&query=%E6%8E%A5%E5%8F%A3&limit=1"),200);
        QCOMPARE(response.value("total").toInt(),1);
        const auto yesterday = QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        QCOMPARE(call("POST",progress,{{"progress",30},{"progressNote","昨天完成联调"},{"logDate",yesterday}}),200);
        QCOMPARE(response.value("progress").toInt(),65);
        QCOMPARE(response.value("status").toString(),"waiting");
        QCOMPARE(call("GET","/logs?taskId="+QString::number(id)+"&to="+yesterday),200);
        QCOMPARE(response.value("total").toInt(),1);
        QCOMPARE(call("POST","/reports",{{"period","daily"},{"date",yesterday}}),200);
        const auto text = response.value("text").toString();
        QVERIFY(text.contains("昨天完成联调") && !text.contains("等待评审"));
        QCOMPARE(call("POST",progress,{{"progress",100},{"progressNote","通过验收"}}),200);
        QCOMPARE(call("GET",path),200);
        QCOMPARE(response.value("status").toString(),"done");
        QCOMPARE(call("POST","/reports",{{"period","weekly"},{"onlyCompleted",true}}),200);
        QVERIFY(response.value("text").toString().contains("通过验收"));
        const auto second = store.saveMember({{"name","其他人"}});
        const auto foreign = store.saveTask({{"title","隐藏"},{"assigneeId",second}});
        QVERIFY(second > 1 && foreign);
        QCOMPARE(call("GET","/tasks/"+QString::number(foreign)),422);
        QCOMPARE(call("POST","/tasks/"+QString::number(foreign)+"/progress",log),422);
        QCOMPARE(call("GET","/tasks"),200);
        QCOMPARE(response.value("total").toInt(),1);
    }

    void validation()
    {
        ExternalApi api(store,dir.path());
        QVERIFY(api.configure(2,port));
        token = api.token();
        QSignalSpy spy(&store,&Store::changed);
        QCOMPARE(call("DELETE","/tasks/1"),405);
        QCOMPARE(call("GET","/unknown"),404);
        QCOMPARE(call("GET","/tasks?limit=2&limit=10"),400);
        QCOMPARE(call("GET","/tasks?today=1"),400);
        QCOMPARE(call("POST","/tasks",{{"assigneeId",2},{"title","失败"}}),422);
        QCOMPARE(call("PATCH","/tasks/1",{{"taskId",2}}),400);
        QCOMPARE(call("PATCH","/tasks/1",{{"progress",65}}),422);
        QCOMPARE(call("POST","/tasks/1/progress",{{"progress",25},{"progressNote","  "}}),422);
        QCOMPARE(call("POST","/tasks/1/progress",{{"progress",101},{"progressNote","超限"}}),422);
        QCOMPARE(call("POST","/tasks/1/progress",{{"progress",20},{"progressNote","未来"},{"logDate","9999-01-01"}}),422);
        QCOMPARE(spy.size(),0);
    }

    void framingAndRevocation()
    {
        ExternalApi api(store,dir.path());
        QVERIFY(api.configure(2,port));
        const QByteArray header = "POST /api/v1/tasks HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(port)
            + "\r\nAuthorization: Bearer " + api.token().toLatin1() + "\r\nContent-Type: application/json\r\n";
        const QByteArray body = R"({"title":"分段提交"})";
        const QByteArray request = header + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n";
        QSignalSpy spy(&store,&Store::changed);
        QTcpSocket split;
        split.connectToHost(QHostAddress::LocalHost,port);
        QVERIFY(split.waitForConnected(1000));
        split.write(request + body.left(3));
        QTest::qWait(50);
        QCOMPARE(spy.size(),0);
        split.write(body.mid(3));
        QTRY_VERIFY(split.canReadLine());
        QVERIFY(split.readLine().startsWith("HTTP/1.1 200 "));
        QCOMPARE(spy.size(),1);

        QTcpSocket large;
        large.connectToHost(QHostAddress::LocalHost,port);
        QVERIFY(large.waitForConnected(1000));
        large.write(header + "Content-Length: 262145\r\n\r\n");
        QTRY_VERIFY(large.canReadLine());
        QVERIFY(large.readLine().startsWith("HTTP/1.1 413 "));

        QTcpSocket pending;
        pending.connectToHost(QHostAddress::LocalHost,port);
        QVERIFY(pending.waitForConnected(1000));
        pending.write(request);
        QTest::qWait(50);
        QVERIFY(api.configure(0,port));
        QTRY_COMPARE(pending.state(),QAbstractSocket::UnconnectedState);
        QCOMPARE(spy.size(),1);
    }

    void examples()
    {
        // Run the optional documentation client against a throwaway workspace.
        const auto script = qEnvironmentVariable("DAYMARK_HTTP_EXAMPLES");
        if (script.isEmpty()) QSKIP("Optional PowerShell and Python clients");
        Store sample;
        QVERIFY(sample.open(":memory:"));
        QVERIFY(sample.finishSetup("样例","","#0EAA90","mist",false));
        const int id = sample.saveTask({{"title","样品确认"}});
        QVERIFY(id > 0);
        ExternalApi api(sample,dir.path());
        QVERIFY(api.configure(2,port));
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("TEST_BASE",api.baseUrl());
        env.insert("TEST_TOKEN",api.token());
        env.insert("TEST_TASK",QString::number(id));
        process.setProcessEnvironment(env);
        process.setProcessChannelMode(QProcess::ForwardedChannels);
        process.start("pwsh",{"-NoProfile","-File",script});
        QVERIFY(process.waitForStarted());
        QTRY_VERIFY_WITH_TIMEOUT(process.state() == QProcess::NotRunning,30000);
        QCOMPARE(process.exitCode(),0);
        QCOMPARE(sample.progressHistory(id,1).size(),2);
        for (const auto &log : sample.progressHistory(id,1))
            QCOMPARE(log.toMap().value("progressNote").toString(),"已提交评审，等待确认");
        QCOMPARE(sample.tasks().first().toMap().value("progress").toInt(),70);
    }
};

QTEST_GUILESS_MAIN(HttpTest)
#include "http_test.moc"
