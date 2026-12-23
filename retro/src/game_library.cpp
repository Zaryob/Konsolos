// Game library: scanning for cores, system folders and the list of games.
#include "game_library.h"
#include "atomic_file.h"
#include "paths.h"
#include "savepaths.h"

#include <QCollator>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace {

QString envValue(const char *name)
{
    const QByteArray raw = qgetenv(name);
    return raw.isEmpty() ? QString() : QString::fromUtf8(raw);
}

QString trimmedDir(QString path)
{
    while (path.size() > 1 && path.endsWith(QLatin1Char('/')))
        path.chop(1);
    return path;
}

// .info: key = "value"; quotes are optional, # starts a comment, empty lines are ignored.
QHash<QString, QString> readInfoFile(const QString &path)
{
    QHash<QString, QString> values;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return values;
    while (!file.atEnd()) {
        QString line = QString::fromUtf8(file.readLine());
        const int comment = line.indexOf(QLatin1Char('#'));
        if (comment >= 0)
            line.truncate(comment);
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq < 1)
            continue;
        const QString key = line.left(eq).trimmed();
        QString value = line.mid(eq + 1).trimmed();
        if (value.size() >= 2 && value.startsWith(QLatin1Char('"'))
            && value.endsWith(QLatin1Char('"')))
            value = value.mid(1, value.size() - 2);
        if (!key.isEmpty())
            values.insert(key, value);
    }
    return values;
}

// Files that a .cue or .m3u in the folder points to are not listed as separate
// games. Only plain file names match.
QSet<QString> hiddenNames(const QDir &dir, const QStringList &names)
{
    constexpr qint64 kMaxIndex = 64 * 1024;
    QSet<QString> hidden;

    auto readHead = [](const QString &path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return QString();
        return QString::fromUtf8(file.read(kMaxIndex));
    };
    auto plain = [](const QString &raw) {
        const QString name = raw.trimmed();
        if (name.isEmpty())
            return QString();
        if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')))
            return QString();
        if (name.contains(QStringLiteral("..")))
            return QString();
        return name;
    };

    for (const QString &name : names) {
        const QString lower = name.toLower();
        if (lower.endsWith(QLatin1String(".cue"))) {
            const QString text = readHead(dir.filePath(name));
            const QStringList lines = text.split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const QString trimmed = line.trimmed();
                if (trimmed.size() < 5
                    || !trimmed.startsWith(QLatin1String("FILE"), Qt::CaseInsensitive))
                    continue;
                if (!trimmed.at(4).isSpace())
                    continue;
                const int first = trimmed.indexOf(QLatin1Char('"'));
                if (first < 0)
                    continue;
                const int last = trimmed.indexOf(QLatin1Char('"'), first + 1);
                if (last < 0)
                    continue;
                const QString ref = plain(trimmed.mid(first + 1, last - first - 1));
                if (!ref.isEmpty())
                    hidden.insert(ref.toLower());
            }
            // A .bin with the same base name is the data of the .cue.
            const QString stem = QFileInfo(name).completeBaseName();
            if (!stem.isEmpty())
                hidden.insert(stem.toLower() + QStringLiteral(".bin"));
        } else if (lower.endsWith(QLatin1String(".m3u"))) {
            const QString text = readHead(dir.filePath(name));
            const QStringList lines = text.split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const QString trimmed = line.trimmed();
                if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
                    continue;
                const QString ref = plain(trimmed);
                if (!ref.isEmpty())
                    hidden.insert(ref.toLower());
            }
        }
    }
    return hidden;
}

struct SystemSpec {
    const char *folders[3];
    const char *name;
    int width;
    int height;
};

