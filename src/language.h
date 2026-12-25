#pragma once

#include <QLocale>
#include <QTranslator>

// One application-wide language shared by QML, reports and local services.
class Language : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool english READ english NOTIFY changed)
    Q_PROPERTY(bool followsSystem READ followsSystem NOTIFY preferenceChanged)
public:
    explicit Language(const QString &directory, const QLocale &system = QLocale::system());
    void loadPreferences(const QString &directory);
    static bool english() { return s_english; }
    bool followsSystem() const { return m_preference.isEmpty(); }
    Q_INVOKABLE bool select(bool useEnglish);
    Q_INVOKABLE bool followSystem();

signals:
    void changed();
    void preferenceChanged();

private:
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool savePreference(const QString &preference);
    bool resolveEnglish(const QString &preference) const;
    void apply(bool useEnglish);
    inline static bool s_english = false;
    QString m_settingsFile;
    QLocale m_system;
    QString m_preference;
    QTranslator m_english;
    QTranslator m_qtChinese;
};
