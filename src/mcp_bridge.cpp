#include "language.h"
#include "mcp_bridge.h"
#include "appimage.h"
#include "mcp_tools.h"
#include "store.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QDir>
#include <QJsonDocument>
#include <QLocalSocket>
#include <QLockFile>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>

namespace {
QString accessFile(const QString &dir) { return QDir(dir).filePath("mcp-access.json"); }

QJsonObject permissions(const QString &dir)
{
    QFile file(accessFile(dir));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024) return {};
    const auto config = QJsonDocument::fromJson(file.readAll()).object();
    const int level = config.value("access").toInt();
    if ((level != 1 && level != 2) || QUuid(config.value("key").toString()).isNull()) return {};
    return config;
}

QString endpoint(const QString &key)
{
    return "daymark-" + QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256).toHex().left(32);
}

QByteArray line(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}
}

McpBridge::McpBridge(Store &store, const QString &directory)
    : m_store(store), m_directory(directory)
{
    connect(&m_server,&QLocalServer::newConnection,this,&McpBridge::acceptConnections);
    const auto config = permissions(directory);
    m_access = config.value("access").toInt();
    m_key = config.value("key").toString();
    listen();
}

bool McpBridge::appImage() const
{
    return !daymarkAppImagePath().isEmpty();
}

QString McpBridge::command() const
{
#ifdef Q_OS_WIN
    return QCoreApplication::applicationDirPath() + "/DaymarkMcp.exe";
#else
    const auto image = daymarkAppImagePath();
    if (!image.isEmpty()) return image;
    return QCoreApplication::applicationDirPath() + "/DaymarkMcp";
#endif
}

void McpBridge::listen()
{
    m_server.close();
    if (!m_access) return;
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    const auto name = endpoint(m_key);
#ifdef Q_OS_UNIX
    // The desktop owns the lock, so a leftover socket is from a previous run.
    QLocalServer::removeServer(name);
#endif
    m_server.listen(name);
}

bool McpBridge::setAccess(int level)
{
    if (level < 0 || level > 2 || (level && m_store.needsSetup())) return false;
    const auto key = level ? QUuid::createUuid().toString(QUuid::WithoutBraces) : QString{};
    const auto data = line({{"access",level},{"key",key}});
    QSaveFile file(accessFile(m_directory));
    if (!file.open(QIODevice::WriteOnly)) return false;
#ifdef Q_OS_UNIX
    if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) return false;
#endif
    if (file.write(data) != data.size() || !file.commit()) return false;
    m_access = level;
    m_key = key;
    listen();
    emit accessChanged();
    return true;
}

void McpBridge::acceptConnections()
{
    while (auto *socket = m_server.nextPendingConnection()) {
        socket->setReadBufferSize(Mcp::maxRequest + 1);
        connect(socket,&QLocalSocket::disconnected,socket,&QObject::deleteLater);
        QTimer::singleShot(15000,socket,[socket] { socket->abort(); });
        const auto receive = [this,socket] {
            if (socket->bytesAvailable() > Mcp::maxRequest) { socket->abort(); return; }
            if (!socket->canReadLine()) return;
            const auto request = QJsonDocument::fromJson(socket->readLine()).object();
            if (!m_access || request.value("key") != m_key || !request.value("args").isObject()) {
                socket->abort();
                return;
            }
            const auto result = Mcp::execute(m_store,m_access == 2,request.value("tool").toString(),
                                              request.value("args").toObject());
            const auto reply = line(result);
            socket->write(reply.size() <= Mcp::maxReply ? reply : line(Mcp::failure(Language::tr("结果过大，请缩小查询范围。"))));
            socket->disconnectFromServer();
        };
        connect(socket,&QLocalSocket::readyRead,socket,receive);
        if (socket->bytesAvailable()) receive();
    }
}

QJsonObject McpBridge::call(const QString &directory, const QString &tool, const QJsonObject &args)
{
    const QString path = QDir(directory).filePath("workspace.sqlite");
    if (directory.isEmpty() || !QFileInfo(path).isFile())
        return Mcp::failure(Language::tr("请先打开日序，完成个人设置并启用 MCP。"));
    QLockFile lock(path + ".lock");
    lock.setStaleLockTime(0);
    // A second client may briefly own the lock without a desktop endpoint.
    // Wait only in that case. A live desktop should receive requests directly.
    bool local = lock.tryLock(0);
    if (!local) {
        QString owner;
        qint64 pid;
        QString host;
        if (lock.getLockInfo(&pid,&host,&owner) && owner.contains("DaymarkMcp",Qt::CaseInsensitive))
            local = lock.tryLock(1500);
    }
    const auto config = permissions(directory);
    const int access = config.value("access").toInt();
    if (!access) return Mcp::failure(Language::tr("请在日序的设置中启用本地 MCP。"));
    if (!Mcp::known(tool,access == 2)) return Mcp::failure(Language::tr("工具不可用，请检查日序的 MCP 写入权限。"));
    if (local) {
        Store store;
        const auto mode = Mcp::writable(tool) ? Store::OpenMode::ExistingWritable : Store::OpenMode::ExistingReadOnly;
        if (!store.open(path,mode)) return Mcp::failure(store.lastError());
        return Mcp::execute(store,access == 2,tool,args);
    }

    // The live desktop must be the sole writer, otherwise its in-memory models
    // would be stale. Never retry an operation after sending any of its bytes.
    QLocalSocket socket;
    const auto key = config.value("key").toString();
    socket.connectToServer(endpoint(key));
    if (!socket.waitForConnected(1800))
        return Mcp::failure(Language::tr("工作区忙或日序版本不支持 MCP，请稍后重试。"));
    const auto request = line({{"key",key},{"tool",tool},{"args",args}});
    if (request.size() > Mcp::maxRequest) return Mcp::failure(Language::tr("请求过大。"));
    QDeadlineTimer deadline(12000);
    const auto lost = Mcp::failure(Language::tr("未收到完整响应。写入可能已生效，请先查询确认。"));
    if (socket.write(request) != request.size()) return lost;
    while (socket.bytesToWrite())
        if (!socket.waitForBytesWritten(deadline.remainingTime())) return lost;
    QByteArray buffer;
    while (!buffer.endsWith('\n')) {
        if (!socket.bytesAvailable() && !socket.waitForReadyRead(deadline.remainingTime())) return lost;
        buffer += socket.readAll();
        if (buffer.size() > Mcp::maxReply || deadline.hasExpired()) return lost;
    }
    const auto response = QJsonDocument::fromJson(buffer);
    return response.isObject() ? response.object() : lost;
}
