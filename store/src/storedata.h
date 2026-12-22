#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace konsolosstore {

struct StoreItem
{
    QString package;
    QString name;
    QString summary;
    QString description;    // simple HTML of the catalogue; empty for the rest
    QString category;       // games, internet, media, office, development, graphics,
                            // education, utilities, system; empty: only found by searching
    QString iconPath;
    QString desktopId;      // foo.desktop
    QString command;        // terminal command of a pick
    bool pick = false;
    bool graphical = false; // opens a window of its own
    bool launchable = true;
};

// "package - summary" lines of "apt-cache search ."
QHash<QString, QString> parseSearch(const QString &output);

// data/picks.json; name and summary come from the package list.
QList<StoreItem> parsePicks(const QByteArray &json, const QHash<QString, QString> &summaries);

// Packages whose state is "installed", from "${db:Status-Abbrev}\t${Package}\n" lines.
QSet<QString> parseInstalled(const QString &output);

// Our category for the freedesktop.org categories of an app.
QString categoryFor(const QStringList &categories);

struct PackageDetails
{
    QString version;
    QString description;     // plain text, paragraphs separated by empty lines
    QString homepage;
    qint64 installedSize = 0;    // bytes
};

// The first record of "apt-cache show".
PackageDetails parseShow(const QString &output);

struct DownloadSize
{
    qint64 bytes = 0;
    int packages = 0;
};

// "apt-get -qq --print-uris install"
DownloadSize parseUris(const QString &output);

// Packages other than name that "apt-get -s remove name" would remove.
QStringList parseAlsoRemoved(const QString &output, const QString &name);

struct DesktopEntry
{
    QString exec;       // without the %f, %U... fields
    bool terminal = false;
};

DesktopEntry parseDesktopEntry(const QString &text);

// The program of a package without a .desktop file, from "dpkg -L"; empty if there is no
// clear one.
QString programFrom(const QString &fileList, const QString &package);

// Where term is found decides the order; 0 means not found.
int searchScore(const StoreItem &item, const QString &term);

} // namespace konsolosstore
