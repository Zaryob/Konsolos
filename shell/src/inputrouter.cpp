#include "inputrouter.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWindow>

namespace {

// With Ctrl+Shift held, key() gives the shifted symbol (e.g. Key_Exclam),
// so digits are matched by scancode first.
konsolos::Key digitForKey(const QKeyEvent *ke)
{
    // xkb keycode = evdev + 8: 10..17 -> 1..8, 19 -> 0.
    switch (ke->nativeScanCode()) {
    case 10: return konsolos::Key::Digit1;
    case 11: return konsolos::Key::Digit2;
    case 12: return konsolos::Key::Digit3;
    case 13: return konsolos::Key::Digit4;
    case 14: return konsolos::Key::Digit5;
    case 15: return konsolos::Key::Digit6;
    case 16: return konsolos::Key::Digit7;
    case 17: return konsolos::Key::Digit8;
    case 19: return konsolos::Key::Digit0;
    default: return konsolos::Key::Other;
    }
}

konsolos::Key keyFor(const QKeyEvent *ke)
{
    const konsolos::Key digit = digitForKey(ke);
    if (digit != konsolos::Key::Other)
        return digit;

    switch (ke->key()) {
    case Qt::Key_Print:
    case Qt::Key_SysReq:
        return konsolos::Key::Select;
    case Qt::Key_Pause:
        return konsolos::Key::Start;
    case Qt::Key_Up:
        return konsolos::Key::Up;
    case Qt::Key_Down:
        return konsolos::Key::Down;
    case Qt::Key_Left:
        return konsolos::Key::Left;
    case Qt::Key_Right:
        return konsolos::Key::Right;
    case Qt::Key_A:
        return konsolos::Key::A;
    case Qt::Key_B:
        return konsolos::Key::B;
    case Qt::Key_X:
        return konsolos::Key::X;
    case Qt::Key_Y:
        return konsolos::Key::Y;
    case Qt::Key_R:
        return konsolos::Key::R;
    case Qt::Key_L:
        return ke->modifiers().testFlag(Qt::MetaModifier) ? konsolos::Key::MetaL : konsolos::Key::L;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return konsolos::Key::Return;
    case Qt::Key_Escape:
        return konsolos::Key::Escape;
    case Qt::Key_Space:
        return konsolos::Key::Space;
    case Qt::Key_0:
        return konsolos::Key::Digit0;
    case Qt::Key_1:
        return konsolos::Key::Digit1;
    case Qt::Key_2:
        return konsolos::Key::Digit2;
    case Qt::Key_3:
        return konsolos::Key::Digit3;
    case Qt::Key_4:
        return konsolos::Key::Digit4;
    case Qt::Key_5:
        return konsolos::Key::Digit5;
    case Qt::Key_6:
        return konsolos::Key::Digit6;
    case Qt::Key_7:
        return konsolos::Key::Digit7;
    case Qt::Key_8:
        return konsolos::Key::Digit8;
    default:
        return konsolos::Key::Other;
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
    case konsolos::AppKind::Home: return QStringLiteral("home");
    case konsolos::AppKind::InProcess: return QStringLiteral("inProcess");
    case konsolos::AppKind::External: return QStringLiteral("external");
    case konsolos::AppKind::Console: return QStringLiteral("console");
    }
    return QStringLiteral("home");
}

void InputRouter::setAppKind(const QString &kind)
{
    konsolos::AppKind next = konsolos::AppKind::Home;
    if (kind == QLatin1String("inProcess"))
        next = konsolos::AppKind::InProcess;
    else if (kind == QLatin1String("external"))
        next = konsolos::AppKind::External;
    else if (kind == QLatin1String("console"))
        next = konsolos::AppKind::Console;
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
    // Without a window manager focusObject() can be empty; the window's active focus
    // item is used then.
    QObject *focus = QGuiApplication::focusObject();
    if (!focus && m_window)
        focus = m_window->activeFocusItem();
    if (!focus)
        return false;
    if (focus->inherits("QQuickTextInput") || focus->inherits("QQuickTextEdit"))
        return true;
    return focus->property("acceptsText").toBool();
}

konsolos::RouterContext InputRouter::context() const
{
    konsolos::RouterContext ctx;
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
    // For the idle counter: typing and touching are activity too.
    if (type == QEvent::KeyPress || type == QEvent::MouseButtonPress || type == QEvent::MouseMove
        || type == QEvent::TouchBegin || type == QEvent::TouchUpdate || type == QEvent::Wheel) {
        const qint64 nowMs = m_clock.elapsed();
        if (nowMs - m_lastActivityMs >= 1000) {
            m_lastActivityMs = nowMs;
            emit activity();
        }
    }
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease)
        return false;
    if (!watched || watched->thread() != thread())
        return false;
    if (!qobject_cast<QWindow *>(watched) && !qobject_cast<QQuickItem *>(watched))
        return false;

    // Remember the window the key event came from (the focus API may be empty).
    if (auto *window = qobject_cast<QQuickWindow *>(watched)) {
        m_window = window;
    } else if (auto *item = qobject_cast<QQuickItem *>(watched)) {
        if (QQuickWindow *window = item->window())
            m_window = window;
    }

