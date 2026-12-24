#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// What the screen does while nobody touches the device, kept in konsolos.conf [display], and the
// backlight. The settings app changes it, the shell acts on it.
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

    // Filled in by the shell, which has the keyboard; -1 when it cannot be set.
    Q_PROPERTY(int brightness MEMBER m_brightness NOTIFY brightnessChanged)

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

    Q_INVOKABLE void setBrightness(int percent) { emit brightnessRequested(percent); }
    // Shows the screen saver now.
    Q_INVOKABLE void preview() { emit previewRequested(); }

signals:
    void changed();
    void brightnessChanged();
    void brightnessRequested(int percent);
    void previewRequested();

private:
    void write(const char *key, const QVariant &value);

    QString m_path;
    QString m_saver;
    double m_saverMinutes = 5;
    double m_offMinutes = 0;
    bool m_lock = false;
    int m_brightness = -1;
};
