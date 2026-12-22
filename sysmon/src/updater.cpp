#include "updater.h"

#include <QFile>
#include <QProcessEnvironment>
#include <QRegularExpression>

namespace konsolossysmon {

namespace {

constexpr int kPollMs = 400;
constexpr double kDownloadShare = 0.4;    // of the bar; the rest is installing
constexpr int kLogLines = 12;

QProcessEnvironment plainEnvironment()
{
    // The texts of apt and sudo are read below; they must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));
    return environment;
}

QString lastLines(const QString &text, int count)
{
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    return lines.mid(qMax(qsizetype(0), lines.size() - count)).join(QLatin1Char('\n'));
}

} // namespace

QList<PackageUpdate> parseUpgradable(const QString &output)
{
    // sudo/stable-security 1.9.16p2-3+deb13u8 arm64 [upgradable from: 1.9.16p2-3+deb13u5]
    static const QRegularExpression pattern(
        QStringLiteral("^([^/\\s]+)/\\S+\\s+(\\S+)\\s+\\S+\\s+\\[upgradable from: ([^\\]]+)\\]"),
        QRegularExpression::MultilineOption);
    QList<PackageUpdate> updates;
    auto matches = pattern.globalMatch(output);
    while (matches.hasNext()) {
        const auto match = matches.next();
        updates.append({match.captured(1), match.captured(3), match.captured(2)});
    }
    return updates;
}

UpdateProgress parseProgress(const QString &statusLines)
{
    // dlstatus:1:23.5:Retrieving file 1 of 3    pmstatus:libc6:45.1:Unpacking libc6 (arm64)
    static const QRegularExpression pattern(
        QStringLiteral("^(dlstatus|pmstatus):(.+?):(\\d+(?:\\.\\d+)?):"));
    const QStringList lines = statusLines.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (auto line = lines.crbegin(); line != lines.crend(); ++line) {
        const auto match = pattern.match(*line);
        if (!match.hasMatch())
            continue;
        UpdateProgress progress;
        progress.percent = qBound(0.0, match.captured(3).toDouble(), 100.0);
        if (match.captured(1) == QLatin1String("dlstatus")) {
            progress.phase = UpdateProgress::Phase::Download;
        } else {
            progress.phase = UpdateProgress::Phase::Install;
            if (match.captured(2) != QLatin1String("dpkg-exec"))
                progress.package = match.captured(2).section(QLatin1Char(':'), 0, 0);
        }
        return progress;
    }
    return {};
}

Updater::Updater(QObject *parent)
    : QObject(parent)
    , m_helper(qEnvironmentVariable("KONSOLOS_UPDATE_HELPER",
                                    QStringLiteral("/usr/lib/konsolos/konsolos-update")))
    , m_dir(qEnvironmentVariable("KONSOLOS_UPDATE_STATE", QStringLiteral("/run/konsolos-update")))
{
    m_poll.setInterval(kPollMs);
    connect(&m_poll, &QTimer::timeout, this, &Updater::poll);

    // An update started before the shell closed may still be running.
    const QString state = readFile(QStringLiteral("state")).trimmed();
    if (state.startsWith(QLatin1String("running "))) {
        m_job = state.section(QLatin1Char(' '), 1);
        m_state = m_job == QLatin1String("install") ? Installing : Checking;
        m_poll.start();
    }
}

Updater::~Updater()
{
    // The processes are children of this object; nothing of theirs may call back into it.
    for (QProcess *process : {m_list, m_sudo}) {
        if (process)
            process->disconnect(this);
    }
}

QString Updater::readFile(const QString &name) const
{
    QFile file(m_dir + QLatin1Char('/') + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void Updater::setState(State state, const QString &error)
{
    m_state = state;
    m_error = error;
    m_log = state == Failed ? lastLines(readFile(QStringLiteral("log")), kLogLines) : QString();
    m_restartNeeded = QFile::exists(QStringLiteral("/run/reboot-required"));
    emit stateChanged();
}

void Updater::setProgress(double progress, const QString &step)
{
    if (qFuzzyCompare(m_progress + 2, progress + 2) && m_step == step)
        return;
    m_progress = progress;
    m_step = step;
    emit progressChanged();
}

void Updater::refresh()
{
    if (m_list)
        return;
    m_list = new QProcess(this);
    m_list->setProcessEnvironment(plainEnvironment());
    const auto finish = [this] {
        if (!m_list)
            return;
        QProcess *process = m_list;
        m_list = nullptr;
        process->deleteLater();
        if (process->error() == QProcess::FailedToStart || process->exitCode() != 0)
            return;
        QVariantList packages;
        const auto updates = parseUpgradable(QString::fromUtf8(process->readAllStandardOutput()));
        for (const PackageUpdate &update : updates) {
            packages.append(QVariantMap{{QStringLiteral("name"), update.name},
                                        {QStringLiteral("oldVersion"), update.oldVersion},
                                        {QStringLiteral("newVersion"), update.newVersion}});
        }
        if (packages != m_packages) {
            m_packages = packages;
            emit packagesChanged();
        }
    };
    connect(m_list, &QProcess::finished, this, finish);
    connect(m_list, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish();
    });
    m_list->start(QStringLiteral("apt"), {QStringLiteral("list"), QStringLiteral("--upgradable")});
}

void Updater::check()
{
    if (!busy())
        start(QStringLiteral("check"));
}

void Updater::install()
{
    if (!busy())
        start(QStringLiteral("install"));
}

void Updater::submitPassword(const QString &password)
{
    if (m_state == Password && !password.isEmpty())
        start(m_job, password);
}

void Updater::cancelPassword()
{
    if (m_state == Password)
        setState(Idle);
}

void Updater::start(const QString &job, const QString &password)
{
    if (m_sudo)
        return;
    m_job = job;
    setProgress(-1, QString());
    setState(Starting);

    const bool withPassword = !password.isEmpty();
    // -n: fail instead of asking. -S: read the password from standard input.
    QStringList arguments = withPassword
        ? QStringList{QStringLiteral("-S"), QStringLiteral("-k"), QStringLiteral("-p"), QString()}
        : QStringList{QStringLiteral("-n")};
    arguments << QStringLiteral("--") << m_helper << QStringLiteral("start") << job;

    m_sudo = new QProcess(this);
    m_sudo->setProcessEnvironment(plainEnvironment());
    connect(m_sudo, &QProcess::finished, this, [this, withPassword](int exitCode) {
        const QString errors = QString::fromUtf8(m_sudo->readAllStandardError());
        m_sudo->deleteLater();
        m_sudo = nullptr;
        started(exitCode, errors, withPassword);
    });
    connect(m_sudo, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_sudo)
            return;
        m_sudo->deleteLater();
        m_sudo = nullptr;
        setState(Failed, tr("sudo çalıştırılamadı"));
    });
    m_sudo->start(QStringLiteral("sudo"), arguments);
    if (withPassword)
        m_sudo->write(password.toUtf8() + '\n');
    m_sudo->closeWriteChannel();
}

