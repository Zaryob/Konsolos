#include "inputrouter.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWindow>

namespace {

// Ctrl+Shift basılıyken key() üst karakteri verir (ör. Key_Exclam);
// bu yüzden rakamlar önce tarama koduyla eşlenir.
pt35::Key digitForKey(const QKeyEvent *ke)
{
    // xkb tuş kodu = evdev + 8: 10..16 -> 1..7, 19 -> 0. Yalnızca 0..6 eşlenir.
    switch (ke->nativeScanCode()) {
    case 10: return pt35::Key::Digit1;
    case 11: return pt35::Key::Digit2;
    case 12: return pt35::Key::Digit3;
    case 13: return pt35::Key::Digit4;
    case 14: return pt35::Key::Digit5;
    case 15: return pt35::Key::Digit6;
    case 19: return pt35::Key::Digit0;
    default: return pt35::Key::Other;
    }
}

pt35::Key keyFor(const QKeyEvent *ke)
{
    const pt35::Key digit = digitForKey(ke);
    if (digit != pt35::Key::Other)
        return digit;

    switch (ke->key()) {
    case Qt::Key_Print:
    case Qt::Key_SysReq:
        return pt35::Key::Select;
    case Qt::Key_Pause:
        return pt35::Key::Start;
    case Qt::Key_Up:
        return pt35::Key::Up;
    case Qt::Key_Down:
        return pt35::Key::Down;
    case Qt::Key_Left:
        return pt35::Key::Left;
    case Qt::Key_Right:
        return pt35::Key::Right;
    case Qt::Key_A:
        return pt35::Key::A;
    case Qt::Key_B:
        return pt35::Key::B;
    case Qt::Key_X:
        return pt35::Key::X;
    case Qt::Key_Y:
        return pt35::Key::Y;
    case Qt::Key_R:
        return pt35::Key::R;
    case Qt::Key_L:
        return ke->modifiers().testFlag(Qt::MetaModifier) ? pt35::Key::MetaL : pt35::Key::L;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return pt35::Key::Return;
    case Qt::Key_Escape:
        return pt35::Key::Escape;
    case Qt::Key_Space:
        return pt35::Key::Space;
    case Qt::Key_0:
        return pt35::Key::Digit0;
    case Qt::Key_1:
        return pt35::Key::Digit1;
    case Qt::Key_2:
        return pt35::Key::Digit2;
    case Qt::Key_3:
        return pt35::Key::Digit3;
    case Qt::Key_4:
        return pt35::Key::Digit4;
    case Qt::Key_5:
        return pt35::Key::Digit5;
    case Qt::Key_6:
        return pt35::Key::Digit6;
    default:
        return pt35::Key::Other;
    }
}

} // namespace

InputRouter::InputRouter(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_timer.setInterval(20);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &InputRouter::onTimeout);
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);
}

InputRouter::~InputRouter()
{
    if (QCoreApplication::instance())
        QCoreApplication::instance()->removeEventFilter(this);
}

QString InputRouter::appKind() const
{
    switch (m_appKind) {
    case pt35::AppKind::Home: return QStringLiteral("home");
    case pt35::AppKind::InProcess: return QStringLiteral("inProcess");
    case pt35::AppKind::External: return QStringLiteral("external");
    case pt35::AppKind::Console: return QStringLiteral("console");
    }
    return QStringLiteral("home");
}

void InputRouter::setAppKind(const QString &kind)
{
    pt35::AppKind next = pt35::AppKind::Home;
    if (kind == QLatin1String("inProcess"))
        next = pt35::AppKind::InProcess;
    else if (kind == QLatin1String("external"))
        next = pt35::AppKind::External;
    else if (kind == QLatin1String("console"))
        next = pt35::AppKind::Console;
    if (m_appKind == next)
        return;
    m_appKind = next;
    emit appKindChanged();
}

void InputRouter::setPanelOpen(bool open)
{
    if (m_panelOpen == open)
        return;
    m_panelOpen = open;
    emit panelOpenChanged();
}

void InputRouter::setLocked(bool locked)
{
    if (m_locked == locked)
        return;
    m_locked = locked;
    emit lockedChanged();
}

void InputRouter::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    QCoreApplication *app = QCoreApplication::instance();
    if (app) {
        if (enabled)
            app->installEventFilter(this);
        else
            app->removeEventFilter(this);
    }
    if (!enabled)
        m_timer.stop();
    emit enabledChanged();
}

bool InputRouter::textFocus() const
{
    // Pencere yöneticisi yokken focusObject() boş kalabilir; o durumda
    // pencerenin etkin odak öğesine bakılır.
    QObject *focus = QGuiApplication::focusObject();
    if (!focus && m_window)
        focus = m_window->activeFocusItem();
    if (!focus)
        return false;
    if (focus->inherits("QQuickTextInput") || focus->inherits("QQuickTextEdit"))
        return true;
    return focus->property("acceptsText").toBool();
}

