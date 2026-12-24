// What radio and podcasts share when they talk to the internet: how a request looks, which
// addresses are accepted, and how text from outside is cleaned before it is shown.
#pragma once

#include <QNetworkRequest>
#include <QString>
#include <QUrl>

namespace web {

// A request that says it comes from Konsolos and gives up when nothing arrives for a while.
QNetworkRequest request(const QUrl &url);

// Only http and https, and only with a host.
bool isWebAddress(const QString &address);

// One line of plain text: entities decoded, control characters and extra spaces removed.
QString plain(const QString &text, int maxLength = 200);

// Two letters, from the time zone; the language when the zone has no country. "" if unknown.
QString countryCode();
// The name of that country in the language of the interface.
QString countryName(const QString &code);

} // namespace web
