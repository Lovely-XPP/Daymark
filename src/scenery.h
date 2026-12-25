#pragma once
#include <QQuickImageProvider>

// A cached, static illustration. Movement is applied to separate Qt Quick items.
class Scenery final : public QQuickImageProvider {
public:
    Scenery() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &key, QSize *size, const QSize &requested) override;
};
