#pragma once

#include <QObject>
#include <QUrl>
#include <QVariant>

class Reports : public QObject
{
    Q_OBJECT

public:
    explicit Reports(QObject *parent = nullptr) : QObject(parent) {}

    // memberId == 0 is the aggregate view. A personal report uses ownership at
    // the time of each event, even if the task was later assigned elsewhere.
    Q_INVOKABLE QString generate(const QVariantList &tasks, const QVariantList &projects,
                                 const QVariantList &members, const QVariantList &events,
                                 const QString &date, bool weekly, int memberId) const;
    Q_INVOKABLE QString generateWithOptions(const QVariantList &tasks, const QVariantList &projects,
                                            const QVariantList &members, const QVariantList &events,
                                            const QString &date, bool weekly, int memberId,
                                            const QVariantMap &options) const;
    Q_INVOKABLE bool save(const QUrl &file, const QString &text) const;
    Q_INVOKABLE void copy(const QString &text) const;
};
