#pragma once

#include <QJsonObject>
#include <QLocalServer>

class Store;

// A private endpoint exists only while the desktop owns workspace.sqlite.lock.
class McpBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int access READ access NOTIFY accessChanged)
    Q_PROPERTY(QString command READ command CONSTANT)
    Q_PROPERTY(bool appImage READ appImage CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY accessChanged)
public:
    McpBridge(Store &store, const QString &directory);
    int access() const { return m_access; }
    QString command() const;
    bool appImage() const;
    bool available() const { return m_server.isListening(); }
    Q_INVOKABLE bool setAccess(int level);
    static QJsonObject call(const QString &directory, const QString &tool, const QJsonObject &args);

signals:
    void accessChanged();

private:
    void listen();
    void acceptConnections();
    Store &m_store;
    QString m_directory;
    QLocalServer m_server;
    QString m_key;
    int m_access = 0;
};
