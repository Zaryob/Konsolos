#include "podcasts.h"

#include "web.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUrlQuery>
#include <QtConcurrentRun>

#include <algorithm>

namespace {

constexpr qint64 kLargestFeed = 40 * 1024 * 1024;
constexpr qint64 kKeepFree = 200 * 1024 * 1024;     // a download leaves this much of the disk
constexpr int kRefreshSeconds = 30 * 60;
constexpr int kWriteEveryMs = 60 * 1000;            // positions, while an episode plays

QString placePath(QStandardPaths::StandardLocation place)
{
    return QStandardPaths::writableLocation(place) + QStringLiteral("/konsolos/podcasts.json");
}

QByteArray toJson(const QJsonObject &object) { return QJsonDocument(object).toJson(QJsonDocument::Compact); }

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

} // namespace

Podcasts::Podcasts(QObject *parent)
    : QObject(parent)
    , m_server(qEnvironmentVariable("KONSOLOS_PODCAST_SERVER", QStringLiteral("https://itunes.apple.com")))
    , m_dataPath(placePath(QStandardPaths::GenericDataLocation))
    , m_statePath(placePath(QStandardPaths::GenericStateLocation))
    , m_folder(qEnvironmentVariable("KONSOLOS_PODCAST_DIR", QDir::homePath() + QStringLiteral("/Podcasts")))
{
    m_sinceWrite.start();
    load();
}

Podcasts::~Podcasts()
{
    flush();
    // The replies are children of m_net; nothing of them may reach us any more.
    for (QNetworkReply *reply : {m_reply.data(), m_refreshReply.data(), m_job.reply.data()}) {
        if (reply)
            reply->disconnect(this);
    }
    endJob();
}

// ---- lists for the screen

QVariantList Podcasts::shows() const
{
    QVariantList out;
    for (const Show &s : m_shows) {
        const auto fresh = std::count_if(s.episodes.begin(), s.episodes.end(), [&s](const podcast::Episode &e) {
            return e.date.isValid() && s.seen.isValid() && e.date > s.seen;
        });
        out.append(QVariantMap{{QStringLiteral("feed"), s.feed}, {QStringLiteral("title"), s.title},
                               {QStringLiteral("author"), s.author}, {QStringLiteral("count"), int(s.episodes.size())},
                               {QStringLiteral("fresh"), int(fresh)}});
    }
    return out;
}

QVariantMap Podcasts::show() const
{
    const Show *s = current();
    if (!s)
        return {};
    return {{QStringLiteral("feed"), s->feed}, {QStringLiteral("title"), s->title},
            {QStringLiteral("author"), s->author}, {QStringLiteral("followed"), followed(s->feed) != nullptr}};
}

QVariantList Podcasts::episodes() const
{
    QVariantList out;
    const Show *s = current();
    if (!s)
        return out;
    out.reserve(s->episodes.size());
    for (const podcast::Episode &e : s->episodes)
        out.append(QVariantMap{{QStringLiteral("key"), keyOf(s->feed, e.id)}, {QStringLiteral("title"), e.title},
                               {QStringLiteral("date"), e.date}, {QStringLiteral("seconds"), e.seconds}});
    return out;
}

const Podcasts::Show *Podcasts::followed(const QString &feed) const
{
    for (const Show &s : m_shows) {
        if (s.feed == feed)
            return &s;
    }
    return nullptr;
}

Podcasts::Show *Podcasts::followed(const QString &feed)
{
    return const_cast<Show *>(std::as_const(*this).followed(feed));
}

const Podcasts::Show *Podcasts::current() const
{
    if (m_open.isEmpty())
        return nullptr;
    if (const Show *s = followed(m_open))
        return s;
    return m_preview.feed == m_open ? &m_preview : nullptr;
}

const podcast::Episode *Podcasts::find(const QString &key, const Show **show) const
{
    const QString feed = key.section(QLatin1Char('\n'), 0, 0);
    const QString id = key.section(QLatin1Char('\n'), 1);
    const Show *s = followed(feed);
    if (!s && m_preview.feed == feed)
        s = &m_preview;
    if (!s)
        return nullptr;
    for (const podcast::Episode &e : s->episodes) {
        if (e.id == id) {
            if (show)
                *show = s;
            return &e;
        }
    }
    return nullptr;
}

