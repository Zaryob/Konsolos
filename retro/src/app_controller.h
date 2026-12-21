// Uygulama akışı: kütüphane modu ile süreç içi oyun oturumları arasında geçiş.
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QVariantMap>
#include <cstdint>
#include <memory>

#include "game_library.h"
#include "session.h"

class AudioOutput;
class QKeyEvent;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(GameLibrary *library READ library CONSTANT)
    Q_PROPERTY(Session *session READ session NOTIFY sessionChanged)
    Q_PROPERTY(bool libraryMode READ libraryMode CONSTANT)
    Q_PROPERTY(QVariantMap currentGame READ currentGame NOTIFY sessionChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
public:
    explicit AppController(bool libraryMode, QObject *parent = nullptr);
    ~AppController() override;

    GameLibrary *library() { return &m_library; }
    Session *session() const { return m_session.get(); }
    bool libraryMode() const { return m_libraryMode; }
    QVariantMap currentGame() const { return m_currentGame; }
    QString lastError() const { return m_lastError; }

    void setWindow(QQuickWindow *window) { m_window = window; }
    // Doğrudan mod: konsolos-retro <çekirdek.so> [oyun]
    bool startDirect(const QString &corePath, const QString &romPath, QString *error);

    // Kütüphaneden oyun başlat; game, GameLibrary oyun haritasıdır.
    Q_INVOKABLE bool play(const QVariantMap &game, bool resumeAuto = false);
    Q_INVOKABLE void quitToShell();
    Q_INVOKABLE QString buttonForKey(int nativeScanCode) const;

    QString inputMapPath() const;

    // Pencere tuşları: oturum varsa ona, yoksa QML ekranlarına gider.
    bool handleKey(QKeyEvent *ev);
    void focusLost();

signals:
    void sessionChanged();
    void lastErrorChanged();
    void debugOpenGames(const QString &systemId);   // geliştirme: oyun listesini aç

private:
    bool startSession(const QString &corePath, const QString &romPath,
                      const QString &systemId, QString *error);
    void onQuitRequested();
    void teardownSession();
    void loadButtonMap();
    void setLastError(const QString &message);

    GameLibrary m_library;
    std::unique_ptr<Session> m_session;
    std::unique_ptr<AudioOutput> m_audio;   // oturumdan önce yok edilir
    QPointer<QQuickWindow> m_window;
    bool m_libraryMode = false;
    bool m_closing = false;
    QVariantMap m_currentGame;
    QString m_currentRelPath;
    QString m_lastError;
    QHash<uint32_t, QString> m_keyButtons;  // tarama kodu -> düğme adı
};
