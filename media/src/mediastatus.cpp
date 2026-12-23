#include "mediastatus.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>
#include <QQmlEngine>
#include <QStandardPaths>

#include <algorithm>

MediaStatus *MediaStatus::instance()
{
    static MediaStatus *s = new MediaStatus;
    return s;
}

MediaStatus *MediaStatus::create(QQmlEngine *, QJSEngine *)
{
    MediaStatus *s = instance();
    QQmlEngine::setObjectOwnership(s, QQmlEngine::CppOwnership);
    return s;
}

void MediaStatus::setVideoPlaying(bool on)
{
    if (m_videoPlaying == on)
        return;
    m_videoPlaying = on;
    emit videoPlayingChanged();
}

bool MediaStatus::pausePlayback()
{
    if (!m_videoPlaying && !m_musicPlaying)
        return false;
    emit pauseRequested();
    return true;
}

QString MediaStatus::videosFolder()
{
    const QByteArray env = qgetenv("KONSOLOS_VIDEO_DIR");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);
    return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
}

QVariantList MediaStatus::listVideos(const QString &folder)
{
    static const QStringList filters{QStringLiteral("*.mkv"), QStringLiteral("*.mp4"), QStringLiteral("*.webm"),
                                     QStringLiteral("*.mov"), QStringLiteral("*.avi"), QStringLiteral("*.m4v")};
    QList<QFileInfo> files;
    QDirIterator it(folder, filters, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext() && files.size() < 500)
        files << QFileInfo(it.next());
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() > b.lastModified();
    });
    QVariantList out;
    for (const QFileInfo &f : files) {
        out << QVariantMap{{QStringLiteral("path"), f.absoluteFilePath()},
                           {QStringLiteral("name"), f.fileName()},
                           {QStringLiteral("size"), f.size()}};
    }
    return out;
}
