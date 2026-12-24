#include "web.h"

#include <QLocale>
#include <QTimeZone>

namespace web {

QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest r(url);
    // Radio Browser asks its clients for a name and a version; nothing else is sent.
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Konsolos/" KONSOLOS_VERSION));
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    r.setTransferTimeout(20000);
    return r;
}

bool isWebAddress(const QString &address)
{
    const QUrl url(address, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty()
           && (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"));
}

QString plain(const QString &text, int maxLength)
{
    QString out = text;
    // Feeds often escape twice, so an entity can be left after the XML is read.
    static const struct { const char *entity; const char *text; } entities[] = {
        {"&nbsp;", " "}, {"&quot;", "\""}, {"&#39;", "'"}, {"&#039;", "'"}, {"&apos;", "'"},
        {"&lt;", "<"}, {"&gt;", ">"}, {"&amp;", "&"},
    };
    if (out.contains(QLatin1Char('&'))) {
        for (const auto &e : entities)
            out.replace(QLatin1String(e.entity), QLatin1String(e.text));
    }
    for (QChar &c : out) {
        if (c.category() == QChar::Other_Control)
            c = QLatin1Char(' ');
    }
    out = out.simplified();
    if (out.size() > maxLength)
        out = out.left(maxLength - 1).trimmed() + QStringLiteral("…");
    return out;
}

QString countryCode()
{
    QLocale::Territory territory = QTimeZone::systemTimeZone().territory();
    if (territory == QLocale::AnyTerritory || territory == QLocale::World)
        territory = QLocale::system().territory();
    const QString code = QLocale::territoryToCode(territory);
    return code.size() == 2 ? code : QString();
}

QString countryName(const QString &code)
{
    const QLocale::Territory territory = QLocale::codeToTerritory(code);
    if (territory == QLocale::AnyTerritory)
        return {};
    // Qt has the name in the language of the interface only if that language is spoken there.
    const QLocale local(QLocale().language(), territory);
    if (local.territory() == territory)
        return local.nativeTerritoryName();
    return QLocale::territoryToString(territory);
}

} // namespace web
