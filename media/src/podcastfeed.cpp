#include "podcastfeed.h"

#include "web.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>

namespace podcast {

namespace {

constexpr int kEpisodes = 500;

const QLatin1String kItunes("http://www.itunes.com/dtds/podcast-1.0.dtd");

bool isSound(const QString &type, const QString &url)
{
    if (type.startsWith(QLatin1String("audio/"), Qt::CaseInsensitive))
        return true;
    if (type.startsWith(QLatin1String("video/"), Qt::CaseInsensitive))
        return false;
    // Some feeds have no type, or a general one.
    static const QRegularExpression sound(QStringLiteral("\\.(mp3|m4a|aac|ogg|oga|opus|flac|wav)$"),
                                          QRegularExpression::CaseInsensitiveOption);
    return sound.match(QUrl(url).path()).hasMatch();
}

// Reads one <item>; the reader stands on its start.
Episode readItem(QXmlStreamReader &xml)
{
    Episode e;
    while (xml.readNextStartElement()) {
        const bool plainName = xml.namespaceUri().isEmpty();
        const bool itunes = xml.namespaceUri().compare(kItunes, Qt::CaseInsensitive) == 0;
        if (plainName && xml.name() == QLatin1String("title")) {
            e.title = web::plain(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        } else if (plainName && xml.name() == QLatin1String("guid")) {
            e.id = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
        } else if (plainName && xml.name() == QLatin1String("pubDate")) {
            e.date = parseDate(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        } else if (itunes && xml.name() == QLatin1String("duration")) {
            e.seconds = parseDuration(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        } else if (plainName && xml.name() == QLatin1String("enclosure")) {
            const QString url = xml.attributes().value(QLatin1String("url")).toString().trimmed();
            const QString type = xml.attributes().value(QLatin1String("type")).toString();
            if (e.url.isEmpty() && web::isWebAddress(url) && isSound(type, url))
                e.url = url;
            xml.skipCurrentElement();
        } else {
            xml.skipCurrentElement();
        }
    }
    if (e.id.isEmpty())
        e.id = e.url;
    if (e.title.isEmpty())
        e.title = QUrl(e.url).fileName();
    return e;
}

} // namespace

Feed parseFeed(const QByteArray &data)
{
    Feed feed;
    QXmlStreamReader xml(data);
    if (!xml.readNextStartElement() || xml.name() != QLatin1String("rss"))
        return feed;
    while (xml.readNextStartElement() && xml.name() != QLatin1String("channel"))
        xml.skipCurrentElement();

    QSet<QString> seen;
    while (xml.readNextStartElement()) {
        const bool plainName = xml.namespaceUri().isEmpty();
        const bool itunes = xml.namespaceUri().compare(kItunes, Qt::CaseInsensitive) == 0;
        if (plainName && xml.name() == QLatin1String("title")) {
            feed.title = web::plain(xml.readElementText(QXmlStreamReader::IncludeChildElements), 120);
        } else if (itunes && xml.name() == QLatin1String("author")) {
            feed.author = web::plain(xml.readElementText(QXmlStreamReader::IncludeChildElements), 120);
        } else if (plainName && xml.name() == QLatin1String("item")) {
            const Episode e = readItem(xml);
            if (!e.url.isEmpty() && !seen.contains(e.id)) {
                seen.insert(e.id);
                feed.episodes.append(e);
            }
        } else {
            xml.skipCurrentElement();
        }
    }
    // Nearly every feed is in this order already; the ones without dates stay as they are.
    std::stable_sort(feed.episodes.begin(), feed.episodes.end(), [](const Episode &a, const Episode &b) {
        return a.date.isValid() && b.date.isValid() && a.date > b.date;
    });
    if (feed.episodes.size() > kEpisodes)
        feed.episodes.resize(kEpisodes);
    return feed;
}

QVariantList parseSearch(const QByteArray &json)
{
    QVariantList out;
    const QJsonArray results = QJsonDocument::fromJson(json).object().value(QLatin1String("results")).toArray();
    for (const QJsonValue &value : results) {
        const QJsonObject o = value.toObject();
        const QString feed = o.value(QLatin1String("feedUrl")).toString();
        const QString title = web::plain(o.value(QLatin1String("collectionName")).toString(), 120);
        if (title.isEmpty() || !web::isWebAddress(feed))
            continue;
        out.append(QVariantMap{
            {QStringLiteral("feed"), feed},
            {QStringLiteral("title"), title},
            {QStringLiteral("author"), web::plain(o.value(QLatin1String("artistName")).toString(), 120)},
            {QStringLiteral("count"), o.value(QLatin1String("trackCount")).toInt()},
        });
    }
    return out;
}

int parseDuration(const QString &text)
{
    int seconds = 0;
    const QStringList parts = text.trimmed().split(QLatin1Char(':'));
    if (parts.size() > 3)
        return 0;
    for (const QString &part : parts) {
        bool ok = false;
        const double n = part.toDouble(&ok);
        if (!ok || n < 0 || n > 360000)
            return 0;
        seconds = seconds * 60 + int(n);
    }
    return seconds;
}

QDateTime parseDate(const QString &text)
{
    QString s = text.simplified();
    // Qt reads the zone as a number only.
    static const struct { const char *name; const char *offset; } zones[] = {
        {"GMT", "+0000"}, {"UTC", "+0000"}, {"UT", "+0000"}, {"Z", "+0000"},
        {"EST", "-0500"}, {"EDT", "-0400"}, {"CST", "-0600"}, {"CDT", "-0500"},
        {"MST", "-0700"}, {"MDT", "-0600"}, {"PST", "-0800"}, {"PDT", "-0700"},
    };
    for (const auto &z : zones) {
        if (s.endsWith(QLatin1Char(' ') + QLatin1String(z.name))) {
            s = s.left(s.size() - qsizetype(qstrlen(z.name))) + QLatin1String(z.offset);
            break;
        }
    }
    QDateTime date = QDateTime::fromString(s, Qt::RFC2822Date);
    if (!date.isValid())
        date = QDateTime::fromString(s, Qt::ISODate);
    return date.isValid() ? date.toUTC() : QDateTime();
}

QString feedAddress(const QString &typed)
{
    QString s = typed.trimmed();
    if (s.contains(QLatin1Char(' ')))
        return {};
    static const QRegularExpression scheme(QStringLiteral("^(feed|itpc|pcast|podcast)(://|:(?=https?:))"),
                                           QRegularExpression::CaseInsensitiveOption);
    const bool named = scheme.match(s).hasMatch();
    if (named)
        s.remove(scheme);
    // "example.com/rss", but not a word such as "history" or "Mr. X".
    static const QRegularExpression bare(QStringLiteral("^[^/:]+\\.[a-zA-Z]{2,}(:\\d+)?/"));
    if (!s.contains(QLatin1String("://")) && (named || bare.match(s).hasMatch()))
        s.prepend(QLatin1String("https://"));
    return web::isWebAddress(s) ? s : QString();
}

QString fileName(const QString &text)
{
    static const QRegularExpression reserved(QStringLiteral("[/\\\\:*?\"<>|\\x00-\\x1f]+"));
    QString name = text;
    name.replace(reserved, QStringLiteral(" "));
    name = name.simplified().left(80).trimmed();
    while (name.startsWith(QLatin1Char('.')))
        name.remove(0, 1);
    while (name.endsWith(QLatin1Char('.')))
        name.chop(1);
    // A file name is at most 255 bytes, and a letter can take four.
    while (name.toUtf8().size() > 200)
        name.chop(1);
    return name.trimmed().isEmpty() ? QStringLiteral("podcast") : name.trimmed();
}

} // namespace podcast
