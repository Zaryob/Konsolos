#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class QProcess;
class QTimer;

// Sunucu anahtarı denetimi: ssh-keyscan ve known_hosts karşılaştırması.
class HostKeyCheck : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    struct Key {
        QString type;
        QString key;
        QString line;
    };

    struct Options {
        QString hostname;
        int port = 22;
        QString proxyJump;
        QString proxyCommand;
        QString hostKeyAlias;
        QStringList userKnownHostsFiles;
    };

    explicit HostKeyCheck(QObject *parent = nullptr);

    void setProgram(const QString &name, const QString &path);
    QString program(const QString &name) const;

    void setHomePath(const QString &home);
    QString homePath() const;

    QString lastError() const;

    Q_INVOKABLE void check(const QString &alias);
    Q_INVOKABLE bool accept(const QString &alias);
    Q_INVOKABLE void cancel(const QString &alias);

    static bool validAlias(const QString &alias);
    static Options parseSshG(const QString &output);
    static QList<Key> parseKnownHosts(const QString &text, bool *hasMarker);
    static QStringList filterScanLines(const QString &output);
    static QList<Key> parseScan(const QStringList &lines);
    static QString fingerprint(const QString &base64Key);
    static QString typeLabel(const QString &sshType);
    static QString hostKeyFor(const QString &host, int port);

signals:
    void result(const QString &alias, const QString &verdict, const QVariantMap &info);
    void lastErrorChanged();

private:
    struct Job;

    void runProcess(Job *job, const QString &program, const QStringList &args,
                    const std::function<void(bool, const QByteArray &)> &next);
    void handleOptions(Job *job, const QString &output);
    void nextKnownHosts(Job *job);
    void handleKnownHosts(Job *job, const QByteArray &output);
    void startScan(Job *job);
    void handleScan(Job *job, const QByteArray &output);
    void evaluate(Job *job);
    QVariantMap buildInfo(const Job *job) const;
    void finish(Job *job, const QString &verdict, const QVariantMap &info);
    void abort(Job *job);

    QHash<QString, QString> m_programs;
    QString m_home;
    QHash<QString, Job *> m_jobs;
    QHash<QString, QStringList> m_pending;
    QString m_lastError;
};
