#include "language.h"
#include "external_api.h"
#include "mcp_tools.h"
#include "store.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

namespace {
using Object = QJsonObject;
using Array = QJsonArray;
constexpr int maxHeader = 16384;
constexpr int maxConnections = 16;
const QString prefix = "/api/v1";

bool privateV4(const QHostAddress &address)
{
    if (address.protocol() != QAbstractSocket::IPv4Protocol) return false;
    const quint32 ip = address.toIPv4Address();
    return (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
}

bool matchesNetwork(const QString &name, const QHostAddress &address, int bits)
{
    const auto net = QNetworkInterface::interfaceFromName(name);
    if (!net.flags().testFlag(QNetworkInterface::IsUp) || !net.flags().testFlag(QNetworkInterface::IsRunning)
        || !privateV4(address) || bits <= 0 || bits >= 32) return false;
    const auto entries = net.addressEntries();
    for (const auto &entry : entries)
        if (entry.ip() == address && entry.prefixLength() == bits) return true;
    return false;
}

struct Route {
    QString method, path, tool;
    Object schema;
};

// Derive request types and the API reference from the same definitions as MCP.
const QList<Route> &routes()
{
    const auto build = [] {
        QList<Route> list{
            {"GET","/projects","list_projects",{}},
            {"POST","/projects","create_project",{}},
            {"GET","/tasks","list_tasks",{}},
            {"POST","/tasks","create_task",{}},
            {"GET","/tasks/{taskId}","get_task",{}},
            {"PATCH","/tasks/{taskId}","update_task",{}},
            {"POST","/tasks/{taskId}/progress","log_progress",{}},
            {"GET","/logs","list_progress_logs",{}},
            {"POST","/reports","generate_report",{}},
        };
        const auto tools = Mcp::tools(true);
        for (auto &r : list) {
            for (const auto &item : tools) {
                const auto t = item.toObject();
                if (t.value("name") != r.tool) continue;
                r.schema = t.value("inputSchema").toObject();
                r.schema.insert("description",t.value("description"));
                if (r.path.contains("{taskId}")) {
                    auto props = r.schema.value("properties").toObject();
                    props.remove("taskId");
                    r.schema.insert("properties",props);
                    auto required = r.schema.value("required").toArray();
                    required.removeAt(0); // taskId comes exclusively from the path.
                    r.schema.insert("required",required);
                    if (r.method == "PATCH") r.schema.insert("minProperties",1);
                }
                break;
            }
            Q_ASSERT(!r.schema.isEmpty());
        }
        return list;
    };
    if (Language::english()) {
        static const auto english = build();
        return english;
    }
    static const auto chinese = build();
    return chinese;
}

Object reference(const QString &base)
{
    Object paths;
    for (const auto &route : routes()) {
        const bool write = Mcp::writable(route.tool);
        Array params;
        if (route.path.contains("{taskId}"))
            params.append(Object{{"name","taskId"},{"in","path"},{"required",true},
                                 {"schema",Object{{"type","integer"},{"minimum",1}}}});
        if (write)
            params.append(Object{{"name","Idempotency-Key"},{"in","header"},
                                 {"description",Language::tr("同一服务会话最近 128 次带键写入去重")},
                                 {"schema",Object{{"type","string"},{"pattern","^[A-Za-z0-9._-]{1,80}$"}}}});
        Object op{{"operationId",route.tool},{"summary",route.schema.value("description")},
                  {"x-requires-write",write}};
        if (route.method == "GET") {
            const auto props = route.schema.value("properties").toObject();
            for (auto it = props.begin(); it != props.end(); ++it)
                params.append(Object{{"name",it.key()},{"in","query"},{"schema",it.value()}});
        } else {
            const Object content{{"application/json",Object{{"schema",route.schema}}}};
            op.insert("requestBody",Object{{"required",true},{"content",content}});
        }
        op.insert("parameters",params);
        const Object json{{"application/json",Object{{"schema",Object{{"type","object"}}}}}};
        const Object responses{{"200",Object{{"description",Language::tr("操作成功，返回项目、任务、列表或报告")},{"content",json}}},
                               {"default",Object{{"description",Language::tr("错误，包含 error 和 message")},{"content",json}}}};
        op.insert("responses",responses);
        auto path = paths.value(route.path).toObject();
        path.insert(route.method.toLower(),op);
        paths.insert(route.path,path);
    }
    const Object bearer{{"type","http"},{"scheme","bearer"}};
    return {{"openapi","3.1.0"},{"info",Object{{"title",Language::tr("日序个人工作台")},{"version","1.0.0"}}},
            {"servers",Array{Object{{"url",base}}}},{"paths",paths},
            {"components",Object{{"securitySchemes",Object{{"token",bearer}}}}},
            {"security",Array{Object{{"token",Array{}}}}}};
}

QByteArray newToken()
{
    quint32 words[8];
    QRandomGenerator::system()->fillRange(words);
    return QByteArray(reinterpret_cast<const char *>(words),sizeof(words)).toHex();
}

Object problem(const QString &code, const QString &message)
{
    return {{"error",code},{"message",message}};
}

void respond(QTcpSocket *s, int status, const Object &data)
{
    static const QHash<int,QByteArray> reasons{
        {200,"OK"},{400,"Bad Request"},{401,"Unauthorized"},{403,"Forbidden"},
        {404,"Not Found"},{405,"Method Not Allowed"},{409,"Conflict"},
        {413,"Content Too Large"},{415,"Unsupported Media Type"},{422,"Unprocessable Content"},
        {431,"Request Header Fields Too Large"},{503,"Service Unavailable"}
    };
    const auto body = QJsonDocument(data).toJson(QJsonDocument::Compact);
    QByteArray head = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reasons.value(status)
        + "\r\nContent-Type: application/json; charset=utf-8\r\nCache-Control: no-store"
          "\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\n";
    if (status == 401) head += "WWW-Authenticate: Bearer\r\n";
    if (status == 405) head += "Allow: " + data.value("allow").toString().toLatin1() + "\r\n";
    head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n";
    s->write(head);
    s->write(body);
    s->disconnectFromHost();
}
} // namespace

ExternalApi::ExternalApi(Store &store, const QString &directory)
    : m_store(store), m_file(QDir(directory).filePath("http-access.json"))
{
    m_server.setProxy(QNetworkProxy::NoProxy);
    m_lan.setProxy(QNetworkProxy::NoProxy);
    connect(&m_server,&QTcpServer::newConnection,this,[this]{ accept(m_server); });
    connect(&m_lan,&QTcpServer::newConnection,this,[this]{ accept(m_lan); });
    m_networkCheck.setInterval(10000);
    connect(&m_networkCheck,&QTimer::timeout,this,[this] {
        if (matchesNetwork(m_interface,m_lan.serverAddress(),m_prefix)) return;
        stopLan();
        m_error = QT_TRANSLATE_NOOP("Language", "网卡或地址已变化，局域网访问已停止。请重新选择网卡。");
        saveAccess();
        emit changed();
    });
    QFile file(m_file);
    if (store.needsSetup() || !file.open(QIODevice::ReadOnly) || file.size() > 1024) return;
    const auto config = QJsonDocument::fromJson(file.readAll()).object();
    const auto level = config.value("access").toInt();
    const auto port = config.value("port").toInt();
    if (port < 1024 || port > 65535) return;
    m_port = port;
    const auto token = config.value("token").toString();
    if ((level != 1 && level != 2) || !QRegularExpression("^[a-f0-9]{64}$").match(token).hasMatch()) return;
    m_pending = config;
    connect(&m_restoreTimer,&QTimer::timeout,this,&ExternalApi::restoreAccess);
    m_restoreTimer.start(3000);
    restoreAccess();
}

void ExternalApi::clearPending()
{
    m_restoreTimer.stop();
    m_pending = {};
}

void ExternalApi::cancelRestore()
{
    if (!pending()) return;
    clearPending();
    m_error = nullptr;
    saveAccess();
    emit changed();
}

void ExternalApi::restoreAccess()
{
    // A delayed desktop network must never silently change the saved
    // adapter, IP, prefix, port, credentials or read/write permission.
    if (m_pending.isEmpty()) return;
    if (!m_level && listen(m_port)) {
        m_level = m_pending.value("access").toInt();
        m_token = m_pending.value("token").toString().toLatin1();
    }
    const auto lan = m_pending.value("lan").toObject();
    const QHostAddress ip(lan.value("address").toString());
    const auto network = lan.value("interface").toString();
    const auto bits = lan.value("prefix").toInt();
    const auto key = lan.value("token").toString();
    if (m_level && !lan.isEmpty() && key != token() && QRegularExpression("^[a-f0-9]{64}$").match(key).hasMatch()
        && matchesNetwork(network,ip,bits) && m_lan.listen(ip,quint16(m_port))) {
        m_interface = network;
        m_prefix = bits;
        m_lanToken = key.toLatin1();
        m_networkCheck.start();
    }
    if (m_level && (lan.isEmpty() || m_lan.isListening())) {
        clearPending();
        m_error = nullptr;
    } else if (++m_retries > 40) {
        clearPending();
        m_error = m_level ? QT_TRANSLATE_NOOP("Language", "原局域网地址不可用，本次仅限本机。请检查网络或重新选择网卡。")
                          : QT_TRANSLATE_NOOP("Language", "本机端口不可用，HTTP 未启动。请释放端口或更换端口后开启。");
    } else {
        m_error = m_level ? QT_TRANSLATE_NOOP("Language", "本机接口已启动，正在等待原局域网地址就绪。")
                          : QT_TRANSLATE_NOOP("Language", "正在等待本机端口可用，最多重试两分钟。");
    }
    emit changed();
}

QString ExternalApi::baseUrl() const { return "http://127.0.0.1:" + QString::number(m_port) + prefix; }

QString ExternalApi::lanUrl() const
{
    return !m_lan.isListening() ? QString{} :
        "http://" + m_lan.serverAddress().toString() + ":" + QString::number(m_port) + prefix;
}

QVariantList ExternalApi::lanInterfaces() const
{
    QVariantList result;
    const auto nets = QNetworkInterface::allInterfaces();
    for (const auto &net : nets) {
        const auto flags = net.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack)) continue;
        const auto entries = net.addressEntries();
        for (const auto &entry : entries) {
            if (!privateV4(entry.ip()) || entry.prefixLength() < 1 || entry.prefixLength() >= 32) continue;
            const auto ip = entry.ip().toString();
            result.append(QVariantMap{{"address",ip},{"interface",net.name()},{"prefix",entry.prefixLength()},
                         {"label",net.humanReadableName() + "   ·   " + ip}});
        }
    }
    return result;
}