pt35::RouterContext InputRouter::context() const
{
    pt35::RouterContext ctx;
    ctx.appKind = m_appKind;
    ctx.textFocus = textFocus();
    ctx.panelOpen = m_panelOpen;
    ctx.locked = m_locked;
    return ctx;
}

bool InputRouter::eventFilter(QObject *watched, QEvent *event)
{
    if (m_synthesizing)
        return false;

    const QEvent::Type type = event->type();
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease)
        return false;
    if (!watched || watched->thread() != thread())
        return false;
    if (!qobject_cast<QWindow *>(watched) && !qobject_cast<QQuickItem *>(watched))
        return false;

    // Tuş olayının geldiği pencereyi hatırla (odak API'si boş olabilir).
    if (auto *window = qobject_cast<QQuickWindow *>(watched)) {
        m_window = window;
    } else if (auto *item = qobject_cast<QQuickItem *>(watched)) {
        if (QQuickWindow *window = item->window())
            m_window = window;
    }

    auto *ke = static_cast<QKeyEvent *>(event);
    if (ke->isAutoRepeat()) {
        // Panel açıkken ve yutulan tuşların tekrarında olay uygulamaya sızmaz.
        if (m_panelOpen)
            return true;
        pt35::Key repeatKey = keyFor(ke);
        // Kilit tuşunun tekrarı Meta olmadan da gelebilir.
        if (ke->key() == Qt::Key_L && m_logic.lockDown())
            repeatKey = pt35::Key::MetaL;
        return m_logic.swallowsRepeat(repeatKey);
    }

    // Aynı olay birkaç nesneye teslim edilir; bir kez işle.
    if (ke == m_lastEvent && type == m_lastType && ke->key() == m_lastKey
        && ke->timestamp() == m_lastTs) {
        return false;
    }
    m_lastEvent = ke;
    m_lastType = type;
    m_lastKey = ke->key();
    m_lastTs = ke->timestamp();

    pt35::Key key = keyFor(ke);
    // Kilit tuşunun bırakışı Meta olmadan da gelebilir.
    if (type == QEvent::KeyRelease && ke->key() == Qt::Key_L && m_logic.lockDown())
        key = pt35::Key::MetaL;

    pt35::Modifiers mods;
    mods.ctrl = ke->modifiers().testFlag(Qt::ControlModifier);
    mods.shift = ke->modifiers().testFlag(Qt::ShiftModifier);
    mods.alt = ke->modifiers().testFlag(Qt::AltModifier);
    mods.meta = ke->modifiers().testFlag(Qt::MetaModifier);

    const pt35::RouterContext ctx = context();
    const int64_t now = m_clock.elapsed();
    const pt35::RouterOut out = (type == QEvent::KeyPress)
        ? m_logic.press(key, mods, ctx, now)
        : m_logic.release(key, mods, ctx, now);

    apply(out);
    syncTimer();
    return out.consume;
}

void InputRouter::apply(const pt35::RouterOut &out)
{
    switch (out.action) {
    case pt35::RouterAction::None: return;
    case pt35::RouterAction::OpenPanel: emit openPanel(); return;
    case pt35::RouterAction::ClosePanel: emit closePanel(); return;
    case pt35::RouterAction::PanelLeft: emit panelLeft(); return;
    case pt35::RouterAction::PanelRight: emit panelRight(); return;
    case pt35::RouterAction::PanelUp: emit panelUp(); return;
    case pt35::RouterAction::PanelDown: emit panelDown(); return;
    case pt35::RouterAction::PanelActivate: emit panelActivate(); return;
    case pt35::RouterAction::LastApp: emit lastApp(); return;
    case pt35::RouterAction::Home: emit home(); return;
    case pt35::RouterAction::OpenMenu: emit openMenu(); return;
    case pt35::RouterAction::Back: emit back(); return;
    case pt35::RouterAction::PrevSection: emit prevSection(); return;
    case pt35::RouterAction::NextSection: emit nextSection(); return;
    case pt35::RouterAction::Activate:
        synthesizeReturn();
        emit activate();
        return;
    case pt35::RouterAction::SwitchToApp: emit switchToApp(out.appNumber); return;
    case pt35::RouterAction::Lock: emit lock(); return;
    }
}

void InputRouter::synthesizeReturn()
{
    // Pencereye gönderilir: QQuickDeliveryAgent olayı odaklı öğeye ve
    // üst öğelere yayar. Pencere yoksa odak nesnesine düşülür.
    QObject *target = m_window.data();
    if (!target)
        target = QGuiApplication::focusWindow();
    if (!target)
        target = QGuiApplication::focusObject();
    if (!target)
        return;

    m_synthesizing = true;
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
    QCoreApplication::sendEvent(target, &press);
    QKeyEvent rel(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
    QCoreApplication::sendEvent(target, &rel);
    m_synthesizing = false;
}

void InputRouter::syncTimer()
{
    if (m_logic.pending()) {
        if (!m_timer.isActive())
            m_timer.start();
    } else if (m_timer.isActive()) {
        m_timer.stop();
    }
}

void InputRouter::onTimeout()
{
    apply(m_logic.tick(m_clock.elapsed(), context()));
    syncTimer();
}
