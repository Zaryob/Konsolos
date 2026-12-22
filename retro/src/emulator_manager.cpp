#include "emulator_manager.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QVariantMap>

#include <csignal>
#include <unistd.h>

namespace {

// The same set as "konsolos-emulator install basic".
const QStringList &basicFolders()
{
    static const QStringList folders{
        QStringLiteral("nes"), QStringLiteral("snes"), QStringLiteral("gb"),
        QStringLiteral("gbc"), QStringLiteral("gba"), QStringLiteral("md"),
        QStringLiteral("psx")};
    return folders;
}

QString toolPath()
{
    const QString asked = qEnvironmentVariable("KONSOLOS_EMULATOR_TOOL");
    if (!asked.isEmpty())
        return QFileInfo(asked).isExecutable() ? asked : QString();
    const QString beside =
        QCoreApplication::applicationDirPath() + QStringLiteral("/konsolos-emulator");
    if (QFileInfo(beside).isExecutable())
        return beside;
    return QStandardPaths::findExecutable(QStringLiteral("konsolos-emulator"));
}

std::unique_ptr<QProcess> makeProcess()
{
    auto process = std::make_unique<QProcess>();
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // The tool refuses to touch cores while konsolos-retro runs; here it is the caller.
    env.insert(QStringLiteral("KONSOLOS_FROM_RETRO"), QStringLiteral("1"));
    process->setProcessEnvironment(env);
    process->setStandardInputFile(QProcess::nullDevice());
    // Its own process group, so stopping it also stops curl and the compilers.
    process->setChildProcessModifier([] { ::setsid(); });
    return process;
}

void stopGroup(QProcess *process)
{
    if (!process || process->state() == QProcess::NotRunning)
        return;
    if (process->state() == QProcess::Starting)
        process->waitForStarted(1000);
    const qint64 pid = process->processId();
    if (pid > 0)
        ::kill(-pid_t(pid), SIGTERM);
}

} // namespace

EmulatorManager::EmulatorManager(QObject *parent)
    : QObject(parent)
{
}

EmulatorManager::~EmulatorManager()
{
    for (QProcess *process : {m_list.get(), m_job.get()}) {
        if (!process)
            continue;
        process->disconnect(this);
        stopGroup(process);
        if (process->state() != QProcess::NotRunning)
            process->waitForFinished(2000);
    }
}

void EmulatorManager::refresh()
{
    if (m_list)
        return;
    const QString tool = toolPath();
    if (tool.isEmpty()) {
        m_toolFound = false;
        m_loaded = true;
        m_entries.clear();
        emit entriesChanged();
        return;
    }

    m_toolFound = true;
    m_list = makeProcess();
    QProcess *process = m_list.get();
    const auto done = [this, process] {
        if (m_list.get() != process)
            return;
        const QByteArray text = process->readAllStandardOutput();
        m_list.release()->deleteLater();
        parseCatalogue(text);
    };
    connect(process, &QProcess::finished, this, done);
    connect(process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done();
    });
    process->start(tool, {QStringLiteral("catalogue")});
}

void EmulatorManager::parseCatalogue(const QByteArray &text)
{
    QVariantList entries;
    const QStringList lines = QString::fromUtf8(text).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList fields = line.split(QLatin1Char('\t'));
        if (fields.size() < 7)
            continue;
        QVariantMap map;
        map.insert(QStringLiteral("core"), fields.at(0));
        map.insert(QStringLiteral("folders"), fields.at(1).split(QLatin1Char(',')));
        map.insert(QStringLiteral("name"),
                   fields.at(2).split(QLatin1Char(',')).join(QStringLiteral(" · ")));
        map.insert(QStringLiteral("sizeKb"), fields.at(3).toInt());
        map.insert(QStringLiteral("state"), fields.at(4));
        map.insert(QStringLiteral("fromSource"), fields.at(5) == QLatin1String("1"));
        map.insert(QStringLiteral("bios"),
                   fields.at(6) == QLatin1String("-") ? QString() : fields.at(6));
        entries.append(map);
    }
    m_entries = entries;
    m_loaded = true;
    emit entriesChanged();
}

QVariantMap EmulatorManager::entryFor(const QString &core) const
{
    for (const QVariant &entry : m_entries) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("core")).toString() == core)
            return map;
    }
    return {};
}

// Only what is missing: "--yes install basic" would overwrite cores installed by hand.
QStringList EmulatorManager::basicTargets() const
{
    QStringList targets;
    for (const QVariant &entry : m_entries) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("state")).toString() != QLatin1String("available"))
            continue;
        const QStringList folders = map.value(QStringLiteral("folders")).toStringList();
        for (const QString &folder : folders) {
            if (basicFolders().contains(folder)) {
                targets += folders;
                break;
            }
        }
    }
    return targets;
}

