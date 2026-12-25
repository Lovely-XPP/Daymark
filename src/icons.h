#pragma once
#include <QQuickImageProvider>

class Icons final : public QQuickImageProvider {
public:
    Icons() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &key, QSize *size, const QSize &requested) override;
};