const SystemSpec kSystemSpecs[] = {
    {{"nes", nullptr, nullptr}, "NES", 256, 240},
    {{"snes", nullptr, nullptr}, "SNES", 256, 224},
    {{"gb", nullptr, nullptr}, "Game Boy", 160, 144},
    {{"gbc", nullptr, nullptr}, "Game Boy Color", 160, 144},
    {{"gba", nullptr, nullptr}, "Game Boy Advance", 240, 160},
    {{"md", "genesis", "megadrive"}, "Mega Drive", 320, 224},
    {{"psx", "ps1", "playstation"}, "PlayStation", 320, 240},
    {{"n64", nullptr, nullptr}, "Nintendo 64", 320, 240},
    {{"dreamcast", "dc", nullptr}, "Dreamcast", 640, 480},
    {{"psp", nullptr, nullptr}, "PSP", 480, 272},
    {{"pce", nullptr, nullptr}, "PC Engine", 256, 240},
    {{"sms", nullptr, nullptr}, "Master System", 256, 192},
    {{"gg", nullptr, nullptr}, "Game Gear", 160, 144},
    {{"ngp", nullptr, nullptr}, "Neo Geo Pocket", 160, 152},
    {{"wswan", nullptr, nullptr}, "WonderSwan", 224, 144},
    {{"vb", nullptr, nullptr}, "Virtual Boy", 384, 224},
    {{"lynx", nullptr, nullptr}, "Atari Lynx", 160, 102},
    {{"a2600", nullptr, nullptr}, "Atari 2600", 160, 210},
    {{"a7800", nullptr, nullptr}, "Atari 7800", 320, 240},
    {{"arcade", nullptr, nullptr}, "Arcade", 320, 240},
    {{"pokemini", nullptr, nullptr}, "Pokémon Mini", 96, 64},
    {{"3do", nullptr, nullptr}, "3DO", 320, 240},
};

constexpr int kSystemSpecCount = int(sizeof(kSystemSpecs) / sizeof(kSystemSpecs[0]));

int specIndexFor(const QString &folder)
{
    const QString lower = folder.toLower();
    for (int i = 0; i < kSystemSpecCount; ++i) {
        for (int j = 0; j < 3 && kSystemSpecs[i].folders[j]; ++j) {
            if (lower == QLatin1String(kSystemSpecs[i].folders[j]))
                return i;
        }
    }
    return -1;
}

QString scaleTextFor(int index)
{
    if (index < 0)
        return QString();
    const int w = kSystemSpecs[index].width;
    const int h = kSystemSpecs[index].height;
    int n = qMin(640 / w, 480 / h);
    if (n < 1)
        n = 1;
    return QCoreApplication::translate("GameLibrary", "%1× ölçek · %2×%3")
        .arg(n).arg(n * w).arg(n * h);
}

} // namespace

GameLibrary::GameLibrary(QObject *parent)
    : QObject(parent)
{
    resolvePaths();
}

// ~/Games, or ~/Oyunlar where an earlier version created it.
static QString defaultGamesDir()
{
    const QString old = QDir::homePath() + QStringLiteral("/Oyunlar");
    return QDir(old).exists() ? old : QDir::homePath() + QStringLiteral("/Games");
}

void GameLibrary::resolvePaths()
{
    m_dataDir = konsolosDataDir();

    m_gamesDir = envValue("KONSOLOS_GAMES_DIR");
    if (m_gamesDir.isEmpty())
        m_gamesDir = defaultGamesDir();
    m_gamesDir = trimmedDir(m_gamesDir);

    m_coreDirs.clear();
    const QString coreEnv = envValue("KONSOLOS_CORE_DIRS");
    if (!coreEnv.isEmpty()) {
        const QStringList parts = coreEnv.split(QLatin1Char(':'), Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            const QString dir = trimmedDir(part);
            if (!dir.isEmpty())
                m_coreDirs.append(dir);
        }
    } else {
        m_coreDirs << QStringLiteral("/usr/lib/konsolos/cores")
                   << m_dataDir + QStringLiteral("/cores");
    }

    QString configDir = envValue("KONSOLOS_CONFIG_DIR");
    if (configDir.isEmpty())
        configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                    + QStringLiteral("/konsolos/retro");
    m_configFile = trimmedDir(configDir) + QStringLiteral("/cores.json");
}

void GameLibrary::refresh()
{
    resolvePaths();
    m_systems.clear();
    loadPreferences();
    scanCores();
    loadLibrary();
    scanSystems();
    emit changed();
}

void GameLibrary::loadPreferences()
{
    m_preferred.clear();
    QFile file(m_configFile);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return;
    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        const QString value = it.value().toString().trimmed();
        if (!value.isEmpty())
            m_preferred.insert(it.key().trimmed().toLower(), value);
    }
}

