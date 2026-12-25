#include "profiles.h"
#include "language.h"

#include <QDir>
#include <QFutureWatcher>
#include <QLockFile>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QtConcurrentRun>
#include <utility>

namespace {
const QString original = QStringLiteral("default");
const QString passwordFile = QStringLiteral("profile-password.dat");
// Version 1 is a fixed-size binary record. Never take the work factor from disk.
const QByteArray passwordVersion("Daymark-PBKDF2-SHA256-600000-v1");
constexpr int saltSize = 16;
constexpr int digestSize = 32;

bool passwordPresent(const QString &path)
{
    const QFileInfo file(QDir(path).filePath(passwordFile));
    return file.exists() || file.isSymLink();
}

QString readCredential(const QString &path, QByteArray &record)
{
    if (!passwordPresent(path)) return {};
    const QFileInfo info(QDir(path).filePath(passwordFile));
    QFile file(info.filePath());
    const auto size = passwordVersion.size() + saltSize + digestSize;
    if (info.isFile() && !info.isSymLink() && info.size() == size && file.open(QIODevice::ReadOnly)) {
        record = file.read(size);
        if (record.size() == size && record.startsWith(passwordVersion)) return {};
    }
    return Language::tr("无法读取该用户的密码设置，请检查工作区文件。");
}

QString saveCredential(const QString &path, const QByteArray &record)
{
    const auto name = QDir(path).filePath(passwordFile);
    if (record.isEmpty()) {
        if (QFile::remove(name)) return {};
    } else {
        QSaveFile file(name);
        if (file.open(QIODevice::WriteOnly)
#ifdef Q_OS_UNIX
            && file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
#endif
            && file.write(record) == record.size() && file.commit()) return {};
    }
    return Language::tr("无法保存密码设置，请检查工作区写入权限。");
}

QString validatePassword(const QString &password, const QString &confirmation)
{
    if (password.trimmed().isEmpty()) return Language::tr("密码不能为空或全是空格。");
    if (password != confirmation) return Language::tr("两次输入的密码不一致。");
    return {};
}

struct PasswordResult {
    enum Status { Success, Incorrect, Failed } status;
    QByteArray replacement;
};

// Worker thread: only operate on copies, without touching SQLite, QML or the translator.
PasswordResult deriveCredential(const QByteArray &record, const QString &current, const QString &replacement)
{
    const auto derive = [](const QString &password, const QByteArray &salt) {
        return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                                 salt, 600000, digestSize);
    };
    if (!record.isEmpty()) {
        const auto digest = derive(current, record.mid(passwordVersion.size(), saltSize));
        if (digest.size() != digestSize) return {PasswordResult::Failed, {}};
        const auto stored = record.right(digestSize);
        unsigned difference = 0;
        for (int i = 0; i < digestSize; ++i)
            difference |= static_cast<unsigned char>(digest.at(i) ^ stored.at(i));
        if (difference) return {PasswordResult::Incorrect, {}};
    }
    if (replacement.isEmpty()) return {PasswordResult::Success, {}};
    quint32 random[saltSize / sizeof(quint32)];
    QRandomGenerator::system()->fillRange(random);
    const QByteArray salt(reinterpret_cast<const char *>(random), sizeof(random));
    const auto digest = derive(replacement, salt);
    if (digest.size() != digestSize) return {PasswordResult::Failed, {}};
    return {PasswordResult::Success, passwordVersion + salt + digest};
}

QString database(const QString &directory)
{
    return QDir(directory).filePath("workspace.sqlite");
}

bool localDirectory(const QString &path)
{
    const QFileInfo info(path);
    return info.isDir() && !info.isSymLink() && !info.isJunction();
}

QString unavailable()
{
    return Language::tr("无法打开该用户的工作区，请检查数据库文件。");
}
}

struct Profiles::Workspace {
    QString id;
    QString directory;
    QLockFile lock;
    Store store; // Close SQLite before releasing the lock.

    Workspace(const QString &key, const QString &path)
        : id(key), directory(path), lock(database(path) + ".lock")
    {
        lock.setStaleLockTime(0);
    }

    QString open(int timeout, bool allowNew)
    {
        if (directory.isEmpty()) return unavailable();
        const QString file = database(directory);
        if (!lock.tryLock(timeout))
            return Language::tr("无法锁定本地数据。请检查日序是否已在运行，或目录是否可写。\n") + directory;
        const QFileInfo info(file);
        if (info.isSymLink() || (!allowNew && (!info.isFile() || info.size() == 0))) return unavailable();
        if (!store.open(file)) return store.lastError();
        if (!allowNew && store.needsSetup()) return unavailable();
        return {};
    }
};

