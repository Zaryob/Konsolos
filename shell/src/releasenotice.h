#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <qqmlintegration.h>

// Tells once about each new version of Konsolos. /usr/lib/konsolos/konsolos-update-check,
// run daily by a systemd timer, writes the version to /run/konsolos/update.
class ReleaseNotice : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString version READ version NOTIFY versionChanged)

public:
    // The defaults are the files of the device; the test gives its own.
    explicit ReleaseNotice(QObject *parent = nullptr);
    ReleaseNotice(const QString &noticeFile, const QString &seenFile, QObject *parent = nullptr);

    QString version() const { return m_version; }   // empty: this is the newest one

signals:
    void versionChanged();
    void released(const QString &version);           // not told about before

private:
    void read();

    QString m_noticeFile;
    QString m_seenFile;
    QString m_version;
    QFileSystemWatcher m_watcher;
    QTimer m_timer;
};
