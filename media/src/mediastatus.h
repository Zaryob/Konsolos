// App-wide media state the shell reacts to: while a video plays the
// assistant stays asleep (software decoding needs the CPU).
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

class MediaStatus : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool videoPlaying READ videoPlaying NOTIFY videoPlayingChanged)

public:
    static MediaStatus *instance();
    static MediaStatus *create(QQmlEngine *, QJSEngine *);

    bool videoPlaying() const { return m_videoPlaying; }
    void setVideoPlaying(bool on);

    // Folder listed in the video section: KONSOLOS_VIDEO_DIR or ~/Videos.
    Q_INVOKABLE static QString videosFolder();
    // Video files under a folder (recursively), newest first.
    Q_INVOKABLE static QVariantList listVideos(const QString &folder);

signals:
    void videoPlayingChanged();

private:
    MediaStatus() = default;
    bool m_videoPlaying = false;
};
