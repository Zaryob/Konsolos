#include "hostkeycheck.h"

#include "sshtools.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>

#include <memory>

namespace {

QString expandHome(const QString &path, const QString &home)
{
    if (path == QLatin1String("~"))
        return home;
    if (path.startsWith(QLatin1String("~/")))
        return home + path.mid(1);
    return path;
}

bool endsWithNewline(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return true;
    if (file.size() == 0)
        return true;
    if (!file.seek(file.size() - 1))
        return true;
    return file.read(1) == "\n";
}

bool optionSet(const QString &value)
{
    return !value.isEmpty() && value.compare(QLatin1String("none"), Qt::CaseInsensitive) != 0;
}

} // namespace

struct HostKeyCheck::Job
{
    QString alias;
    QTimer *deadline = nullptr;
    QProcess *process = nullptr;
    Options options;
    QString hostname;
    int port = 22;
    QString hostKey;
    QStringList knownHostsFiles;
    QList<Key> storedKeys;
    bool hasMarker = false;
    QStringList scannedLines;
    QList<Key> scannedKeys;
    bool done = false;
};

HostKeyCheck::HostKeyCheck(QObject *parent)
    : QObject(parent)
    , m_home(QDir::homePath())
{
}

void HostKeyCheck::setProgram(const QString &name, const QString &path)
{
    if (path.isEmpty())
        m_programs.remove(name);
    else
        m_programs.insert(name, path);
}

QString HostKeyCheck::program(const QString &name) const
{
    return m_programs.value(name, name);
}

void HostKeyCheck::setHomePath(const QString &home)
{
    m_home = home.isEmpty() ? QDir::homePath() : home;
}

QString HostKeyCheck::homePath() const
{
    return m_home;
}

QString HostKeyCheck::lastError() const
{
    return m_lastError;
}

bool HostKeyCheck::validAlias(const QString &alias)
{
    if (alias.isEmpty())
        return false;
    if (alias.startsWith(QLatin1Char('-')))
        return false;
    for (const QChar c : alias) {
        const ushort u = c.unicode();
        if (u < 0x20 || u == 0x7f)
            return false;
        if (c.isSpace())
            return false;
    }
    return true;
}

void HostKeyCheck::check(const QString &alias)
{
    if (!validAlias(alias)) {
        m_pending.remove(alias);
        emit result(alias, QStringLiteral("invalid"), QVariantMap());
        return;
    }
    if (m_jobs.contains(alias))
        return;

    auto *job = new Job;
    job->alias = alias;
    m_jobs.insert(alias, job);

    job->deadline = new QTimer(this);
    job->deadline->setSingleShot(true);
    connect(job->deadline, &QTimer::timeout, this, [this, job] {
        finish(job, QStringLiteral("skip"), QVariantMap());
    });
    job->deadline->start(8000);

    runProcess(job, program(QStringLiteral("ssh")),
               {QStringLiteral("-G"), QStringLiteral("--"), alias},
               [this, job](bool ok, const QByteArray &out) {
                   if (!ok) {
                       finish(job, QStringLiteral("skip"), QVariantMap());
                       return;
                   }
                   handleOptions(job, QString::fromUtf8(out));
               });
}

