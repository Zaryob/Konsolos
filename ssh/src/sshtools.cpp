#include "sshtools.h"

#include <QDir>
#include <QProcess>

SshTools::SshTools(QObject *parent)
    : QObject(parent)
    , m_home(QDir::homePath())
{
}

void SshTools::setProgram(const QString &name, const QString &path)
{
    if (path.isEmpty()) {
        m_programs.remove(name);
    } else {
        m_programs.insert(name, path);
    }
}

QString SshTools::program(const QString &name) const
{
    return m_programs.value(name, name);
}

void SshTools::setHomePath(const QString &home)
{
    m_home = home.isEmpty() ? QDir::homePath() : home;
}

QString SshTools::homePath() const
{
    return m_home;
}

QString SshTools::knownHostKey(const QString &host, int port)
{
    if (port == 22 || port <= 0) {
        return host;
    }
    return QStringLiteral("[%1]:%2").arg(host).arg(port);
}

void SshTools::testConnection(const QString &alias)
{
    auto *process = new QProcess(this);
    process->setProgram(program(QStringLiteral("ssh")));
    process->setArguments({QStringLiteral("-o"), QStringLiteral("BatchMode=yes"),
                           QStringLiteral("-o"), QStringLiteral("ConnectTimeout=5"),
                           alias, QStringLiteral("true")});

    connect(process, &QProcess::errorOccurred, this,
            [this, process, alias](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) {
                    return;
                }
                process->deleteLater();
                emit connectionTested(alias, true ? false : false, tr("ssh çalıştırılamadı"));
            });

    connect(process, &QProcess::finished, this,
            [this, process, alias](int exitCode, QProcess::ExitStatus status) {
                const QString err = QString::fromUtf8(process->readAllStandardError()).trimmed();
                process->deleteLater();

                QString lastLine;
                const QStringList lines = err.split(QLatin1Char('\n'));
                for (const QString &line : lines) {
                    if (!line.trimmed().isEmpty()) {
                        lastLine = line.trimmed();
                    }
                }

                const bool ok = status == QProcess::NormalExit && exitCode == 0;
                if (ok) {
                    emit connectionTested(alias, true, QString());
                } else {
                    emit connectionTested(alias, false,
                                          lastLine.isEmpty() ? tr("Bağlantı kurulamadı") : lastLine);
                }
            });

    process->start();
}

void SshTools::knownHost(const QString &host, int port)
{
    auto *process = new QProcess(this);
    process->setProgram(program(QStringLiteral("ssh-keygen")));
    process->setArguments({QStringLiteral("-F"), knownHostKey(host, port)});

    connect(process, &QProcess::errorOccurred, this,
            [this, process, host, port](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) {
                    return;
                }
                process->deleteLater();
                emit knownHostChecked(host, port, false);
            });

    connect(process, &QProcess::finished, this,
            [this, process, host, port](int exitCode, QProcess::ExitStatus status) {
                process->deleteLater();
                const bool known = status == QProcess::NormalExit && exitCode == 0;
                emit knownHostChecked(host, port, known);
            });

    process->start();
}

void SshTools::keyScan(const QString &host, int port)
{
    auto *scan = new QProcess(this);
    scan->setProgram(program(QStringLiteral("ssh-keyscan")));
    scan->setArguments({QStringLiteral("-p"), QString::number(port > 0 ? port : 22),
                        QStringLiteral("-t"), QStringLiteral("ed25519,ecdsa,rsa"), host});

    connect(scan, &QProcess::errorOccurred, this,
            [this, scan, host, port](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) {
                    return;
                }
                scan->deleteLater();
                emit keyScanned(host, port, QStringList());
            });

    connect(scan, &QProcess::finished, this,
            [this, scan, host, port](int, QProcess::ExitStatus) {
                const QByteArray keys = scan->readAllStandardOutput();
                scan->deleteLater();

                if (keys.trimmed().isEmpty()) {
                    emit keyScanned(host, port, QStringList());
                    return;
                }

                auto *gen = new QProcess(this);
                gen->setProgram(program(QStringLiteral("ssh-keygen")));
                gen->setArguments({QStringLiteral("-lf"), QStringLiteral("-")});

                connect(gen, &QProcess::started, this, [gen, keys] {
                    gen->write(keys);
                    gen->closeWriteChannel();
                });
                connect(gen, &QProcess::errorOccurred, this,
                        [this, gen, host, port](QProcess::ProcessError error) {
                            if (error != QProcess::FailedToStart) {
                                return;
                            }
                            gen->deleteLater();
                            emit keyScanned(host, port, QStringList());
                        });
                connect(gen, &QProcess::finished, this,
                        [this, gen, host, port](int, QProcess::ExitStatus) {
                            const QString output = QString::fromUtf8(gen->readAllStandardOutput());
                            gen->deleteLater();
                            emit keyScanned(host, port, parseFingerprints(output));
                        });

                gen->start();
            });

    scan->start();
}

QStringList SshTools::keygenCommand(const QString &alias) const
{
    const QString path =
        QDir(m_home).filePath(QStringLiteral(".ssh/id_ed25519_") + alias);
    return {program(QStringLiteral("ssh-keygen")), QStringLiteral("-t"),
            QStringLiteral("ed25519"), QStringLiteral("-f"), path};
}

QStringList SshTools::parseFingerprints(const QString &text)
{
    QStringList out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }

        QString hash;
        const QStringList parts = trimmed.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            if (part.startsWith(QLatin1String("SHA256:"))
                || part.startsWith(QLatin1String("MD5:"))) {
                hash = part;
                break;
            }
        }
        if (hash.isEmpty()) {
            continue;
        }

        QString type;
        const int open = trimmed.lastIndexOf(QLatin1Char('('));
        if (open >= 0 && trimmed.endsWith(QLatin1Char(')'))) {
            type = trimmed.mid(open + 1, trimmed.size() - open - 2).trimmed();
        }
        out.append(type.isEmpty() ? hash : QStringLiteral("%1 (%2)").arg(hash, type));
    }
    return out;
}
