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

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void appKindChanged();
    void panelOpenChanged();
    void lockedChanged();
    void enabledChanged();

    void openPanel();
    void closePanel();
    void panelLeft();
    void panelRight();
    void panelUp();
    void panelDown();
    void panelActivate();
    void lastApp();
    void home();
    void openMenu();
    void back();
    void prevSection();
    void nextSection();
    void activate();
    void switchToApp(int number);
    void lock();
    void activity();   // herhangi bir tuş, dokunma ya da fare; en çok saniyede bir

private slots:
    void onTimeout();

private:
    konsolos::RouterContext context() const;
    bool textFocus() const;
    void apply(const konsolos::RouterOut &out);
    void syncTimer();
    void synthesizeKey(int key, const QString &text);

    konsolos::InputRouterLogic m_logic;
    QElapsedTimer m_clock;
    QTimer m_timer;
    konsolos::AppKind m_appKind = konsolos::AppKind::Home;
    bool m_panelOpen = false;
    bool m_locked = false;
    bool m_enabled = true;
    bool m_synthesizing = false;

    // Olayların geldiği pencere: odak API'si boş döndüğünde kullanılır.
    QPointer<QQuickWindow> m_window;

    QKeyEvent *m_lastEvent = nullptr;
    qint64 m_lastActivityMs = -1000;
    quint64 m_lastTs = 0;
    int m_lastKey = 0;
    QEvent::Type m_lastType = QEvent::None;
};
