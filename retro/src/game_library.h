// Game library: scanning for cores, system folders, the list of games and persistent
// data (library.json). Given to QML as a context property.
#pragma once

#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class GameLibrary : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList systems READ systems NOTIFY changed)
    Q_PROPERTY(int totalGames READ totalGames NOTIFY changed)
    Q_PROPERTY(int coreCount READ coreCount NOTIFY changed)
    Q_PROPERTY(QVariantMap continueGame READ continueGame NOTIFY changed)
public:
    explicit GameLibrary(QObject *parent = nullptr);

    QVariantList systems() const;
    int totalGames() const;
    QString gamesDir() const { return m_gamesDir; }
    int coreCount() const { return int(m_cores.size()); }
    QVariantMap continueGame() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantList games(const QString &system, const QString &filter) const;
    Q_INVOKABLE bool toggleFavorite(const QString &relPath);
    // What to do about the delay of Bluetooth sound in this game: "" asks, "headset", "speaker".
    Q_INVOKABLE void setBluetoothSound(const QString &relPath, const QString &choice);
    Q_INVOKABLE QString bluetoothSound(const QString &relPath) const { return m_persist.value(relPath).bluetoothSound; }
    Q_INVOKABLE void recordPlay(const QString &relPath, int seconds);

signals:
    void changed();

private:
    struct Firmware {
        QString path;
        QString desc;
        bool optional = false;
    };

    struct Core {
        QString base;          // mgba_libretro
        QString soPath;
        bool hasInfo = false;
        QString displayName;
        QString coreName;
        QString systemName;
        QString systemId;
        QStringList extensions;  // lower case
        QList<Firmware> firmware;
    };

    struct Game {
        QString path;
        QString relPath;
        QString title;
        QString system;
        QString systemName;
        QString corePath;
        QString coreName;
        bool favorite = false;
        QDateTime lastPlayed;
        int playSeconds = 0;
        int stateCount = 0;
        bool hasAutoState = false;
        QUrl cover;
        QStringList missingBios;
    };

    struct System {
        QString id;
        QString name;
        QString scaleText;
        int rank = 900;
        QList<Game> games;
    };

    struct Persist {
        bool favorite = false;
        QString bluetoothSound;
        QDateTime lastPlayed;
        int playSeconds = 0;
    };

    void resolvePaths();
    void scanCores();
    void loadPreferences();
    void scanSystems();
    void loadLibrary();
    void saveLibrary();

    const Core *chooseCore(const QString &extension, const QString &folderId,
                           const QString &systemName) const;
    Game makeGame(const QString &folder, const QString &systemName,
                  const QFileInfo &file, const Core &core) const;
    QString stateDir(const QString &systemId, const QString &title) const;
    QUrl findCover(const QString &systemId, const QString &title,
                   const QString &coreName) const;
    QDateTime autoStateTime(const QString &systemId, const QString &title,
                            const QString &coreName) const;
    QVariantMap gameMap(const Game &game) const;
    void applyPersist(Game &game) const;

    QString m_dataDir;
    QString m_gamesDir;
    QString m_configFile;
    QStringList m_coreDirs;
    QList<Core> m_cores;
    QHash<QString, QString> m_preferred;   // folder -> base name of the core
    QHash<QString, Persist> m_persist;
    QList<System> m_systems;
};