void GameLibrary::scanCores()
{
    m_cores.clear();
    QSet<QString> seen;
    const QStringList filters{QStringLiteral("*_libretro.so"), QStringLiteral("*_libretro.dylib")};

    for (const QString &dirPath : m_coreDirs) {
        QDir dir(dirPath);
        if (!dir.exists())
            continue;
        const QStringList entries =
            dir.entryList(filters, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &name : entries) {
            const QFileInfo file(dir.filePath(name));
            const QString base = file.completeBaseName();
            if (base.isEmpty() || seen.contains(base))
                continue;
            seen.insert(base);

            Core core;
            core.base = base;
            core.soPath = file.absoluteFilePath();

            QString infoPath = file.absolutePath() + QLatin1Char('/') + base
                               + QStringLiteral(".info");
            if (!QFileInfo::exists(infoPath)) {
                const QString shared = QStringLiteral("/usr/share/libretro/info/") + base
                                       + QStringLiteral(".info");
                infoPath = QFileInfo::exists(shared) ? shared : QString();
            }
            if (infoPath.isEmpty()) {
                m_cores.append(core);
                continue;
            }

            const QHash<QString, QString> info = readInfoFile(infoPath);
            core.hasInfo = true;
            core.displayName = info.value(QStringLiteral("display_name"));
            core.coreName = info.value(QStringLiteral("corename"));
            core.systemName = info.value(QStringLiteral("systemname"));
            core.systemId = info.value(QStringLiteral("systemid"));

            const QStringList exts = info.value(QStringLiteral("supported_extensions"))
                                         .split(QLatin1Char('|'), Qt::SkipEmptyParts);
            for (const QString &ext : exts) {
                const QString lower = ext.trimmed().toLower();
                if (!lower.isEmpty())
                    core.extensions.append(lower);
            }

            const int firmwareCount = info.value(QStringLiteral("firmware_count")).toInt();
            for (int i = 0; i < firmwareCount; ++i) {
                Firmware fw;
                fw.path = info.value(QStringLiteral("firmware%1_path").arg(i));
                fw.desc = info.value(QStringLiteral("firmware%1_desc").arg(i));
                fw.optional = info.value(QStringLiteral("firmware%1_opt").arg(i))
                                  .compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
                if (!fw.path.isEmpty())
                    core.firmware.append(fw);
            }
            m_cores.append(core);
        }
    }

    std::sort(m_cores.begin(), m_cores.end(), [](const Core &a, const Core &b) {
        return a.base.compare(b.base, Qt::CaseInsensitive) < 0;
    });
}

