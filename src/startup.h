#pragma once

#include <QObject>

// A single user-level login entry is shared by all Daymark installations.
// Its actual contents are the source of truth, including the startup mode.
class Startup : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int mode READ mode NOTIFY changed)
    Q_PROPERTY(bool otherCopy READ otherCopy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Mode { Disabled, Window, Background };
    explicit Startup(const QString &sandbox = {});
    int mode() const { return m_mode; }
    bool otherCopy() const { return m_other; }
    QString error() const { return m_error; }
    Q_INVOKABLE bool setMode(int mode, bool replace = false);
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    QString entry(int mode) const;
    QString read() const;
    bool write(const QString &value);
    QString m_location;
    QString m_exe;
    QString m_error;
    bool m_sandbox = false;
    bool m_other = false;
    int m_mode = Disabled;
};
