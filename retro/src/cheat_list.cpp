#include "cheat_list.h"

#include "savepaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>

#include <cstdio>

namespace konsolos {

namespace {

constexpr qint64 kMaxFile = 1024 * 1024;
constexpr int kMaxCheats = 500;

// Quotes end a value in the file, and there is no way to write one inside.
QString clean(QString text)
{
    text.replace(QLatin1Char('"'), QLatin1Char('\''));
    return text.simplified();
}

} // namespace

QList<Cheat> CheatList::parse(const QByteArray &text)
{
    static const QRegularExpression line(QStringLiteral(R"re(^\s*cheat(\d{1,4})_(\w+)\s*=\s*(?:"([^"]*)"|(\S*)))re"));
    QMap<int, Cheat> found;
    for (const QString &row : QString::fromUtf8(text).split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch match = line.match(row);
        if (!match.hasMatch())
            continue;
        const int index = match.captured(1).toInt();
        if (index >= kMaxCheats)
            continue;
        const QString key = match.captured(2);
        const QString value = match.captured(3).isEmpty() ? match.captured(4) : match.captured(3);
        Cheat &cheat = found[index];
        if (key == QLatin1String("desc"))
            cheat.name = value.simplified();
        else if (key == QLatin1String("code"))
            cheat.code = value.trimmed();
        else if (key == QLatin1String("enable"))
            cheat.on = value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 || value == QLatin1String("1");
        else
            cheat.rest.append({key, value});
    }
    QList<Cheat> cheats;
    for (const Cheat &cheat : std::as_const(found)) {
        // Some entries are carried out by RetroArch itself and have no code for the core.
        if (!cheat.code.isEmpty())
            cheats.append(cheat);
    }
    return cheats;
}

QByteArray CheatList::print(const QList<Cheat> &cheats)
{
    QString text = QStringLiteral("cheats = %1\n").arg(cheats.size());
    for (int i = 0; i < cheats.size(); ++i) {
        const Cheat &cheat = cheats[i];
        const QString key = QStringLiteral("cheat%1_").arg(i);
        text += QStringLiteral("\n%1desc = \"%2\"\n").arg(key, clean(cheat.name));
        text += QStringLiteral("%1code = \"%2\"\n").arg(key, clean(cheat.code));
        text += QStringLiteral("%1enable = %2\n").arg(key, cheat.on ? QStringLiteral("true") : QStringLiteral("false"));
        for (const auto &[name, value] : cheat.rest)
            text += QStringLiteral("%1%2 = \"%3\"\n").arg(key, name, value);
    }
    return text.toUtf8();
}

void CheatList::open(const QString &dataDir, const QString &system, const QString &title, const QString &gamePath)
{
    m_cheats.clear();
    m_path = dataDir + QStringLiteral("/cheats/") + (system.isEmpty() ? QString() : system + QLatin1Char('/'))
             + savepaths::safeName(title) + QStringLiteral(".cht");
    const QFileInfo game(gamePath);
    const QString beside = game.path() + QStringLiteral("/cheats/") + game.completeBaseName() + QStringLiteral(".cht");
    for (const QString &path : {m_path, gamePath.isEmpty() ? QString() : beside}) {
        QFile file(path);
        if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
            continue;
        m_cheats = parse(file.read(kMaxFile));
        return;
    }
}

int CheatList::active() const
{
    int n = 0;
    for (const Cheat &cheat : m_cheats)
        n += cheat.on;
    return n;
}

bool CheatList::add(const QString &name, const QString &code)
{
    // Written on paper a code often has its parts below each other or with commas between.
    static const QRegularExpression between(QStringLiteral(R"(\s*[,;+]\s*)"));
    QString parts = clean(code).toUpper();
    parts.replace(between, QStringLiteral("+"));
    while (parts.startsWith(QLatin1Char('+')))
        parts.remove(0, 1);
    while (parts.endsWith(QLatin1Char('+')))
        parts.chop(1);
    if (parts.isEmpty() || m_cheats.size() >= kMaxCheats)
        return false;
    Cheat cheat;
    cheat.name = clean(name).isEmpty() ? parts : clean(name);
    cheat.code = parts;
    cheat.on = true;
    QList<Cheat> next = m_cheats;
    next.append(cheat);
    return store(next);
}

bool CheatList::remove(int index)
{
    if (index < 0 || index >= m_cheats.size())
        return false;
    QList<Cheat> next = m_cheats;
    next.removeAt(index);
    return store(next);
}

bool CheatList::set(int index, bool on)
{
    if (index < 0 || index >= m_cheats.size() || m_cheats[index].on == on)
        return false;
    QList<Cheat> next = m_cheats;
    next[index].on = on;
    return store(next);
}

bool CheatList::store(const QList<Cheat> &next)
{
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly) || file.write(print(next)) < 0 || !file.commit()) {
        std::fprintf(stderr, "konsolos-retro: could not write %s\n", qPrintable(m_path));
        return false;
    }
    m_cheats = next;
    return true;
}

} // namespace konsolos
