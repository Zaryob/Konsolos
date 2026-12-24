#include "radiobrowser.h"

#include "web.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

namespace {
constexpr int kStations = 60;
constexpr qint64 kLargestAnswer = 4 * 1024 * 1024;
}

RadioBrowser::RadioBrowser(QObject *parent)
    : QObject(parent)
    , m_server(qEnvironmentVariable("KONSOLOS_RADIO_SERVER", QStringLiteral("https://all.api.radio-browser.info")))
    , m_path(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
             + QStringLiteral("/konsolos/radio.json"))
    , m_country(web::countryCode())
{
    load();
}

QString RadioBrowser::countryName() const { return web::countryName(m_country); }

// StreamTheWorld hands out a numbered server for one visit; the directory keeps
// that address and it answers 503 later. Its redirect address always works.
static QString lastingAddress(const QString &url)
{
    static const QRegularExpression numbered(
        QStringLiteral("^https?://\\d+\\.live\\.streamtheworld\\.com(?::\\d+)?/([\\w.-]+)$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = numbered.match(url);
    return m.hasMatch() ? QLatin1String("https://playerservices.streamtheworld.com/api/livestream-redirect/")
                              + m.captured(1)
                        : url;
}

QVariantList RadioBrowser::parseStations(const QByteArray &json)
{
    QVariantList out;
    QSet<QString> seen;
    const QJsonArray all = QJsonDocument::fromJson(json).array();
    for (const QJsonValue &value : all) {
        const QJsonObject o = value.toObject();
        QString url = o.value(QLatin1String("url_resolved")).toString().trimmed();
        if (url.isEmpty())
            url = o.value(QLatin1String("url")).toString().trimmed();
        url = lastingAddress(url);
        const QString id = o.value(QLatin1String("stationuuid")).toString();
        const QString name = web::plain(o.value(QLatin1String("name")).toString(), 80);
        if (id.isEmpty() || name.isEmpty() || !web::isWebAddress(url) || seen.contains(url))
            continue;
        seen.insert(url);
        // MPD reads HLS through ffmpeg, which wants this prefix.
        if (o.value(QLatin1String("hls")).toInt() == 1)
            url.prepend(QLatin1String("hls+"));
        const QString codec = web::plain(o.value(QLatin1String("codec")).toString(), 12);
        out.append(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("url"), url},
            {QStringLiteral("tags"), web::plain(o.value(QLatin1String("tags")).toString()
                                                    .replace(QLatin1Char(','), QLatin1String(", ")), 80)},
            {QStringLiteral("country"), web::plain(o.value(QLatin1String("country")).toString(), 40)},
            {QStringLiteral("codec"), codec == QLatin1String("UNKNOWN") ? QString() : codec},
            {QStringLiteral("bitrate"), qMax(0, o.value(QLatin1String("bitrate")).toInt())},
        });
    }
    return out;
}

void RadioBrowser::loadPopular()
{
    if (!m_popular.isEmpty() || m_reply)
        return;
    QUrlQuery q;
    if (!m_country.isEmpty())
        q.addQueryItem(QStringLiteral("countrycode"), m_country);
    ask(q, [this](const QVariantList &stations) {
        m_popular = stations;
        emit popularChanged();
    });
}

void RadioBrowser::search(const QString &words)
{
    const QString name = words.simplified();
    if (name.isEmpty()) {
        clearSearch();
        return;
    }
    QUrlQuery q;
    // The value is encoded here: QUrlQuery leaves "+" as it is, and the server reads it as a space.
    q.addQueryItem(QStringLiteral("name"), QString::fromLatin1(QUrl::toPercentEncoding(name)));
    ask(q, [this, name](const QVariantList &stations) {
        m_query = name;
        m_results = stations;
        emit resultsChanged();
    });
}

void RadioBrowser::clearSearch()
{
    drop();
    setError(QString());
    if (m_query.isEmpty() && m_results.isEmpty())
        return;
    m_query.clear();
    m_results.clear();
    emit resultsChanged();
}

// Only the newest question matters; the answer of an older one is not waited for.
void RadioBrowser::drop()
{
    if (!m_reply)
        return;
    QNetworkReply *old = m_reply;
    m_reply.clear();
    old->abort();
    emit loadingChanged();
}

void RadioBrowser::ask(QUrlQuery query, const std::function<void(const QVariantList &)> &done)
{
    drop();
    setError(QString());
    query.addQueryItem(QStringLiteral("hidebroken"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("order"), QStringLiteral("clickcount"));
    query.addQueryItem(QStringLiteral("reverse"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("limit"), QString::number(kStations));
    QUrl url(m_server + QStringLiteral("/json/stations/search"));
    url.setQuery(query);

    QNetworkReply *reply = m_net.get(web::request(url));
    m_reply = reply;
    emit loadingChanged();
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > kLargestAnswer)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        if (m_reply != reply)
            return;
        m_reply.clear();
        emit loadingChanged();
        if (reply->error() != QNetworkReply::NoError) {
            qWarning("radio: %s", qPrintable(reply->errorString()));
            setError(tr("İstasyon listesi alınamadı. İnternet bağlantısını kontrol et."));
            return;
        }
        done(parseStations(reply->readAll()));
    });
}

bool RadioBrowser::isFavorite(const QString &id) const
{
    for (const QVariant &v : m_favorites) {
        if (v.toMap().value(QStringLiteral("id")).toString() == id)
            return true;
    }
    return false;
}

void RadioBrowser::toggleFavorite(const QVariantMap &station)
{
    const QString id = station.value(QStringLiteral("id")).toString();
    if (id.isEmpty())
        return;
    const auto removed = m_favorites.removeIf([&id](const QVariant &v) {
        return v.toMap().value(QStringLiteral("id")).toString() == id;
    });
    if (removed == 0) {
        QVariantMap kept;
        for (const char *key : {"id", "name", "url", "tags", "country", "codec", "bitrate"})
            kept.insert(QLatin1String(key), station.value(QLatin1String(key)));
        m_favorites.append(kept);
    }
    save();
    emit favoritesChanged();
}

void RadioBrowser::load()
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray stations = QJsonDocument::fromJson(file.readAll()).object()
                                    .value(QLatin1String("favorites")).toArray();
    for (const QJsonValue &value : stations) {
        const QVariantMap station = value.toObject().toVariantMap();
        if (!station.value(QStringLiteral("id")).toString().isEmpty()
            && !station.value(QStringLiteral("url")).toString().isEmpty())
            m_favorites.append(station);
    }
}

void RadioBrowser::save()
{
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    const QJsonObject root{{QStringLiteral("favorites"), QJsonArray::fromVariantList(m_favorites)}};
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson()) < 0 || !file.commit()) {
        qWarning("radio: cannot write %s", qPrintable(m_path));
        setError(tr("Favoriler kaydedilemedi."));
    }
}

void RadioBrowser::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}