QDateTime Podcasts::newest(const Show &show)
{
    QDateTime date;
    for (const podcast::Episode &e : show.episodes) {
        if (e.date.isValid() && (!date.isValid() || e.date > date))
            date = e.date;
    }
    return date;
}

// ---- asking the internet

QNetworkReply *Podcasts::get(const QUrl &url, const std::function<void(QNetworkReply *)> &done,
                             const QByteArray &etag, const QByteArray &modified)
{
    QNetworkRequest request = web::request(url);
    if (!etag.isEmpty())
        request.setRawHeader("If-None-Match", etag);
    if (!modified.isEmpty())
        request.setRawHeader("If-Modified-Since", modified);
    QNetworkReply *reply = m_net.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > kLargestFeed)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        done(reply);
    });
    return reply;
}

// Forgets the question that is on its way; its answer is not used.
void Podcasts::drop()
{
    ++m_question;
    if (m_reply) {
        QNetworkReply *old = m_reply;
        m_reply.clear();
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }
    m_reading = false;
    emit loadingChanged();
}

void Podcasts::search(const QString &words)
{
    const QString text = words.simplified();
    if (text.isEmpty()) {
        clearSearch();
        return;
    }
    const QString feed = podcast::feedAddress(text);
    if (!feed.isEmpty()) {
        openShow(feed);
        return;
    }
    drop();
    setError(QString());
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("media"), QStringLiteral("podcast"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("40"));
    if (const QString country = web::countryCode(); !country.isEmpty())
        q.addQueryItem(QStringLiteral("country"), country);
    // Encoded here, or a "+" would arrive as a space.
    q.addQueryItem(QStringLiteral("term"), QString::fromLatin1(QUrl::toPercentEncoding(text)));
    QUrl url(m_server + QStringLiteral("/search"));
    url.setQuery(q);
    m_reply = get(url, [this, text](QNetworkReply *reply) {
        m_reply.clear();
        emit loadingChanged();
        if (reply->error() != QNetworkReply::NoError) {
            qWarning("podcasts: %s", qPrintable(reply->errorString()));
            setError(tr("Arama yapılamadı. İnternet bağlantısını kontrol et."));
            return;
        }
        m_query = text;
        m_results = podcast::parseSearch(reply->readAll());
        emit resultsChanged();
    });
    emit loadingChanged();
}

void Podcasts::clearSearch()
{
    drop();
    setError(QString());
    if (m_query.isEmpty() && m_results.isEmpty())
        return;
    m_query.clear();
    m_results.clear();
    emit resultsChanged();
}

void Podcasts::openShow(const QString &feed)
{
    drop();
    setError(QString());
    if (Show *s = followed(feed)) {
        m_open = feed;
        const QDateTime last = newest(*s);
        if (last != s->seen) {
            s->seen = last;
            save();
            emit showsChanged();
        }
        emit showChanged();
        emit episodesChanged();
        return;
    }
    if (m_preview.feed == feed && !m_preview.episodes.isEmpty()) {
        m_open = feed;
        emit showChanged();
        emit episodesChanged();
        return;
    }
    fetchPreview(feed);
}

void Podcasts::fetchPreview(const QString &feed)
{
    m_reply = get(QUrl(feed), [this, feed](QNetworkReply *reply) {
        m_reply.clear();
        if (reply->error() != QNetworkReply::NoError) {
            emit loadingChanged();
            qWarning("podcasts: %s", qPrintable(reply->errorString()));
            setError(tr("Podcast açılamadı. Adresi ve internet bağlantısını kontrol et."));
            return;
        }
        // A long feed takes a while to read, and this thread draws the whole screen.
        setReading(true);
        const int question = m_question;
        const QByteArray etag = reply->rawHeader("ETag"), modified = reply->rawHeader("Last-Modified");
        QtConcurrent::run(podcast::parseFeed, reply->readAll())
            .then(this, [this, feed, question, etag, modified](const podcast::Feed &fresh) {
                if (question != m_question)
                    return;
                setReading(false);
                if (fresh.episodes.isEmpty()) {
                    setError(tr("Bu adreste dinlenecek bir podcast yok."));
                    return;
                }
                m_preview = Show();
                m_preview.feed = feed;
                m_preview.title = fresh.title.isEmpty() ? QUrl(feed).host() : fresh.title;
                m_preview.author = fresh.author;
                m_preview.episodes = fresh.episodes;
                m_preview.etag = etag;
                m_preview.modified = modified;
                m_preview.checked = QDateTime::currentDateTimeUtc();
                m_open = feed;
                emit showChanged();
                emit episodesChanged();
            });
    });
    emit loadingChanged();
}

