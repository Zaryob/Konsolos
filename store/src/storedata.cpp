#include "storedata.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace konsolosstore {

QHash<QString, QString> parseSearch(const QString &output)
{
    QHash<QString, QString> summaries;
    const auto lines = QStringView(output).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    summaries.reserve(lines.size());
    for (const QStringView line : lines) {
        const qsizetype dash = line.indexOf(QLatin1String(" - "));
        if (dash > 0)
            summaries.insert(line.left(dash).toString(), line.mid(dash + 3).toString());
    }
    return summaries;
}

QList<StoreItem> parsePicks(const QByteArray &json, const QHash<QString, QString> &summaries)
{
    QList<StoreItem> items;
    const QJsonArray picks = QJsonDocument::fromJson(json).object().value(QLatin1String("picks")).toArray();
    for (const QJsonValue &value : picks) {
        const QJsonObject pick = value.toObject();
        StoreItem item;
        item.package = pick.value(QLatin1String("package")).toString();
        const auto summary = summaries.constFind(item.package);
        if (item.package.isEmpty() || summary == summaries.cend())
            continue;    // not in the package sources of this device
        item.name = item.package;
        item.summary = *summary;
        item.category = pick.value(QLatin1String("category")).toString();
        item.command = pick.value(QLatin1String("command")).toString(item.package);
        item.launchable = pick.value(QLatin1String("launch")).toBool(true);
        item.pick = true;
        items.append(item);
    }
    return items;
}

QSet<QString> parseInstalled(const QString &output)
{
    QSet<QString> installed;
    const auto lines = QStringView(output).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QStringView line : lines) {
        const qsizetype tab = line.indexOf(QLatin1Char('\t'));
        // "ii " or "hi ": the second letter is the state.
        if (tab >= 2 && line.at(1) == QLatin1Char('i'))
            installed.insert(line.mid(tab + 1).toString());
    }
    return installed;
}

QString categoryFor(const QStringList &categories)
{
    // The first match wins: a game is a game even if it is also "Education".
    static const std::pair<const char *, const char *> map[] = {
        {"Game", "games"},          {"Development", "development"}, {"Office", "office"},
        {"Graphics", "graphics"},   {"AudioVideo", "media"},        {"Audio", "media"},
        {"Video", "media"},         {"Network", "internet"},        {"Education", "education"},
        {"Science", "education"},   {"System", "system"},           {"Settings", "system"},
        {"Utility", "utilities"}};
    for (const auto &[theirs, ours] : map) {
        if (categories.contains(QLatin1String(theirs)))
            return QLatin1String(ours);
    }
    return QStringLiteral("utilities");
}

PackageDetails parseShow(const QString &output)
{
    PackageDetails details;
    bool inDescription = false;
    const QStringList lines = output.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.isEmpty())
            break;    // the next version of the package
        if (line.startsWith(QLatin1Char(' '))) {
            if (!inDescription)
                continue;
            const QString text = line.mid(1);
            details.description += text == QLatin1String(".") ? QStringLiteral("\n\n")
                : text.startsWith(QLatin1Char(' ')) ? QLatin1Char('\n') + text.trimmed()
                : (details.description.isEmpty() || details.description.endsWith(QLatin1Char('\n'))
                       ? text : QLatin1Char(' ') + text);
            continue;
        }
        const qsizetype colon = line.indexOf(QLatin1Char(':'));
        const QString key = line.left(colon);
        const QString value = line.mid(colon + 1).trimmed();
        inDescription = key == QLatin1String("Description")
            || (key.startsWith(QLatin1String("Description-")) && key != QLatin1String("Description-md5"));
        if (key == QLatin1String("Version"))
            details.version = value;
        else if (key == QLatin1String("Homepage"))
            details.homepage = value;
        else if (key == QLatin1String("Installed-Size"))
            details.installedSize = value.toLongLong() * 1024;
    }
    details.description = details.description.trimmed();
    return details;
}

DownloadSize parseUris(const QString &output)
{
    // 'http://…/foo.deb' foo.deb 612280 SHA256:…
    static const QRegularExpression pattern(QStringLiteral("^'[^']+' \\S+ (\\d+)"),
                                            QRegularExpression::MultilineOption);
    DownloadSize size;
    auto matches = pattern.globalMatch(output);
    while (matches.hasNext()) {
        size.bytes += matches.next().captured(1).toLongLong();
        ++size.packages;
    }
    return size;
}

QStringList parseAlsoRemoved(const QString &output, const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral("^Remv (\\S+)"),
                                            QRegularExpression::MultilineOption);
    QStringList others;
    auto matches = pattern.globalMatch(output);
    while (matches.hasNext()) {
        const QString package = matches.next().captured(1);
        if (package != name)
            others.append(package);
    }
    return others;
}

DesktopEntry parseDesktopEntry(const QString &text)
{
    DesktopEntry entry;
    bool inMain = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inMain = line == QLatin1String("[Desktop Entry]");
        } else if (inMain && line.startsWith(QLatin1String("Exec="))) {
            static const QRegularExpression fields(QStringLiteral("\\s*(--\\s+)?\"?%[a-zA-Z]\"?"));
            entry.exec = line.mid(5).remove(fields).trimmed();
        } else if (inMain && line.startsWith(QLatin1String("Terminal="))) {
            entry.terminal = line.mid(9).compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
        }
    }
    return entry;
}

QString programFrom(const QString &fileList, const QString &package)
{
    static const QRegularExpression pattern(QStringLiteral("^/usr/(?:bin|games)/([^/\\n]+)$"),
                                            QRegularExpression::MultilineOption);
    QStringList programs;
    auto matches = pattern.globalMatch(fileList);
    while (matches.hasNext())
        programs.append(matches.next().captured(1));
    if (programs.contains(package))
        return package;
    return programs.size() == 1 ? programs.first() : QString();
}

int searchScore(const StoreItem &item, const QString &term)
{
    int score = 0;
    if (item.package == term || item.name.compare(term, Qt::CaseInsensitive) == 0)
        score = 100;
    else if (item.name.startsWith(term, Qt::CaseInsensitive) || item.package.startsWith(term))
        score = 80;
    else if (item.name.contains(term, Qt::CaseInsensitive) || item.package.contains(term))
        score = 60;
    else if (item.summary.contains(term, Qt::CaseInsensitive))
        score = 40;
    else if (const QStringList words = term.split(QLatin1Char(' '), Qt::SkipEmptyParts); words.size() > 1) {
        // "photo organizer" also finds "organizer for photos and videos".
        const bool all = std::all_of(words.cbegin(), words.cend(), [&item](const QString &word) {
            return item.name.contains(word, Qt::CaseInsensitive) || item.summary.contains(word, Qt::CaseInsensitive);
        });
        score = all ? 30 : 0;
    }
    if (score == 0)
        return 0;
    if (!item.category.isEmpty())
        return score + 15;    // an app, not just a package
    // Parts of other programs come last.
    static const QRegularExpression parts(
        QStringLiteral("^(lib|gir1\\.|python3-|golang-|node-|ruby-|php|r-cran-|fonts-)"
                       "|-(dev|dbg|dbgsym|doc|data|common|perl|java|l10n)$"));
    return parts.match(item.package).hasMatch() ? score / 4 : score;
}

} // namespace konsolosstore
