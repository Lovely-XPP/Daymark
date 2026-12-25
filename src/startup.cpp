#include "language.h"
#include "startup.h"
#include "appimage.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

Startup::Startup(const QString &sandbox)
    : m_exe(QCoreApplication::applicationFilePath()), m_sandbox(!sandbox.isEmpty())
{
#ifdef Q_OS_WIN
    m_location = m_sandbox ? QDir(sandbox).filePath("login-test.ini")
        : QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
#elif defined(Q_OS_MACOS)
    m_location = QDir(m_sandbox ? sandbox : QDir::homePath())
        .filePath("Library/LaunchAgents/org.daymark.workspace.plist");
#else
    const auto image = daymarkAppImagePath();
    if (!image.isEmpty()) m_exe = image;
    const auto config = m_sandbox ? sandbox : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (!config.isEmpty()) m_location = QDir(config).filePath("autostart/org.daymark.workspace.desktop");
#endif
    refresh();
}

QString Startup::entry(int mode) const
{
    if (mode == Disabled) return {};
    const bool background = mode == Background;
#ifdef Q_OS_WIN
    return "\"" + QDir::toNativeSeparators(m_exe) + "\" --autostart"
        + (background ? QStringLiteral(" --background") : QString{});
#elif defined(Q_OS_MACOS)
    return QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<plist version=\"1.0\"><dict>\n"
        "<key>Label</key><string>org.daymark.workspace</string>\n"
        "<key>ProgramArguments</key><array><string>%1</string><string>--autostart</string>%2</array>\n"
        "<key>RunAtLoad</key><true/>\n"
        "<key>LimitLoadToSessionType</key><string>Aqua</string>\n"
        "</dict></plist>\n").arg(m_exe.toHtmlEscaped(),background ? "<string>--background</string>" : "");
#else
    // Desktop entries unescape string values before unquoting the Exec arguments.
    auto exe = m_exe;
    exe.replace("%","%%").replace("\\","\\\\").replace("\"","\\\"").replace("$","\\$").replace("\x60","\\\x60");
    exe.replace("\\","\\\\");
    return "[Desktop Entry]\nType=Application\nName=Daymark\nTerminal=false\nExec=\"" + exe +
        "\" --autostart" + (background ? " --background\n" : "\n");
#endif
}

QString Startup::read() const
{
#ifdef Q_OS_WIN
    QSettings settings(m_location,m_sandbox ? QSettings::IniFormat : QSettings::NativeFormat);
    settings.setFallbacksEnabled(false);
    return settings.value("Daymark").toString();
#else
    QFile file(m_location);
    if (!file.exists()) return {};
    if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly)) return QStringLiteral("unreadable");
    return QString::fromUtf8(file.read(32768));
#endif
}

bool Startup::write(const QString &value)
{
    if (m_location.isEmpty()) return false;
#ifdef Q_OS_WIN
    QSettings settings(m_location,m_sandbox ? QSettings::IniFormat : QSettings::NativeFormat);
    settings.setFallbacksEnabled(false);
    if (value.isEmpty()) settings.remove("Daymark");
    else settings.setValue("Daymark",value);
    settings.sync();
    return settings.status() == QSettings::NoError;
#else
    if (QFileInfo(m_location).isSymLink()) return false;
    if (value.isEmpty()) return !QFileInfo::exists(m_location) || QFile::remove(m_location);
    if (!QDir().mkpath(QFileInfo(m_location).absolutePath())) return false;
    QSaveFile file(m_location);
    const auto bytes = value.toUtf8();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
#endif
}

void Startup::refresh()
{
    const auto saved = read();
    const int current = saved == entry(Window) ? Window : saved == entry(Background) ? Background : Disabled;
    const bool other = !saved.isEmpty() && current == Disabled;
    if (current == m_mode && other == m_other) return;
    m_mode = current;
    m_other = other;
    emit changed();
}

bool Startup::setMode(int mode, bool replace)
{
    if (mode < Disabled || mode > Background) return false;
    refresh();
    m_error.clear();
    if (m_other && (!replace || mode == Disabled))
        m_error = Language::tr("已有其他启动项，请确认是否切换到当前版本。");
    else if (m_exe.contains('\n') || m_exe.contains('\r') || m_exe.contains('\t'))
        m_error = Language::tr("程序路径包含不支持的字符。");
#ifdef Q_OS_WIN
    else if (entry(mode).size() > 260)
        m_error = Language::tr("启动命令过长，请将日序移到较短的安装路径。");
#endif
    else if (mode != m_mode && (!write(entry(mode)) || read() != entry(mode)))
        m_error = Language::tr("无法更新当前用户的登录启动项，请检查系统权限。");
    refresh();
    emit changed();
    return m_error.isEmpty();
}
