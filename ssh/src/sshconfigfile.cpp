#include "sshconfigfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include <algorithm>

namespace {

constexpr int kMaxIncludeDepth = 8;

// Splits a line by the wildcard and space rules; handles quotes and # comments.
QStringList tokenizeLine(const QString &line)
{
    QStringList out;
    QString current;
    bool have = false;
    bool quoted = false;

    for (const QChar ch : line) {
        if (quoted) {
            if (ch == QLatin1Char('"')) {
                quoted = false;
            } else {
                current.append(ch);
                have = true;
            }
            continue;
        }
        if (ch == QLatin1Char('#')) {
            // A comment starts only at the beginning of a word.
            if (!have) {
                break;
            }
            current.append(ch);
            have = true;
            continue;
        }
        if (ch == QLatin1Char('"')) {
            quoted = true;
            have = true;
            continue;
        }
        if (ch.isSpace()) {
            if (have) {
                out.append(current);
                current.clear();
                have = false;
            }
            continue;
        }
        if (ch == QLatin1Char('=')) {
            if (out.isEmpty()) {
                if (have) {
                    out.append(current);
                    current.clear();
                    have = false;
                }
                continue;
            }
            if (!have) {
                // The separator in "Key = value".
                continue;
            }
            current.append(ch);
            have = true;
            continue;
        }
        current.append(ch);
        have = true;
    }

    if (have) {
        out.append(current);
    }
    return out;
}

// Returns the raw text after the keyword, without the separator in front and the spaces at the end.
QString rawValueAfterKeyword(const QString &line)
{
    qsizetype i = 0;
    const qsizetype n = line.size();
    while (i < n && line.at(i).isSpace()) {
        ++i;
    }
    while (i < n && !line.at(i).isSpace() && line.at(i) != QLatin1Char('=')) {
        ++i;
    }
    while (i < n && (line.at(i).isSpace() || line.at(i) == QLatin1Char('='))) {
        ++i;
    }
    QString value = line.mid(i);
    while (!value.isEmpty() && value.back().isSpace()) {
        value.chop(1);
    }
    return value;
}

// Returns the contents if the value is a single double-quoted group, otherwise the raw text.
QString decodeQuoted(const QString &text)
{
    QString value = text;
    while (!value.isEmpty() && value.back().isSpace()) {
        value.chop(1);
    }
    if (value.size() < 2 || !value.startsWith(QLatin1Char('"'))) {
        return value;
    }
    const qsizetype close = value.indexOf(QLatin1Char('"'), 1);
    if (close < 0 || close != value.size() - 1) {
        return value;
    }
    return value.mid(1, close - 1);
}

// Puts a path value that contains spaces in double quotes.
QString quoteIfNeeded(const QString &value)
{
    for (const QChar ch : value) {
        if (ch.isSpace()) {
            return QLatin1Char('"') + value + QLatin1Char('"');
        }
    }
    return value;
}

bool parseBool(const QString &value)
{
    const QString text = value.trimmed().toLower();
    return text == QLatin1String("yes") || text == QLatin1String("true")
        || text == QLatin1String("force") || text == QLatin1String("auto")
        || text == QLatin1String("on");
}

bool isNone(const QString &value)
{
    return value.trimmed().compare(QLatin1String("none"), Qt::CaseInsensitive) == 0;
}

QStringList expandInclude(const QString &pattern, const QString &baseDir)
{
    QString path = pattern.trimmed();
    if (path.isEmpty()) {
        return {};
    }

    if (path.startsWith(QLatin1String("~/"))) {
        path = QDir::homePath() + path.mid(1);
    } else if (path == QLatin1String("~")) {
        path = QDir::homePath();
    } else if (!QDir::isAbsolutePath(path)) {
        path = baseDir + QLatin1Char('/') + path;
    }
    path = QDir::cleanPath(path);

    const bool glob = path.contains(QLatin1Char('*'))
        || path.contains(QLatin1Char('?'))
        || path.contains(QLatin1Char('['));
    if (!glob) {
        return QFileInfo::exists(path) ? QStringList{path} : QStringList{};
    }

    const QFileInfo info(path);
    const QDir dir(info.absolutePath());
    QStringList names = dir.entryList({info.fileName()}, QDir::Files | QDir::Hidden, QDir::NoSort);
    std::sort(names.begin(), names.end());

    QStringList out;
    out.reserve(names.size());
    for (const QString &name : names) {
        out.append(dir.absoluteFilePath(name));
    }
    return out;
}

void applyKeyword(SshEntry &entry, const QString &keyword, const QString &value)
{
    if (keyword == QLatin1String("hostname")) {
        entry.hostName = value;
    } else if (keyword == QLatin1String("user")) {
        entry.user = value;
    } else if (keyword == QLatin1String("port")) {
        bool ok = false;
        const int port = value.toInt(&ok);
        if (ok && port >= 1 && port <= 65535) {
            entry.port = port;
        }
    } else if (keyword == QLatin1String("identityfile")) {
        entry.identityFile = value;
    } else if (keyword == QLatin1String("identitiesonly")) {
        entry.identitiesOnly = parseBool(value);
    } else if (keyword == QLatin1String("identityagent")) {
        entry.identityAgent = isNone(value) ? QString() : value;
    } else if (keyword == QLatin1String("proxyjump")) {
        entry.proxyJump = isNone(value) ? QString() : value;
    } else if (keyword == QLatin1String("localforward")) {
        if (!value.isEmpty()) {
            entry.localForwards.append(value);
        }
    } else if (keyword == QLatin1String("remotecommand")) {
        entry.remoteCommand = value;
    } else if (keyword == QLatin1String("requesttty")) {
        entry.requestTty = parseBool(value);
    }
}

void parseInto(const QString &text, const QString &sourcePath, int depth,
               QSet<QString> &visited, QList<SshEntry> &out)
{
    const QString baseDir = QFileInfo(sourcePath).absolutePath();
    const QStringList lines = text.split(QLatin1Char('\n'));

    QList<SshEntry> block;
    bool skipping = false;

    const auto flush = [&out, &block] {
        for (const SshEntry &entry : block) {
            out.append(entry);
        }
        block.clear();
    };

    for (const QString &line : lines) {
        const QStringList tokens = tokenizeLine(line);
        if (tokens.isEmpty()) {
            continue;
        }

        const QString keyword = tokens.first().toLower();
        const QStringList args = tokens.mid(1);
        QString value = args.join(QLatin1Char(' '));

        if (keyword == QLatin1String("host")) {
            flush();
            skipping = false;

            bool plain = !args.isEmpty();
            for (const QString &pattern : args) {
                if (!SshConfigFile::isPlainAlias(pattern)) {
                    plain = false;
                    break;
                }
            }
            if (!plain) {
                skipping = true;
                continue;
            }
            for (const QString &pattern : args) {
                SshEntry entry;
                entry.alias = pattern;
                entry.source = sourcePath;
                block.append(entry);
            }
            continue;
        }

        if (keyword == QLatin1String("match")) {
            flush();
            skipping = true;
            continue;
        }

        if (keyword == QLatin1String("include")) {
            if (skipping || depth >= kMaxIncludeDepth) {
                continue;
            }
            for (const QString &pattern : args) {
                const QStringList files = expandInclude(pattern, baseDir);
                for (const QString &file : files) {
                    const QFileInfo info(file);
                    const QString canonical = info.canonicalFilePath();
                    const QString key = canonical.isEmpty() ? info.absoluteFilePath() : canonical;
                    if (visited.contains(key)) {
                        continue;
                    }
                    visited.insert(key);

                    QFile included(file);
                    if (!included.open(QIODevice::ReadOnly)) {
                        continue;
                    }
                    const QString content = QString::fromUtf8(included.readAll());
                    included.close();
                    parseInto(content, info.absoluteFilePath(), depth + 1, visited, out);
                }
            }
            continue;
        }

        if (skipping || block.isEmpty()) {
            continue;
        }

        if (keyword == QLatin1String("identityfile")
            || keyword == QLatin1String("identityagent")
            || keyword == QLatin1String("remotecommand")) {
            // For paths and free text take the rest of the line as it is; unquote it.
            value = decodeQuoted(rawValueAfterKeyword(line));
        }

        for (SshEntry &entry : block) {
            applyKeyword(entry, keyword, value);
        }
    }

    flush();
}

} // namespace