void GameLibrary::loadLibrary()
{
    m_persist.clear();
    QFile file(m_dataDir + QStringLiteral("/library.json"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return;
    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        const QJsonObject entry = it.value().toObject();
        Persist persist;
        persist.favorite = entry.value(QStringLiteral("favorite")).toBool();
        persist.bluetoothSound = entry.value(QStringLiteral("bluetoothSound")).toString();
        persist.lastPlayed = QDateTime::fromString(
            entry.value(QStringLiteral("lastPlayed")).toString(), Qt::ISODate);
        persist.playSeconds = entry.value(QStringLiteral("playSeconds")).toInt();
        m_persist.insert(it.key(), persist);
    }
}

void GameLibrary::saveLibrary()
{
    QJsonObject root;
    for (auto it = m_persist.constBegin(); it != m_persist.constEnd(); ++it) {
        const Persist &persist = it.value();
        if (!persist.favorite && !persist.lastPlayed.isValid() && persist.playSeconds == 0
            && persist.bluetoothSound.isEmpty())
            continue;
        QJsonObject entry;
        entry.insert(QStringLiteral("favorite"), persist.favorite);
        if (persist.lastPlayed.isValid())
            entry.insert(QStringLiteral("lastPlayed"),
                         persist.lastPlayed.toString(Qt::ISODate));
        entry.insert(QStringLiteral("playSeconds"), persist.playSeconds);
        if (!persist.bluetoothSound.isEmpty())
            entry.insert(QStringLiteral("bluetoothSound"), persist.bluetoothSound);
        root.insert(it.key(), entry);
    }
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QDir().mkpath(m_dataDir);
    const std::string path = (m_dataDir + QStringLiteral("/library.json")).toStdString();
    konsolos::writeFileAtomic(path, json.constData(), size_t(json.size()));
}

const GameLibrary::Core *GameLibrary::chooseCore(const QString &extension,
                                                 const QString &folderId,
                                                 const QString &systemName) const
{
    // 1) the preference in cores.json
    const QString preferred = m_preferred.value(folderId.toLower());
    if (!preferred.isEmpty()) {
        for (const Core &core : m_cores) {
            if (core.base.compare(preferred, Qt::CaseInsensitive) != 0)
                continue;
            if (!core.hasInfo || core.extensions.contains(extension))
                return &core;
        }
    }

    const QString folderKey = folderId.toLower();
    const QString nameKey = systemName.toLower();

    // 2) the first core whose system name or id matches
    for (const Core &core : m_cores) {
        if (!core.hasInfo || !core.extensions.contains(extension))
            continue;
        const QString hay = (core.systemName + QLatin1Char(' ') + core.systemId
                             + QLatin1Char(' ') + core.displayName).toLower();
        if (hay.contains(folderKey) || (!nameKey.isEmpty() && hay.contains(nameKey)))
            return &core;
    }

    // 3) the first core that supports the extension
    for (const Core &core : m_cores) {
        if (core.hasInfo && core.extensions.contains(extension))
            return &core;
    }
    return nullptr;
}

QString GameLibrary::stateDir(const QString &systemId, const QString &title) const
{
    return konsolos::savepaths::stateDir(m_dataDir, systemId, title);
}

GameLibrary::Game GameLibrary::makeGame(const QString &folder, const QString &systemName,
                                        const QFileInfo &file, const Core &core) const
{
    Game game;
    game.path = file.absoluteFilePath();
    game.relPath = folder + QLatin1Char('/') + file.fileName();
    game.title = file.completeBaseName();
    game.system = folder;
    game.systemName = systemName;
    game.corePath = core.soPath;
    game.coreName = !core.coreName.isEmpty()      ? core.coreName
                    : !core.displayName.isEmpty() ? core.displayName
                                                  : core.base;
    applyPersist(game);

    for (int slot = 1; slot <= 3; ++slot) {
        if (!konsolos::savepaths::readableSlotBase(m_dataDir, folder, game.title, slot,
                                                   game.coreName).isEmpty())
            ++game.stateCount;
    }
    game.hasAutoState = !konsolos::savepaths::readableSlotBase(m_dataDir, folder, game.title, 0,
                                                               game.coreName).isEmpty();
    game.cover = findCover(folder, game.title, game.coreName);

    for (const Firmware &fw : core.firmware) {
        if (fw.optional)
            continue;
        if (!QFileInfo::exists(m_dataDir + QStringLiteral("/system/") + fw.path))
            game.missingBios.append(fw.path);
    }
    return game;
}

void GameLibrary::applyPersist(Game &game) const
{
    const auto it = m_persist.constFind(game.relPath);
    if (it == m_persist.constEnd())
        return;
    game.favorite = it->favorite;
    game.lastPlayed = it->lastPlayed;
    game.playSeconds = it->playSeconds;
}

QUrl GameLibrary::findCover(const QString &systemId, const QString &title,
                            const QString &coreName) const
{
    // "kapaklar" is the folder's earlier name.
    const char *const folders[] = {"/covers/", "/kapaklar/"};
    const char *const exts[] = {".png", ".jpg"};
    for (const char *folder : folders) {
        const QString base = m_gamesDir + QLatin1Char('/') + systemId
                             + QLatin1String(folder) + title;
        for (const char *ext : exts) {
            const QFileInfo file(base + QLatin1String(ext));
            if (file.isFile())
                return QUrl::fromLocalFile(file.absoluteFilePath());
        }
    }

    const QString dir = stateDir(systemId, title);
    const QFileInfo autoCover(dir + QStringLiteral("/auto.png"));
    if (autoCover.isFile())
        return QUrl::fromLocalFile(autoCover.absoluteFilePath());

    QFileInfo newest;
    QDateTime newestTime;
    for (int slot = 1; slot <= 3; ++slot) {
        const QFileInfo file(dir + QStringLiteral("/slot") + QString::number(slot)
                             + QStringLiteral(".png"));
        if (!file.isFile())
            continue;
        const QDateTime when = file.lastModified();
        if (newest.filePath().isEmpty() || when > newestTime) {
            newest = file;
            newestTime = when;
        }
    }
    if (!newest.filePath().isEmpty())
        return QUrl::fromLocalFile(newest.absoluteFilePath());

    // Old layout: the thumbnail counts only if the state belongs to the same core.
    for (int slot = 0; slot <= 3; ++slot) {
        const QString old = konsolos::savepaths::readableSlotBase(m_dataDir, systemId, title,
                                                                  slot, coreName);
        if (old.isEmpty())
            continue;
        const QFileInfo png(old + QStringLiteral(".png"));
        if (png.isFile())
            return QUrl::fromLocalFile(png.absoluteFilePath());
    }
    return QUrl();
}

QDateTime GameLibrary::autoStateTime(const QString &systemId, const QString &title,
                                     const QString &coreName) const
{
    const QString base = konsolos::savepaths::readableSlotBase(m_dataDir, systemId, title, 0,
                                                               coreName);
    if (base.isEmpty())
        return QDateTime();
    const QFileInfo json(base + QStringLiteral(".json"));
    if (json.isFile()) {
        QFile file(json.absoluteFilePath());
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            const QDateTime when = QDateTime::fromString(
                doc.object().value(QStringLiteral("time")).toString(), Qt::ISODate);
            if (when.isValid())
                return when;
        }
        return json.lastModified();
    }
    return QFileInfo(base + QStringLiteral(".state")).lastModified();
}