void Podcasts::closeShow()
{
    drop();
    setError(QString());
    if (m_open.isEmpty())
        return;
    m_open.clear();
    emit showChanged();
    emit episodesChanged();
}

// ---- shows the user follows

bool Podcasts::follows(const QString &feed) const { return followed(feed) != nullptr; }

void Podcasts::follow(const QString &feed)
{
    if (followed(feed) || m_preview.feed != feed)
        return;
    Show s = m_preview;
    s.seen = newest(s);
    m_shows.append(s);
    std::sort(m_shows.begin(), m_shows.end(), [](const Show &a, const Show &b) {
        return a.title.localeAwareCompare(b.title) < 0;
    });
    save();
    emit showsChanged();
    emit showChanged();
    bump();
}

int Podcasts::downloadCount(const QString &feed) const
{
    const Show *s = followed(feed);
    return s ? int(s->files.size()) : 0;
}

void Podcasts::unfollow(const QString &feed)
{
    Show *s = followed(feed);
    if (!s)
        return;
    const QString start = keyOf(feed, QString());
    m_waiting.removeIf([&start](const QString &key) { return key.startsWith(start); });
    if (m_job.key.startsWith(start))
        cancelDownload(m_job.key);
    for (const QString &file : std::as_const(s->files)) {
        QFile::remove(file);
        QDir().rmdir(QFileInfo(file).path());       // only when it is empty
    }
    m_progress.removeIf([&start](const auto &it) { return it.key().startsWith(start); });
    m_unwritten = true;
    // The list on the screen stays as it was.
    m_preview = *s;
    m_preview.files.clear();
    m_shows.removeIf([&feed](const Show &x) { return x.feed == feed; });
    save();
    flush();
    emit showsChanged();
    emit showChanged();
    bump();
}

void Podcasts::refresh()
{
    if (m_refreshReply || !m_toRefresh.isEmpty())
        return;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    for (const Show &s : std::as_const(m_shows)) {
        // A clock that was wrong before the network came up must not stop the checks.
        if (!s.checked.isValid() || s.checked > now || s.checked.secsTo(now) >= kRefreshSeconds)
            m_toRefresh.append(s.feed);
    }
    refreshNext();
}

void Podcasts::refreshNext()
{
    const Show *s = nullptr;
    while (!s && !m_toRefresh.isEmpty())
        s = followed(m_toRefresh.takeFirst());
    if (!s)
        return;
    const QString feed = s->feed;
    m_refreshReply = get(QUrl(feed), [this, feed](QNetworkReply *reply) {
        m_refreshReply.clear();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            // Without a connection the others would fail as well; the next visit tries again.
            qWarning("podcasts: %s", qPrintable(reply->errorString()));
            if (status == 0)
                m_toRefresh.clear();
            refreshNext();
            return;
        }
        const QByteArray etag = reply->rawHeader("ETag"), modified = reply->rawHeader("Last-Modified");
        const QByteArray body = status == 304 ? QByteArray() : reply->readAll();
        QtConcurrent::run(podcast::parseFeed, body)
            .then(this, [this, feed, etag, modified](const podcast::Feed &fresh) {
                if (Show *s = followed(feed)) {
                    s->checked = QDateTime::currentDateTimeUtc();
                    if (!fresh.episodes.isEmpty()) {
                        const auto before = s->episodes;
                        merge(*s, fresh);
                        s->etag = etag;
                        s->modified = modified;
                        // What arrives while the list is open is seen at once.
                        if (m_open == feed)
                            s->seen = newest(*s);
                        if (s->episodes != before) {
                            emit showsChanged();
                            if (m_open == feed)
                                emit episodesChanged();
                        }
                    }
                    save();
                }
                refreshNext();
            });
    }, s->etag, s->modified);
}

