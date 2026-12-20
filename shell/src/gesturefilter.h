// pt35-shell: QKeyEvent -> ButtonGestures köprüsü.
#pragma once

#include <QElapsedTimer>
#include <QEvent>
#include <QObject>
#include <QTimer>

#include "gestures.h"

class QKeyEvent;

class GestureFilter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool homeVisible READ homeVisible WRITE setHomeVisible NOTIFY homeVisibleChanged)
public:
    explicit GestureFilter(QObject *parent = nullptr);

    bool homeVisible() const { return m_homeVisible; }
    void setHomeVisible(bool visible);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void homeVisibleChanged();
    void homeRequested();
    void quickSettingsRequested();
    void lockRequested();
    void selectShortPressed();
    void startShortPressed();
    void switcherStep(int dir);
    void switcherCommit();
    void switcherCancel();

private:
    void apply(const pt35::GestureOut &out);
    void syncTimer();
    void onTimeout();

    pt35::ButtonGestures m_gestures;
    QElapsedTimer m_clock;
    QTimer m_timer;
    bool m_homeVisible = true;
    bool m_lockKeyDown = false;

    // Aynı QKeyEvent birkaç nesneye birden teslim edilir; bir kez işle.
    QKeyEvent *m_lastEvent = nullptr;
    quint64 m_lastTs = 0;
    int m_lastKey = 0;
    QEvent::Type m_lastType = QEvent::None;
};