void Updater::started(int exitCode, const QString &errors, bool withPassword)
{
    if (exitCode == 0) {
        setState(m_job == QLatin1String("install") ? Installing : Checking);
        m_poll.start();
        poll();
        return;
    }
    if (!withPassword && errors.contains(QLatin1String("password is required"))) {
        setState(Password);
        return;
    }
    if (withPassword && (errors.contains(QLatin1String("incorrect password"))
                         || errors.contains(QLatin1String("no password was provided")))) {
        setState(Password, tr("parola yanlış"));
        return;
    }
    if (errors.contains(QLatin1String("not in the sudoers"))
        || errors.contains(QLatin1String("not allowed to"))) {
        setState(Failed, tr("Bu kullanıcının güncelleme yetkisi yok"));
        return;
    }
    setState(Failed, lastLines(errors, 1));
}

void Updater::poll()
{
    const QString state = readFile(QStringLiteral("state")).trimmed();
    const bool installing = m_job == QLatin1String("install");

    if (state.startsWith(QLatin1String("running "))) {
        const UpdateProgress now = parseProgress(readFile(QStringLiteral("progress")));
        switch (now.phase) {
        case UpdateProgress::Phase::None:
            setProgress(-1, tr("Hazırlanıyor…"));
            break;
        case UpdateProgress::Phase::Download:
            setProgress(now.percent / 100 * (installing ? kDownloadShare : 1.0), tr("İndiriliyor…"));
            break;
        case UpdateProgress::Phase::Install:
            setProgress(kDownloadShare + now.percent / 100 * (1 - kDownloadShare),
                        now.package.isEmpty() ? tr("Kuruluyor…")
                                              : tr("Kuruluyor: %1.").arg(now.package));
            break;
        }
        return;
    }

    m_poll.stop();
    if (state.startsWith(QLatin1String("done ")))
        setState(installing ? Installed : Idle);
    else
        setState(Failed, installing ? tr("Güncellemeler kurulamadı")
                                    : tr("Paket listesi indirilemedi"));
    refresh();
    emit finished();
}

} // namespace konsolossysmon
