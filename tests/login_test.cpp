#include "external_api.h"
#include "mcp_bridge.h"
#include "profiles.h"
#include "startup.h"
#include "store.h"

#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QProcess>
#include <QScopeGuard>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class LoginTest : public QObject
{
    Q_OBJECT

private slots:
#ifdef Q_OS_LINUX
    void appImagePaths()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto image = dir.filePath("Daymark Test.AppImage");
        QVERIFY(QFile::link(QCoreApplication::applicationFilePath(),image));
        const auto oldImage = qgetenv("APPIMAGE");
        const auto oldDir = qgetenv("APPDIR");
        const auto restore = qScopeGuard([&] {
            if (oldImage.isNull()) qunsetenv("APPIMAGE"); else qputenv("APPIMAGE",oldImage);
            if (oldDir.isNull()) qunsetenv("APPDIR"); else qputenv("APPDIR",oldDir);
        });
        qputenv("APPIMAGE",image.toUtf8());
        qputenv("APPDIR",dir.path().toUtf8());
        Store store;
        McpBridge bridge(store,dir.path());
        QVERIFY(!bridge.appImage());
        QCOMPARE(bridge.command(),QCoreApplication::applicationDirPath()+"/DaymarkMcp");
        QVERIFY(QDir().mkpath(dir.filePath("usr")));
        QVERIFY(QFile::link(QCoreApplication::applicationDirPath(),dir.filePath("usr/bin")));
        QVERIFY(bridge.appImage());
        QCOMPARE(bridge.command(),image);
        Startup entry(dir.path());
        QVERIFY(entry.setMode(Startup::Background));
        QFile launcher(dir.filePath("autostart/org.daymark.workspace.desktop"));
        QVERIFY(launcher.open(QIODevice::ReadOnly));
        QVERIFY(launcher.readAll().contains("Exec=\"" + image.toUtf8() + "\" --autostart --background"));
    }
#endif

    void registration()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Startup entry(dir.path());
        QCOMPARE(entry.mode(),0);
        QVERIFY(!entry.setMode(7));
        QVERIFY(entry.setMode(1));
        QCOMPARE(Startup(dir.path()).mode(),1);
        QVERIFY(entry.setMode(2));
        QCOMPARE(Startup(dir.path()).mode(),2);
#ifdef Q_OS_WIN
        QSettings check(dir.filePath("login-test.ini"),QSettings::IniFormat);
        QCOMPARE(check.value("Daymark").toString(),
                 "\"" + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + "\" --autostart --background");
        check.setValue("Daymark","\"D:\\Other Version\\Daymark.exe\" --autostart");
        check.sync();
        entry.refresh();
        QVERIFY(entry.otherCopy());
        QVERIFY(!entry.setMode(0));
        QVERIFY(!entry.setMode(2));
        QVERIFY(entry.setMode(1,true));