void Podcasts::merge(Show &show, const podcast::Feed &fresh)
{
    QList<podcast::Episode> episodes = fresh.episodes;
    // An episode that left the feed stays as long as it is on the device.
    for (const podcast::Episode &old : std::as_const(show.episodes)) {
        const bool listed = std::any_of(fresh.episodes.begin(), fresh.episodes.end(),
                                        [&old](const podcast::Episode &e) { return e.id == old.id; });
        if (!listed && show.files.contains(old.id))
            episodes.append(old);
    }
    show.episodes = episodes;
    if (!fresh.title.isEmpty())
        show.title = fresh.title;
    show.author = fresh.author;
}

// ---- one episode

QVariantMap Podcasts::state(const QString &key, int revision) const
{
    Q_UNUSED(revision)
    const Progress p = m_progress.value(key);
    const Show *s = followed(key.section(QLatin1Char('\n'), 0, 0));
    const QString file = s ? s->files.value(key.section(QLatin1Char('\n'), 1)) : QString();
    return {{QStringLiteral("position"), p.position}, {QStringLiteral("seconds"), p.duration},
            {QStringLiteral("done"), p.done},
            {QStringLiteral("file"), !file.isEmpty() && QFileInfo::exists(file) ? file : QString()},
            {QStringLiteral("waiting"), m_waiting.contains(key)}};
}

QVariantMap Podcasts::playItem(const QString &key) const
{
    const Show *show = nullptr;
    const podcast::Episode *e = find(key, &show);
    if (!e)
        return {};
    const QVariantMap now = state(key);
    const QString file = now.value(QStringLiteral("file")).toString();
    return {{QStringLiteral("kind"), QStringLiteral("podcast")}, {QStringLiteral("id"), key},
            {QStringLiteral("url"), file.isEmpty() ? e->url : file}, {QStringLiteral("title"), e->title},
            {QStringLiteral("subtitle"), show->title},
            {QStringLiteral("position"), now.value(QStringLiteral("position"))}};
}

void Podcasts::savePosition(const QString &key, double position, double duration)
{
    // Only for the shows that are followed; the others are forgotten when they are closed.
    if (position <= 0 || !followed(key.section(QLatin1Char('\n'), 0, 0)))
        return;
    Progress &p = m_progress[key];
    if (duration > 0)
        p.duration = duration;
    // The last words are often credits: near the end it counts as heard, and starts over.
    const bool end = duration > 0 && position >= duration - std::min(30.0, duration * 0.05);
    const bool finished = end && !p.done;
    p.position = end ? 0 : position;
    p.done = p.done || end;
    m_unwritten = true;
    if (finished || m_sinceWrite.elapsed() >= kWriteEveryMs)
        flush();
    bump();
}

void Podcasts::flush()
{
    if (!m_unwritten)
        return;
    QJsonObject root;
    for (auto it = m_progress.cbegin(); it != m_progress.cend(); ++it) {
        QJsonObject o{{QStringLiteral("position"), it->position}, {QStringLiteral("seconds"), it->duration}};
        if (it->done)
            o.insert(QStringLiteral("done"), true);
        root.insert(it.key(), o);
    }
    if (write(m_statePath, toJson(root)))
        m_unwritten = false;
    m_sinceWrite.restart();
}

// ---- downloads, one at a time

void Podcasts::download(const QString &key)
{
    const Show *show = nullptr;
    if (!find(key, &show) || show == &m_preview || key == m_job.key || m_waiting.contains(key)
        || !state(key).value(QStringLiteral("file")).toString().isEmpty())
        return;
    setError(QString());
    m_waiting.append(key);
    bump();
    startNextDownload();
}

