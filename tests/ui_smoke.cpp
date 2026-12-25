#include "store.h"
#include "reports.h"
#include <QFile>
#include <QScreen>
#include <QSettings>
#include <QElapsedTimer>
#include <QMutex>
#include <algorithm>
#include <memory>
#ifdef Q_OS_WIN
#include <QAbstractNativeEventFilter>
#include <qt_windows.h>
#endif
#include <QDir>
#include <QQuickItem>
#include <QJSValue>
#include <QQuickWindow>
#include <QTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QLocalSocket>
#include <QCryptographicHash>
#include <QQmlEngine>
#include <QQmlContext>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDate>

namespace {
#ifdef Q_OS_WIN
// Observe the real window-manager requests without taking control of the desktop cursor.
class FrameProbe final : public QAbstractNativeEventFilter {
public:
    explicit FrameProbe(WId id) : hwnd(reinterpret_cast<HWND>(id))
    {
        qApp->installNativeEventFilter(this);
    }
    ~FrameProbe() override { qApp->removeNativeEventFilter(this); }
    bool nativeEventFilter(const QByteArray &, void *data, qintptr *result) override
    {
        const auto *msg = static_cast<const MSG *>(data);
        if (msg->hwnd != hwnd) return false;
        if (msg->message == WM_SYSCOMMAND && (msg->wParam & 0xfff0) == SC_SIZE)
            direction = int(msg->wParam & 0xf);
        else if (msg->message == WM_SYSCOMMAND && (msg->wParam & 0xfff0) == SC_MOVE)
            moved = true;
        else if (msg->message == WM_NCLBUTTONDOWN && msg->wParam == HTCAPTION)
            moved = true;
        else if (msg->message == WM_NCLBUTTONDOWN && msg->wParam >= HTLEFT && msg->wParam <= HTBOTTOMRIGHT)
            direction = int(msg->wParam - HTLEFT + 1);
        else return false;
        if (result) *result = 0;
        return true;
    }
    HWND hwnd;
    int direction = 0;
    bool moved = false;
};
#endif
// frameSwapped can arrive on the render thread. Never read QML objects from that callback.
template<class Run>
void sampleAnimation(QQuickWindow *window, const char *scenario, Run run)
{
    struct Samples {
        QElapsedTimer timer;
        QMutex lock;
        QList<qint64> times;
    };
    auto frames = std::make_shared<Samples>();
    frames->times.reserve(640);
    frames->timer.start();
    const auto connection = QObject::connect(window, &QQuickWindow::frameSwapped, window, [frames] {
        QMutexLocker guard(&frames->lock);
        frames->times.append(frames->timer.nsecsElapsed());
    }, Qt::DirectConnection);
    run();
    QObject::disconnect(connection);
    QMutexLocker guard(&frames->lock);
    const auto &timestamps = frames->times;
    if (timestamps.size() < 2) {
        qWarning() << "No continuous swaps on this backend";
        return;
    }
    QList<double> ms;
    for (int i = 1; i < timestamps.size(); ++i)
        ms.append((timestamps.at(i)-timestamps.at(i-1)) / 1e6);
    std::sort(ms.begin(), ms.end());
    const auto hz = window->screen()->refreshRate();
    qInfo() << "Animation sample" << scenario << window->size() << window->devicePixelRatio() << "DPR"
            << hz << "Hz" << timestamps.size() << "swaps"
            << 1e9 * ms.size() / (timestamps.last()-timestamps.first()) << "fps"
            << ms.at(ms.size()/2) << "ms median" << ms.at((ms.size()*95-1)/100) << "ms p95"
            << ms.last() << "ms max";
}

bool hasVisibleToolTip(QQuickItem *item)
{
    if (!item || !item->isVisible()) return false;
    if (item->inherits("QQuickToolTip") || item->inherits("QQuickToolTipItem")) return true;
    for (auto child : item->childItems())
        if (hasVisibleToolTip(child)) return true;
    return false;
}

QQuickItem *findVisible(QQuickItem *item, const QString &name)
{
    if (!item || !item->isVisible()) return nullptr;
    if (item->objectName() == name) return item;
    for (auto child : item->childItems())
        if (auto match = findVisible(child, name)) return match;
    return nullptr;
}
}

// Run on a new database in a QTemporaryDir; never interact with the user's data.
int runSmokeTest(QQuickWindow *&window, Store &db, const QString &output)
{
    if (!window || output.isEmpty() || !QDir().mkpath(output)) return 2;
    if (!window->flags().testFlag(Qt::FramelessWindowHint)) {
        qCritical() << "Custom frame was not activated";
        return 2;
    }
#if defined(Q_OS_WIN)
    // SW_HIDE can suppress frame delivery to the first native window. Keep an
    // exposed, transparent and non-interactive target to drive the render thread.
    if (QGuiApplication::platformName() == "windows" && !window->isExposed()) {
        window->hide();
        window->setFlags(Qt::Tool | Qt::WindowDoesNotAcceptFocus | Qt::FramelessWindowHint
                         | Qt::WindowTransparentForInput | Qt::WindowStaysOnBottomHint);
        window->setOpacity(0);
        window->setPosition(0,0);
        window->show();
        if (!QTest::qWaitForWindowExposed(window,3000)) {
            qCritical() << "No native rendering surface";
            return 2;
        }
    }
#endif
    const auto locate = [&](const QString &name) {
        auto obj = findVisible(window->contentItem(),name);
        if (!obj) qCritical() << "Missing control" << name;
        return obj;
    };
    const auto shot = [&](const QString &name) {
        QTest::qWait(310);
        const auto frame = window->grabWindow();
        if (frame.isNull()) return false;
        if (qEnvironmentVariableIsSet("DAYMARK_SCREEN_PREVIEWS"))
            frame.scaledToWidth(900,Qt::SmoothTransformation).save(output + "/" + name + "-preview.png");
        return frame.save(output + "/" + name + ".png");
    };
    const auto click = [&](const QString &name, double ratio=.5) {
        auto obj = locate(name);
        if (!obj || !obj->isEnabled()) return false;
        const auto pos = obj->mapToScene({obj->width()*ratio,obj->height()/2}).toPoint();
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos);
        QTest::qWait(70);
        return true;
    };
    const auto type = [&](const QString &name, const QString &s) {
        auto obj = locate(name);
        return obj && obj->setProperty("text",s);
    };
    const auto text = [&](const QString &name) {
        auto obj = locate(name);
        return obj ? obj->property("text").toString() : QString();
    };
