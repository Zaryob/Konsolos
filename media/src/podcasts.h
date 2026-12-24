// Podcasts: the shows the user follows, their episodes, how far each was heard, and the
// episodes kept on the device. New shows are found through Apple's directory or by the address
// of their feed. The sound itself is played by MPD.
//   ~/.local/share/konsolos/podcasts.json   shows, episodes, downloaded files
//   ~/.local/state/konsolos/podcasts.json   how far each episode was heard
//   ~/Podcasts/<show>/                      downloaded episodes (KONSOLOS_PODCAST_DIR)
#pragma once

#include "podcastfeed.h"

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

class Podcasts : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // { feed, title, author, count, fresh }; fresh: episodes newer than the last visit.
    Q_PROPERTY(QVariantList shows READ shows NOTIFY showsChanged)
    // The show whose episodes are listed: { feed, title, author, followed }, or empty.
    Q_PROPERTY(QVariantMap show READ show NOTIFY showChanged)
    // { key, title, date, seconds } of that show, newest first.
    Q_PROPERTY(QVariantList episodes READ episodes NOTIFY episodesChanged)
    // Shows found by the search: { feed, title, author, count }
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QString query READ query NOTIFY resultsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Goes up when state() of some episode is different.
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    // The episode that is being downloaded, and how much of it is here (0 to 1).
    Q_PROPERTY(QString downloading READ downloading NOTIFY revisionChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)

public:
    explicit Podcasts(QObject *parent = nullptr);
    ~Podcasts() override;

    QVariantList shows() const;
    QVariantMap show() const;
    QVariantList episodes() const;
    QVariantList results() const { return m_results; }
    QString query() const { return m_query; }
    bool loading() const { return !m_reply.isNull() || m_reading; }
    QString error() const { return m_error; }
    int revision() const { return m_revision; }
    QString downloading() const { return m_job.key; }
    double downloadProgress() const { return m_job.total > 0 ? double(m_job.received) / double(m_job.total) : 0; }

    // Looks for new episodes, at most every half hour.
    Q_INVOKABLE void refresh();
    // Words go to the directory; the address of a feed opens that show.
    Q_INVOKABLE void search(const QString &words);
    Q_INVOKABLE void clearSearch();

    Q_INVOKABLE void openShow(const QString &feed);
    Q_INVOKABLE void closeShow();
    Q_INVOKABLE bool follows(const QString &feed) const;
    Q_INVOKABLE void follow(const QString &feed);
    // Also deletes its downloaded episodes.
    Q_INVOKABLE void unfollow(const QString &feed);
    Q_INVOKABLE int downloadCount(const QString &feed) const;

    // { position, seconds, done, file, waiting } of an episode. The revision is not used; a
    // binding that names it is read again when something changed.
    Q_INVOKABLE QVariantMap state(const QString &key, int revision = 0) const;
    // What MusicPlayer::playStream wants.
    Q_INVOKABLE QVariantMap playItem(const QString &key) const;
    Q_INVOKABLE void savePosition(const QString &key, double position, double duration);
    // Writes the positions to disk now.
    Q_INVOKABLE void flush();

    Q_INVOKABLE void download(const QString &key);
    Q_INVOKABLE void cancelDownload(const QString &key);
    Q_INVOKABLE void removeDownload(const QString &key);

signals:
    void showsChanged();
    void showChanged();
    void episodesChanged();
    void resultsChanged();
    void loadingChanged();
    void errorChanged();
    void revisionChanged();
    void downloadProgressChanged();

private:
    struct Show {
        QString feed;
        QString title;
        QString author;
        QDateTime checked;
        QDateTime seen;             // newest episode at the last visit
        QByteArray etag;
        QByteArray modified;
        QList<podcast::Episode> episodes;
        QHash<QString, QString> files;      // episode id → downloaded file
    };
    struct Progress {
        double position = 0;
        double duration = 0;
        bool done = false;
    };
    struct Job {
        QString key;
        QPointer<QNetworkReply> reply;
        QFile *file = nullptr;
        QString path;
        qint64 received = 0;
        qint64 total = 0;
    };

    static QString keyOf(const QString &feed, const QString &id) { return feed + QLatin1Char('\n') + id; }
    Show *followed(const QString &feed);
    const Show *followed(const QString &feed) const;
    const Show *current() const;
    // The show and the episode of a key; null when they are gone.
    const podcast::Episode *find(const QString &key, const Show **show = nullptr) const;

    QNetworkReply *get(const QUrl &url, const std::function<void(QNetworkReply *)> &done,
                       const QByteArray &etag = {}, const QByteArray &modified = {});
    void drop();
    void fetchPreview(const QString &feed);
    void refreshNext();
    static void merge(Show &show, const podcast::Feed &fresh);
    static QDateTime newest(const Show &show);

    void startNextDownload();
    void finishDownload();
    void endJob();

    void setError(const QString &error);
    void setReading(bool reading);
    void bump();
    void load();
    void save();
    bool write(const QString &path, const QByteArray &data);

    QNetworkAccessManager m_net;
    QPointer<QNetworkReply> m_reply;            // what the user asked for
    QPointer<QNetworkReply> m_refreshReply;     // the feeds, in the background
    int m_question = 0;             // answers to an older question are thrown away
    bool m_reading = false;         // a feed is being parsed
    QString m_server;
    QString m_dataPath;
    QString m_statePath;
    QString m_folder;

    QList<Show> m_shows;
    Show m_preview;                 // an opened show that is not followed
    QString m_open;
    QStringList m_toRefresh;
    QVariantList m_results;
    QString m_query;
    QString m_error;

    QHash<QString, Progress> m_progress;
    QElapsedTimer m_sinceWrite;
    bool m_unwritten = false;
    int m_revision = 0;

    Job m_job;
    QStringList m_waiting;
};