bool EmulatorManager::install(const QString &core)
{
    const QVariantMap entry = entryFor(core);
    if (entry.value(QStringLiteral("state")).toString() != QLatin1String("available"))
        return false;
    const QStringList folders = entry.value(QStringLiteral("folders")).toStringList();
    const QString parent = QFileInfo(m_gamesDir).fileName();
    QStringList places;
    for (const QString &folder : folders)
        places.append(parent.isEmpty() ? folder : parent + QLatin1Char('/') + folder);
    return start(QStringList{QStringLiteral("--yes"), QStringLiteral("install")} + folders, {core},
                 tr("%1 kuruldu. Oyunları %2 klasörüne koyun.")
                     .arg(entry.value(QStringLiteral("name")).toString(), places.join(QStringLiteral(", "))));
}

bool EmulatorManager::installBasic()
{
    const QStringList targets = basicTargets();
    if (targets.isEmpty())
        return false;
    QStringList cores;
    for (const QVariant &value : std::as_const(m_entries)) {
        const QVariantMap map = value.toMap();
        if (targets.contains(map.value(QStringLiteral("folders")).toStringList().constFirst()))
            cores.append(map.value(QStringLiteral("core")).toString());
    }
    return start(QStringList{QStringLiteral("--yes"), QStringLiteral("install")} + targets, cores,
                 tr("Temel sistemler kuruldu."));
}

bool EmulatorManager::remove(const QString &core)
{
    const QVariantMap entry = entryFor(core);
    if (entry.value(QStringLiteral("state")).toString() != QLatin1String("installed"))
        return false;
    return start(QStringList{QStringLiteral("--yes"), QStringLiteral("remove")}
                     + entry.value(QStringLiteral("folders")).toStringList(),
                 {core}, tr("%1 kaldırıldı.").arg(entry.value(QStringLiteral("name")).toString()));
}

void EmulatorManager::cancel()
{
    if (!m_job)
        return;
    m_cancelled = true;
    stopGroup(m_job.get());
}

bool EmulatorManager::start(const QStringList &args, const QStringList &cores,
                            const QString &doneText)
{
    const QString tool = toolPath();
    if (m_job || tool.isEmpty())
        return false;

    m_out.clear();
    m_err.clear();
    m_cancelled = false;
    m_activeCores = cores;
    m_doneText = doneText;
    m_activity.clear();
    m_job = makeProcess();
    QProcess *process = m_job.get();
    connect(process, &QProcess::readyReadStandardOutput, this, &EmulatorManager::readOutput);
    connect(process, &QProcess::readyReadStandardError, this, &EmulatorManager::readOutput);
    connect(process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        jobFinished(status == QProcess::NormalExit && code == 0);
    });
    connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            jobFinished(false);
    });
    emit busyChanged();
    emit activityChanged();
    process->start(tool, args);
    return true;
}

// The last line written so far, for example "[2/6] SNES · snes9x downloading…".
void EmulatorManager::readOutput()
{
    if (!m_job)
        return;
    m_out += m_job->readAllStandardOutput();
    m_err += m_job->readAllStandardError();
    const QStringList lines = QString::fromUtf8(m_out).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    const QString last = lines.isEmpty() ? QString() : lines.constLast().trimmed();
    if (last == m_activity)
        return;
    m_activity = last;
    emit activityChanged();
}

void EmulatorManager::jobFinished(bool ok)
{
    if (!m_job)
        return;
    readOutput();
    const QString message = ok ? m_doneText
                               : m_cancelled ? tr("Durduruldu.") : failureText();
    m_job.release()->deleteLater();
    m_activeCores.clear();
    m_activity.clear();
    emit busyChanged();
    emit activityChanged();
    // Part of the work may be done even when it failed.
    emit coresChanged();
    refresh();
    emit finished(ok, message);
}

QString EmulatorManager::failureText() const
{
    // curl: 6 = name not resolved, 7 = could not connect, 28 = timed out.
    for (const char *code : {"curl: (6)", "curl: (7)", "curl: (28)"}) {
        if (m_err.contains(code))
            return tr("İndirilemedi. İnternet bağlantısını denetleyin.");
    }
    const QStringList lines = QString::fromUtf8(m_err).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (!line.startsWith(QLatin1String("curl:")))
            return line.trimmed();
    }
    return tr("İşlem tamamlanamadı.");
}