void ExternalApi::stopLan()
{
    m_networkCheck.stop();
    m_lan.close();
    for (auto *s : m_lan.findChildren<QTcpSocket *>()) s->abort();
    m_interface.clear();
    m_prefix = -1;
    m_lanToken.clear();
    m_recent.removeIf([](const Record &r) { return r.key.startsWith("lan:"); });
}

bool ExternalApi::setLan(const QString &address)
{
    if (!m_level) return false;
    m_error = nullptr;
    if (address.isEmpty()) {
        stopLan();
    } else {
        if (m_lan.isListening()) return false;
        const auto interfaces = lanInterfaces();
        for (const auto &item : interfaces) {
            const auto network = item.toMap();
            if (network.value("address").toString() != address) continue;
            if (m_lan.listen(QHostAddress(address),quint16(m_port))) {
                m_interface = network.value("interface").toString();
                m_prefix = network.value("prefix").toInt();
                m_lanToken = newToken();
                m_networkCheck.start();
            }
            break;
        }
        if (!m_lan.isListening()) {
            m_error = QT_TRANSLATE_NOOP("Language", "局域网地址不可用或端口被占用，本机接口保持开启。");
            emit changed();
            return false;
        }
    }
    clearPending();
    const bool saved = saveAccess();
    emit changed();
    return saved;
}

