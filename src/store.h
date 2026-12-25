#pragma once

#include <QObject>
#include <QVariant>

#include <functional>
#include <memory>

class Store : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList projects READ projects NOTIFY changed)
    Q_PROPERTY(QVariantList members READ members NOTIFY changed)
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY changed)
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)
    Q_PROPERTY(bool hasDemo READ hasDemo NOTIFY changed)
    Q_PROPERTY(bool needsSetup READ needsSetup NOTIFY setupChanged)
    Q_PROPERTY(QString themeName READ themeName NOTIFY appearanceChanged)
    Q_PROPERTY(bool motionEnabled READ motionEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(bool backgroundMotionEnabled READ backgroundMotionEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)

public:
    explicit Store(QObject *parent = nullptr);
    ~Store() override;

    enum class OpenMode { Desktop, ExistingReadOnly, ExistingWritable };
    bool open(const QString &filePath, OpenMode mode = OpenMode::Desktop);
    static QVariantMap readProfile(const QString &filePath);
    Q_INVOKABLE QVariantList trends(const QString &today, int memberId) const;
    QVariantList projects() const;
    QVariantList members() const;
    QVariantList tasks() const;
    QVariantList events() const;
    bool hasDemo() const;
    bool needsSetup() const;
    QString themeName() const;
    bool motionEnabled() const;
    bool backgroundMotionEnabled() const;
    QString lastError() const;

    Q_INVOKABLE bool finishSetup(const QString &name, const QString &role, const QString &color,
                                 const QString &themeName, bool includeDemo);
    Q_INVOKABLE bool setAppearance(const QString &themeName, bool motionEnabled,
                                   bool backgroundMotionEnabled);
    Q_INVOKABLE int saveProject(const QVariantMap &fields);
    Q_INVOKABLE int saveMember(const QVariantMap &fields);
    Q_INVOKABLE int saveTask(const QVariantMap &fields);
    Q_INVOKABLE QVariantList progressHistory(int taskId, int memberId) const;
    Q_INVOKABLE bool updateProgressNote(int eventId, const QString &original, const QString &note);
    Q_INVOKABLE bool editProgressLog(const QVariantMap &original, const QString &date, int progress, const QString &note);
    Q_INVOKABLE bool deleteProgressLog(const QVariantMap &original);
    Q_INVOKABLE bool deleteTask(int id);
    Q_INVOKABLE bool deleteProject(int id);
    Q_INVOKABLE bool deleteMember(int id);
    Q_INVOKABLE bool seedDemo();
    Q_INVOKABLE bool clearDemo();
    Q_INVOKABLE QVariantMap reportOptions(bool weekly) const;
    Q_INVOKABLE bool setReportOptions(bool weekly, const QVariantMap &options);
    Q_INVOKABLE QVariantMap reportDraft(const QString &key);
    Q_INVOKABLE bool saveDraft(const QString &key, const QString &original, const QString &text);
    Q_INVOKABLE bool backup(const QString &path);

signals:
    void changed();
    void setupChanged();
    void appearanceChanged();
    void errorChanged();

private:
    struct Database;
    std::unique_ptr<Database> m_db;
    QString m_error;

    bool reviseProgressLog(const QVariantMap &original, const QString &date, int progress,
                           const QString &note, bool remove);
    void setError(const QString &message);
    bool write(const std::function<void(Database &)> &operation);
};
