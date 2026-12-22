// Safety check before running "git status" in someone else's folder.
//
// Git runs some commands from a repository's own configuration by itself:
// core.fsmonitor, filter.*.clean and submodule settings. Merely opening a folder
// from a USB drive or an archive must not trigger them.
#pragma once

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace konsolos {

// Goes before the "status" command.
inline QStringList gitSafeOptions()
{
    return {QStringLiteral("-c"), QStringLiteral("core.fsmonitor=false"),
            QStringLiteral("-c"), QStringLiteral("core.hooksPath=/dev/null"),
            QStringLiteral("--no-optional-locks")};
}

// False if the repository's settings contain a section that can run commands.
// gitDir: the .git directory (or the worktree directory).
inline bool gitConfigIsHarmless(const QString &gitDir)
{
    QString common = gitDir;
    QFile link(gitDir + QStringLiteral("/commondir"));
    if (link.open(QIODevice::ReadOnly)) {
        const QString target = QFile::decodeName(link.readAll().trimmed());
        common = QDir::isAbsolutePath(target) ? target : QDir(gitDir).filePath(target);
    }

    const QStringList files = {common + QStringLiteral("/config"),
                               gitDir + QStringLiteral("/config.worktree"),
                               common + QStringLiteral("/config.worktree")};
    for (const QString &path : files) {
        QFile file(path);
        if (!file.exists())
            continue;
        if (!file.open(QIODevice::ReadOnly))
            return false;
        const QByteArray text = file.read(256 * 1024).toLower();
        if (!file.atEnd())
            return false;   // unexpectedly large configuration file
        // A section header can be anywhere on a line: "[core] x=1 [filter "a"]".
        if (text.contains("[filter") || text.contains("[include"))
            return false;
    }
    return true;
}

// Looks for .git from the given folder upwards; returns empty if there is none.
inline QString findGitDir(const QString &path)
{
    QDir dir(path);
    for (int depth = 0; depth < 64; ++depth) {
        const QString candidate = dir.filePath(QStringLiteral(".git"));
        const QFileInfo info(candidate);
        if (info.isDir())
            return candidate;
        if (info.isFile()) {
            QFile file(candidate);
            if (!file.open(QIODevice::ReadOnly))
                return {};
            const QByteArray line = file.readLine(4096).trimmed();
            if (!line.startsWith("gitdir:"))
                return {};
            const QString target = QFile::decodeName(line.mid(7).trimmed());
            return QDir::isAbsolutePath(target) ? target : dir.filePath(target);
        }
        if (dir.isRoot() || !dir.cdUp())
            break;
    }
    return {};
}

} // namespace konsolos
