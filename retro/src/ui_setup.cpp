#include "ui_setup.h"

#include "app_controller.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSurfaceFormat>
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

void setupGraphics()
{
    // Çekirdekler GLES 3 ister: sahne grafiği de aynı API üzerinden çalışsın.
    qputenv("QSG_RHI_BACKEND", "opengl");
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);

    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGLES);
    format.setVersion(3, 1);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);
}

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

    controller.setWindow(window);
    // Süzgeç pencerenin çocuğudur; pencereyle birlikte yok olur.
    window->installEventFilter(new KeyFilter(&controller));
    return window;
}