#define VERIFY(e) do { if (!(e)) { qCritical() << "UI test failed" << #e << __LINE__; shot("failed"); return 1; } } while(false)
    const auto today = QDate::currentDate();
    const auto monday = today.addDays(1-today.dayOfWeek()).toString(Qt::ISODate);
    const auto day = today.toString(Qt::ISODate);
    window->resize(1280,820);
    VERIFY(db.needsSetup() && !db.hasDemo() && locate("firstRun"));
    VERIFY(!findVisible(window->contentItem(),"newTask"));
    VERIFY(locate("titleBar") && locate("windowBorder") && locate("windowClose"));
    VERIFY(locate("windowMaximize") && locate("windowMinimize"));
    if (qEnvironmentVariableIsSet("DAYMARK_TEST_ENGLISH")) {
        const auto folder = QFileInfo(QQmlEngine::contextForObject(window)
            ->contextProperty("databasePath").toString()).absolutePath();
        const auto savedLanguage = [&] {
            return QSettings(folder + "/desktop.ini", QSettings::IniFormat).value("language").toString();
        };
        window->resize(960,610);
        VERIFY(savedLanguage().isEmpty() && locate("languageSystem"));
        const auto initialLabel = text("setupSubmit");
        VERIFY(type("setupName","Alex") && click("languageEnglish"));
        VERIFY(savedLanguage()=="en" && text("setupName")=="Alex");
        VERIFY(text("setupSubmit")=="Open workspace" && shot("welcome-en"));
        VERIFY(type("setupName","") && click("setupSubmit"));
        VERIFY(text("setupError")=="Enter your name or nickname");
        VERIFY(type("setupName","Alex") && click("setupDemo") && click("setupSubmit"));
        VERIFY(!db.needsSetup() && db.hasDemo() && db.projects().first().toMap()["name"]=="Website redesign");
        VERIFY(text("metric0")=="To do" && shot("home-en"));
        VERIFY(click("newTask") && shot("editor-en"));
        VERIFY(click("editDate") && shot("calendar-en"));
        QTest::keyClick(window,Qt::Key_Escape);
        QTest::qWait(160);
        VERIFY(click("cancelEdit"));
        QTest::qWait(180);
        for (int i=1; i<=6; ++i) {
            VERIFY(click("nav"+QString::number(i)) && shot("page-en-"+QString::number(i)));
            if (i==5) {
                VERIFY(click("toggleEditing") && text("reportEditor").startsWith("# Daily report"));
                VERIFY(click("reportWeekly") && text("reportEditor").startsWith("# Weekly report"));
                VERIFY(type("reportEditor","保留草稿 · Personal draft"));
                QTest::qWait(500);
            }
        }
        window->resize(1420,900);
        VERIFY(shot("settings-en") && click("apiHelp"));
        VERIFY(text("apiReference").contains("Daymark HTTP API v1") && shot("api-en"));
        VERIFY(click("closeApiHelp") && click("theme_forest") && shot("dark-en"));
        VERIFY(click("languageSystem") && savedLanguage().isEmpty());
        VERIFY(text("newTask") == (initialLabel=="Open workspace" ? "New task" : "新建任务"));
        VERIFY(click("languageChinese"));
        VERIFY(savedLanguage()=="zh_CN" && text("newTask")=="新建任务");
        VERIFY(click("nav5") && click("toggleEditing"));
        VERIFY(text("reportEditor")=="保留草稿 · Personal draft");
        VERIFY(click("reportDaily") && text("reportEditor").startsWith("# 工作日报"));
        VERIFY(db.projects().first().toMap()["name"]=="Website redesign");
        VERIFY(click("nav6") && click("languageEnglish") && text("newTask")=="New task");
        VERIFY(click("nav5") && shot("reports-en"));

        // Switching replaces the window, the store and all per-user services.
        const auto service = [&](const QString &name) {
            return QQmlEngine::contextForObject(window)->contextProperty(name).value<QObject *>();
        };
        const auto current = [&] { return qobject_cast<Store *>(service("workspaceStore")); };
        const auto desktop = service("desktopService");
        const auto profiles = service("profileService");
        const auto passwordReady = [&] {
            if (!QTest::qWaitFor([&] { return !profiles->property("passwordBusy").toBool(); },15000))
                return false;
            QTest::qWait(250); // Allow the queued session change to replace the old window.
            return true;
        };
        bool saved = false;
        VERIFY(QMetaObject::invokeMethod(desktop,"setCloseAction",Q_RETURN_ARG(bool,saved),Q_ARG(int,1)) && saved);
        VERIFY(QMetaObject::invokeMethod(service("mcpBridge"),"setAccess",Q_RETURN_ARG(bool,saved),Q_ARG(int,1)) && saved);
        QTcpServer probe;
        VERIFY(probe.listen(QHostAddress::LocalHost));
        const int httpPort = probe.serverPort();
        probe.close();
        VERIFY(QMetaObject::invokeMethod(service("externalApi"),"configure",Q_RETURN_ARG(bool,saved),
                                         Q_ARG(int,1),Q_ARG(int,httpPort)) && saved);
        window->resize(960,610);
        VERIFY(click("profile") && shot("users-dark-en"));
        VERIFY(click("addUser") && type("userName"," alex ") && click("createUser"));
        VERIFY(text("userError").contains("already in use"));
        VERIFY(type("userName","小辰") && type("userRole","设计师"));
        VERIFY(type("newPassword","first") && type("confirmPassword","different") && click("createUser"));
        VERIFY(text("userError").contains("do not match"));
        VERIFY(type("confirmPassword","first") && shot("add-user-en"));
        VERIFY(click("createUser") && passwordReady() && profiles->property("hasPassword").toBool());
        VERIFY(current() && current()->members().first().toMap()["name"]=="小辰");
        VERIFY(current()->themeName()=="mist" && current()->tasks().isEmpty() && current()->events().isEmpty());
        VERIFY(desktop->property("closeAction").toInt()==0 && service("mcpBridge")->property("access")==0);
        VERIFY(service("externalApi")->property("access")==0 && service("languageService")->property("followsSystem").toBool());
        VERIFY(window->size()==QSize(960,610) && locate("metric0"));
        VERIFY(click("nav6") && click("languageChinese") && click("theme_sand"));
        VERIFY(text("switchUser")=="切换用户" && savedLanguage()=="en" && shot("user-settings"));
        VERIFY(text("managePassword")=="修改密码" && click("managePassword") && shot("change-password"));
        VERIFY(type("currentPassword","first") && type("newPassword","second") && type("confirmPassword","second"));
        VERIFY(click("savePassword") && passwordReady() && !findVisible(window->contentItem(),"savePassword"));
        VERIFY(click("switchUser") && shot("users-light"));
        VERIFY(click("userRow0") && text("editName")=="小辰");
        VERIFY(type("editName","林小辰") && click("saveEdit"));
        VERIFY(click("nav5") && click("toggleEditing") && text("reportEditor").startsWith("# 工作日报"));
        VERIFY(type("reportEditor","小辰的日报"));
        VERIFY(click("profile") && click("userRow1"));
        QTest::qWait(260);
        VERIFY(current()->members().first().toMap()["name"]=="Alex" && current()->themeName()=="forest");
        VERIFY(!profiles->property("hasPassword").toBool());
        VERIFY(text("newTask")=="New task" && current()->hasDemo() && desktop->property("closeAction")==1);
        VERIFY(service("mcpBridge")->property("access")==1 && service("externalApi")->property("access")==1);
        VERIFY(click("nav5") && click("toggleEditing") && text("reportEditor")!="小辰的日报");
        VERIFY(click("reportWeekly") && text("reportEditor")=="保留草稿 · Personal draft");
        VERIFY(click("profile") && click("userRow1"));
        VERIFY(locate("currentPassword")->hasActiveFocus() && type("currentPassword","first"));
        VERIFY(click("unlockUser") && passwordReady() && text("userError").contains("Incorrect password"));
        VERIFY(current()->hasDemo() && text("currentPassword").isEmpty() && shot("password-error-en"));
        VERIFY(type("currentPassword","second") && click("cancelPassword"));
        VERIFY(current()->hasDemo() && click("userRow1") && text("currentPassword").isEmpty());
        VERIFY(type("currentPassword","second"));
        QTest::keyClick(window,Qt::Key_Return);
        VERIFY(passwordReady());
        VERIFY(current()->members().first().toMap()["name"]=="林小辰" && current()->themeName()=="sand");
        VERIFY(text("newTask")=="新建任务" && click("nav5") && click("toggleEditing"));
        VERIFY(text("reportEditor")=="小辰的日报");
        VERIFY(click("nav6") && click("removePassword") && type("currentPassword","second"));
        VERIFY(click("savePassword") && passwordReady() && text("managePassword")=="设置密码");
        VERIFY(click("managePassword") && type("newPassword","third") && type("confirmPassword","third"));
        VERIFY(click("savePassword") && passwordReady() && text("managePassword")=="修改密码");
        return 0;
    }
    // The rest of this workflow checks Chinese labels on every CI host.
    VERIFY(click("languageChinese") && text("setupSubmit")=="进入工作台");
    VERIFY(shot("welcome"));
    const auto frameColor = locate("windowBorder")->parentItem()->property("accent");
    const auto welcome = window->grabWindow();
    VERIFY(welcome.pixelColor(0,0).alpha()==0 && welcome.pixelColor(30,30).alpha()==255);
    VERIFY(window->property("corner").toInt()==13);
    const QList<int> edges{Qt::LeftEdge, Qt::RightEdge, Qt::TopEdge,
        Qt::TopEdge | Qt::LeftEdge, Qt::TopEdge | Qt::RightEdge, Qt::BottomEdge,
        Qt::BottomEdge | Qt::LeftEdge, Qt::BottomEdge | Qt::RightEdge};
    for (int edge : edges) {
        auto handle = locate("resize"+QString::number(edge));
        VERIFY(handle && handle->width()>0 && handle->height()>0);
        const auto center = handle->mapToScene(handle->boundingRect().center());
        VERIFY(window->contentItem()->contains(center));
#ifdef Q_OS_WIN
        if (QGuiApplication::platformName()=="windows") {
            FrameProbe probe(window->winId());
            QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,center.toPoint());
            QTest::qWait(25);
            VERIFY(probe.direction == edges.indexOf(edge)+1);
        }