bool HostKeyCheck::accept(const QString &alias)
{
    m_lastError.clear();
    emit lastErrorChanged();

    if (!m_pending.contains(alias) || m_pending.value(alias).isEmpty()) {
        m_lastError = tr("Onaylanmış anahtar yok");
        emit lastErrorChanged();
        return false;
    }
    const QStringList lines = m_pending.value(alias);

    const QString dir = QDir(homePath()).filePath(QStringLiteral(".ssh"));
    const QString path = QDir(dir).filePath(QStringLiteral("known_hosts"));
    const bool dirExisted = QFileInfo::exists(dir);
    const bool fileExisted = QFileInfo::exists(path);

    if (!QDir().mkpath(dir)) {
        m_lastError = tr("%1 oluşturulamadı").arg(dir);
        emit lastErrorChanged();
        return false;
    }
    if (!dirExisted) {
        QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                       | QFileDevice::ExeOwner);
    }

    if (!fileExisted) {
        QFile created(path);
        if (!created.open(QIODevice::WriteOnly)) {
            m_lastError = tr("%1 oluşturulamadı").arg(path);
            emit lastErrorChanged();
            return false;
        }
        created.close();
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }

    if (!endsWithNewline(path)) {
        QFile tail(path);
        if (!tail.open(QIODevice::Append)) {
            m_lastError = tr("%1 açılamadı").arg(path);
            emit lastErrorChanged();
            return false;
        }
        tail.write("\n");
        tail.close();
    }

    QByteArray data;
    for (const QString &line : lines) {
        data += line.toUtf8();
        data += '\n';
    }

    QFile file(path);
    if (!file.open(QIODevice::Append)) {
        m_lastError = tr("%1 açılamadı").arg(path);
        emit lastErrorChanged();
        return false;
    }
    const qint64 written = file.write(data);
    file.close();
    if (written != data.size()) {
        m_lastError = tr("%1 yazılamadı").arg(path);
        emit lastErrorChanged();
        return false;
    }

    m_pending.remove(alias);
    return true;
}

void HostKeyCheck::cancel(const QString &alias)
{
    m_pending.remove(alias);
    if (Job *job = m_jobs.value(alias, nullptr))
        abort(job);
}

void HostKeyCheck::runProcess(Job *job, const QString &program, const QStringList &args,
                              const std::function<void(bool, const QByteArray &)> &next)
{
    auto *process = new QProcess(this);
    process->setProgram(program);
    process->setArguments(args);
    job->process = process;

    auto handled = std::make_shared<bool>(false);

    auto dispatch = [this, job, process, next, handled](bool ok) {
        if (*handled)
            return;
        *handled = true;
        const QByteArray out = process->readAllStandardOutput();
        process->readAllStandardError();
        if (job->process == process)
            job->process = nullptr;
        process->deleteLater();
        if (job->done)
            return;
        next(ok, out);
    };

    connect(process, &QProcess::errorOccurred, this,
            [dispatch](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart)
                    dispatch(false);
            });
    connect(process, &QProcess::finished, this,
            [dispatch](int exitCode, QProcess::ExitStatus status) {
                dispatch(status == QProcess::NormalExit && exitCode == 0);
            });

    process->start();
}

void HostKeyCheck::handleOptions(Job *job, const QString &output)
{
    job->options = parseSshG(output);
    job->port = job->options.port > 0 ? job->options.port : 22;
    job->hostname = job->options.hostname.isEmpty() ? job->alias : job->options.hostname;

    if (optionSet(job->options.proxyJump) || optionSet(job->options.proxyCommand)
        || optionSet(job->options.hostKeyAlias)) {
        finish(job, QStringLiteral("skip"), QVariantMap());
        return;
    }

    const QString expected = QDir(homePath()).filePath(QStringLiteral(".ssh/known_hosts"));
    bool userFileOk = false;
    if (!job->options.userKnownHostsFiles.isEmpty()) {
        const QString first = job->options.userKnownHostsFiles.first();
        if (first == QLatin1String("~/.ssh/known_hosts")
            || expandHome(first, homePath()) == expected) {
            userFileOk = true;
        }
    }
    if (!userFileOk) {
        finish(job, QStringLiteral("skip"), QVariantMap());
        return;
    }

    job->hostKey = hostKeyFor(job->hostname, job->port);
    job->knownHostsFiles.clear();
    job->knownHostsFiles.append(expected);
    const QString systemKnownHosts = QStringLiteral("/etc/ssh/ssh_known_hosts");
    if (QFileInfo::exists(systemKnownHosts))
        job->knownHostsFiles.append(systemKnownHosts);

    nextKnownHosts(job);
}

void HostKeyCheck::nextKnownHosts(Job *job)
{
    if (job->done)
        return;
    if (job->knownHostsFiles.isEmpty()) {
        if (job->hasMarker) {
            finish(job, QStringLiteral("skip"), QVariantMap());
            return;
        }
        startScan(job);
        return;
    }

    const QString file = job->knownHostsFiles.takeFirst();
    runProcess(job, program(QStringLiteral("ssh-keygen")),
               {QStringLiteral("-F"), job->hostKey, QStringLiteral("-f"), file},
               [this, job](bool, const QByteArray &out) {
                   handleKnownHosts(job, out);
                   nextKnownHosts(job);
               });
}

