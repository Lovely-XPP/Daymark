#include "language.h"
#include "desktop.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QLocalSocket>
#include <QSettings>
#include <QTimer>

namespace {
QString activationName(const QString &directory)
{
    const auto path = QDir(directory).absolutePath().toUtf8();
    return "daymark-show-" + QCryptographicHash::hash(path,QCryptographicHash::Sha256).toHex().left(32);
}
}

Desktop::Desktop(const QString &directory, bool enableTray)
{
    // At login the desktop shell may start after us. A visible tray icon
    // registers automatically once the system tray becomes available.
    if (enableTray) {
        m_open = m_menu.addAction(QString{},this,&Desktop::restore);
        m_background = m_menu.addAction(QString{},this,&Desktop::backgroundRequested);
        m_menu.addSeparator();
        m_exit = m_menu.addAction(QString{},this,&Desktop::exitRequested);
        m_tray.setIcon(QApplication::windowIcon());
        translateMenu();
        m_tray.setContextMenu(&m_menu);
        connect(&m_tray,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
                restore();
        });
        m_tray.show();
        if (!hasTray()) {
            auto *waiting = new QTimer(this);
            connect(waiting,&QTimer::timeout,this,[this,waiting] {
                if (hasTray()) {
                    waiting->stop();
                    emit trayChanged();
                }
            });
            waiting->start(5000);
        }
    }
    // Independent of MCP. The application lock is held before creating this
    // endpoint, and the only action an incoming connection can perform is show.
    m_activation.setSocketOptions(QLocalServer::UserAccessOption);
    const auto name = activationName(directory);
#ifdef Q_OS_UNIX
    QLocalServer::removeServer(name);
#endif
    connect(&m_activation,&QLocalServer::newConnection,this,[this] {
        while (auto *socket = m_activation.nextPendingConnection()) {
            socket->disconnectFromServer();
            socket->deleteLater();
            restore();
        }
    });
    m_activation.listen(name);
}

void Desktop::loadPreferences(const QString &directory)
{
    m_settingsFile = QDir(directory).filePath("desktop.ini");
    const int saved = QSettings(m_settingsFile,QSettings::IniFormat).value("closeAction",0).toInt();
    m_closeAction = saved == 1 || saved == 2 ? saved : 0;
    emit closeActionChanged();
}

void Desktop::attach(QWindow *window)
{
    m_window = window;
    connect(window,&QWindow::windowStateChanged,this,[this](Qt::WindowState state) {
        if (state == Qt::WindowMaximized) m_maximized = true;
        if (state == Qt::WindowNoState && m_window->isVisible()) m_maximized = false;
    });
}

void Desktop::translateMenu()
{
    if (!m_open) return;
    m_open->setText(Language::tr("打开日序"));
    m_background->setText(Language::tr("后台运行"));
    m_exit->setText(Language::tr("退出日序"));
}

void Desktop::setApiStatus(const QString &status)
{
    m_tray.setToolTip(status.isEmpty() ? Language::tr("日序 · 个人工作台")
                                      : Language::tr("日序 · ") + status);
}

bool Desktop::activateExisting(const QString &directory)
{
    QLocalSocket socket;
    socket.connectToServer(activationName(directory));
    if (!socket.waitForConnected(600)) return false;
    if (socket.state() == QLocalSocket::ConnectedState) socket.waitForDisconnected(600);
    return true;
}

bool Desktop::setCloseAction(int value)
{
    if (value < 0 || value > 2) return false;
    QSettings settings(m_settingsFile,QSettings::IniFormat);
    settings.setValue("closeAction",value);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    m_closeAction = value;
    emit closeActionChanged();
    return true;
}

void Desktop::background()
{
    if (!m_window) return;
    if (m_window->windowState() != Qt::WindowMinimized)
        m_maximized = m_window->windowState() == Qt::WindowMaximized;
    if (hasTray()) m_window->hide();
    else m_window->showMinimized();
}

void Desktop::restore()
{
    if (!m_window) emit showRequested();
    if (!m_window) return;
    if (!m_window->isVisible() || m_window->windowState() == Qt::WindowMinimized) {
        if (m_maximized) m_window->showMaximized();
        else m_window->showNormal();
    }
    if (QApplication::platformName() != "offscreen") {
        m_window->raise();
        m_window->requestActivate();
    }
}

void Desktop::exitApplication()
{
    m_tray.hide();
    if (m_window) m_window->hide();
    QCoreApplication::exit(0);
}
