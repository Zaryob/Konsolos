#include "mpdprotocol.h"

#include <QFileInfo>
#include <QLocale>
#include <QStringList>

namespace mpd {

QByteArray quote(const QString &arg)
{
    QByteArray out = "\"";
    for (const char c : arg.toUtf8()) {
        if (c == '"' || c == '\\')
            out += '\\';
        // A newline would end the command; MPD arguments never need one.
        out += (c == '\n' || c == '\r') ? ' ' : c;
    }
    out += '"';
    return out;
}

QByteArray command(const QString &name, const QStringList &args)
{
    QByteArray out = name.toUtf8();
    for (const QString &a : args)
        out += ' ' + quote(a);
    out += '\n';
    return out;
}

Pairs parsePairs(const QByteArray &body)
{
    Pairs out;
    for (const QByteArray &raw : body.split('\n')) {
        if (raw.isEmpty())
            continue;
        const int colon = raw.indexOf(": ");
        if (colon <= 0)
            continue;
        out.append({QString::fromUtf8(raw.left(colon)), QString::fromUtf8(raw.mid(colon + 2))});
    }
    return out;
}

QVariantMap toMap(const Pairs &pairs)
{
    QVariantMap m;
    for (const auto &p : pairs)
        m.insert(p.first, p.second);
    return m;
}

void fillNames(QVariantMap &song)
{
    const QString file = song.value(QStringLiteral("file")).toString();
    if (file.isEmpty() || !song.value(QStringLiteral("Title")).toString().isEmpty())
        return;
    // The last part of a web address is not the name of what plays.
    if (file.contains(QLatin1String("://")))
        return;
    QString title = QFileInfo(file).completeBaseName();
    // "Artist - Title.mp3"
    const int dash = title.indexOf(QLatin1String(" - "));
    if (song.value(QStringLiteral("Artist")).toString().isEmpty() && dash > 0 && dash + 3 < title.size()) {
        song.insert(QStringLiteral("Artist"), title.left(dash).trimmed());
        title = title.mid(dash + 3).trimmed();
    }
    song.insert(QStringLiteral("Title"), title);
}

QVariantList toSongs(const Pairs &pairs)
{
    QVariantList out;
    QVariantMap cur;
    for (const auto &p : pairs) {
        if (p.first == QLatin1String("file") && !cur.isEmpty()) {
            fillNames(cur);
            out.append(cur);
            cur.clear();
        }
        cur.insert(p.first, p.second);
    }
    if (!cur.isEmpty()) {
        fillNames(cur);
        out.append(cur);
    }
    return out;
}

QVariantList toAlbums(const Pairs &pairs)
{
    // Group keys come before the album they belong to.
    QVariantList out;
    QString artist, date;
    for (const auto &p : pairs) {
        if (p.first == QLatin1String("AlbumArtist") || p.first == QLatin1String("Artist")) {
            artist = p.second;
        } else if (p.first == QLatin1String("Date")) {
            date = p.second;
        } else if (p.first == QLatin1String("Album")) {
            if (p.second.isEmpty())
                continue;
            QVariantMap a;
            a.insert(QStringLiteral("album"), p.second);
            a.insert(QStringLiteral("artist"), artist);
            a.insert(QStringLiteral("date"), date.left(4));
            out.append(a);
        }
    }
    return out;
}

QVariantList toLooseSongs(const Pairs &pairs)
{
    QVariantList out;
    for (const QVariant &v : toSongs(pairs)) {
        const QVariantMap song = v.toMap();
        if (!song.value(QStringLiteral("file")).toString().isEmpty()
            && song.value(QStringLiteral("Album")).toString().isEmpty())
            out.append(song);
    }
    return out;
}

QString ackMessage(const QByteArray &line)
{
    const int close = line.indexOf('}');
    QByteArray msg = close >= 0 ? line.mid(close + 1) : line.mid(3);
    return QString::fromUtf8(msg.trimmed());
}

QString formatAudio(const QString &audioFormat)
{
    const QStringList parts = audioFormat.split(QLatin1Char(':'));
    if (parts.size() < 2)
        return {};
    bool ok = false;
    const double rate = parts.at(0).toDouble(&ok);
    if (!ok || rate <= 0)
        return {};
    QLocale l(QLocale::Turkish);
    QString text = l.toString(rate / 1000.0, 'f', rate == 44100 ? 1 : (int(rate) % 1000 ? 1 : 0))
                   + QStringLiteral(" kHz");
    const QString bits = parts.at(1);
    if (bits == QLatin1String("f"))
        text += QStringLiteral(" · float");
    else if (!bits.isEmpty() && bits != QLatin1String("*"))
        text += QStringLiteral(" · %1 bit").arg(bits);
    return text;
}

} // namespace mpd
