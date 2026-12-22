#include "packagejob.h"

#include <QFile>
#include <QProcessEnvironment>
#include <QQmlEngine>
#include <QRegularExpression>

namespace {

constexpr int kPollMs = 400;
constexpr double kDownloadShare = 0.4;    // of the bar; the rest is installing
constexpr int kLogLines = 12;

QString lastLines(const QString &text, int count)
{
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    return lines.mid(qMax(qsizetype(0), lines.size() - count)).join(QLatin1Char('\n'));
}

} // namespace

PackageProgress parsePackageProgress(const QString &statusLines)
{
    // dlstatus:1:23.5:Retrieving file 1 of 3    pmstatus:libc6:45.1:Unpacking libc6 (arm64)
    static const QRegularExpression pattern(
        QStringLiteral("^(dlstatus|pmstatus):(.+?):(\\d+(?:\\.\\d+)?):"));
    const QStringList lines = statusLines.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (auto line = lines.crbegin(); line != lines.crend(); ++line) {
        const auto match = pattern.match(*line);
        if (!match.hasMatch())
            continue;
        PackageProgress progress;
        progress.percent = qBound(0.0, match.captured(3).toDouble(), 100.0);
        if (match.captured(1) == QLatin1String("dlstatus")) {
            progress.phase = PackageProgress::Phase::Download;
        } else {
            progress.phase = PackageProgress::Phase::Install;
            if (match.captured(2) != QLatin1String("dpkg-exec"))
                progress.package = match.captured(2).section(QLatin1Char(':'), 0, 0);
        }
        return progress;
    }
    return {};
}

PackageJob::PackageJob(QObject *parent)
    : QObject(parent)
    , m_helper(qEnvironmentVariable("KONSOLOS_PACKAGE_HELPER",
                                    QStringLiteral("/usr/lib/konsolos/konsolos-package")))
    , m_dir(qEnvironmentVariable("KONSOLOS_PACKAGE_STATE", QStringLiteral("/run/konsolos-package")))
{
    m_poll.setInterval(kPollMs);
    connect(&m_poll, &QTimer::timeout, this, &PackageJob::poll);

    // A job started before the shell closed may still be running: "running install foo".
    const QStringList state = readFile(QStringLiteral("state")).trimmed().split(QLatin1Char(' '));
    if (state.size() >= 2 && state.first() == QLatin1String("running")) {
        m_action = state.at(1);
        m_package = state.value(2);
        m_state = Running;
        m_poll.start();
    }
}

PackageJob::~PackageJob()
{
    // The process is a child of this object; it must not call back into it.
    if (m_sudo)
        m_sudo->disconnect(this);
}

PackageJob *PackageJob::instance()
{
    static PackageJob *job = new PackageJob;
    return job;
}

PackageJob *PackageJob::create(QQmlEngine *, QJSEngine *jsEngine)
{
    PackageJob *job = instance();
    if (jsEngine)
        QJSEngine::setObjectOwnership(job, QJSEngine::CppOwnership);
    return job;
}

QString PackageJob::readFile(const QString &name) const
{
    QFile file(m_dir + QLatin1Char('/') + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void PackageJob::setState(State state, const QString &error)
{
    m_state = state;
    m_error = error;
    m_log = state == Failed ? lastLines(readFile(QStringLiteral("log")), kLogLines) : QString();
    m_restartNeeded = QFile::exists(QStringLiteral("/run/reboot-required"));
    emit stateChanged();
}

void PackageJob::setProgress(double progress, const QString &step)
{
    if (qFuzzyCompare(m_progress + 2, progress + 2) && m_step == step)
        return;
    m_progress = progress;
    m_step = step;
    emit progressChanged();
}

bool PackageJob::run(const QString &action, const QString &package)
{
    if (busy() || m_sudo)
        return false;
    m_action = action;
    m_package = package;
    start();
    return true;
}

void PackageJob::submitPassword(const QString &password)
{
    if (m_state == Password && !password.isEmpty())
        start(password);
}

void PackageJob::cancelPassword()
{
    if (m_state == Password)
        setState(Idle);
}

void PackageJob::dismiss()
{
    if (m_state == Done || m_state == Failed)
        setState(Idle);
}

void PackageJob::start(const QString &password)
{
    if (m_sudo)
        return;
    setProgress(-1, QString());
    setState(Starting);

    const bool withPassword = !password.isEmpty();
    // -n: fail instead of asking. -S: read the password from standard input.
    QStringList arguments = withPassword
        ? QStringList{QStringLiteral("-S"), QStringLiteral("-k"), QStringLiteral("-p"), QString()}
        : QStringList{QStringLiteral("-n")};
    arguments << QStringLiteral("--") << m_helper << QStringLiteral("start") << m_action;
    if (!m_package.isEmpty())
        arguments << m_package;

    m_sudo = new QProcess(this);
    // The messages of sudo are read below; they must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));
    m_sudo->setProcessEnvironment(environment);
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

void PackageJob::started(int exitCode, const QString &errors, bool withPassword)
{
    if (exitCode == 0) {
        setState(Running);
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
        setState(Failed, tr("Bu kullanıcının paket kurma yetkisi yok"));
        return;
    }
    setState(Failed, lastLines(errors, 1));
}

void PackageJob::poll()
{
    const QString state = readFile(QStringLiteral("state")).trimmed();

    if (state.startsWith(QLatin1String("running "))) {
        const PackageProgress now = parsePackageProgress(readFile(QStringLiteral("progress")));
        // Only a check has nothing to do after the download, only a removal nothing before it.
        const double share = m_action == QLatin1String("check") ? 1.0
            : m_action == QLatin1String("remove") ? 0.0 : kDownloadShare;
        switch (now.phase) {
        case PackageProgress::Phase::None:
            setProgress(-1, tr("Hazırlanıyor…"));
            break;
        case PackageProgress::Phase::Download:
            setProgress(now.percent / 100 * share, tr("İndiriliyor…"));
            break;
        case PackageProgress::Phase::Install:
            setProgress(share + now.percent / 100 * (1 - share),
                        now.package.isEmpty() ? tr("Uygulanıyor…")
                                              : tr("Uygulanıyor: %1.").arg(now.package));
            break;
        }
        return;
    }

    m_poll.stop();
    const bool ok = state.startsWith(QLatin1String("done "));
    if (ok)
        setState(Done);
    else if (m_action == QLatin1String("check"))
        setState(Failed, tr("Paket listesi indirilemedi"));
    else if (m_action == QLatin1String("upgrade"))
        setState(Failed, tr("Güncellemeler kurulamadı"));
    else if (m_action == QLatin1String("remove"))
        setState(Failed, tr("%1 kaldırılamadı").arg(m_package));
    else
        setState(Failed, tr("%1 kurulamadı").arg(m_package));
    emit finished(m_action, m_package, ok);
}