    auto *ke = static_cast<QKeyEvent *>(event);
    // Seen again at another object, the same press must not count twice.
    const bool again = ke == m_lastEvent && type == m_lastType && ke->key() == m_lastKey
        && ke->timestamp() == m_lastTs;
    if (hardwareKey(ke->key(), type == QEvent::KeyPress && !again, ke->isAutoRepeat())) {
        m_lastEvent = ke;
        m_lastType = type;
        m_lastKey = ke->key();
        m_lastTs = ke->timestamp();
        return true;
    }
    if (ke->isAutoRepeat()) {
        // With the panel open, and for repeats of swallowed keys, nothing leaks to the app.
        if (m_panelOpen)
            return true;
        konsolos::Key repeatKey = keyFor(ke);
        // The repeat of the lock key can arrive without Meta.
        if (ke->key() == Qt::Key_L && m_logic.lockDown())
            repeatKey = konsolos::Key::MetaL;
        return m_logic.swallowsRepeat(repeatKey);
    }

    // The same event is delivered to several objects; handle it once.
    if (again)
        return false;
    m_lastEvent = ke;
    m_lastType = type;
    m_lastKey = ke->key();
    m_lastTs = ke->timestamp();

    konsolos::Key key = keyFor(ke);
    // The release of the lock key can arrive without Meta.
    if (type == QEvent::KeyRelease && ke->key() == Qt::Key_L && m_logic.lockDown())
        key = konsolos::Key::MetaL;

    konsolos::Modifiers mods;
    mods.ctrl = ke->modifiers().testFlag(Qt::ControlModifier);
    mods.shift = ke->modifiers().testFlag(Qt::ShiftModifier);
    mods.alt = ke->modifiers().testFlag(Qt::AltModifier);
    mods.meta = ke->modifiers().testFlag(Qt::MetaModifier);

    const konsolos::RouterContext ctx = context();
    const int64_t now = m_clock.elapsed();
    const konsolos::RouterOut out = (type == QEvent::KeyPress)
        ? m_logic.press(key, mods, ctx, now)
        : m_logic.release(key, mods, ctx, now);

    apply(out);
    syncTimer();
    return out.consume;
}

// True when the key is one of these, which no app gets.
bool InputRouter::hardwareKey(int key, bool press, bool repeat)
{
    switch (key) {
    case Qt::Key_MediaPrevious:
    case Qt::Key_MediaNext:
        if (press && !repeat)
            emit mediaKey(key == Qt::Key_MediaNext ? 1 : -1);
        return true;
    case Qt::Key_MediaPlay:
    case Qt::Key_MediaPause:
    case Qt::Key_MediaTogglePlayPause:
        if (press && !repeat)
            emit mediaKey(0);
        return true;
    case Qt::Key_VolumeMute:
        if (press && !repeat)
            emit volumeKey(0);
        return true;
    case Qt::Key_VolumeDown:
    case Qt::Key_VolumeUp:
        if (press)
            emit volumeKey(key == Qt::Key_VolumeUp ? 1 : -1);
        return true;
    case Qt::Key_MonBrightnessDown:
    case Qt::Key_MonBrightnessUp:
        if (press)
            emit brightnessKey(key == Qt::Key_MonBrightnessUp ? 1 : -1);
        return true;
    default:
        return false;
    }
}

void InputRouter::apply(const konsolos::RouterOut &out)
{
    switch (out.action) {
    case konsolos::RouterAction::None: return;
    case konsolos::RouterAction::OpenPanel: emit openPanel(); return;
    case konsolos::RouterAction::ClosePanel: emit closePanel(); return;
    case konsolos::RouterAction::PanelLeft: emit panelLeft(); return;
    case konsolos::RouterAction::PanelRight: emit panelRight(); return;
    case konsolos::RouterAction::PanelUp: emit panelUp(); return;
    case konsolos::RouterAction::PanelDown: emit panelDown(); return;
    case konsolos::RouterAction::PanelActivate: emit panelActivate(); return;
    case konsolos::RouterAction::PanelClose: emit panelClose(); return;
    case konsolos::RouterAction::VolumeDown: emit volumeStep(-5); return;
    case konsolos::RouterAction::VolumeUp: emit volumeStep(5); return;
    case konsolos::RouterAction::LastApp: emit lastApp(); return;
    case konsolos::RouterAction::Home: emit home(); return;
    case konsolos::RouterAction::OpenMenu: emit openMenu(); return;
    case konsolos::RouterAction::OpenSettings: emit openSettings(); return;
    case konsolos::RouterAction::Back: emit back(); return;
    case konsolos::RouterAction::PrevSection: emit prevSection(); return;
    case konsolos::RouterAction::NextSection: emit nextSection(); return;
    case konsolos::RouterAction::Activate:
        if (m_questionOpen) {
            emit questionAccepted();
            return;
        }
        synthesizeKey(Qt::Key_Return, QStringLiteral("\r"));
        emit activate();
        return;
    case konsolos::RouterAction::SwitchToApp: emit switchToApp(out.appNumber); return;
    case konsolos::RouterAction::Lock: emit lock(); return;
    case konsolos::RouterAction::Escape:
        emit closePanel();
        // Sent once the panel has closed and focus is back in the app.
        QTimer::singleShot(60, this, [this] { synthesizeKey(Qt::Key_Escape, QStringLiteral("\x1b")); });
        return;
    }
}

void InputRouter::synthesizeKey(int key, const QString &text)
{
    // Sent to the window: QQuickDeliveryAgent passes the event to the focused item and
    // its parents. Without a window it goes to the focus object.
    QObject *target = m_window.data();
    if (!target)
        target = QGuiApplication::focusWindow();
    if (!target)
        target = QGuiApplication::focusObject();
    if (!target)
        return;

    m_synthesizing = true;
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(target, &press);
    QKeyEvent rel(QEvent::KeyRelease, key, Qt::NoModifier, text);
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