#endif
        QVERIFY(entry.setMode(0));
        QCOMPARE(Startup(dir.path()).mode(),0);
    }

    void hiddenSession_data()
    {
        QTest::addColumn<bool>("secondUser");
        QTest::newRow("original") << false;
        QTest::newRow("last selected user") << true;
    }

    void hiddenSession()
    {
        QFETCH(bool,secondUser);
        const auto exe = qEnvironmentVariable("DAYMARK_TEST_APP");
        QVERIFY(QFileInfo(exe).isExecutable());
        QTemporaryDir dir(QDir::tempPath()+"/daymark-boot-XXXXXX");
        QVERIFY(dir.isValid());
        QString folder;
        int id = 0;
        QString base, token, lanBase, lanKey;
        {
            Profiles profiles(dir.path());
            QVERIFY(profiles.openLast(0).isEmpty());
            auto &original = profiles.store();
            QVERIFY(original.finishSetup("测试","","#0EAA90","mist",false));
            if (secondUser) {
                QVERIFY(profiles.createUser("另一位用户","","#D6EAE7").isEmpty());
                profiles.finishSwitch();
            }
            auto &store = profiles.store();
            folder = profiles.directory();
            id = store.saveTask({{"title","自动启动测试"}});
            QVERIFY(id);
            McpBridge mcp(store,folder);
            QVERIFY(mcp.setAccess(1));
            QTcpServer probe;
            QVERIFY(probe.listen(QHostAddress::LocalHost));
            const auto port = probe.serverPort();
            probe.close();
            ExternalApi api(store,folder);
            QVERIFY(api.configure(2,port));
            base = api.baseUrl();
            token = api.token();
            if (qEnvironmentVariableIsSet("DAYMARK_TEST_LAN") && !api.lanInterfaces().isEmpty()) {
                QVERIFY(api.setLan(api.lanInterfaces().first().toMap().value("address").toString()));
                lanBase = api.lanUrl();
                lanKey = api.lanToken();
            }
        }
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("DAYMARK_TEST_LOGIN_DIR",dir.path());
        env.insert("QT_FORCE_STDERR_LOGGING","1");
        QProcess host;
        host.setProcessEnvironment(env);
        host.setProcessChannelMode(QProcess::MergedChannels);
        host.start(exe,{"--autostart","--background"});
        QVERIFY(host.waitForStarted());
        QByteArray output;
        QVERIFY2(QTest::qWaitFor([&] {
            output += host.readAll();
            return output.contains("LOGIN_READY");
        },10000),output.constData());
        qInfo() << output;
        if (env.contains("DAYMARK_TEST_TRAY")) QVERIFY(output.contains("LOGIN_READY true"));

        QProcess duplicate;
        duplicate.setProcessEnvironment(env);
        duplicate.start(exe,{"--autostart","--background"});
        QVERIFY(duplicate.waitForFinished(9500));
        QCOMPARE(duplicate.exitCode(),0);
        QTest::qWait(350);
        QCOMPARE(host.state(),QProcess::Running);

        QNetworkAccessManager client;
        client.setProxy(QNetworkProxy::NoProxy);
        QNetworkRequest request(QUrl(base + "/tasks/" + QString::number(id) + "/progress"));
        request.setRawHeader("Authorization","Bearer "+token.toLatin1());
        request.setRawHeader("Content-Type","application/json");
        auto *reply = client.post(request,R"({"progress":61,"progressNote":"登录后后台写入"})");
        QVERIFY(QTest::qWaitFor([&]{return reply->isFinished();},5000));
        QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),200);
        QCOMPARE(QJsonDocument::fromJson(reply->readAll()).object().value("progress").toInt(),61);
        if (!lanBase.isEmpty()) {
            QNetworkRequest viaLan(QUrl(lanBase + "/tasks/" + QString::number(id)));
            viaLan.setRawHeader("Authorization","Bearer "+lanKey.toLatin1());
            auto *read = client.get(viaLan);
            QVERIFY(QTest::qWaitFor([&]{return read->isFinished();},5000));
            QCOMPARE(read->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),200);
            QCOMPARE(QJsonDocument::fromJson(read->readAll()).object().value("progress").toInt(),61);
            qInfo() << "LAN authorization restored before window creation";
        }
        const auto task = McpBridge::call(folder,"get_task",{{"taskId",id}});
        QCOMPARE(task.value("progress").toInt(),61);
        QCOMPARE(host.state(),QProcess::Running);

        // A manual launch must show the existing UI. The isolated probe exits
        // after confirming the window became visible, then releases its lock.
        QProcess manual;
        manual.setProcessEnvironment(env);
        manual.start(exe,QStringList{});
        QVERIFY(manual.waitForFinished(8500));
        QCOMPARE(manual.exitCode(),0);
        QVERIFY(host.state()==QProcess::NotRunning || host.waitForFinished(8000));
        QCOMPARE(host.exitStatus(),QProcess::NormalExit);
        QCOMPARE(host.exitCode(),0);
        Store reopened;
        QVERIFY(reopened.open(QDir(folder).filePath("workspace.sqlite")));
        QCOMPARE(reopened.progressHistory(id,1).size(),1);
        QCOMPARE(reopened.tasks().first().toMap().value("progress").toInt(),61);
    }
};

QTEST_GUILESS_MAIN(LoginTest)
#include "login_test.moc"