#endif
    }
    VERIFY(type("setupName","   "));
    VERIFY(click("setupSubmit"));
    VERIFY(db.needsSetup() && !text("setupError").isEmpty());
    VERIFY(type("setupName","林小满") && type("setupRole","产品设计师"));
    VERIFY(click("setupColor1") && click("setup_midnight"));
    VERIFY(db.themeName()=="mist");
    VERIFY(click("setupDemo"));
    window->resize(960,610);
    VERIFY(shot("welcome-dark"));
    VERIFY(frameColor != locate("windowBorder")->parentItem()->property("accent"));
    VERIFY(click("setupSubmit"));
    VERIFY(!db.needsSetup() && db.hasDemo() && db.themeName()=="midnight");
    VERIFY(db.members().first().toMap().value("name")=="林小满");
    VERIFY(db.members().first().toMap().value("role")=="产品设计师");
    VERIFY(db.members().first().toMap().value("color").toString().compare("#DBE5FF",Qt::CaseInsensitive)==0);
    VERIFY(!findVisible(window->contentItem(),"firstRun"));
    window->resize(1420,900);
    VERIFY(shot("midnight"));
    // Isolated windows are off-screen. Exercise both foreground and idle rendering.
    auto landscape = locate("homeLandscape");
    VERIFY(landscape && landscape->setProperty("foreground",true));
    const auto captureLandscape = [&]() {
        const auto frame = window->grabWindow();
        const auto rect = landscape->mapRectToScene(landscape->boundingRect());
        const auto dpr = frame.devicePixelRatio();
        return frame.copy(QRectF(rect.topLeft()*dpr,rect.size()*dpr).toAlignedRect());
    };
    QTest::qWait(180);
    const auto moving = captureLandscape();
    const bool benchmark = qEnvironmentVariableIsSet("DAYMARK_SAMPLE_FRAMES");
    if (benchmark) sampleAnimation(window,"landscape",[]{ QTest::qWait(3000); });
    else QTest::qWait(1250);
    VERIFY(landscape->property("animate").toBool() && moving != captureLandscape());
    VERIFY(landscape->setProperty("foreground",false));
    QTest::qWait(180);
    const auto idle = captureLandscape();
    QTest::qWait(420);
    VERIFY(!landscape->property("animate").toBool() && idle == captureLandscape());
    VERIFY(landscape->setProperty("foreground",true));
    QTest::qWait(490);
    VERIFY(landscape->property("animate").toBool() && idle != captureLandscape());
    if (benchmark) {
        bool navigated = true;
        // Switch again before the 185 ms slide finishes to exercise interruptions.
        sampleAnimation(window,"navigation",[&] {
            for (int i = 1; i <= 14; ++i) {
                navigated &= click("nav"+QString::number(i%7));
                QTest::qWait(70);
            }
        });
        QTest::qWait(240);
        VERIFY(navigated && locate("homeLandscape"));
    }
    auto dragZone = locate("dragZone");
    VERIFY(dragZone && dragZone->width()>=32);
    const auto center = dragZone->mapToScene(dragZone->boundingRect().center()).toPoint();
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName()=="windows") {
        auto hwnd = reinterpret_cast<HWND>(window->winId());
        const auto hit = [&](QPoint point) {
            const auto pixel=point*window->devicePixelRatio();
            POINT pos{pixel.x(),pixel.y()};
            ClientToScreen(hwnd,&pos);
            return SendMessageW(hwnd,WM_NCHITTEST,0,MAKELPARAM(pos.x,pos.y));
        };
        VERIFY(hit(center)==HTCAPTION);
        for (const auto &name: {"collapse","search","newTask","windowClose","windowMaximize","bell"}) {
            auto button=locate(name);
            VERIFY(button && hit(button->mapToScene(button->boundingRect().center()).toPoint())!=HTCAPTION);
        }
        QElapsedTimer hitTime;
        hitTime.start();
        for (int n=0;n<1000;++n) VERIFY(hit(center)==HTCAPTION);
        qInfo()<<"Native caption hit test (mean us)"<<hitTime.nsecsElapsed()/1e6;
        SendMessageW(hwnd,WM_ENTERSIZEMOVE,0,0);
        VERIFY(window->property("systemMoving").toBool() && !locate("homeLandscape")->property("animate").toBool());
        if (benchmark) {
            // Move only the isolated, transparent test surface. This measures
            // native geometry handling, not end-to-end mouse-to-display latency.
            RECT initial{}, moved{};
            VERIFY(GetWindowRect(hwnd,&initial));
            const UINT flags=SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER;
            QList<double> elapsed;
            for (int i=1;i<=120;++i) {
                const int x=initial.left+2*i, y=initial.top+i;
                hitTime.restart();
                VERIFY(SetWindowPos(hwnd,nullptr,x,y,0,0,flags));
                elapsed.append(hitTime.nsecsElapsed()/1e6);
                VERIFY(GetWindowRect(hwnd,&moved) && moved.left==x && moved.top==y);
                QTest::qWait(5);
            }
            VERIFY(SetWindowPos(hwnd,nullptr,initial.left,initial.top,0,0,flags));
            std::sort(elapsed.begin(),elapsed.end());
            qInfo()<<"Native geometry dispatch 120 moves (ms) median"<<elapsed.at(60)
                   <<"p95"<<elapsed.at(113)<<"max"<<elapsed.last();
        }
        SendMessageW(hwnd,WM_EXITSIZEMOVE,0,0);
        VERIFY(!window->property("systemMoving").toBool());
        {
            const auto point=center*window->devicePixelRatio();
            POINT pos{point.x(),point.y()};
            ClientToScreen(hwnd,&pos);
            VERIFY(hit(center)==HTCAPTION);
            SendMessageW(hwnd,WM_NCRBUTTONDOWN,HTCAPTION,MAKELPARAM(pos.x,pos.y));
            SendMessageW(hwnd,WM_NCRBUTTONUP,HTCAPTION,MAKELPARAM(pos.x,pos.y));
            QTest::qWait(120);
            VERIFY(locate("windowMenuMaximize") && hit(center)!=HTCAPTION);
            QTest::keyClick(window,Qt::Key_Escape);
            QTest::qWait(150);
            VERIFY(hit(center)==HTCAPTION);
        }
        FrameProbe probe(window->winId());
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,center);
        QTest::mouseMove(window,center+QPoint(4,0),25);
        QTest::mouseMove(window,center+QPoint(6,0),25);
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,center+QPoint(6,0));
        QTest::qWait(60);
        VERIFY(probe.moved);
        qInfo() << "Windows frame requests passed for movement and all eight resize directions";
    }
