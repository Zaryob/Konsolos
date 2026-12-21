#include "notifier.h"

#include <QQmlEngine>

namespace {
Notifier *g_instance = nullptr;
}

Notifier::Notifier(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(3000);
    connect(&m_timer, &QTimer::timeout, this, &Notifier::dismiss);
}

Notifier *Notifier::instance()
{
    if (!g_instance)
        g_instance = new Notifier;
    return g_instance;
}

std::unique_ptr<Notifier> Notifier::createForTest()
{
    return std::unique_ptr<Notifier>(new Notifier);
}

Notifier *Notifier::create(QQmlEngine *, QJSEngine *)
{
    Notifier *n = instance();
    // The engine must not delete it on shutdown: it lives as long as the process.
    QQmlEngine::setObjectOwnership(n, QQmlEngine::CppOwnership);
    return n;
}

bool Notifier::isCritical(const QString &category)
{
    return category == QLatin1String("battery") || category == QLatin1String("temperature");
}

bool Notifier::contains(const QString &text) const
{
    if (m_showing && m_current.text == text)
        return true;
    for (const Item &i : m_queue) {
        if (i.text == text)
            return true;
    }
    for (const Item &i : m_held) {
        if (i.text == text)
            return true;
    }
    return false;
}

void Notifier::post(const QString &text, const QString &kind, const QString &category)
{
    const QString t = text.trimmed();
    if (t.isEmpty() || contains(t))
        return;
    Item item{t, kind.isEmpty() ? QStringLiteral("info") : kind,
              category.isEmpty() ? QStringLiteral("general") : category};

    if (m_gameMode && !isCritical(item.category)) {
        // Shown once the game ends; the oldest are dropped.
        m_held.append(item);
        while (m_held.size() > kMaxHeld)
            m_held.removeFirst();
        return;
    }

    if (isCritical(item.category)) {
        // Warnings go to the front of the queue.
        int at = 0;
        while (at < m_queue.size() && isCritical(m_queue.at(at).category))
            ++at;
        m_queue.insert(at, item);
    } else {
        m_queue.append(item);
    }
    while (m_queue.size() > kMaxQueue)
        m_queue.removeLast();
    emit pendingChanged();

    if (!m_showing)
        showNext();
}

void Notifier::dismiss()
{
    m_timer.stop();
    if (!m_showing && m_queue.isEmpty())
        return;
    m_showing = false;
    m_current = {};
    emit currentChanged();
    showNext();
}

void Notifier::showNext()
{
    if (m_queue.isEmpty())
        return;
    m_current = m_queue.takeFirst();
    m_showing = true;
    emit pendingChanged();
    emit currentChanged();
    m_timer.start();
}

void Notifier::setGameMode(bool on)
{
    if (m_gameMode == on)
        return;
    m_gameMode = on;
    emit gameModeChanged();

    if (on) {
        // When a game starts, ordinary notifications on screen and in the queue are held.
        QList<Item> keep;
        for (const Item &i : std::as_const(m_queue)) {
            if (isCritical(i.category))
                keep.append(i);
            else
                m_held.append(i);
        }
        m_queue = keep;
        if (m_showing && !isCritical(m_current.category)) {
            m_held.prepend(m_current);
            m_timer.stop();
            m_showing = false;
            m_current = {};
            emit currentChanged();
        }
        while (m_held.size() > kMaxHeld)
            m_held.removeFirst();
        emit pendingChanged();
        if (!m_showing)
            showNext();
        return;
    }

    const QList<Item> held = m_held;
    m_held.clear();
    for (const Item &i : held)
        post(i.text, i.kind, i.category);
}

void Notifier::setDuration(int ms)
{
    ms = qBound(500, ms, 30000);
    if (ms == m_timer.interval())
        return;
    m_timer.setInterval(ms);
    emit durationChanged();
}
