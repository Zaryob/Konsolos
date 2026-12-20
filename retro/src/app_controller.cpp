#include "app_controller.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>

#include <cstdio>
#include <string>

#include "audio_output.h"
#include "session.h"

AppController::AppController(bool libraryMode, QObject *parent)
    : QObject(parent), m_libraryMode(libraryMode)
{
    loadButtonMap();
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
        std::fprintf(stderr, "pt35-retro: %s\n", qPrintable(message));
    emit lastErrorChanged();
}

QString AppController::inputMapPath() const
{
    const QString found = QStandardPaths::locate(QStandardPaths::GenericConfigLocation,
                                                 QStringLiteral("pt35/retro/input.json"));
    return found.isEmpty() ? QStringLiteral(":/Pt35Retro/config/input.json") : found;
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
        if (!pt35::evdevCodeFromName(it.key().toStdString(), &code)
            || !pt35::retroButtonFromName(it.value().toString().toStdString(), &id))
            continue;
        const QString label = pt35ButtonName(id);
        if (!label.isEmpty())
            m_keyButtons.insert(code, label);
    }
}

QString AppController::buttonForKey(int nativeScanCode) const
{
    const uint32_t code = uint32_t(nativeScanCode) - uint32_t(pt35ScancodeOffset());
    const auto it = m_keyButtons.constFind(code);
    return it == m_keyButtons.cend() ? QString() : it.value();
}

bool AppController::startSession(const QString &corePath, const QString &romPath, QString *error)
{
    auto session = std::make_unique<Session>();
    if (!session->loadInputMap(inputMapPath()))
        std::fprintf(stderr, "pt35-retro: tuş eşlemesi okunamadı\n");
    if (!session->start(corePath, romPath, error))
        return false;

    auto audio = std::make_unique<AudioOutput>(session->audio());
    if (audio->start())
        std::fprintf(stderr, "pt35-retro: ses çıkışı %s\n", qPrintable(audio->backendName()));
    else
        std::fprintf(stderr, "pt35-retro: ses çıkışı açılamadı\n");

    connect(session.get(), &Session::quitRequested, this, &AppController::onQuitRequested);
    m_session = std::move(session);
    m_audio = std::move(audio);
    return true;
}

bool AppController::startDirect(const QString &corePath, const QString &romPath, QString *error)
{
    if (!startSession(corePath, romPath, error))
        return false;
    emit sessionChanged();
    return true;
}

bool AppController::play(const QVariantMap &game, bool resumeAuto)
{
    if (m_session || m_closing) {
        setLastError(QStringLiteral("oyun zaten çalışıyor"));
        return false;
    }

    const QStringList missingBios = game.value("missingBios").toStringList();
    if (!missingBios.isEmpty()) {
        setLastError(QStringLiteral("BIOS eksik: ") + missingBios.join(QStringLiteral(", ")));
        return false;
    }

    const QString corePath = game.value("corePath").toString();
    const QString romPath = game.value("path").toString();
    if (corePath.isEmpty() || romPath.isEmpty()) {
        setLastError(QStringLiteral("oyun bilgisi eksik"));
        return false;
    }

    QString error;
    if (!startSession(corePath, romPath, &error)) {
        setLastError(error.isEmpty() ? QStringLiteral("oyun başlatılamadı") : error);
        return false;
    }

    m_currentGame = game;
    m_currentRelPath = game.value("relPath").toString();
    setLastError(QString());
    loadButtonMap();

    if (resumeAuto) {
        const int result = m_session->resumeAutoState(false);
        if (result == Session::LoadVersionMismatch)
            std::fprintf(stderr, "pt35-retro: otomatik durum sürümü uyuşmuyor, yeni başladı\n");
        else if (result == Session::LoadFailed)
            std::fprintf(stderr, "pt35-retro: otomatik durum yüklenemedi\n");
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

    // saveAndQuit otomatik durumu ve SRAM'i zaten yazdı.
    if (m_session && !m_currentRelPath.isEmpty())
        m_library.recordPlay(m_currentRelPath, m_session->playSeconds());
    QTimer::singleShot(0, this, &AppController::teardownSession);
}

void AppController::teardownSession()
{
    // Önce oturumu ayır: QML null görüp oyun katmanını yok eder.
    std::unique_ptr<Session> session = std::move(m_session);
    m_currentGame.clear();
    m_currentRelPath.clear();
    emit sessionChanged();

    // Ses hattı çekirdekten önce kapanmalı, oturum sonra (dlclose sırası).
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