QString ExternalApi::error() const
{
    return m_error ? Language::tr(m_error) : QString{};
}

QString ExternalApi::documentation() const
{
    QFile file(Language::english() ? ":/docs/API.en.md" : ":/docs/API.md");
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString{};
}

bool ExternalApi::listen(int port)
{
    if (m_server.listen(QHostAddress::LocalHost,quint16(port))) return true;
    m_error = QT_TRANSLATE_NOOP("Language", "端口不可用，请更换端口后再开启。");
    return false;
}

bool ExternalApi::configure(int level, int port)
{
    if (level < 0 || level > 2 || (level && m_store.needsSetup())) return false;
    m_error = nullptr;
    if (port < 1024 || port > 65535 || (m_level && port != m_port)) {
        m_error = QT_TRANSLATE_NOOP("Language", "请在关闭服务后填写 1024 到 65535 之间的端口。");
        emit changed();
        return false;
    }
    if (level && !m_level && !listen(port)) {
        emit changed();
        return false;
    }
    clearPending();
    if (!level) {
        m_server.close();
        stopLan();
    }
    for (auto *server : {&m_server,&m_lan})
        for (auto *s : server->findChildren<QTcpSocket *>()) s->abort();
    m_recent.clear();
    m_level = level;
    m_port = port;
    m_token = level ? newToken() : QByteArray{};
    if (m_lan.isListening()) m_lanToken = newToken();
    const bool saved = saveAccess();
    emit changed();
    return saved;
}