Profiles::Profiles(const QString &root) : m_root(root) {}
Profiles::~Profiles() = default;

QString Profiles::directoryFor(const QString &root, const QString &id)
{
    if (root.isEmpty()) return {};
    if (id == original) return root;
    // IDs are generated locally. Never treat a user name or MCP argument as a path.
    static const QRegularExpression valid(R"(^user-[a-zA-Z0-9]{12}\z)");
    const auto base = QDir(root).filePath("profiles");
    if (!valid.match(id).hasMatch() || !localDirectory(base)) return {};
    const auto path = QDir(base).filePath(id);
    return localDirectory(path) ? path : QString{};
}

QString Profiles::openLast(int lockTimeout)
{
    QFile active(QDir(m_root).filePath("profiles/active"));
    QString key = original;
    const bool hasSelection = active.exists();
    if (hasSelection) {
        if (!active.open(QIODevice::ReadOnly) || active.size() > 64) return unavailable();
        key = QString::fromUtf8(active.readAll());
    }
    auto current = std::make_unique<Workspace>(key, directoryFor(m_root, key));
    const auto error = current->open(lockTimeout, !hasSelection);
    if (error.isEmpty()) m_active = std::move(current);
    return error;
}

QString Profiles::directory() const { return m_active->directory; }
QString Profiles::id() const { return m_active->id; }
Store &Profiles::store() const { return m_active->store; }
bool Profiles::hasPassword() const { return m_active && passwordPresent(directory()); }

bool Profiles::isWorkspaceFile(const QUrl &url) const
{
    // An inactive user's database has no live WAL to protect it from an export.
    if (!url.isLocalFile()) return false;
    QFileInfo file(url.toLocalFile());
    if (file.exists()) file = QFileInfo(file.canonicalFilePath());
    const auto folder = file.dir().canonicalPath();
    if (folder.isEmpty()) return false;
    const QDir root(m_root);
    const auto name = file.fileName().toLower();
    if (QDir(folder) == QDir(root.filePath("profiles"))) return name == "active";
    if (QDir(folder) != root && QDir(folder + "/..") != QDir(root.filePath("profiles"))) return false;
    return name == passwordFile || name == "desktop.ini" || name == "daymark.lock" || name == "http-access.json"
        || name == "mcp-access.json" || name == "workspace.sqlite" || name == "workspace.sqlite.lock"
        || name.startsWith("workspace.sqlite-");
}

QVariantList Profiles::users() const
{
    QVariantList result;
    QStringList keys{id()};
    if (id() != original) keys << original;
    const QDir base(QDir(m_root).filePath("profiles"));
    for (const auto &key : base.entryList({"user-*"}, QDir::Dirs | QDir::NoSymLinks, QDir::Name))
        if (key != id()) keys << key;
    for (const auto &key : std::as_const(keys)) {
        QVariantMap row;
        if (key == id()) {
            const auto members = store().members();
            for (const auto &item : members) {
                if (item.toMap().value("id").toInt() != 1) continue;
                row = item.toMap();
                break;
            }
        } else {
            const auto path = directoryFor(m_root, key);
            if (path.isEmpty() || !QFileInfo(database(path)).isFile() || QFileInfo(database(path)).isSymLink()) continue;
            QLockFile lock(database(path) + ".lock");
            lock.setStaleLockTime(0);
            if (lock.tryLock()) row = Store::readProfile(database(path));
        }
        if (row.isEmpty()) {
            row["name"] = key;
            row["role"] = Language::tr("工作区暂不可用");
            row["color"] = "#D6E0E6";
        }
        row["id"] = key;
        row["current"] = key == id();
        row["hasPassword"] = passwordPresent(directoryFor(m_root, key));
        result << row;
    }
    return result;
}

