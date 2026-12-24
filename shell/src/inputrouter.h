#pragma once

#include <QElapsedTimer>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "inputrouter_logic.h"

class QKeyEvent;
class QQuickWindow;

class InputRouter : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString appKind READ appKind WRITE setAppKind NOTIFY appKindChanged)
    Q_PROPERTY(bool panelOpen READ panelOpen WRITE setPanelOpen NOTIFY panelOpenChanged)
    Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY lockedChanged)
    // A question of the shell is on top: A answers it instead of going to the app.
    Q_PROPERTY(bool questionOpen MEMBER m_questionOpen NOTIFY questionOpenChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)

public:
    explicit InputRouter(QObject *parent = nullptr);
    ~InputRouter() override;

    QString appKind() const;
    void setAppKind(const QString &kind);
    bool panelOpen() const { return m_panelOpen; }
    void setPanelOpen(bool open);
    bool locked() const { return m_locked; }
    void setLocked(bool locked);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    // True while letters are typed into something.
    Q_INVOKABLE bool textFocus() const;

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void appKindChanged();
    void panelOpenChanged();
    void lockedChanged();
    void enabledChanged();
    void questionOpenChanged();
    void questionAccepted();

    void openPanel();
    void closePanel();
    void panelLeft();
    void panelRight();
    void panelUp();
    void panelDown();
    void panelActivate();
    void panelClose();
    void volumeStep(int percent);
    void lastApp();
    void home();
    void openMenu();
    void openSettings();
    void back();
    void prevSection();
    void nextSection();
    void activate();
    void switchToApp(int number);
    void lock();
    // The keys of the Fn layer: they mean the same in every app and while locked.
    void mediaKey(int direction);        // -1 previous, 0 play or pause, 1 next
    void volumeKey(int direction);       // -1 down, 0 mute, 1 up
    void brightnessKey(int direction);   // -1 down, 1 up
    void activity();   // any key, touch or mouse input; at most once per second

private slots:
    void onTimeout();

private:
    bool hardwareKey(int key, bool press, bool repeat);
    konsolos::RouterContext context() const;
    void apply(const konsolos::RouterOut &out);
    void syncTimer();
    void synthesizeKey(int key, const QString &text);

    konsolos::InputRouterLogic m_logic;
    QElapsedTimer m_clock;
    QTimer m_timer;
    konsolos::AppKind m_appKind = konsolos::AppKind::Home;
    bool m_panelOpen = false;
    bool m_questionOpen = false;
    bool m_locked = false;
    bool m_enabled = true;
    bool m_synthesizing = false;

    // The window events come from; used when the focus API is empty.
    QPointer<QQuickWindow> m_window;

    QKeyEvent *m_lastEvent = nullptr;
    qint64 m_lastActivityMs = -1000;
    quint64 m_lastTs = 0;
    int m_lastKey = 0;
    QEvent::Type m_lastType = QEvent::None;
};