bool ExternalApi::saveAccess()
{
    Object config{{"access",m_level},{"port",m_port},{"token",token()}};
    if (m_lan.isListening())
        config.insert("lan",Object{{"address",m_lan.serverAddress().toString()},{"interface",m_interface},
                                   {"prefix",m_prefix},{"token",lanToken()}});
    const auto data = QJsonDocument(config).toJson(QJsonDocument::Compact);
    QSaveFile file(m_file);
    bool saved = file.open(QIODevice::WriteOnly);
#ifdef Q_OS_UNIX
    saved = saved && file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
    saved = saved && file.write(data) == data.size() && file.commit();
    if (!saved) {
        // Fail closed even if revocation cannot be persisted.
        m_error = QT_TRANSLATE_NOOP("Language", "无法保存权限，服务已停止。请检查目录权限并重新关闭服务，避免重启后恢复旧授权。");
        m_server.close();
        for (auto *s : m_server.findChildren<QTcpSocket *>()) s->abort();
        stopLan();
        m_level = 0;
        m_token.clear();
        m_recent.clear();
    }
    return saved;
}

struct ExternalApi::Request {
    QString method;
    QUrl url;
    QByteArray key, body;
    bool lan;
};

void ExternalApi::accept(QTcpServer &server)
{
    while (auto *s = server.nextPendingConnection()) {
        connect(s,&QTcpSocket::disconnected,s,&QObject::deleteLater);
        if (&server == &m_lan && (!privateV4(s->peerAddress()) ||
            !s->peerAddress().isInSubnet(m_lan.serverAddress(),m_prefix))) {
            s->abort();
            continue;
        }
        if (server.findChildren<QTcpSocket *>().size() > maxConnections) {
            respond(s,503,problem("busy",Language::tr("请稍后再试。")));
            continue;
        }
        s->setReadBufferSize(maxHeader + Mcp::maxRequest + 1);
        QTimer::singleShot(10000,s,[s] { s->abort(); });
        connect(s,&QTcpSocket::readyRead,this,[this,s] { receive(s); });
        if (s->bytesAvailable()) receive(s);
    }
}

// One bounded, length-delimited request per connection. No proxy requests,
// protocol upgrades, chunked uploads or pipelining.
void ExternalApi::receive(QTcpSocket *s)
{
    if (s->state() != QAbstractSocket::ConnectedState) return;
    const auto bad = [s] { respond(s,400,problem("invalid_request",Language::tr("请检查 HTTP 请求格式、参数和正文长度。"))); };
    const auto head = s->peek(maxHeader);
    const auto end = head.indexOf("\r\n\r\n");
    if (end < 0) {
        if (head.size() >= maxHeader) respond(s,431,problem("headers_too_large",Language::tr("请求头过大。")));
        return;
    }
    auto lines = head.left(end).split('\n');
    const auto first = lines.takeFirst().trimmed().split(' ');
    if (first.size() != 3 || first[2] != "HTTP/1.1" || !first[1].startsWith("/api/v1/")) return bad();
    QHash<QByteArray,QByteArray> headers;
    for (const auto &line : lines) {
        const auto pos = line.indexOf(':');
        const auto key = line.left(pos).toLower();
        if (pos < 1 || key.contains(' ') || key.contains('\t') || headers.contains(key)) return bad();
        headers.insert(key,line.mid(pos+1).trimmed());
    }
    if (headers.contains("transfer-encoding") || headers.contains("content-encoding") ||
        headers.contains("expect") || headers.contains("upgrade")) return bad();
    const bool lan = s->parent() == &m_lan;
    const auto &server = lan ? m_lan : m_server;
    if (!m_level || !server.isListening() || s->localAddress() != server.serverAddress() ||
        headers.contains("origin") || headers.contains("sec-fetch-site") ||
        headers.value("host") != server.serverAddress().toString().toLatin1() + ":" + QByteArray::number(m_port)) {
        respond(s,403,problem("forbidden",Language::tr("请使用设置页中的地址和脚本客户端。")));
        return;
    }
    const auto &secret = lan ? m_lanToken : m_token;
    if (secret.isEmpty() || headers.value("authorization") != "Bearer " + secret) {
        respond(s,401,problem("unauthorized",Language::tr("请检查访问令牌。")));
        return;
    }
    bool ok = false;
    const auto length = headers.value("content-length","0").toLongLong(&ok);
    if (!ok || length < 0) return bad();
    if (length > Mcp::maxRequest) {
        respond(s,413,problem("body_too_large",Language::tr("请求正文不能超过 256 KiB。")));
        return;
    }
    const auto total = end + 4 + length;
    if (s->bytesAvailable() < total) return;
    if (s->bytesAvailable() != total) return bad();
    if (first[0] == "POST" || first[0] == "PATCH") {
        if (headers.value("content-type").split(';').first().trimmed().toLower() != "application/json") {
            respond(s,415,problem("expected_json",Language::tr("请使用 application/json。")));
            return;
        }
    } else if (length) return bad();

    const auto url = QUrl::fromEncoded(first[1],QUrl::StrictMode);
    if (!url.isValid() || url.hasFragment() || url.path().contains(QChar::Null)) return bad();
    const auto key = headers.value("idempotency-key");
    static const QRegularExpression validKey("^[A-Za-z0-9._-]{1,80}$");
    if (headers.contains("idempotency-key") && !validKey.match(QString::fromLatin1(key)).hasMatch()) return bad();
    s->read(end + 4);
    const auto scopedKey = key.isEmpty() ? key : (lan ? "lan:" : "local:") + key;
    const auto result = dispatch({QString::fromLatin1(first[0]),url,scopedKey,s->read(length),lan});
    respond(s,result.status,result.data);
}

