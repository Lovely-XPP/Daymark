#pragma once

#include <QLocalServer>
#include <QMenu>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QWindow>

class Desktop : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasTray READ hasTray NOTIFY trayChanged)
    Q_PROPERTY(int closeAction READ closeAction NOTIFY closeActionChanged)
public:
    explicit Desktop(const QString &directory, bool enableTray);
    void loadPreferences(const QString &directory);
    void attach(QWindow *window);
    static bool activateExisting(const QString &directory);
    void translateMenu();
    void setApiStatus(const QString &status);
    bool hasTray() const { return m_tray.isVisible() && QSystemTrayIcon::isSystemTrayAvailable(); }
    int closeAction() const { return m_closeAction; }
    Q_INVOKABLE bool setCloseAction(int value);
    Q_INVOKABLE void background();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void exitApplication();

signals:
    void showRequested();
    void trayChanged();
    void closeActionChanged();
    void backgroundRequested();
    void exitRequested();

private:
    QString m_settingsFile;
    QLocalServer m_activation;
    QMenu m_menu;
    QAction *m_open = nullptr;
    QAction *m_background = nullptr;
    QAction *m_exit = nullptr;
    QSystemTrayIcon m_tray;
    QPointer<QWindow> m_window;
    int m_closeAction = 0;
    bool m_maximized = false;
};