void GameLibrary::scanSystems()
{
    QDir root(m_gamesDir);
    if (!root.exists())
        return;

    const QStringList folders = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &folder : folders) {
        if (folder.startsWith(QLatin1Char('.')))
            continue;

        const int spec = specIndexFor(folder);
        System system;
        system.id = folder;
        system.name = spec >= 0 ? QString::fromUtf8(kSystemSpecs[spec].name) : folder;
        system.scaleText = scaleTextFor(spec);
        system.rank = spec >= 0 ? spec : 900;

        QDir dir(root.filePath(folder));
        const QStringList files =
            dir.entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
        const QSet<QString> hidden = hiddenNames(dir, files);
        for (const QString &name : files) {
            if (name.startsWith(QLatin1Char('.')))
                continue;
            if (hidden.contains(name.toLower()))
                continue;   // a helper file of a cue/m3u is not a separate game
            const QFileInfo file(dir.filePath(name));
            const QString extension = file.suffix().toLower();
            if (extension.isEmpty())
                continue;
            const Core *core = chooseCore(extension, folder, system.name);
            if (!core)
                continue;
            system.games.append(makeGame(folder, system.name, file, *core));
        }
        m_systems.append(system);
    }

    std::sort(m_systems.begin(), m_systems.end(), [](const System &a, const System &b) {
        const bool aHas = !a.games.isEmpty();
        const bool bHas = !b.games.isEmpty();
        if (aHas != bHas)
            return aHas;
        if (a.rank != b.rank)
            return a.rank < b.rank;
        return a.id.compare(b.id, Qt::CaseInsensitive) < 0;
    });
}

QVariantList GameLibrary::systems() const
{
    QVariantList out;
    for (const System &system : m_systems) {
        int favorites = 0;
        for (const Game &game : system.games) {
            if (game.favorite)
                ++favorites;
        }
        QVariantMap map;
        map.insert(QStringLiteral("id"), system.id);
        map.insert(QStringLiteral("name"), system.name);
        map.insert(QStringLiteral("gameCount"), int(system.games.size()));
        map.insert(QStringLiteral("favoriteCount"), favorites);
        map.insert(QStringLiteral("scaleText"), system.scaleText);
        out.append(map);
    }
    return out;
}

int GameLibrary::totalGames() const
{
    int total = 0;
    for (const System &system : m_systems)
        total += int(system.games.size());
    return total;
}

