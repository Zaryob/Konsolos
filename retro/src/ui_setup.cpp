#include "ui_setup.h"

#include "app_controller.h"

#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QUrl>

namespace {

// Hands window keys to the controller before the QML screens see them.
class KeyFilter : public QObject {
public:
    explicit KeyFilter(AppController *controller)
        : m_controller(controller)
        , m_shot(qEnvironmentVariableIsSet("KONSOLOS_SHOT"))
    {
    }

    ~KeyFilter() override
    {
        if (QObject *owner = parent())
            owner->removeEventFilter(this);
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            return m_controller->handleKey(static_cast<QKeyEvent *>(event));
        case QEvent::FocusOut:
        case QEvent::WindowDeactivate:
            // A simulated focus loss while grabbing a screenshot must not pause.
            if (!m_shot)
                m_controller->focusLost();
            break;
        default:
            break;
        }
        return QObject::eventFilter(object, event);
    }

private:
    AppController *m_controller;
    bool m_shot;
};

} // namespace

QQuickWindow *setupUi(QQmlApplicationEngine &engine, AppController &controller)
{
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    // Resource URL instead of loadFromModule, which needs Qt 6.5.
    engine.load(QUrl(QStringLiteral("qrc:/KonsolosRetro/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return nullptr;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return nullptr;

    // Parented to the window, so the filter lives exactly as long as the window.
    window->installEventFilter(new KeyFilter(&controller));
    return window;
}