bool Profiles::nameTaken(const QString &name, bool includeCurrent) const
{
    const auto list = users();
    for (const auto &item : list) {
        const auto user = item.toMap();
        if ((includeCurrent || !user.value("current").toBool())
            && user.value("name").toString().compare(name.trimmed(), Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

QString Profiles::editUser(const QString &name, const QString &role, const QString &color)
{
    if (nameTaken(name, false)) return Language::tr("该用户名已存在，请换一个名字。");
    if (!store().saveMember({{"id", 1}, {"name", name}, {"role", role}, {"color", color}}))
        return store().lastError();
    return {};
}

QString Profiles::verifyPassword(const QString &path, const QString &current, const QString &replacement,
                                 const std::function<QString(const QByteArray &)> &complete)
{
    if (m_passwordBusy || m_next) return Language::tr("正在切换用户");
    QByteArray record;
    if (!path.isEmpty()) {
        const auto error = readCredential(path, record);
        if (!error.isEmpty()) return error;
    }
    if (!record.isEmpty() && current.isEmpty()) return Language::tr("请输入密码。");
    if (record.isEmpty() && replacement.isEmpty()) return complete({});

    m_passwordBusy = true;
    emit passwordStateChanged();
    auto *watcher = new QFutureWatcher<PasswordResult>(this);
    connect(watcher, &QFutureWatcher<PasswordResult>::finished, this, [this, watcher, path, record, complete] {
        const auto result = watcher->result();
        watcher->deleteLater();
        QString error;
        if (result.status == PasswordResult::Incorrect) error = Language::tr("密码错误，请重试。");
        else if (result.status == PasswordResult::Failed) error = Language::tr("密码处理失败，请重试。");
        else {
            // Never switch or overwrite the password if the record changed during verification.
            QByteArray latest;
            if (!path.isEmpty()) error = readCredential(path, latest);
            if (error.isEmpty() && latest != record) error = Language::tr("密码设置已更改，请重试。");
            if (error.isEmpty()) error = complete(result.replacement);
        }
        m_passwordBusy = false;
        emit passwordStateChanged();
        emit passwordFinished(error);
    });
    watcher->setFuture(QtConcurrent::run(deriveCredential, record, current, replacement));
    return {};
}

QString Profiles::setPassword(const QString &current, const QString &password, const QString &confirmation)
{
    const auto error = validatePassword(password, confirmation);
    if (!error.isEmpty()) return error;
    return verifyPassword(directory(), current, password, [this](const QByteArray &record) {
        return saveCredential(directory(), record);
    });
}

QString Profiles::removePassword(const QString &current)
{
    if (!hasPassword()) return Language::tr("该用户尚未设置密码。");
    return verifyPassword(directory(), current, {}, [this](const QByteArray &) {
        return saveCredential(directory(), {});
    });
}

QString Profiles::createUser(const QString &name, const QString &role, const QString &color,
                             const QString &password, const QString &confirmation)
{
    if (name.trimmed().isEmpty()) return Language::tr("请输入姓名或昵称");
    if (nameTaken(name, true)) return Language::tr("该用户名已存在，请换一个名字。");
    if (!password.isEmpty() || !confirmation.isEmpty()) {
        const auto error = validatePassword(password, confirmation);
        if (!error.isEmpty()) return error;
    }
    return verifyPassword({}, {}, password, [this, name, role, color](const QByteArray &record) {
        return createWorkspace(name, role, color, record);
    });
}

QString Profiles::createWorkspace(const QString &name, const QString &role, const QString &color,
                                  const QByteArray &credential)
{
    const QString base = QDir(m_root).filePath("profiles");
    if (!QDir().mkpath(base) || !localDirectory(base)) return Language::tr("无法创建用户目录。");
    QTemporaryDir folder(base + "/user-XXXXXXXXXXXX");
    if (!folder.isValid()) return Language::tr("无法创建用户目录。");
    const QString key = QFileInfo(folder.path()).fileName();
    auto next = std::make_unique<Workspace>(key, directoryFor(m_root, key));
    const auto error = next->open(0, true);
    if (!error.isEmpty()) return error;
    if (!next->store.finishSetup(name, role, color, "mist", false)) return next->store.lastError();
    if (!credential.isEmpty()) {
        const auto passwordError = saveCredential(next->directory, credential);
        if (!passwordError.isEmpty()) return passwordError;
    }
    const auto result = prepare(std::move(next));
    if (result.isEmpty()) folder.setAutoRemove(false);
    return result;
}

QString Profiles::switchTo(const QString &key, const QString &password)
{
    if (id() == key) return {};
    const auto path = directoryFor(m_root, key);
    if (path.isEmpty()) return unavailable();
    return verifyPassword(path, password, {}, [this, key, path](const QByteArray &) {
        if (directoryFor(m_root, key) != path) return unavailable();
        auto next = std::make_unique<Workspace>(key, path);
        const auto error = next->open(0, false);
        if (!error.isEmpty()) return error;
        return prepare(std::move(next));
    });
}

QString Profiles::prepare(std::unique_ptr<Workspace> next)
{
    if (m_next) return Language::tr("正在切换用户");
    QSaveFile active(QDir(m_root).filePath("profiles/active"));
    const auto key = next->id.toUtf8();
    if (!active.open(QIODevice::WriteOnly) || active.write(key) != key.size() || !active.commit())
        return Language::tr("无法保存当前用户，请检查工作区写入权限。");
    // Keep both locks until the old QML call has returned and its services are gone.
    m_next = std::move(next);
    emit switchReady();
    return {};
}

void Profiles::finishSwitch()
{
    Q_ASSERT(m_next);
    m_active = std::move(m_next);
}
