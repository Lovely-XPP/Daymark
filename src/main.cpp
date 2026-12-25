#include "language.h"
#include "profiles.h"
#include "mcp_bridge.h"
#include "external_api.h"
#include "desktop.h"
#include "startup.h"
#include "icons.h"
#include "scenery.h"
#include "reports.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QFileInfo>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <optional>

#include "window_caption.h"

#ifdef DAYMARK_UI_TESTS
int runSmokeTest(QQuickWindow *&, Store &, const QString &);
#endif

struct UserSession {
    explicit UserSession(Profiles &profiles)
        : bridge(profiles.store(), profiles.directory()), api(profiles.store(), profiles.directory()) {}
    McpBridge bridge;
    ExternalApi api;
    QQmlApplicationEngine engine;
};

int main(int argc, char *argv[])
{
    QElapsedTimer launch;
    launch.start();
    QQuickWindow::setDefaultAlphaBuffer(true);
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    app.setApplicationName("Daymark");
    app.setOrganizationName("Daymark");
    const auto args = app.arguments();
    // IFW runs these before removing the binaries. Never open a workspace
    // or remove the registration of a different copy of Daymark.
    if (args.contains("--ifw-installed")) return 0;
    if (args.contains("--ifw-uninstall")) {
        if (qEnvironmentVariable("DAYMARK_IFW_UPGRADE") == "1") return 0;
        Startup registration;
        if (registration.mode() != Startup::Disabled && !registration.setMode(Startup::Disabled))
            qWarning() << registration.error();
        return 0;
    }
    app.setWindowIcon(QIcon(":/assets/mark.svg"));
    app.setApplicationVersion(DAYMARK_VERSION);
    QQuickStyle::setStyle("Basic");
    QFont font = app.font();
    font.setFamilies({"Microsoft YaHei UI", "PingFang SC", "Noto Sans CJK SC", "WenQuanYi Micro Hei", font.family()});
    font.setPixelSize(14);
    app.setFont(font);

    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const bool check = app.arguments().contains("--check-install");
    const bool login = args.contains("--autostart");
    const bool hidden = !check && args.contains("--background");
    bool isolated = check;
    bool loginProbe = false;
#ifdef DAYMARK_UI_TESTS
    const int test = app.arguments().indexOf("--smoke-test");
    isolated |= test > 0;
    if (!isolated && qEnvironmentVariableIsSet("DAYMARK_TEST_LOGIN_DIR")) {
        const auto testDir = qEnvironmentVariable("DAYMARK_TEST_LOGIN_DIR");
        if (!QFileInfo(testDir).isDir() || !QFileInfo(testDir).fileName().startsWith("daymark-boot-"))
            return 2;
        directory = testDir;
        isolated = loginProbe = true;
    }
#endif
    std::optional<QTemporaryDir> sandbox;
    if (isolated && !loginProbe) {
        sandbox.emplace();
        if (!sandbox->isValid()) return 2;
        directory = sandbox->path();
    }
    Language language(directory);
    const auto updateName = [&] { app.setApplicationDisplayName(Language::tr("日序 · 个人工作台")); };
    updateName();
    QObject::connect(&language, &Language::changed, &app, updateName);
    const auto fail = [isolated,hidden](const QString &reason) {
        qCritical() << reason;
        if (isolated || hidden) return 2;
        QMessageBox::critical(nullptr, Language::tr("日序"), reason);
        return 1;
    };
    if (directory.isEmpty() || !QDir().mkpath(directory))
        return fail(Language::tr("无法创建工作台数据目录。\n") + directory);
    // Manual launch always activates this desktop, even across workspace changes.
    QLockFile lock(QDir(directory).filePath("daymark.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(login || hidden ? 3500 : 1000)) {
        if (login || hidden) return lock.error() == QLockFile::LockFailedError ? 0 : 2;
        if ((!isolated || loginProbe) && Desktop::activateExisting(directory)) return 0;
        return fail(Language::tr("无法锁定本地数据。请检查日序是否已在运行，或目录是否可写。\n") + directory);
    }

    Profiles profiles(directory);
    const auto error = profiles.openLast(login || hidden ? 3500 : 1000);
    if (!error.isEmpty()) return fail(error);
    Reports reports;
    Desktop desktop(directory,!isolated || (!check && qEnvironmentVariableIsSet("DAYMARK_TEST_TRAY")));
    Startup startup(isolated ? directory : QString{});
    QObject::connect(&language, &Language::changed, &desktop, &Desktop::translateMenu);
    const auto availableFonts = QFontDatabase::families();
    for (const auto &family : font.families()) {
        if (availableFonts.contains(family)) { font.setFamily(family); break; }
    }
    bool qmlWarnings = false;
    std::unique_ptr<UserSession> session;
    const auto startSession = [&] {
        const auto path = profiles.directory();
        language.loadPreferences(path);
        desktop.loadPreferences(path);
        session = std::make_unique<UserSession>(profiles);
        auto &api = session->api;
        const auto updateStatus = [&] {
            desktop.setApiStatus(api.pending() ? Language::tr("HTTP 正在重试")
                : !api.error().isEmpty() ? Language::tr("请检查 HTTP 设置")
                : !api.lanUrl().isEmpty() ? Language::tr("HTTP 本机和局域网已启动")
                : api.access() ? Language::tr("本机 HTTP 已启动") : QString{});
        };
        QObject::connect(&api,&ExternalApi::changed,&desktop,updateStatus);
        QObject::connect(&language, &Language::changed, &api, &ExternalApi::changed);
        updateStatus();

        auto &engine = session->engine;
        if (isolated) {
            QObject::connect(&engine, &QQmlEngine::warnings, &engine, [&qmlWarnings] { qmlWarnings = true; });
            engine.setInitialProperties({{"x", -12000}, {"y", -12000}});
        }
        QObject::connect(&language, &Language::changed, &engine, &QQmlEngine::retranslate);
        engine.addImageProvider("glyph", new Icons);
        engine.addImageProvider("scenery", new Scenery);
        auto *context = engine.rootContext();
        context->setContextProperty("uiFamily", font.family());
        context->setContextProperty("englishFamily", availableFonts.contains("Segoe UI")
            ? QStringLiteral("Segoe UI") : QFontDatabase::systemFont(QFontDatabase::GeneralFont).family());
        context->setContextProperty("languageService", &language);
        context->setContextProperty("profileService", &profiles);
        context->setContextProperty("profileId", profiles.id());
        context->setContextProperty("workspaceStore", &profiles.store());
        context->setContextProperty("mcpBridge", &session->bridge);
        context->setContextProperty("externalApi", &api);
        context->setContextProperty("desktopService", &desktop);
        context->setContextProperty("startupService", &startup);
        context->setContextProperty("reportService", &reports);
        context->setContextProperty("databasePath", QDir::toNativeSeparators(QDir(path).filePath("workspace.sqlite")));
    };
    startSession();
    // Do not construct a native main window during a tray-only login.
    // HTTP, MCP and activation are already ready before the UI is requested.
    QQuickWindow *window = nullptr;
    const auto loadWindow = [&] {
        if (window) return;
        auto &engine = session->engine;
        engine.loadFromModule("Daymark", "Main");
        if (engine.rootObjects().isEmpty()) return;
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (!window) return;
        desktop.attach(window);
#ifdef Q_OS_WIN
        new WindowCaption(window);
#endif
    };
    QObject::connect(&desktop,&Desktop::showRequested,&app,[&] {
        loadWindow();
        if (!window) app.exit(fail(Language::tr("无法加载工作台界面，请检查 Qt 运行库。")));
    });
    QObject::connect(&desktop,&Desktop::exitRequested,&app,[&] {
        if (!window) desktop.exitApplication();
    });
    // Tear down the old engine (including Desk, pending timers and all editors)
    // and network endpoints before releasing its database or binding the next port.
    QObject::connect(&profiles, &Profiles::switchReady, &app, [&] {
        const QRect geometry = window->geometry();
        const bool maximized = window->windowState() == Qt::WindowMaximized;
        window = nullptr;
        session.reset();
        profiles.finishSwitch();
        startSession();
        QVariantMap props{{"x",geometry.x()}, {"y",geometry.y()}};
        if (!maximized) {
            props.insert("width",geometry.width());
            props.insert("height",geometry.height());
        }
        session->engine.setInitialProperties(props);
        loadWindow();
        if (!window) app.exit(fail(Language::tr("无法加载工作台界面，请检查 Qt 运行库。")));
        else if (maximized) window->showMaximized();
    }, Qt::QueuedConnection);
    if (!hidden) {
        loadWindow();
        if (!window) return fail(Language::tr("无法加载工作台界面，请检查 Qt 运行库。"));
    }
    if (check) {
        QTimer::singleShot(0, &app, [&] {
            auto &store = profiles.store();
            const bool initial = store.needsSetup() && !window->grabWindow().isNull();
            const bool prepared = initial && store.finishSetup("安装自检", "", "#D6EAE7", "mist", true);
            const QImage frame = window->grabWindow();
            const bool valid = prepared && !qmlWarnings && !frame.isNull() && !store.needsSetup()
                               && store.hasDemo() && !store.tasks().isEmpty();
            qInfo() << "Installation check" << (valid ? "passed" : "failed")
                    << frame.size() << launch.elapsed() << "ms";
            app.exit(valid ? 0 : 2);
        });
    }
#ifdef DAYMARK_UI_TESTS
    if (loginProbe) {
        QTimer::singleShot(0,&app,[&] {
            if (window || !session->engine.rootObjects().isEmpty()) app.exit(3);
            else qInfo() << "LOGIN_READY" << desktop.hasTray();
        });
        QObject::connect(&desktop,&Desktop::showRequested,&app,[&] {
            QTimer::singleShot(200,&app,[&] {
                app.exit(window && window->isVisible() && !qmlWarnings ? 0 : 4);
            });
        });
        QTimer::singleShot(30000,&app,[&]{ app.exit(5); });
    }
    if (test > 0 && !check) {
        QTimer::singleShot(100, &app, [&] {
            const int code = runSmokeTest(window, profiles.store(), app.arguments().value(test + 1));
            app.exit(qmlWarnings ? 2 : code);
        });
    }
#endif
    return app.exec();
}
