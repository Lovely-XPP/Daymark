#pragma once

#include <QJsonArray>
#include <QJsonObject>

class Store;

namespace Mcp {
constexpr int maxRequest = 256 * 1024;
constexpr int maxReply = 16 * 1024 * 1024;
QJsonArray tools(bool allowWrite);
bool known(const QString &name, bool allowWrite);
bool writable(const QString &name);
QJsonObject failure(const QString &message);
QJsonObject execute(Store &db, bool allowWrite, const QString &name, const QJsonObject &args);
}
