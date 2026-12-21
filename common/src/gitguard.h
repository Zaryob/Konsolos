// Yabancı bir klasörde "git status" çalıştırmadan önceki güvenlik denetimi.
//
// Git, deponun kendi ayar dosyasındaki bazı komutları kendiliğinden çalıştırır:
// core.fsmonitor, filter.*.clean ve alt modüllerin ayarları. USB bellekten ya da
// arşivden gelen bir klasörü yalnızca açmak bu komutları tetiklememeli.
#pragma once

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace konsolos {

// "status" komutundan önce verilir.
inline QStringList gitSafeOptions()
{
    return {QStringLiteral("-c"), QStringLiteral("core.fsmonitor=false"),
            QStringLiteral("-c"), QStringLiteral("core.hooksPath=/dev/null"),
            QStringLiteral("--no-optional-locks")};
}

// Deponun ayarları komut çalıştırabilecek bir bölüm içeriyorsa false.
// gitDir: .git dizini (ya da worktree dizini).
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
            return false;   // beklenmedik büyüklükte ayar dosyası
        // Bölüm başlığı satırın herhangi bir yerinde olabilir: "[core] x=1 [filter "a"]".
        if (text.contains("[filter") || text.contains("[include"))
            return false;
    }
    return true;
}

// Verilen klasörden yukarı doğru .git arar; bulamazsa boş döner.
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