void HostKeyCheck::handleKnownHosts(Job *job, const QByteArray &output)
{
    bool marker = false;
    const QList<Key> keys = parseKnownHosts(QString::fromUtf8(output), &marker);
    if (marker)
        job->hasMarker = true;
    for (const Key &key : keys)
        job->storedKeys.append(key);
}

void HostKeyCheck::startScan(Job *job)
{
    runProcess(job, program(QStringLiteral("ssh-keyscan")),
               {QStringLiteral("-T"), QStringLiteral("4"),
                QStringLiteral("-p"), QString::number(job->port),
                QStringLiteral("-t"), QStringLiteral("ed25519,ecdsa,rsa"),
                QStringLiteral("--"), job->hostname},
               [this, job](bool, const QByteArray &out) {
                   handleScan(job, out);
               });
}

void HostKeyCheck::handleScan(Job *job, const QByteArray &output)
{
    job->scannedLines = filterScanLines(QString::fromUtf8(output));
    job->scannedKeys = parseScan(job->scannedLines);
    if (job->scannedLines.isEmpty() || job->scannedKeys.isEmpty()) {
        finish(job, QStringLiteral("skip"), QVariantMap());
        return;
    }
    evaluate(job);
}

void HostKeyCheck::evaluate(Job *job)
{
    if (job->storedKeys.isEmpty()) {
        finish(job, QStringLiteral("new"), buildInfo(job));
        return;
    }

    bool match = false;
    bool common = false;
    for (const Key &scanned : job->scannedKeys) {
        for (const Key &stored : job->storedKeys) {
            if (scanned.type != stored.type)
                continue;
            common = true;
            if (scanned.key == stored.key)
                match = true;
        }
    }

    if (match) {
        finish(job, QStringLiteral("known"), buildInfo(job));
        return;
    }
    if (!common) {
        finish(job, QStringLiteral("skip"), QVariantMap());
        return;
    }

    QVariantMap info = buildInfo(job);
    QString oldFingerprint;
    QString newFingerprint;
    for (const Key &scanned : job->scannedKeys) {
        bool found = false;
        for (const Key &stored : job->storedKeys) {
            if (scanned.type != stored.type)
                continue;
            newFingerprint = fingerprint(scanned.key);
            oldFingerprint = fingerprint(stored.key);
            found = true;
            break;
        }
        if (found)
            break;
    }
    info.insert(QStringLiteral("oldFingerprint"), oldFingerprint);
    info.insert(QStringLiteral("newFingerprint"), newFingerprint);
    info.insert(QStringLiteral("removeCommand"),
                QStringLiteral("ssh-keygen -R '%1'").arg(job->hostKey));
    finish(job, QStringLiteral("changed"), info);
}

QVariantMap HostKeyCheck::buildInfo(const Job *job) const
{
    QVariantMap info;
    info.insert(QStringLiteral("host"), job->hostname);
    info.insert(QStringLiteral("port"), job->port);

    QVariantList keys;
    for (const Key &key : job->scannedKeys) {
        QVariantMap entry;
        entry.insert(QStringLiteral("type"), typeLabel(key.type));
        entry.insert(QStringLiteral("fingerprint"), fingerprint(key.key));
        keys.append(entry);
    }
    info.insert(QStringLiteral("keys"), keys);
    return info;
}

void HostKeyCheck::finish(Job *job, const QString &verdict, const QVariantMap &info)
{
    if (!job || job->done)
        return;
    job->done = true;

    if (job->deadline) {
        job->deadline->stop();
        job->deadline->deleteLater();
        job->deadline = nullptr;
    }
    if (job->process) {
        QProcess *process = job->process;
        job->process = nullptr;
        QObject::disconnect(process, nullptr, this, nullptr);
        process->kill();
        process->deleteLater();
    }

    const QString alias = job->alias;
    if (verdict == QLatin1String("new"))
        m_pending.insert(alias, job->scannedLines);
    else
        m_pending.remove(alias);

    m_jobs.remove(alias);
    delete job;

    emit result(alias, verdict, info);
}

