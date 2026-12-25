#include "profiles.h"

#include <QLockFile>
#include <QTemporaryDir>
#include <QtTest>

class ProfilesTest : public QObject
{
    Q_OBJECT
private slots:
    void passwords()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const auto secret = QStringLiteral(" 我的 daymark passphrase ");
        const auto passwordFile = root.filePath("profile-password.dat");
        QString second;
        {
            Profiles profiles(root.path());
            QVERIFY(profiles.openLast(0).isEmpty());
            QVERIFY(profiles.store().finishSetup("林禾","","#DBE5FF","mist",false));
            QVERIFY(!profiles.hasPassword());
            QSignalSpy done(&profiles,&Profiles::passwordFinished);
            QSignalSpy switched(&profiles,&Profiles::switchReady);
            QVERIFY(!profiles.setPassword({},"  ","  ").isEmpty());
            QVERIFY(!profiles.setPassword({},secret,"wrong").isEmpty());
            QVERIFY(!profiles.hasPassword());
            QVERIFY(profiles.setPassword({},secret,secret).isEmpty());
            QVERIFY(profiles.passwordBusy());
            QVERIFY(!profiles.createUser("Alex","","#DBE5FF").isEmpty());
            QVERIFY(done.wait(15000));
            QVERIFY(done.takeFirst().first().toString().isEmpty());
            QVERIFY(profiles.hasPassword());
            QVERIFY(profiles.isWorkspaceFile(QUrl::fromLocalFile(passwordFile)));
            QFile credential(passwordFile);
            QVERIFY(credential.open(QIODevice::ReadOnly));
            const auto stored = credential.readAll();
            credential.close();
            QVERIFY(!stored.isEmpty() && !stored.contains(secret.toUtf8()));
            QVERIFY(!profiles.createUser("Alex","","#DBE5FF","one","two").isEmpty());
            QCOMPARE(profiles.users().size(),1);
            QVERIFY(profiles.createUser("Alex","","#DBE5FF",secret,secret).isEmpty());
            QVERIFY(done.wait(15000));
            QVERIFY(done.takeFirst().first().toString().isEmpty());
            QCOMPARE(switched.size(),1);
            profiles.finishSwitch();
            second = profiles.id();
            QVERIFY(profiles.hasPassword());
            QFile other(QDir(profiles.directory()).filePath("profile-password.dat"));
            QVERIFY(other.open(QIODevice::ReadOnly));
            QVERIFY(other.readAll() != stored);
            other.close();
            QVERIFY(!profiles.setPassword({},"new","new").isEmpty());
            QVERIFY(profiles.setPassword("wrong","new","new").isEmpty());
            QVERIFY(done.wait(15000));
            QVERIFY(!done.takeFirst().first().toString().isEmpty());
            QVERIFY(profiles.setPassword(secret,"new","new").isEmpty());
            QVERIFY(done.wait(15000));
            QVERIFY(done.takeFirst().first().toString().isEmpty());
            QVERIFY(!profiles.switchTo("default").isEmpty());
            QVERIFY(profiles.switchTo("default",secret.trimmed()).isEmpty());
            QVERIFY(done.wait(15000));
            QVERIFY(!done.takeFirst().first().toString().isEmpty());
            QCOMPARE(switched.size(),1);
            QCOMPARE(profiles.id(),second);
        }
        // Reopening the last user does not require a password. Switching still does.
        Profiles reopened(root.path());
        QVERIFY(reopened.openLast(0).isEmpty());
        QCOMPARE(reopened.id(),second);
        QVERIFY(reopened.hasPassword());
        QSignalSpy done(&reopened,&Profiles::passwordFinished);
        QVERIFY(reopened.removePassword(secret).isEmpty());
        QVERIFY(done.wait(15000));
        QVERIFY(!done.takeFirst().first().toString().isEmpty());
        QVERIFY(reopened.hasPassword());
        QVERIFY(reopened.removePassword("new").isEmpty());
        QVERIFY(done.wait(15000));
        QVERIFY(done.takeFirst().first().toString().isEmpty());
        QVERIFY(!reopened.hasPassword());
        QVERIFY(reopened.switchTo("default",secret).isEmpty());
        QVERIFY(done.wait(15000));
        QVERIFY(done.takeFirst().first().toString().isEmpty());
        reopened.finishSwitch();
        QVERIFY(reopened.hasPassword());
        QVERIFY(reopened.switchTo(second).isEmpty());
        reopened.finishSwitch();
        QVERIFY(!reopened.hasPassword());
        QFile damaged(passwordFile);
        QVERIFY(damaged.open(QIODevice::WriteOnly));
        QVERIFY(damaged.write("damaged") > 0);
        damaged.close();
        QVERIFY(!reopened.switchTo("default").isEmpty());
        QVERIFY(!reopened.switchTo("default",secret).isEmpty());
        QCOMPARE(reopened.id(),second);
    }

    void independentWorkspaces()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString key = "day/2026-12-24/1/classic/8";
        const auto original = root.filePath("workspace.sqlite");
        {
            Store old;
            QVERIFY(old.open(original));
            QVERIFY(old.finishSetup("林禾","设计师","#DBE5FF","midnight",false));
            QVERIFY(old.saveMember({{"name","旧成员"}}));
            const int project = old.saveProject({{"name","原项目"}});
            QVERIFY(project);
            QVERIFY(old.saveTask({{"title","原任务"},{"projectId",project},{"assigneeId",1},
                                  {"progress",21},{"progressNote","原日志"}}));
            QVERIFY(old.saveDraft(key,"原文","原稿"));
            QVERIFY(old.setReportOptions(false,{{"style","project"},{"onlyCompleted",false},
                {"showProgress",false},{"showDates",false},{"showNotes",true},{"showProject",true},
                {"showSummary",false},{"showPlan",false},{"showOverdue",false}}));
        }
        QString second;
        {
            Profiles profiles(root.path());
            QVERIFY(profiles.openLast(0).isEmpty());
            QCOMPARE(profiles.directory(),root.path());
            QCOMPARE(profiles.users().size(),1);
            QVERIFY(!profiles.createUser("  ","","#DBE5FF").isEmpty());
            QVERIFY(!profiles.createUser(" 林禾 ","","#DBE5FF").isEmpty());
            QVERIFY(!profiles.createUser("Alex","","invalid").isEmpty());
            QCOMPARE(profiles.users().size(),1);
            QVERIFY(profiles.createUser("Alex","开发","#D6EAE7").isEmpty());
            QCOMPARE(profiles.store().tasks().size(),1);
            QLockFile lock(original + ".lock");
            QVERIFY(!lock.tryLock());
            profiles.finishSwitch();
            second = profiles.id();
            QVERIFY(second != "default");
            QCOMPARE(profiles.directory(), Profiles::directoryFor(root.path(), second));
            QVERIFY(lock.tryLock());
            auto &other = profiles.store();
            QVERIFY(!other.needsSetup() && !other.hasDemo());
            QCOMPARE(other.themeName(),"mist");
            QCOMPARE(other.members().size(),1);
            QCOMPARE(other.members().first().toMap()["name"],"Alex");
            QVERIFY(other.projects().isEmpty() && other.tasks().isEmpty() && other.events().isEmpty());
            QVERIFY(other.reportDraft(key).isEmpty() && other.reportOptions(false).isEmpty());
            QVERIFY(other.saveDraft(key,"original","Alex draft"));
            QVERIFY(other.saveTask({{"title","Alex task"},{"assigneeId",1}}));
            QVERIFY(profiles.isWorkspaceFile(QUrl::fromLocalFile(original)));
            QVERIFY(profiles.isWorkspaceFile(QUrl::fromLocalFile(root.filePath("profiles/active"))));
            QVERIFY(!profiles.isWorkspaceFile(QUrl::fromLocalFile(root.filePath("Alex.sqlite"))));
            QVERIFY(other.backup(root.filePath("Alex.sqlite")));
            Store snapshot;
            QVERIFY(snapshot.open(root.filePath("Alex.sqlite"),Store::OpenMode::ExistingReadOnly));
            QCOMPARE(snapshot.tasks().size(),1);
            QCOMPARE(snapshot.tasks().first().toMap()["title"],"Alex task");
            QCOMPARE(snapshot.reportDraft(key)["text"],"Alex draft");
            QVERIFY(!profiles.switchTo("default").isEmpty());
            QCOMPARE(profiles.id(),second);
            lock.unlock();
            QVERIFY(!profiles.editUser("林禾","","#D6EAE7").isEmpty());
            QVERIFY(profiles.editUser("Alex Chen","开发","#D6EAE7").isEmpty());
        }
        Profiles reopened(root.path());
        QVERIFY(reopened.openLast(0).isEmpty());
        QCOMPARE(reopened.id(),second);
        QCOMPARE(reopened.users().size(),2);
        QCOMPARE(reopened.store().reportDraft(key)["text"],"Alex draft");
        QVERIFY(reopened.switchTo("default").isEmpty());
        reopened.finishSwitch();
        QCOMPARE(reopened.directory(),root.path());
        const auto otherFile = QDir(Profiles::directoryFor(root.path(),second)).filePath("workspace.sqlite");
        QVERIFY(reopened.isWorkspaceFile(QUrl::fromLocalFile(otherFile)));
        QCOMPARE(reopened.users().last().toMap()["name"],"Alex Chen");
        QCOMPARE(reopened.store().themeName(),"midnight");
        QCOMPARE(reopened.store().members().size(),2);
        QCOMPARE(reopened.store().projects().first().toMap()["name"],"原项目");
        QCOMPARE(reopened.store().tasks().first().toMap()["title"],"原任务");
        QCOMPARE(reopened.store().progressHistory(0,1).first().toMap()["progressNote"],"原日志");
        QCOMPARE(reopened.store().reportDraft(key)["text"],"原稿");
        QCOMPARE(reopened.store().reportOptions(false)["style"],"project");
    }

    void invalidTarget()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        Profiles profiles(root.path());
        QVERIFY(profiles.openLast(0).isEmpty());
        QVERIFY(profiles.store().finishSetup("林禾","","#DBE5FF","mist",false));
        QSignalSpy switches(&profiles,&Profiles::switchReady);
        QVERIFY(!profiles.switchTo("../default").isEmpty());
        QVERIFY(!profiles.switchTo("").isEmpty());
        QVERIFY(!profiles.switchTo("user-123456789abc").isEmpty());
        QVERIFY(QDir().mkpath(root.filePath("profiles/active")));
        QVERIFY(!profiles.createUser("Alex","","#DBE5FF").isEmpty());
        QCOMPARE(switches.size(),0);
        QCOMPARE(profiles.users().size(),1);
        QVERIFY(profiles.store().saveTask({{"title","仍可写入"}}));
        QCOMPARE(profiles.id(),"default");
    }
};

QTEST_GUILESS_MAIN(ProfilesTest)
#include "profiles_test.moc"
