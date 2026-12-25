#pragma once

#include <QCoreApplication>
#include <QFileInfo>

// Only use an AppImage's persistent path when running inside its own mount.
// A terminal or another AppImage can pass these variables to a normal install.
inline QString daymarkAppImagePath()
{
#ifdef Q_OS_LINUX
    const auto root = qEnvironmentVariable("APPDIR");
    const QFileInfo image(qEnvironmentVariable("APPIMAGE"));
    if (!root.isEmpty() && image.isAbsolute() && image.isFile() && image.isExecutable()
        && QFileInfo(root + "/usr/bin").canonicalFilePath() == QCoreApplication::applicationDirPath())
        return image.absoluteFilePath();
#endif
    return {};
}
