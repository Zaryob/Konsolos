#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// What the screen does while nobody touches the device, kept in konsolos.conf [display].
class DisplaySettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // clock, stars or rain; empty for none.
    Q_PROPERTY(QString saver READ saver WRITE setSaver NOTIFY changed)
    Q_PROPERTY(double saverMinutes READ saverMinutes WRITE setSaverMinutes NOTIFY changed)
    // The screen goes off after this; 0 = never.
    Q_PROPERTY(double offMinutes READ offMinutes WRITE setOffMinutes NOTIFY changed)
    // Ask for the password after either of them.
    Q_PROPERTY(bool lock READ lock WRITE setLock NOTIFY changed)

public:
    explicit DisplaySettings(QObject *parent = nullptr);
    static DisplaySettings *instance();
    static DisplaySettings *create(QQmlEngine *, QJSEngine *);

    QString saver() const { return m_saver; }
    void setSaver(const QString &saver);
    double saverMinutes() const { return m_saverMinutes; }
    void setSaverMinutes(double minutes);
    double offMinutes() const { return m_offMinutes; }
    void setOffMinutes(double minutes);
    bool lock() const { return m_lock; }
    void setLock(bool lock);

signals:
    void changed();

private:
    void write(const char *key, const QVariant &value);

    QString m_path;
    QString m_saver;
    double m_saverMinutes = 5;
    double m_offMinutes = 0;
    bool m_lock = false;
};