ExternalApi::Reply ExternalApi::dispatch(const Request &request)
{
    auto path = request.url.path().mid(prefix.size());
    if (request.method == "GET" && path == "/openapi.json" && !request.url.hasQuery())
        return {200,reference(request.lan ? lanUrl() : baseUrl())};

    static const QRegularExpression taskPath("^/tasks/([1-9][0-9]*)(/progress)?$");
    const auto match = taskPath.match(path);
    if (match.hasMatch()) path = "/tasks/{taskId}" + match.captured(2);
    const Route *route = nullptr;
    QStringList allow;
    for (const auto &r : routes()) {
        if (r.path != path || (r.path.contains("{taskId}") && !match.hasMatch())) continue;
        allow.append(r.method);
        if (r.method == request.method) route = &r;
    }
    if (!route) {
        if (allow.isEmpty()) return {404,problem("not_found",Language::tr("接口路径不存在。"))};
        auto error = problem("method_not_allowed",Language::tr("请求方法不支持。"));
        error.insert("allow",allow.join(", "));
        return {405,error};
    }
    const bool write = Mcp::writable(route->tool);
    if (write && m_level != 2) return {403,problem("read_only",Language::tr("请在日序中允许 HTTP 写入，并复制新令牌。"))};
    Object args;
    if (request.method == "GET") {
        const auto props = route->schema.value("properties").toObject();
        const auto query = QUrlQuery(request.url).queryItems(QUrl::FullyDecoded);
        for (const auto &[name,value] : query) {
            if (!props.contains(name) || args.contains(name))
                return {400,problem("invalid_query",Language::tr("查询参数未知或重复。"))};
            const auto type = props.value(name).toObject().value("type");
            if (type == "integer") {
                bool ok = false;
                const int n = value.toInt(&ok);
                if (!ok) return {400,problem("invalid_query",name + Language::tr(" 应为整数。"))};
                args.insert(name,n);
            } else if (type == "boolean") {
                if (value != "true" && value != "false")
                    return {400,problem("invalid_query",name + Language::tr(" 应为 true 或 false。"))};
                args.insert(name,value == "true");
            } else args.insert(name,value);
        }
    } else {
        const auto json = QJsonDocument::fromJson(request.body);
        if (!json.isObject() || request.url.hasQuery() || json.object().contains("taskId"))
            return {400,problem("invalid_json",Language::tr("请提供 JSON 对象，任务编号只填在路径中。"))};
        args = json.object();
    }
    if (match.hasMatch()) args.insert("taskId",match.captured(1).toInt());

    QByteArray fingerprint;
    if (write && !request.key.isEmpty()) {
        fingerprint = QCryptographicHash::hash(route->tool.toUtf8() + '\n' +
            QJsonDocument(args).toJson(QJsonDocument::Compact),QCryptographicHash::Sha256);
        for (const auto &record : std::as_const(m_recent)) {
            if (record.key != request.key) continue;
            if (record.fingerprint == fingerprint) return record.reply;
            return {409,problem("key_conflict",Language::tr("同一幂等键不能用于不同的写入。"))};
        }
    }
    const auto result = Mcp::execute(m_store,m_level == 2,route->tool,args);
    if (result.contains("error"))
        return {422,problem("validation_failed",result.value("error").toString())};
    const Reply reply{200,result};
    if (!fingerprint.isEmpty()) {
        if (m_recent.size() >= 128) m_recent.removeFirst();
        m_recent.append({request.key,fingerprint,reply});
    }
    return reply;
}
