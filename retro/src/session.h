// Oyun oturumu: çekirdeği kendi iş parçacığında çalıştırır, menüye
// QML'den çağrılabilen işlemleri açar (devam, kaydet, yükle, hızlı ileri).
#pragma once

#include <QObject>
#include <QHash>
#include <QString>
#include <QThread>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>

#include "core_host.h"

class QKeyEvent;

class Session : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Session C++ tarafında oluşturulur")
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(int fastForward READ fastForward WRITE setFastForward NOTIFY fastForwardChanged)
    Q_PROPERTY(QString gameTitle READ gameTitle CONSTANT)
public:
    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    bool start(const QString &corePath, const QString &romPath, QString *error);
    pt35::CoreHost &host() { return m_host; }

    bool paused() const { return m_paused; }
    int fastForward() const { return m_fastForward; }
    void setFastForward(int f);
    QString gameTitle() const { return m_title; }

    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE bool saveState(int slot);
    Q_INVOKABLE bool loadState(int slot);
    Q_INVOKABLE void saveAndQuit();

    // Pencereden gelen tuşlar; SELECT+START menüyü açar.
    bool handleKey(QKeyEvent *ev);
    bool loadInputMap(const QString &jsonPath);

signals:
    void pausedChanged();
    void fastForwardChanged();
    void quitRequested();
    void frameReady();      // emülasyon iş parçacığından; kuyruklu bağlantıyla gelir

private:
    void loop();                 // emülasyon iş parçacığı
    QString sramPath() const;
    QString statePath(int slot) const;

    pt35::CoreHost m_host;
    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_pauseRequested{false};
    std::atomic<bool> m_idle{false};   // iş parçacığı duraklamada bekliyor
    bool m_paused = false;
    std::atomic<int> m_fastForward{1};
    QString m_title, m_romPath, m_dataDir;
    QHash<quint32, unsigned> m_keyMap;  // evdev kodu -> RETRO_DEVICE_ID_JOYPAD_*
    bool m_selectDown = false, m_startDown = false;
};