#endif
    QTest::mouseClick(window,Qt::RightButton,Qt::NoModifier,center);
    QTest::qWait(90);
    VERIFY(locate("windowMenuMaximize"));
    QTest::keyClick(window,Qt::Key_Escape);
    QTest::qWait(100);
    VERIFY(!findVisible(window->contentItem(),"windowMenuMaximize"));
    QTest::mouseDClick(window,Qt::LeftButton,Qt::NoModifier,center);
    QTest::qWait(170);
    VERIFY(window->visibility()==QWindow::Maximized);
    qInfo() << "Maximized geometry" << window->geometry() << "work area" << window->screen()->availableGeometry();
    VERIFY(!findVisible(window->contentItem(),"windowBorder") && !findVisible(window->contentItem(),"resize1"));
    VERIFY(click("windowMaximize") && window->visibility()==QWindow::Windowed);
    VERIFY(locate("windowBorder") && window->property("corner").toInt()==13);
    VERIFY(click("windowMinimize") && window->visibility()==QWindow::Minimized);
    window->showNormal();
    window->resize(1420,900);
    VERIFY(QTest::qWaitForWindowExposed(window,3000));
    QTest::qWait(350);
    VERIFY(click("quickTheme") && click("quick_sand"));
    VERIFY(db.themeName()=="sand" && shot("sand"));
    VERIFY(click("nav6"));
    QTest::qWait(220);
    VERIFY(click("theme_forest"));
    VERIFY(db.themeName()=="forest" && shot("appearance"));
    VERIFY(click("toggleMotion") && !db.motionEnabled() && db.backgroundMotionEnabled());
    VERIFY(click("toggleBackground") && !db.motionEnabled() && !db.backgroundMotionEnabled());
    VERIFY(click("nav0"));
    VERIFY(locate("homeLandscape") && !locate("homeLandscape")->property("animate").toBool());
    VERIFY(shot("forest"));
    VERIFY(click("newTask") && shot("editor-dark"));
    VERIFY(click("editDate") && shot("calendar-dark"));
    QTest::keyClick(window,Qt::Key_Escape);
    QTest::qWait(150);
    VERIFY(click("cancelEdit"));
    VERIFY(click("nav6") && click("toggleMotion") && click("toggleBackground"));
    VERIFY(db.motionEnabled() && db.backgroundMotionEnabled());
    VERIFY(click("theme_mist") && db.themeName()=="mist" && click("nav0"));
    VERIFY(locate("newTask")->property("tone").value<QColor>() == QColor(Qt::white));
    const int other = db.saveMember({{"name","旧成员"}});
    const int otherProject = db.saveProject({{"name","他人的私有项目"}});
    const int otherTask = db.saveTask({{"title","不可见任务"},{"projectId",otherProject},
                                      {"assigneeId",other},{"dueDate",day},
                                      {"progress",22},{"progressNote","他人的日志"}});
    const int unassigned = db.saveTask({{"title","未分配任务"},{"assigneeId",0},{"dueDate",day}});
    VERIFY(other && otherTask && unassigned);
    VERIFY(db.saveDraft("day/"+day+"/0","原文","工作区旧草稿"));
    window->resize(1420,900);
    VERIFY(shot("home"));
    VERIFY(!findVisible(window->contentItem(),"progress"+QString::number(otherProject)));
    VERIFY(!findVisible(window->contentItem(),"todayTask"+QString::number(otherTask)));
    const auto modelRows=[](QQuickItem *list) {
        const auto model=list->property("model");
        return model.canConvert<QJSValue>() ? model.value<QJSValue>().toVariant().toList() : model.toList();
    };
    const QStringList priorities={"high","medium","low"};
    for (bool todo : {false,true}) {
        auto list=locate(todo?"homeNotStarted":"homeOpenTasks");
        VERIFY(list);
        const auto rows=modelRows(list);
        VERIFY(rows.size()==(todo?5:10));
        int priorRank=-1;
        QString priorDue;
        for (const auto &item : rows) {
            const auto task=item.toMap();
            const auto status=task.value("status").toString();
            VERIFY(task.value("assigneeId")==1);
            VERIFY(todo ? status=="todo" : status=="doing" || status=="waiting");
            const int rank=priorities.indexOf(task.value("priority").toString());
            const auto due=task.value("dueDate").toString();
            VERIFY(rank>priorRank || (rank==priorRank && (due.isEmpty() || (!priorDue.isEmpty() && due>=priorDue))));
            priorRank=rank;
            priorDue=due;
        }
    }
    for (const auto &name: {"metric0","homeProgress7"}) {
        auto control=locate(name);
        VERIFY(control);
        const auto pos=control->mapToScene(control->boundingRect().center()).toPoint();
        QTest::mouseMove(window,pos);
        QTest::qWait(700);
        VERIFY(!hasVisibleToolTip(window->contentItem()));
    }
    VERIFY(locate("metric0")->property("metric")==5 && click("metric0"));
    VERIFY(locate("taskList") && locate("taskList")->property("count")==5);
    VERIFY(click("nav0") && click("allToday"));
    VERIFY(locate("taskList") && locate("taskList")->property("count")==10);
    VERIFY(click("nav0"));
    const auto plannedId=modelRows(locate("homeNotStarted")).first().toMap().value("id").toString();
    VERIFY(click("startTask"+plannedId));
    QTest::qWait(180);
    VERIFY(text("progressNumber")=="0" && click("saveEdit"));
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(type("progressNote","已开始，尚未完成首项") && click("saveEdit"));
    QTest::qWait(180);
    VERIFY(locate("homeNotStarted")->property("count")==4 && locate("homeOpenTasks")->property("count")==11);
    VERIFY(click("nav1"));
    QTest::qWait(190);
    auto chart=locate("ganttRows");
    VERIFY(chart && chart->property("count")==18);
    const auto started=db.progressHistory(plannedId.toInt(),1).first().toMap();
    VERIFY(started.value("status")=="doing" && started.value("progress")==0);
    VERIFY(db.deleteProgressLog(started));
    QTest::qWait(180);
    VERIFY(chart->property("count")==17);
    for (int i=0;i<5;++i) {
        VERIFY(locate("ganttPage")->setProperty("filter",i));
        QTest::qWait(70);
        const auto items=modelRows(chart);
        for (const auto &entry:items) VERIFY(entry.toMap().value("status")!="todo");
        if (i==1) VERIFY(items.size()==10);
    }
    VERIFY(click("nav0"));
    VERIFY(click("newTask"));
    VERIFY(shot("editor"));
    VERIFY(locate("newLogDate")->property("value")==day);
    VERIFY(click("editStartDate"));
    QTest::qWait(180);
    QTest::keyClick(window,Qt::Key_Up);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(150);
    VERIFY(locate("editStartDate")->property("value")==today.addDays(-7).toString(Qt::ISODate));
    VERIFY(!findVisible(window->contentItem(),"editOwner"));
    VERIFY(type("editName","核对交付清单"));
    VERIFY(click("editProgress",.64));
    const auto originalCount = db.tasks().size();
    VERIFY(type("progressNote","   \n "));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().size()==originalCount);
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(type("progressNote","核对完成第一版交付清单"));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("title") == "核对交付清单");
    VERIFY(db.tasks().last().toMap().value("progress").toInt() > 50);
    VERIFY(db.tasks().last().toMap().value("assigneeId")==1);
    const auto id = db.tasks().last().toMap().value("id").toString();
    const auto myHistory = [&]() { return db.progressHistory(id.toInt(),1); };
    VERIFY(myHistory().size()==1);
    VERIFY(click("nav1"));
    VERIFY(click("quickTheme") && click("quick_midnight"));
    QTest::qWait(2400); // Let the task-created notification clear before capturing the chart.
    VERIFY(shot("gantt"));
    VERIFY(locate("ganttRows") && locate("ganttRows")->property("count").toInt()==18);
    VERIFY(click("nextRange"));
    VERIFY(locate("ganttDate")->property("value")==today.addDays(14).toString(Qt::ISODate));
    VERIFY(click("backToday") && click("span28"));
    VERIFY(locate("ganttPage")->property("span")==28 && locate("ganttDate")->property("value")==day);
    window->resize(960,610);
    VERIFY(shot("gantt-compact"));
    window->resize(1420,900);
    VERIFY(click("span7") && click("span14"));
    VERIFY(click("progressTask"+id));
    QTest::qWait(190);
    VERIFY(text("progressNote").isEmpty());
    VERIFY(click("progressNumber"));
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_8);
    QTest::keyClick(window,Qt::Key_2);
    VERIFY(text("progressNumber")=="82");
    VERIFY(type("progressNote","完成接口验收，还需确认上线窗口。"));
    VERIFY(shot("progress"));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("progress")==82);
    VERIFY(myHistory().size()==2);
    VERIFY(click("taskRow"+id));
    VERIFY(locate("editStartDate")->property("value")==today.addDays(-7).toString(Qt::ISODate));
    QTest::qWait(160);
    VERIFY(click("editStatus"));
    QTest::keyClick(window,Qt::Key_End);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(120);
    VERIFY(text("progressNumber")=="100");
    VERIFY(click("saveEdit"));
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(click("cancelEdit"));
    VERIFY(db.tasks().last().toMap().value("progress")==82 && myHistory().size()==2);
    VERIFY(click("nav2"));
    VERIFY(shot("tasks"));
    VERIFY(locate("taskList")->property("count").toInt()==db.tasks().size()-2);
    VERIFY(click("showBoard"));
    VERIFY(shot("board"));
    VERIFY(locate("lane1"));
    VERIFY(click("advance4"));
    QTest::qWait(190);
    VERIFY(click("saveEdit"));
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(type("progressNote","开始评审交互并记录问题"));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().at(3).toMap().value("status")=="doing");
    VERIFY(db.tasks().at(3).toMap().value("progress")==0);
    VERIFY(click("nav3"));
    VERIFY(click("quickTheme") && click("quick_sand"));
    VERIFY(shot("projects"));
    VERIFY(click("newProject"));
    QTest::qWait(120);
    VERIFY(type("editName","应用集成验证"));
    VERIFY(click("saveEdit"));
    VERIFY(db.projects().size()==6);
    VERIFY(click("nav4"));
    VERIFY(click("quickTheme") && click("quick_mist"));
    VERIFY(shot("journal"));
    VERIFY(!findVisible(window->contentItem(),"newMember"));
    VERIFY(locate("progressTimeline")->property("count").toInt()==db.progressHistory(0,1).size());
    VERIFY(type("logSearch","他人的日志"));
    QTest::qWait(180);
    VERIFY(locate("progressTimeline")->property("count").toInt()==0);
    VERIFY(type("logSearch","交付清单"));
    QTest::qWait(180);
    VERIFY(locate("progressTimeline")->property("count").toInt()==2);
    const auto logId = myHistory().first().toMap().value("id").toString();
    const auto originalLog = myHistory().first().toMap();
    const auto beforeEdit = db.events().size();
    VERIFY(click("editLog"+logId));
    QTest::qWait(180);
    VERIFY(text("logEditText")==originalLog.value("progressNote").toString());
    VERIFY(type("logEditText","   \n") && click("saveLogEdit"));
    VERIFY(text("logEditWarning").contains("请填写"));
    VERIFY(click("resetLogEdit") && text("logEditText")==originalLog.value("progressNote").toString());
    VERIFY(type("logEditText","未保存的修改") && click("cancelLogEdit"));
    VERIFY(myHistory().first().toMap()==originalLog);
    VERIFY(click("deleteLog"+logId));
    QTest::qWait(190);
    VERIFY(click("cancelConfirmation") && myHistory().first().toMap()==originalLog);
    VERIFY(click("editLog"+logId));
    QTest::qWait(180);
    VERIFY(click("logEditDate"));
    QTest::qWait(170);
    QTest::keyClick(window,Qt::Key_Up);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(150);
    VERIFY(type("logEditNumber","100") && shot("change-log") && click("saveLogEdit"));
    VERIFY(myHistory().last().toMap().value("at").toString().left(10)==today.addDays(-7).toString(Qt::ISODate));
    VERIFY(myHistory().last().toMap().value("progress")==100);
    VERIFY(db.tasks().last().toMap().value("progress")==myHistory().first().toMap().value("progress"));
    VERIFY(click("editLog"+logId));
    QTest::qWait(180);
    VERIFY(click("logEditDate"));
    QTest::qWait(170);
    QTest::keyClick(window,Qt::Key_Home);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(150);
    VERIFY(type("logEditNumber","82"));
    const QString revised = "完成接口验收，已确认周五上线。";
    VERIFY(type("logEditText",revised) && shot("edit-log") && click("saveLogEdit"));
    VERIFY(db.events().size()==beforeEdit && myHistory().size()==2);
    VERIFY(myHistory().first().toMap().value("progressNote")==revised);
    VERIFY(db.tasks().last().toMap().value("latestProgressNote")==revised);
    VERIFY(type("logSearch","周五上线"));
    QTest::qWait(180);
    VERIFY(locate("progressTimeline")->property("count").toInt()==1);
    VERIFY(click("newLog"));
    QTest::qWait(170);
    VERIFY(click("logTaskPicker"));
    QTest::keyClick(window,Qt::Key_Down);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(150);
    VERIFY(type("progressNote","等待反馈，进度保持不变"));
    VERIFY(click("saveEdit"));
    VERIFY(db.events().last().toMap().value("progressNote")=="等待反馈，进度保持不变");
    VERIFY(click("nav5"));
    VERIFY(click("quickTheme") && click("quick_forest"));
    auto notesOnly=[&]() {
        for (const auto &name : {"OnlyCompleted","ShowSummary","ShowProgress","ShowDates",
                                 "ShowNotes","ShowProject","ShowPlan","ShowOverdue"}) {
            const auto item=locate(QStringLiteral("report")+name);
            if (!item || item->property("value").toBool()!=(QString(name)=="ShowNotes")) return false;
        }
        return !locate("reportReset")->isEnabled();
    };
    VERIFY(shot("daily-report") && notesOnly());
    VERIFY(!findVisible(window->contentItem(),"reportMember"));
    VERIFY(click("toggleEditing"));
    VERIFY(text("reportEditor").contains("核对交付清单"));
    VERIFY(text("reportEditor").contains(revised) && !text("reportEditor").contains("还需确认上线窗口"));
    VERIFY(!text("reportEditor").contains("他人的日志"));
    VERIFY(!text("reportEditor").contains("未分配任务"));
    VERIFY(!text("reportEditor").contains("工作区旧草稿"));
    VERIFY(db.saveDraft("week/"+monday+"/1","旧稿","旧版完整周报"));
    VERIFY(click("reportWeekly"));
    VERIFY(shot("weekly-report") && notesOnly());
    VERIFY(!text("reportEditor").contains("%") && !text("reportEditor").contains(monday));
    VERIFY(text("reportEditor").contains("工作周报"));
    VERIFY(text("reportEditor").contains("核对完成第一版交付清单"));
    VERIFY(text("reportEditor").contains(revised));
    VERIFY(type("reportEditor","保留手动编辑"));
    QTest::qWait(500);
    VERIFY(db.reportDraft("week/"+monday+"/1/classic/8").value("text").toString()=="保留手动编辑");
    VERIFY(click("reportDaily"));
    VERIFY(click("reportWeekly"));
    VERIFY(text("reportEditor")=="保留手动编辑");
    VERIFY(click("reportProgress") && click("reportShowProgress"));
    VERIFY(text("reportEditor").contains("## 进行中") && text("reportEditor").contains("82%"));
    VERIFY(!text("reportEditor").contains("他人的日志"));
    VERIFY(click("reportShowProgress") && !text("reportEditor").contains("%"));
    VERIFY(click("reportShowNotes") && !text("reportEditor").contains("完成接口验收"));
    VERIFY(click("reportShowProgress") && click("reportShowNotes"));
    VERIFY(type("reportEditor","按进度的手写草稿"));
    VERIFY(click("reportProject"));
    VERIFY(text("reportEditor").contains("## 项目 · ") && text("reportEditor").contains("核对交付清单"));
    VERIFY(!locate("reportShowProject")->isEnabled());
    VERIFY(click("toggleEditing") && shot("templates") && click("toggleEditing"));
    VERIFY(click("reportDateStyle") && click("reportShowDates") && text("reportEditor").contains("## "+day+" 周"));
    VERIFY(click("reportShowDates") && !text("reportEditor").contains(day) && text("reportEditor").contains("## 周"));
    VERIFY(click("reportOnlyCompleted") && !text("reportEditor").contains("核对交付清单"));
    VERIFY(!locate("reportShowPlan")->isEnabled() && !locate("reportShowOverdue")->isEnabled());
    VERIFY(click("reportOnlyCompleted") && click("reportShowDates"));
    VERIFY(db.reportOptions(true).value("style")=="date");
    const auto dateText = text("reportEditor");
    QFile exported(output+"/weekly-date.md");
    VERIFY(Reports().save(QUrl::fromLocalFile(QFileInfo(exported).absoluteFilePath()),dateText));
    VERIFY(exported.open(QIODevice::ReadOnly) && QString::fromUtf8(exported.readAll())==dateText);
    exported.close();
    VERIFY(click("toggleEditing") && shot("date-report"));
    window->resize(960,610);
    QTest::qWait(160);
    VERIFY(click("collapse"));
    QTest::qWait(140);
    VERIFY(click("reportSettings") && shot("compact-report"));
    VERIFY(locate("reportReset")->mapToScene({0,0}).y()>locate("titleBar")->height());
    VERIFY(click("reportShowSummary") && db.reportOptions(true).value("showSummary").toBool());
    QTest::keyClick(window,Qt::Key_Escape);
    QTest::qWait(100);
    VERIFY(click("collapse"));
    window->resize(1420,900);
    QTest::qWait(180);
    VERIFY(click("reportDaily") && locate("reportClassic")->property("value").toBool());
    VERIFY(click("reportWeekly") && locate("reportDateStyle")->property("value").toBool());
    VERIFY(click("reportShowSummary") && click("reportShowDates") && click("reportProgress") && click("toggleEditing"));
    VERIFY(text("reportEditor")=="按进度的手写草稿");
    VERIFY(click("reportReset") && notesOnly() && text("reportEditor")=="保留手动编辑");
    for (const auto &flag : {"ShowProgress","ShowDates","ShowProject","ShowSummary","ShowPlan","ShowOverdue"})
        VERIFY(click(QStringLiteral("report")+flag));
    VERIFY(text("reportEditor")=="旧版完整周报");
    VERIFY(click("reportReset") && notesOnly() && text("reportEditor")=="保留手动编辑");
    VERIFY(click("reportRegenerate"));
    QTest::qWait(160);
    VERIFY(click("confirmAction"));
    VERIFY(text("reportEditor").contains("工作周报"));
    VERIFY(click("search"));
    QTest::qWait(140);
    VERIFY(type("findInput","核对交付清单"));
    VERIFY(shot("search"));
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(240);
    VERIFY(text("editName")=="核对交付清单");
    VERIFY(click("editProject"));
    QTest::keyClick(window,Qt::Key_End);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(120);
    const auto selectedProject = locate("editProject")->property("currentIndex").toInt();
    VERIFY(selectedProject>0);
    VERIFY(click("viewHistory"));
    VERIFY(locate("taskHistory")->property("count").toInt()==2);
    VERIFY(click("editHistoryLog"+logId));
    QTest::qWait(190);
    VERIFY(text("logEditText")==revised);
    VERIFY(type("logEditText","完成接口验收，已排期。") && click("saveLogEdit"));
    VERIFY(locate("taskHistory")->property("count").toInt()==2);
    VERIFY(click("editHistoryLog"+logId));
    QTest::qWait(190);
    VERIFY(text("logEditText")=="完成接口验收，已排期。" && click("cancelLogEdit"));
    VERIFY(click("viewHistory"));
    VERIFY(locate("editProject")->property("currentIndex").toInt()==selectedProject);
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("projectId")==db.projects().last().toMap().value("id"));
    VERIFY(db.tasks().last().toMap().value("assigneeId")==1);
    VERIFY(myHistory().size()==2);
    VERIFY(click("nav0"));
    window->resize(1000,640);
    VERIFY(shot("compact"));
    VERIFY(click("nav6"));
    VERIFY(shot("settings"));
    auto settings = locate("settingsPage");
    auto httpToggle = locate("toggleHttp");
    VERIFY(settings && httpToggle && !httpToggle->property("value").toBool());
    VERIFY(settings->setProperty("contentY",httpToggle->mapToItem(settings,QPointF()).y()-50));
    QTest::qWait(100);
    QTcpServer freePort;
    VERIFY(freePort.listen(QHostAddress::LocalHost));
    VERIFY(type("apiPort",QString::number(freePort.serverPort())));
    freePort.close();
    VERIFY(click("toggleHttp") && httpToggle->property("value").toBool());
    auto lanToggle = locate("toggleLan");
    VERIFY(lanToggle && !lanToggle->property("value").toBool());
    VERIFY(click("toggleLan"));
    QTest::qWait(180);
    VERIFY(click("cancelLan") && !lanToggle->property("value").toBool());
    QTest::qWait(180);
    VERIFY(click("toggleHttpWrite"));
    QTest::qWait(180);
    VERIFY(click("confirmAction"));
    QTest::qWait(180);
    VERIFY(shot("http"));
    VERIFY(click("apiHelp"));
    QTest::qWait(180);
    VERIFY(text("apiReference").contains("progressNote"));
    VERIFY(shot("http-reference"));
    VERIFY(click("closeApiHelp"));
    QTest::qWait(150);
    if (qEnvironmentVariableIsSet("DAYMARK_TEST_LAN")) {
        VERIFY(click("toggleLan"));
        QTest::qWait(180);
        auto openLan = locate("confirmLan");
        VERIFY(openLan);
        if (openLan->isEnabled()) {
            VERIFY(click("confirmLan") && lanToggle->property("value").toBool());
            QTest::qWait(180);
            VERIFY(click("toggleLan") && !lanToggle->property("value").toBool());
        } else VERIFY(click("cancelLan"));
        QTest::qWait(180);
    }
    VERIFY(click("toggleHttp") && !httpToggle->property("value").toBool());
    VERIFY(settings->setProperty("contentY",0));
    QTest::qWait(100);
    auto mcpToggle = locate("toggleMcp");
    VERIFY(settings && mcpToggle && !mcpToggle->property("value").toBool());
    const auto mcpTop = mcpToggle->mapToItem(settings,QPointF()).y();
    VERIFY(settings->setProperty("contentY",mcpTop-50));
    QTest::qWait(100);
    VERIFY(click("toggleMcp") && mcpToggle->property("value").toBool());
    auto writeToggle = locate("toggleMcpWrite");
    VERIFY(locate("copyMcp") && writeToggle && !writeToggle->property("value").toBool());
    VERIFY(shot("mcp"));
    VERIFY(click("toggleMcpWrite"));
    QTest::qWait(180);
    VERIFY(click("confirmAction"));
    QTest::qWait(180);
    VERIFY(writeToggle->property("value").toBool());
    VERIFY(click("toggleMcp") && !mcpToggle->property("value").toBool());
    VERIFY(settings->setProperty("contentY",0));
    QTest::qWait(100);
    auto startup = locate("startupTray");
    VERIFY(startup && settings->setProperty("contentY",startup->mapToItem(settings,QPointF()).y()-55));
    QTest::qWait(100);
    auto *login = QQmlEngine::contextForObject(window)->contextProperty("startupService").value<QObject *>();
    VERIFY(login && login->property("mode").toInt()==0);
    VERIFY(click("startupWindow") && login->property("mode").toInt()==1);
    VERIFY(click("startupTray") && login->property("mode").toInt()==2);
    VERIFY(shot("startup"));
    VERIFY(click("startupOff") && login->property("mode").toInt()==0);
    VERIFY(settings && settings->setProperty("contentY",settings->property("contentHeight").toReal()-settings->height()));
    QTest::qWait(100);
    VERIFY(click("demoAction"));
    QTest::qWait(170);
    VERIFY(click("confirmAction"));
    VERIFY(!db.hasDemo() && db.members().size()==2 && db.projects().size()==2 && db.tasks().size()==3);
    VERIFY(click("nav0"));
    VERIFY(click("homeProgress"+id));
    QTest::qWait(180);
    VERIFY(text("progressNumber")=="82");
    VERIFY(text("progressNote").isEmpty());
    VERIFY(type("progressNote","尚未提交的新说明"));
    VERIFY(click("editHistoryLog"+logId));
    QTest::qWait(180);
    VERIFY(type("logEditText","完成接口验收，待发布。") && click("saveLogEdit"));
    VERIFY(text("progressNote")=="尚未提交的新说明" && text("progressNumber")=="82");
    VERIFY(click("cancelEdit"));
    VERIFY(click("check"+id));
    QTest::qWait(180);
    VERIFY(text("progressNumber")=="100");
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("status")=="doing");
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(shot("required"));
    VERIFY(click("cancelEdit"));
    VERIFY(myHistory().size()==2);
    VERIFY(click("check"+id));
    QTest::qWait(180);
    VERIFY(type("progressNote","已完成交付验收"));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("status")=="done");
    VERIFY(locate("homeOpenTasks")->property("count").toInt()==0);
    VERIFY(click("nav2") && click("showList"));
    VERIFY(click("check"+id));
    QTest::qWait(180);
    VERIFY(text("progressNote").isEmpty());
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("status")=="done");
    VERIFY(type("progressNote","发现遗漏，补充最后一项"));
    VERIFY(click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("status")=="todo");
    VERIFY(myHistory().size()==4 && click("nav0"));
    QTest::qWait(180);
    VERIFY(locate("homeOpenTasks")->property("count")==0 && locate("homeNotStarted")->property("count")==1);
    VERIFY(click("notStartedTask"+id));
    QTest::qWait(180);
    VERIFY(click("viewHistory"));
    QTest::qWait(140);
    const auto reopened = myHistory().first().toMap().value("id").toString();
    VERIFY(click("deleteHistoryLog"+reopened) && shot("delete-log"));
    VERIFY(myHistory().size()==4 && click("confirmAction"));
    VERIFY(myHistory().size()==3 && db.tasks().last().toMap().value("progress")==100);
    VERIFY(click("viewHistory") && text("progressNumber")=="100");
    VERIFY(click("cancelEdit"));
    VERIFY(click("nav4"));
    VERIFY(type("logSearch","已完成交付验收"));
    QTest::qWait(220);
    VERIFY(click("editLog"+myHistory().first().toMap().value("id").toString()));
    QTest::qWait(180);
    VERIFY(click("removeLogEdit"));
    QTest::qWait(180);
    VERIFY(click("confirmAction"));
    VERIFY(myHistory().size()==2 && db.tasks().last().toMap().value("progress")==82);
    VERIFY(click("nav0"));
    QTest::qWait(200);
    VERIFY(click("homeProgress"+id));
    QTest::qWait(180);
    VERIFY(locate("newLogDate")->property("value")==day && click("newLogDate"));
    QTest::qWait(180);
    QTest::keyClick(window,Qt::Key_Up);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(150);
    VERIFY(text("progressNumber")=="0");
    VERIFY(click("progressNumber"));
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_3);
    QTest::keyClick(window,Qt::Key_0);
    VERIFY(type("progressNote","补录上周的准备工作") && shot("backfill") && click("saveEdit"));
    VERIFY(myHistory().size()==3 && myHistory().last().toMap().value("progress")==30);
    VERIFY(myHistory().last().toMap().value("at").toString().left(10)==today.addDays(-7).toString(Qt::ISODate));
    VERIFY(db.tasks().last().toMap().value("progress")==82);
    VERIFY(click("todayTask"+id) && shot("editor-compact"));
    VERIFY(locate("newLogDate")->property("value")==day);
    QTest::qWait(170);
    VERIFY(click("removeRecord"));
    QTest::qWait(180);
    VERIFY(click("confirmAction"));
    VERIFY(db.tasks().size()==2 && myHistory().size()==3);
    VERIFY(db.progressHistory(otherTask,other).size()==1);
    VERIFY(shot("empty"));
    const int source=db.saveTask({{"title","校对上线清单"},{"priority","high"},{"progress",100},
        {"description","逐项验证交付物"},{"progressNote","首轮验收通过"}});
    VERIFY(source && click("newTask"));
    QTest::qWait(180);
    VERIFY(click("predecessorChoice"));
    QTest::keyClick(window,Qt::Key_End);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(140);
    VERIFY(text("editName").contains("校对上线清单") && text("taskDescription")=="逐项验证交付物");
    VERIFY(text("progressNumber")=="0" && locate("editPriority")->property("currentIndex")==0);
    VERIFY(click("cancelEdit") && click("nav2"));
    QTest::qWait(220);
    VERIFY(click("taskRow"+QString::number(source)));
    QTest::qWait(170);
    VERIFY(click("followUp") && shot("follow-up"));
    VERIFY(type("editName","确认验收反馈") && click("editStatus"));
    QTest::keyClick(window,Qt::Key_Home);
    QTest::keyClick(window,Qt::Key_Down);
    QTest::keyClick(window,Qt::Key_Down);
    QTest::keyClick(window,Qt::Key_Return);
    QTest::qWait(140);
    VERIFY(click("editProgress",.65) && click("saveEdit"));
    VERIFY(text("editWarning").contains("进度说明"));
    VERIFY(type("progressNote","已送审，等待反馈") && shot("waiting") && click("saveEdit"));
    const auto child=db.tasks().last().toMap();
    VERIFY(child.value("predecessorId")==source && child.value("status")=="waiting");
    VERIFY(child.value("progress").toInt()>0 && child.value("progress").toInt()<100);
    VERIFY(db.tasks().at(db.tasks().size()-2).toMap().value("status")=="done");
    VERIFY(click("nav0"));
    QTest::qWait(240);
    VERIFY(locate("metric2")->property("metric")==1 && click("metric2"));
    QTest::qWait(210);
    VERIFY(locate("taskList")->property("count")==1 && click("showBoard"));
    QTest::qWait(180);
    VERIFY(locate("lane2")->property("count")==1 && locate("lane3")->property("count")==1);
    VERIFY(shot("waiting-board"));
    VERIFY(click("advance"+child.value("id").toString()));
    QTest::qWait(180);
    VERIFY(type("progressNote","已收到回复") && click("saveEdit"));
    VERIFY(db.tasks().last().toMap().value("status")=="doing");
    VERIFY(db.tasks().last().toMap().value("progress")==child.value("progress"));
    // Closing to the background must keep the live workspace and HTTP service.
    auto *context = QQmlEngine::contextForObject(window);
    VERIFY(context);
    auto *desktop = context->contextProperty("desktopService").value<QObject *>();
    auto *api = context->contextProperty("externalApi").value<QObject *>();
    VERIFY(desktop && api);
    bool configured = false;
    VERIFY(QMetaObject::invokeMethod(api,"configure",Q_RETURN_ARG(bool,configured),Q_ARG(int,2),
                                     Q_ARG(int,api->property("port").toInt())) && configured);
    VERIFY(click("windowClose") && window->isVisible());
    VERIFY(shot("close-window") && click("cancelClose"));
    QTest::qWait(180);
    VERIFY(click("windowClose"));
    QTest::qWait(180);
    VERIFY(click("rememberClose") && click("runInBackground"));
    QTest::qWait(160);
    const bool tray = desktop->property("hasTray").toBool();
    qInfo() << "Background mode, tray available" << tray;
    VERIFY(tray ? !window->isVisible() : window->windowState()==Qt::WindowMinimized);
    VERIFY(desktop->property("closeAction").toInt()==1);
    QString key;
    VERIFY(QMetaObject::invokeMethod(api,"token",Q_RETURN_ARG(QString,key)));
    QTcpSocket background;
    const int port = api->property("port").toInt();
    background.connectToHost(QHostAddress::LocalHost,port);
    VERIFY(background.waitForConnected(1500));
    const auto note = QJsonDocument(QJsonObject{{"progress",87},{"progressNote","后台同步验收"}}).toJson();
    const auto request = "POST /api/v1/tasks/" + child.value("id").toString().toLatin1()
        + "/progress HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(port)
        + "\r\nAuthorization: Bearer " + key.toLatin1() + "\r\nContent-Type: application/json\r\nContent-Length: "
        + QByteArray::number(note.size()) + "\r\n\r\n" + note;
    background.write(request);
    VERIFY(QTest::qWaitFor([&]{ return background.canReadLine(); },3000));
    VERIFY(background.readLine().startsWith("HTTP/1.1 200 "));
    VERIFY(db.tasks().last().toMap().value("progress").toInt()==87);
    // Simulate a second launch on this isolated workspace via local IPC.
    const auto folder = QFileInfo(context->contextProperty("databasePath").toString()).absolutePath();
    QLocalSocket activation;
    activation.connectToServer("daymark-show-" + QCryptographicHash::hash(folder.toUtf8(),
        QCryptographicHash::Sha256).toHex().left(32));
    VERIFY(activation.waitForConnected(1500));
    QTest::qWait(300);
    VERIFY(window->isVisible() && window->windowState()!=Qt::WindowMinimized);
    VERIFY(click("windowClose"));
    QTest::qWait(180);
    VERIFY(tray ? !window->isVisible() : window->windowState()==Qt::WindowMinimized);
    VERIFY(QMetaObject::invokeMethod(desktop,"restore"));
    VERIFY(QMetaObject::invokeMethod(desktop,"setCloseAction",Q_ARG(int,0)));
    QTest::qWait(250);
    VERIFY(click("windowClose"));
    QTest::qWait(180);
    VERIFY(click("exitApp") && !window->isVisible());
    qInfo() << "Desktop workflow passed";
    return 0;
}
