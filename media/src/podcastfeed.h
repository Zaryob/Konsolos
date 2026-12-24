// Reading podcasts: the RSS feed of a show and the answer of Apple's podcast search.
// Pure functions, unit tested.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QVariantList>

namespace podcast {

struct Episode {
    QString id;             // the feed's guid, or the address when it has none
    QString title;
    QString url;
    QDateTime date;
    int seconds = 0;        // 0 when the feed does not tell

    bool operator==(const Episode &) const = default;
};

struct Feed {
    QString title;
    QString author;
    QList<Episode> episodes;        // newest first
};

// Episodes without sound are left out. A broken feed gives what could be read before the error.
Feed parseFeed(const QByteArray &xml);
// { feed, title, author, count } for every show that has a feed.
QVariantList parseSearch(const QByteArray &json);

// "1:02:03", "62:03" or "3723".
int parseDuration(const QString &text);
// "Thu, 24 Dec 2026 06:00:00 GMT" and its relatives.
QDateTime parseDate(const QString &text);

// The address of a feed from what was typed ("feed://…", "example.com/rss"); "" if it is not one.
QString feedAddress(const QString &typed);
// A file name for an episode: no separators or reserved characters, not too long.
QString fileName(const QString &text);

} // namespace podcast
