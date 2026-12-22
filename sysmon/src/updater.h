#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QVariantList>

namespace konsolossysmon {

// One line of "apt list --upgradable".
struct PackageUpdate
{
    QString name;
    QString oldVersion;
    QString newVersion;
};

QList<PackageUpdate> parseUpgradable(const QString &output);

// The last status line of apt that says something about progress.
struct UpdateProgress
{
    enum class Phase { None, Download, Install };
    Phase phase = Phase::None;
    double percent = 0;    // of the phase, 0..100
    QString package;       // only while installing
};

UpdateProgress parseProgress(const QString &statusLines);

// Checks for and installs system updates through /usr/lib/konsolos/konsolos-update, which
// runs as root in its own unit. This class starts it with sudo and follows its files.
class Updater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QVariantList packages READ packages NOTIFY packagesChanged)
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
        Checking,
        Installing,
        Installed,
        Failed
    };
    Q_ENUM(State)

    explicit Updater(QObject *parent = nullptr);
    ~Updater() override;

    State state() const { return m_state; }
    bool busy() const { return m_state == Starting || m_state == Checking || m_state == Installing; }
    QVariantList packages() const { return m_packages; }
    double progress() const { return m_progress; }
    QString step() const { return m_step; }
    QString error() const { return m_error; }
    QString log() const { return m_log; }
    bool restartNeeded() const { return m_restartNeeded; }

    Q_INVOKABLE void refresh();    // reads the list, no root needed
    Q_INVOKABLE void check();
    Q_INVOKABLE void install();
    Q_INVOKABLE void submitPassword(const QString &password);
    Q_INVOKABLE void cancelPassword();

signals:
    void stateChanged();
    void packagesChanged();
    void progressChanged();
    void finished();               // the package state of the system may have changed

private:
    void start(const QString &job, const QString &password = QString());
    void started(int exitCode, const QString &errors, bool withPassword);
    void poll();
    void setState(State state, const QString &error = QString());
    void setProgress(double progress, const QString &step);
    QString readFile(const QString &name) const;

    State m_state = Idle;
    QString m_job;
    QString m_error;
    QString m_log;
    QString m_step;
    double m_progress = -1;        // 0..1; negative: unknown
    bool m_restartNeeded = false;
    QVariantList m_packages;
    QProcess *m_list = nullptr;
    QProcess *m_sudo = nullptr;
    QTimer m_poll;
    QString m_helper;
    QString m_dir;
};

} // namespace konsolossysmon