QVariantMap GameLibrary::gameMap(const Game &game) const
{
    QVariantMap map;
    map.insert(QStringLiteral("path"), game.path);
    map.insert(QStringLiteral("relPath"), game.relPath);
    map.insert(QStringLiteral("title"), game.title);
    map.insert(QStringLiteral("system"), game.system);
    map.insert(QStringLiteral("systemName"), game.systemName);
    map.insert(QStringLiteral("corePath"), game.corePath);
    map.insert(QStringLiteral("coreName"), game.coreName);
    map.insert(QStringLiteral("favorite"), game.favorite);
    map.insert(QStringLiteral("lastPlayed"), game.lastPlayed);
    map.insert(QStringLiteral("playSeconds"), game.playSeconds);
    map.insert(QStringLiteral("stateCount"), game.stateCount);
    map.insert(QStringLiteral("hasAutoState"), game.hasAutoState);
    map.insert(QStringLiteral("cover"), game.cover);
    map.insert(QStringLiteral("missingBios"), game.missingBios);
    return map;
}

QVariantList GameLibrary::games(const QString &system, const QString &filter) const
{
    QVariantList out;
    const System *found = nullptr;
    for (const System &candidate : m_systems) {
        if (candidate.id.compare(system, Qt::CaseInsensitive) == 0) {
            found = &candidate;
            break;
        }
    }
    if (!found)
        return out;

    QList<Game> list;
    if (filter == QLatin1String("fav")) {
        for (const Game &game : found->games) {
            if (game.favorite)
                list.append(game);
        }
    } else if (filter == QLatin1String("recent")) {
        for (const Game &game : found->games) {
            if (game.lastPlayed.isValid())
                list.append(game);
        }
        std::sort(list.begin(), list.end(), [](const Game &a, const Game &b) {
            return a.lastPlayed > b.lastPlayed;
        });
        for (const Game &game : list)
            out.append(gameMap(game));
        return out;
    } else {
        list = found->games;
    }

    QCollator collator(QLocale(QStringLiteral("tr_TR")));
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(list.begin(), list.end(), [&collator](const Game &a, const Game &b) {
        const int order = collator.compare(a.title, b.title);
        if (order != 0)
            return order < 0;
        return a.relPath < b.relPath;
    });

    for (const Game &game : list)
        out.append(gameMap(game));
    return out;
}

bool GameLibrary::toggleFavorite(const QString &relPath)
{
    if (relPath.isEmpty())
        return false;

    Persist &persist = m_persist[relPath];
    persist.favorite = !persist.favorite;
    const bool state = persist.favorite;

    for (System &system : m_systems) {
        for (Game &game : system.games) {
            if (game.relPath == relPath)
                game.favorite = state;
        }
    }
    saveLibrary();
    emit changed();
    return state;
}

void GameLibrary::setBluetoothSound(const QString &relPath, const QString &choice)
{
    if (relPath.isEmpty() || bluetoothSound(relPath) == choice)
        return;
    m_persist[relPath].bluetoothSound = choice;
    saveLibrary();
}

void GameLibrary::recordPlay(const QString &relPath, int seconds)
{
    if (relPath.isEmpty())
        return;

    Persist &persist = m_persist[relPath];
    persist.lastPlayed = QDateTime::currentDateTime();
    if (seconds > 0)
        persist.playSeconds += seconds;
    const QDateTime when = persist.lastPlayed;
    const int total = persist.playSeconds;

    for (System &system : m_systems) {
        for (Game &game : system.games) {
            if (game.relPath == relPath) {
                game.lastPlayed = when;
                game.playSeconds = total;
            }
        }
    }
    saveLibrary();
    emit changed();
}

QVariantMap GameLibrary::continueGame() const
{
    const Game *best = nullptr;
    for (const System &system : m_systems) {
        for (const Game &game : system.games) {
            if (!game.hasAutoState || !game.lastPlayed.isValid())
                continue;
            if (!best || game.lastPlayed > best->lastPlayed)
                best = &game;
        }
    }
    if (!best)
        return QVariantMap();

    QVariantMap map = gameMap(*best);
    map.insert(QStringLiteral("autoTime"),
               autoStateTime(best->system, best->title, best->coreName));
    return map;
}
