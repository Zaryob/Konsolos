#include "gesturefilter.h"

#include <QKeyEvent>
#include <QQuickItem>
#include <QWindow>

namespace {

pt35::Btn buttonFor(const QKeyEvent *ke)
{
    switch (ke->key()) {
    case Qt::Key_Print:
    case Qt::Key_SysReq:
        return pt35::Btn::Select;
    case Qt::Key_Pause:
        return pt35::Btn::Start;
    case Qt::Key_Left:
        return pt35::Btn::Left;
    case Qt::Key_Right:
        return pt35::Btn::Right;
    default:
        break;
    }
    // Kilit tuşu Meta+L gönderir; Meta ayrı bir tuş olarak da gelebilir.
    if (ke->key() == Qt::Key_L && (ke->modifiers() & Qt::MetaModifier))
        return pt35::Btn::Lock;
    return pt35::Btn::Other;
}

} // namespace

GestureFilter::GestureFilter(QObject *parent)
    : QObject(parent)
{
    m_clock.start();
    m_timer.setInterval(20);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &GestureFilter::onTimeout);
    m_gestures.setHomeVisible(m_homeVisible);
}

void GestureFilter::setHomeVisible(bool visible)
{
    if (m_homeVisible == visible)
        return;
    m_homeVisible = visible;
    m_gestures.setHomeVisible(visible);
    emit homeVisibleChanged();
}

bool GestureFilter::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease)
        return false;
    if (!watched || watched->thread() != thread())
        return false;
    if (!qobject_cast<QWindow *>(watched) && !qobject_cast<QQuickItem *>(watched))
        return false;

    auto *ke = static_cast<QKeyEvent *>(event);
    if (ke->isAutoRepeat())
        return false;

    if (ke == m_lastEvent && type == m_lastType && ke->key() == m_lastKey
        && ke->timestamp() == m_lastTs) {
        return false;
    }
    m_lastEvent = ke;
    m_lastType = type;
    m_lastKey = ke->key();
    m_lastTs = ke->timestamp();

    const bool press = (type == QEvent::KeyPress);
    pt35::Btn btn = buttonFor(ke);
    if (!press) {
        // Kilit tuşunun bırakışı Meta olmadan da gelebilir.
        if (m_lockKeyDown && ke->key() == Qt::Key_L) {
            btn = pt35::Btn::Lock;
            m_lockKeyDown = false;
        }
    } else if (btn == pt35::Btn::Lock) {
        m_lockKeyDown = true;
    }

    const int64_t now = m_clock.elapsed();
    const pt35::GestureOut out = press ? m_gestures.press(btn, now)
                                       : m_gestures.release(btn, now);
    apply(out);
    syncTimer();
    return out.consume;
}

void GestureFilter::apply(const pt35::GestureOut &out)
{
    if (out.home)
        emit homeRequested();
    if (out.quickSettings)
        emit quickSettingsRequested();
    if (out.lock)
        emit lockRequested();
    if (out.selectShort)
        emit selectShortPressed();
    if (out.startShort)
        emit startShortPressed();
    if (out.switcherStep != 0)
        emit switcherStep(out.switcherStep);
    if (out.switcherCommit)
        emit switcherCommit();
    if (out.switcherCancel)
        emit switcherCancel();
}

void GestureFilter::syncTimer()
{
    if (m_gestures.pending()) {
        if (!m_timer.isActive())
            m_timer.start();
    } else if (m_timer.isActive()) {
        m_timer.stop();
    }
}

void GestureFilter::onTimeout()
{
    apply(m_gestures.tick(m_clock.elapsed()));
    syncTimer();
}
