#pragma once

#include <QJsonObject>
#include <QTcpServer>
#include <QTimer>

class Store;

// All domain calls run on the owning Store's thread.
class ExternalApi : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int access READ access NOTIFY changed)
    Q_PROPERTY(int port READ port NOTIFY changed)
    Q_PROPERTY(QString baseUrl READ baseUrl NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString lanUrl READ lanUrl NOTIFY changed)
    Q_PROPERTY(bool pending READ pending NOTIFY changed)
public:
    ExternalApi(Store &store, const QString &directory);
    int access() const { return m_level; }
    int port() const { return m_port; }
    QString baseUrl() const;
    QString lanUrl() const;
    bool pending() const { return m_restoreTimer.isActive(); }
    Q_INVOKABLE void cancelRestore();
    Q_INVOKABLE QVariantList lanInterfaces() const;
    Q_INVOKABLE bool setLan(const QString &address);
    Q_INVOKABLE QString lanToken() const { return QString::fromLatin1(m_lanToken); }
    QString error() const;
    Q_INVOKABLE QString token() const { return QString::fromLatin1(m_token); }
    Q_INVOKABLE QString documentation() const;
    Q_INVOKABLE bool configure(int level, int port);

signals:
    void changed();

private:
    struct Request;
    struct Reply {
        int status;
        QJsonObject data;
    };
    struct Record {
        QByteArray key, fingerprint;
        Reply reply;
    };

    bool listen(int port);
    void restoreAccess();
    void clearPending();
    bool saveAccess();
    void stopLan();
    void accept(QTcpServer &server);
    void receive(QTcpSocket *socket);
    Reply dispatch(const Request &request);

    Store &m_store;
    QString m_file;
    QTcpServer m_server;
    QTcpServer m_lan;
    QTimer m_networkCheck;
    QTimer m_restoreTimer;
    QJsonObject m_pending;
    int m_retries = 0;
    int m_prefix = -1;
    QString m_interface;
    QByteArray m_lanToken;
    int m_level = 0;
    int m_port = 17863;
    const char *m_error = nullptr;
    QByteArray m_token;
    QList<Record> m_recent;
};
