#include "app_controller.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>

#include <cstdio>
#include <string>

#include "audio_output.h"
#include "session.h"

namespace {

// Moves the auto.* files to a time-stamped backup; the newest 3 backups are kept.
void backupAutoState(const QString &base)
{
    const QString dir = QFileInfo(base).absolutePath();
    if (!QFileInfo(dir).isDir())
        return;

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString target = dir + QStringLiteral("/auto-yedek-") + stamp;
    for (const char *ext : {".state", ".png", ".json"}) {
        const QString from = base + QLatin1String(ext);
        if (QFileInfo::exists(from))
            QFile::rename(from, target + QLatin1String(ext));
    }

    const QDir folder(dir);
    const QStringList backups = folder.entryList({QStringLiteral("auto-yedek-*.state")},
                                                 QDir::Files, QDir::Name);
    for (qsizetype i = 0; i + 3 < backups.size(); ++i) {
        const QString stem = dir + QLatin1Char('/')
                             + QFileInfo(backups.at(i)).completeBaseName();
        for (const char *ext : {".state", ".png", ".json"})
            QFile::remove(stem + QLatin1String(ext));
    }
}

} // namespace

AppController::AppController(bool libraryMode, QObject *parent)
    : QObject(parent), m_libraryMode(libraryMode)
{
    loadButtonMap();
    connect(&m_emulators, &EmulatorManager::coresChanged, &m_library, &GameLibrary::refresh);
    connect(&m_library, &GameLibrary::changed, &m_emulators,
            [this] { m_emulators.setGamesDir(m_library.gamesDir()); });
}

AppController::~AppController()
{
    if (m_audio)
        m_audio->stop();
}

void AppController::setLastError(const QString &message)
{
    if (m_lastError == message)
        return;
    m_lastError = message;
    if (!message.isEmpty())
        std::fprintf(stderr, "konsolos-retro: %s\n", qPrintable(message));
    emit lastErrorChanged();
}

QString AppController::inputMapPath() const
{
    const QString found = QStandardPaths::locate(QStandardPaths::GenericConfigLocation,
                                                 QStringLiteral("konsolos/retro/input.json"));
    return found.isEmpty() ? QStringLiteral(":/KonsolosRetro/config/input.json") : found;
}

void AppController::loadButtonMap()
{
    m_keyButtons.clear();
    QFile f(inputMapPath());
    if (!f.open(QIODevice::ReadOnly))
        return;

    const QJsonObject keys =
        QJsonDocument::fromJson(f.readAll()).object().value("keys").toObject();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        uint32_t code = 0;
        unsigned id = 0;
        if (!konsolos::evdevCodeFromName(it.key().toStdString(), &code)
            || !konsolos::retroButtonFromName(it.value().toString().toStdString(), &id))
            continue;
        const QString label = konsolosButtonName(id);
        if (!label.isEmpty())
            m_keyButtons.insert(code, label);
    }
}

QString AppController::buttonForKey(int nativeScanCode) const
{
    const uint32_t code = uint32_t(nativeScanCode) - uint32_t(konsolosScancodeOffset());
    const auto it = m_keyButtons.constFind(code);
    return it == m_keyButtons.cend() ? QString() : it.value();
}

bool AppController::startSession(const QString &corePath, const QString &romPath,
                                 const QString &systemId, QString *error)
{
    auto session = std::make_unique<Session>();
    if (!session->loadInputMap(inputMapPath()))
        std::fprintf(stderr, "konsolos-retro: could not read the key mapping\n");
    session->setRenderWindow(m_window);
    session->setSystemId(systemId);
    if (!session->start(corePath, romPath, error))
        return false;

    auto audio = std::make_unique<AudioOutput>(session->audio());
    if (audio->start())
        std::fprintf(stderr, "konsolos-retro: sound output: %s\n", qPrintable(audio->backendName()));
    else
        std::fprintf(stderr, "konsolos-retro: could not open the sound output\n");

    connect(session.get(), &Session::quitRequested, this, &AppController::onQuitRequested);
    m_session = std::move(session);
    m_audio = std::move(audio);
    return true;
}

bool AppController::startDirect(const QString &corePath, const QString &romPath, QString *error)
{
    if (!startSession(corePath, romPath, QString(), error))
        return false;
    emit sessionChanged();
    return true;
}

bool AppController::play(const QVariantMap &game, bool resumeAuto)
{
    if (m_session || m_closing) {
        setLastError(tr("oyun zaten çalışıyor"));
        return false;
    }

    const QStringList missingBios = game.value("missingBios").toStringList();
    if (!missingBios.isEmpty()) {
        setLastError(tr("BIOS eksik: %1").arg(missingBios.join(QStringLiteral(", "))));
        return false;
    }

    const QString corePath = game.value("corePath").toString();
    const QString romPath = game.value("path").toString();
    if (corePath.isEmpty() || romPath.isEmpty()) {
        setLastError(tr("oyun bilgisi eksik"));
        return false;
    }

    QString error;
    if (!startSession(corePath, romPath, game.value("system").toString(), &error)) {
        setLastError(error.isEmpty() ? tr("oyun başlatılamadı") : error);
        return false;
    }

    m_currentGame = game;
    m_currentRelPath = game.value("relPath").toString();
    setLastError(QString());
    loadButtonMap();

    if (resumeAuto) {
        const int result = m_session->resumeAutoState(false);
        if (result == Session::LoadVersionMismatch || result == Session::LoadFailed) {
            // Keep the old save before the new game writes over auto.state.
            backupAutoState(m_session->slotBase(0));
            setLastError(QCoreApplication::translate(
                "AppController", "Kayıt bu çekirdek sürümüyle açılamadı; yedeği saklandı"));
        }
    }

    emit sessionChanged();
    return true;
}

void AppController::onQuitRequested()
{
    if (m_closing)
        return;
    m_closing = true;

    if (!m_libraryMode) {
        QCoreApplication::quit();
        return;
    }

    // saveAndQuit has already written the automatic state and the SRAM.
    if (m_session && !m_currentRelPath.isEmpty())
        m_library.recordPlay(m_currentRelPath, m_session->playSeconds());
    QTimer::singleShot(0, this, &AppController::teardownSession);
}

void AppController::teardownSession()
{
    // Detach the session first: QML sees null and destroys the game layer.
    std::unique_ptr<Session> session = std::move(m_session);
    m_currentGame.clear();
    m_currentRelPath.clear();
    emit sessionChanged();

    // The sound pipeline has to close before the core, the session after it (order of dlclose).
    if (m_audio) {
        m_audio->stop();
        m_audio.reset();
    }
    session.reset();
    m_closing = false;

    if (m_libraryMode)
        m_library.refresh();
}

void AppController::quitToShell()
{
    QCoreApplication::quit();
}

bool AppController::handleKey(QKeyEvent *ev)
{
    return m_session ? m_session->handleKey(ev) : false;
}

void AppController::focusLost()
{
    if (m_session)
        m_session->focusLost();
}
