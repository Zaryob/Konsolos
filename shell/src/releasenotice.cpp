#include "releasenotice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

QString firstLine(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine(100)).trimmed() : QString();
}

QString defaultNotice()
{
    return qEnvironmentVariable("KONSOLOS_UPDATE_NOTICE", QStringLiteral("/run/konsolos/update"));
}

} // namespace

ReleaseNotice::ReleaseNotice(QObject *parent)
    : ReleaseNotice(defaultNotice(), QDir::homePath() + QStringLiteral("/.local/state/konsolos/update-seen"), parent)
{
}

ReleaseNotice::ReleaseNotice(const QString &noticeFile, const QString &seenFile, QObject *parent)
    : QObject(parent), m_noticeFile(noticeFile), m_seenFile(seenFile)
{
    m_watcher.addPath(QFileInfo(noticeFile).absolutePath());
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &ReleaseNotice::read);
    // Later: whoever made the object connects to its signals first.
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ReleaseNotice::read);
    m_timer.start(0);
}

void ReleaseNotice::read()
{
    static const QRegularExpression valid(QStringLiteral("^[0-9][0-9A-Za-z.+~-]*$"));
    QString version = firstLine(m_noticeFile);
    if (!valid.match(version).hasMatch())
        version.clear();
    if (version == m_version)
        return;
    m_version = version;
    emit versionChanged();

    if (version.isEmpty() || firstLine(m_seenFile) == version)
        return;
    QDir().mkpath(QFileInfo(m_seenFile).absolutePath());
    QFile seen(m_seenFile);
    if (seen.open(QIODevice::WriteOnly))
        seen.write(version.toUtf8() + '\n');
    emit released(version);
}