void Podcasts::startNextDownload()
{
    if (!m_job.key.isEmpty())
        return;
    const Show *show = nullptr;
    const podcast::Episode *e = nullptr;
    QString key;
    while (!e && !m_waiting.isEmpty()) {
        key = m_waiting.takeFirst();
        e = find(key, &show);
    }
    if (!e)
        return;

    const QString folder = m_folder + QLatin1Char('/') + podcast::fileName(show->title);
    QString suffix = QFileInfo(QUrl(e->url).path()).suffix().toLower();
    if (suffix.isEmpty() || suffix.size() > 4)
        suffix = QStringLiteral("mp3");
    const QString date = e->date.isValid() ? e->date.toLocalTime().toString(QStringLiteral("yyyy-MM-dd ")) : QString();
    const QString base = folder + QLatin1Char('/') + date + podcast::fileName(e->title);
    QString path = base + QLatin1Char('.') + suffix;
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QStringLiteral("%1 (%2).%3").arg(base).arg(n).arg(suffix);

    m_job.key = key;
    m_job.path = path;
    m_job.file = new QFile(path + QStringLiteral(".part"));
    if (!QDir().mkpath(folder) || !m_job.file->open(QIODevice::WriteOnly)) {
        qWarning("podcasts: cannot write %s", qPrintable(path));
        endJob();
        m_waiting.clear();
        setError(tr("Bölüm kaydedilemedi: klasöre yazılamıyor."));
        bump();
        return;
    }

    QNetworkReply *reply = m_net.get(web::request(QUrl(e->url)));
    m_job.reply = reply;
    connect(reply, &QNetworkReply::metaDataChanged, this, [this, reply] {
        const qint64 size = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        const qint64 room = QStorageInfo(QFileInfo(m_job.path).path()).bytesAvailable();
        if (room >= 0 && room - size < kKeepFree) {
            setError(tr("Bölüm indirilemedi: diskte yer yok."));
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        const QByteArray part = reply->readAll();
        if (m_job.file->write(part) != part.size()) {
            setError(tr("Bölüm indirilemedi: diskte yer yok."));
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        const int before = int(downloadProgress() * 100);
        m_job.received = received;
        m_job.total = total;
        if (int(downloadProgress() * 100) != before)
            emit downloadProgressChanged();
    });
    connect(reply, &QNetworkReply::finished, this, &Podcasts::finishDownload);
    emit downloadProgressChanged();
    bump();
}

void Podcasts::finishDownload()
{
    QNetworkReply *reply = m_job.reply;
    if (!reply)
        return;
    const QString type = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    // A page where the sound should be: the sign-in page of a hotel network, for example.
    const bool page = type.startsWith(QLatin1String("text/"), Qt::CaseInsensitive);
    const QString id = m_job.key.section(QLatin1Char('\n'), 1);
    Show *show = followed(m_job.key.section(QLatin1Char('\n'), 0, 0));

    if (reply->error() == QNetworkReply::NoError && !page && show && m_job.file->size() > 0
        && m_job.file->flush()) {
        m_job.file->close();
        if (m_job.file->rename(m_job.path)) {
            show->files.insert(id, m_job.path);
            save();
        } else {
            setError(tr("Bölüm kaydedilemedi: klasöre yazılamıyor."));
        }
    } else if (m_error.isEmpty()) {
        qWarning("podcasts: %s", qPrintable(reply->errorString()));
        setError(tr("Bölüm indirilemedi. İnternet bağlantısını kontrol et."));
    }
    endJob();
    bump();
    startNextDownload();
}

// Lets go of the current download; a file that is not whole is deleted.
void Podcasts::endJob()
{
    if (m_job.reply) {
        m_job.reply->disconnect(this);
        m_job.reply->abort();
        m_job.reply->deleteLater();
    }
    if (m_job.file) {
        m_job.file->close();
        if (m_job.file->fileName().endsWith(QLatin1String(".part")))
            m_job.file->remove();
        delete m_job.file;
        QDir().rmdir(QFileInfo(m_job.path).path());
    }
    m_job = Job();
}

void Podcasts::cancelDownload(const QString &key)
{
    if (m_waiting.removeAll(key) > 0) {
        bump();
        return;
    }
    if (key.isEmpty() || key != m_job.key)
        return;
    endJob();
    bump();
    startNextDownload();
}

void Podcasts::removeDownload(const QString &key)
{
    Show *s = followed(key.section(QLatin1Char('\n'), 0, 0));
    if (!s)
        return;
    const QString file = s->files.take(key.section(QLatin1Char('\n'), 1));
    if (file.isEmpty())
        return;
    if (QFileInfo::exists(file) && !QFile::remove(file))
        qWarning("podcasts: cannot delete %s", qPrintable(file));
    QDir().rmdir(QFileInfo(file).path());
    save();
    bump();
}

// ---- disk

void Podcasts::load()
{
    const QJsonArray shows = readJson(m_dataPath).value(QLatin1String("shows")).toArray();
    for (const QJsonValue &value : shows) {
        const QJsonObject o = value.toObject();
        Show s;
        s.feed = o.value(QLatin1String("feed")).toString();
        s.title = o.value(QLatin1String("title")).toString();
        if (!web::isWebAddress(s.feed) || followed(s.feed))
            continue;
        s.author = o.value(QLatin1String("author")).toString();
        s.checked = QDateTime::fromString(o.value(QLatin1String("checked")).toString(), Qt::ISODate);
        s.seen = QDateTime::fromString(o.value(QLatin1String("seen")).toString(), Qt::ISODate);
        s.etag = o.value(QLatin1String("etag")).toString().toLatin1();
        s.modified = o.value(QLatin1String("modified")).toString().toLatin1();
        const QJsonArray episodes = o.value(QLatin1String("episodes")).toArray();
        for (const QJsonValue &v : episodes) {
            const QJsonObject eo = v.toObject();
            podcast::Episode e;
            e.id = eo.value(QLatin1String("id")).toString();
            e.title = eo.value(QLatin1String("title")).toString();
            e.url = eo.value(QLatin1String("url")).toString();
            e.date = QDateTime::fromString(eo.value(QLatin1String("date")).toString(), Qt::ISODate);
            e.seconds = eo.value(QLatin1String("seconds")).toInt();
            const QString file = eo.value(QLatin1String("file")).toString();
            if (!file.isEmpty())
                s.files.insert(e.id, file);
            s.episodes.append(e);
        }
        m_shows.append(s);
    }
    const QJsonObject progress = readJson(m_statePath);
    for (auto it = progress.begin(); it != progress.end(); ++it) {
        const QJsonObject o = it->toObject();
        m_progress.insert(it.key(), {o.value(QLatin1String("position")).toDouble(),
                                     o.value(QLatin1String("seconds")).toDouble(),
                                     o.value(QLatin1String("done")).toBool()});
    }
}

void Podcasts::save()
{
    QJsonArray shows;
    for (const Show &s : std::as_const(m_shows)) {
        QJsonArray episodes;
        for (const podcast::Episode &e : s.episodes) {
            QJsonObject o{{QStringLiteral("id"), e.id}, {QStringLiteral("title"), e.title},
                          {QStringLiteral("url"), e.url}, {QStringLiteral("seconds"), e.seconds}};
            if (e.date.isValid())
                o.insert(QStringLiteral("date"), e.date.toString(Qt::ISODate));
            if (const QString file = s.files.value(e.id); !file.isEmpty())
                o.insert(QStringLiteral("file"), file);
            episodes.append(o);
        }
        shows.append(QJsonObject{{QStringLiteral("feed"), s.feed}, {QStringLiteral("title"), s.title},
                                 {QStringLiteral("author"), s.author},
                                 {QStringLiteral("checked"), s.checked.toString(Qt::ISODate)},
                                 {QStringLiteral("seen"), s.seen.toString(Qt::ISODate)},
                                 {QStringLiteral("etag"), QString::fromLatin1(s.etag)},
                                 {QStringLiteral("modified"), QString::fromLatin1(s.modified)},
                                 {QStringLiteral("episodes"), episodes}});
    }
    write(m_dataPath, toJson(QJsonObject{{QStringLiteral("shows"), shows}}));
}

bool Podcasts::write(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit())
        return true;
    qWarning("podcasts: cannot write %s", qPrintable(path));
    setError(tr("Podcast listesi kaydedilemedi."));
    return false;
}

void Podcasts::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void Podcasts::setReading(bool reading)
{
    m_reading = reading;
    emit loadingChanged();
}

void Podcasts::bump()
{
    ++m_revision;
    emit revisionChanged();
}
