#pragma once

#include "store.h"

#include <QUrl>
#include <functional>

// Each desktop user owns a complete workspace, including its own member 1.
// The original workspace stays at the data root, including its old MCP config.
class Profiles : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasPassword READ hasPassword NOTIFY passwordStateChanged)
    Q_PROPERTY(bool passwordBusy READ passwordBusy NOTIFY passwordStateChanged)
public:
    explicit Profiles(const QString &root);
    ~Profiles() override;
    static QString directoryFor(const QString &root, const QString &id);
    QString openLast(int lockTimeout);
    QString directory() const;
    QString id() const;
    Store &store() const;
    bool hasPassword() const;
    bool passwordBusy() const { return m_passwordBusy; }

    Q_INVOKABLE QVariantList users() const;
    Q_INVOKABLE bool isWorkspaceFile(const QUrl &url) const;
    Q_INVOKABLE QString createUser(const QString &name, const QString &role, const QString &color,
                                   const QString &password = {}, const QString &confirmation = {});
    Q_INVOKABLE QString switchTo(const QString &id, const QString &password = {});
    Q_INVOKABLE QString setPassword(const QString &current, const QString &password, const QString &confirmation);
    Q_INVOKABLE QString removePassword(const QString &current);
    Q_INVOKABLE QString editUser(const QString &name, const QString &role, const QString &color);
    void finishSwitch();

signals:
    void switchReady();
    void passwordStateChanged();
    void passwordFinished(const QString &error);

private:
    struct Workspace;
    QString createWorkspace(const QString &name, const QString &role, const QString &color,
                            const QByteArray &credential);
    QString verifyPassword(const QString &path, const QString &current, const QString &replacement,
                           const std::function<QString(const QByteArray &)> &complete);
    QString prepare(std::unique_ptr<Workspace> next);
    bool nameTaken(const QString &name, bool includeCurrent) const;
    QString m_root;
    std::unique_ptr<Workspace> m_active;
    std::unique_ptr<Workspace> m_next;
    bool m_passwordBusy = false;
};
