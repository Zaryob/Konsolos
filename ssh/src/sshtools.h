#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

// ssh, ssh-keygen ve ssh-keyscan sarmalayıcıları.
class SshTools : public QObject
{
    Q_OBJECT

public:
    explicit SshTools(QObject *parent = nullptr);

    void setProgram(const QString &name, const QString &path);
    QString program(const QString &name) const;

    void setHomePath(const QString &home);
    QString homePath() const;

    void testConnection(const QString &alias);
    void knownHost(const QString &host, int port = 22);
    void keyScan(const QString &host, int port = 22);

    QStringList keygenCommand(const QString &alias) const;

    static QString knownHostKey(const QString &host, int port);
    static QStringList parseFingerprints(const QString &text);

signals:
    void connectionTested(const QString &alias, bool ok, const QString &message);
    void knownHostChecked(const QString &host, int port, bool known);
    void keyScanned(const QString &host, int port, const QStringList &fingerprints);

private:
    QHash<QString, QString> m_programs;
    QString m_home;
};