namespace SshConfigFile {

bool isPlainAlias(const QString &pattern)
{
    if (pattern.isEmpty()) {
        return false;
    }
    if (pattern.contains(QLatin1Char('*')) || pattern.contains(QLatin1Char('?'))
        || pattern.contains(QLatin1Char('!'))) {
        return false;
    }
    for (const QChar ch : pattern) {
        if (ch.isSpace()) {
            return false;
        }
    }
    return pattern != QLatin1String("none");
}

QList<SshEntry> parse(const QString &text, const QString &sourcePath)
{
    QList<SshEntry> out;
    if (text.isEmpty()) {
        return out;
    }

    const QFileInfo info(sourcePath);
    const QString canonical = info.canonicalFilePath();
    QSet<QString> visited;
    visited.insert(canonical.isEmpty() ? info.absoluteFilePath() : canonical);

    parseInto(text, info.absoluteFilePath(), 0, visited, out);
    return out;
}

QString serialize(const QList<SshEntry> &entries)
{
    QString out;
    out += QStringLiteral("# Managed by Konsolos; do not edit by hand.\n");

    for (const SshEntry &entry : entries) {
        const QString alias = entry.alias.trimmed();
        if (alias.isEmpty()) {
            continue;
        }
        out += QLatin1Char('\n');
        out += QStringLiteral("Host ") + alias + QLatin1Char('\n');
        if (!entry.hostName.isEmpty()) {
            out += QStringLiteral("    HostName ") + entry.hostName + QLatin1Char('\n');
        }
        if (!entry.user.isEmpty()) {
            out += QStringLiteral("    User ") + entry.user + QLatin1Char('\n');
        }
        if (entry.port > 0 && entry.port != 22) {
            out += QStringLiteral("    Port ") + QString::number(entry.port) + QLatin1Char('\n');
        }
        if (!entry.identityFile.isEmpty()) {
            out += QStringLiteral("    IdentityFile ") + quoteIfNeeded(entry.identityFile)
                + QLatin1Char('\n');
        }
        if (entry.identitiesOnly) {
            out += QStringLiteral("    IdentitiesOnly yes\n");
        }
        if (!entry.identityAgent.isEmpty()) {
            out += QStringLiteral("    IdentityAgent ") + quoteIfNeeded(entry.identityAgent)
                + QLatin1Char('\n');
        }
        if (!entry.proxyJump.isEmpty()) {
            out += QStringLiteral("    ProxyJump ") + entry.proxyJump + QLatin1Char('\n');
        }
        for (const QString &forward : entry.localForwards) {
            if (!forward.isEmpty()) {
                out += QStringLiteral("    LocalForward ") + forward + QLatin1Char('\n');
            }
        }
        if (!entry.remoteCommand.isEmpty()) {
            // Free text is the rest of the line; quotes are kept as they are.
            out += QStringLiteral("    RemoteCommand ") + entry.remoteCommand + QLatin1Char('\n');
        }
        if (entry.requestTty) {
            out += QStringLiteral("    RequestTTY yes\n");
        }
    }

    return out;
}

} // namespace SshConfigFile