void HostKeyCheck::abort(Job *job)
{
    if (!job)
        return;
    job->done = true;

    if (job->deadline) {
        job->deadline->stop();
        job->deadline->deleteLater();
        job->deadline = nullptr;
    }
    if (job->process) {
        QProcess *process = job->process;
        job->process = nullptr;
        QObject::disconnect(process, nullptr, this, nullptr);
        process->kill();
        process->deleteLater();
    }

    m_jobs.remove(job->alias);
    delete job;
}

HostKeyCheck::Options HostKeyCheck::parseSshG(const QString &output)
{
    Options options;
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
            continue;
        const int space = trimmed.indexOf(QLatin1Char(' '));
        if (space <= 0)
            continue;
        const QString key = trimmed.left(space).toLower();
        const QString value = trimmed.mid(space + 1).trimmed();

        if (key == QLatin1String("hostname")) {
            options.hostname = value;
        } else if (key == QLatin1String("port")) {
            bool ok = false;
            const int port = value.toInt(&ok);
            if (ok && port > 0)
                options.port = port;
        } else if (key == QLatin1String("proxyjump")) {
            options.proxyJump = value;
        } else if (key == QLatin1String("proxycommand")) {
            options.proxyCommand = value;
        } else if (key == QLatin1String("hostkeyalias")) {
            options.hostKeyAlias = value;
        } else if (key == QLatin1String("userknownhostsfile")) {
            options.userKnownHostsFiles.append(value.split(QLatin1Char(' '), Qt::SkipEmptyParts));
        }
    }
    if (options.port <= 0)
        options.port = 22;
    return options;
}

QList<HostKeyCheck::Key> HostKeyCheck::parseKnownHosts(const QString &text, bool *hasMarker)
{
    QList<Key> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
            continue;
        const QStringList parts = trimmed.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        int base = 0;
        if (!parts.isEmpty() && parts.first().startsWith(QLatin1Char('@'))) {
            if (hasMarker)
                *hasMarker = true;
            base = 1;
        }
        if (parts.size() - base < 3)
            continue;
        Key key;
        key.type = parts.at(base + 1);
        key.key = parts.at(base + 2);
        key.line = trimmed;
        out.append(key);
    }
    return out;
}

QStringList HostKeyCheck::filterScanLines(const QString &output)
{
    QStringList out;
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
            continue;
        out.append(trimmed);
    }
    return out;
}

QList<HostKeyCheck::Key> HostKeyCheck::parseScan(const QStringList &lines)
{
    QList<Key> out;
    for (const QString &line : lines) {
        const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (parts.size() < 3)
            continue;
        Key key;
        key.type = parts.at(1);
        key.key = parts.at(2);
        key.line = line;
        out.append(key);
    }
    return out;
}

QString HostKeyCheck::fingerprint(const QString &base64Key)
{
    const QByteArray blob = QByteArray::fromBase64(base64Key.toLatin1());
    if (blob.isEmpty())
        return QString();
    const QByteArray hash = QCryptographicHash::hash(blob, QCryptographicHash::Sha256);
    return QStringLiteral("SHA256:")
        + QString::fromLatin1(hash.toBase64(QByteArray::Base64Encoding
                                            | QByteArray::OmitTrailingEquals));
}

QString HostKeyCheck::typeLabel(const QString &sshType)
{
    if (sshType.startsWith(QLatin1String("ssh-ed25519")))
        return QStringLiteral("ED25519");
    if (sshType.startsWith(QLatin1String("ecdsa-")))
        return QStringLiteral("ECDSA");
    if (sshType.startsWith(QLatin1String("ssh-rsa"))
        || sshType.startsWith(QLatin1String("rsa-")))
        return QStringLiteral("RSA");
    if (sshType.startsWith(QLatin1String("ssh-dss"))
        || sshType.startsWith(QLatin1String("dsa")))
        return QStringLiteral("DSA");
    return sshType.toUpper();
}

QString HostKeyCheck::hostKeyFor(const QString &host, int port)
{
    return SshTools::knownHostKey(host, port);
}
