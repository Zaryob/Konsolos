// Pure helpers for MPD's text protocol: quoting arguments and turning
// "key: value" responses into maps and song lists. Unit tested.
#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace mpd {

using Pairs = QList<QPair<QString, QString>>;

// Quotes one argument: "a b" with backslash-escaped quotes and backslashes.
QByteArray quote(const QString &arg);
// "cmd arg1 arg2\n" with every argument quoted.
QByteArray command(const QString &name, const QStringList &args = {});

// Splits a complete response (without the final OK line) into pairs.
Pairs parsePairs(const QByteArray &body);
// The last value for each key (status, currentsong, stats).
QVariantMap toMap(const Pairs &pairs);
// Gives a song without tags a Title, and an Artist if the file is named "Artist - Title".
void fillNames(QVariantMap &song);
// Songs from playlistinfo / find: a new song starts at every "file" key.
QVariantList toSongs(const Pairs &pairs);
// Groups from "list album group albumartist group date": a new entry starts at
// every "Album" key and takes the latest group values seen before it.
QVariantList toAlbums(const Pairs &pairs);
// The songs that have no album tag, from "find album \"\"".
QVariantList toLooseSongs(const Pairs &pairs);

// "ACK [50@0] {play} No such song" → "No such song".
QString ackMessage(const QByteArray &line);

// "44100:16:2" → "44,1 kHz · 16 bit" (sample rate and depth for the screen).
QString formatAudio(const QString &audioFormat);

} // namespace mpd
