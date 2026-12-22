#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

// The last status line of apt that says something about progress.
struct PackageProgress
{
    enum class Phase { None, Download, Install };
    Phase phase = Phase::None;
    double percent = 0;    // of the phase, 0..100
    QString package;       // only while installing or removing
};

PackageProgress parsePackageProgress(const QString &statusLines);

// Refreshes the package lists, installs updates, and installs or removes a package through
// /usr/lib/konsolos/konsolos-package, which runs as root in a systemd unit of its own. This
// class starts it with sudo and follows its files. There is one job at a time on the device,
// so there is one object, shared by the System app and the store.
class PackageJob : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString action READ action NOTIFY stateChanged)
    Q_PROPERTY(QString package READ package NOTIFY stateChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString step READ step NOTIFY progressChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString log READ log NOTIFY stateChanged)
    Q_PROPERTY(bool restartNeeded READ restartNeeded NOTIFY stateChanged)

public:
    enum State {
        Idle,
        Password,      // sudo wants a password; see submitPassword()
        Starting,
        Running,
        Done,
        Failed
    };
    Q_ENUM(State)

    explicit PackageJob(QObject *parent = nullptr);
    ~PackageJob() override;

    static PackageJob *instance();
    static PackageJob *create(QQmlEngine *engine, QJSEngine *jsEngine);

    State state() const { return m_state; }
    bool busy() const { return m_state == Starting || m_state == Running; }
    QString action() const { return m_action; }      // check, upgrade, install or remove
    QString package() const { return m_package; }    // of install and remove
    double progress() const { return m_progress; }
    QString step() const { return m_step; }
    QString error() const { return m_error; }
    QString log() const { return m_log; }
    bool restartNeeded() const { return m_restartNeeded; }

    // false: another job is running.
    Q_INVOKABLE bool run(const QString &action, const QString &package = QString());
    Q_INVOKABLE void submitPassword(const QString &password);
    Q_INVOKABLE void cancelPassword();
    Q_INVOKABLE void dismiss();    // forgets a finished or failed job

signals:
    void stateChanged();
    void progressChanged();
    void finished(const QString &action, const QString &package, bool ok);

private:
    void start(const QString &password = QString());
    void started(int exitCode, const QString &errors, bool withPassword);
    void poll();
    void setState(State state, const QString &error = QString());
    void setProgress(double progress, const QString &step);
    QString readFile(const QString &name) const;

    State m_state = Idle;
    QString m_action;
    QString m_package;
    QString m_error;
    QString m_log;
    QString m_step;
    double m_progress = -1;        // 0..1; negative: unknown
    bool m_restartNeeded = false;
    QProcess *m_sudo = nullptr;
    QTimer m_poll;
    QString m_helper;
    QString m_dir;
};
