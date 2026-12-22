#include "keytap.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QKeyEvent>
#include <QWindow>

namespace {

int qtKey(const QString &name)
{
    static const QHash<QString, int> keys = {
        {QStringLiteral("A"), Qt::Key_A}, {QStringLiteral("B"), Qt::Key_B},
        {QStringLiteral("X"), Qt::Key_X}, {QStringLiteral("Y"), Qt::Key_Y},
        {QStringLiteral("L"), Qt::Key_L}, {QStringLiteral("R"), Qt::Key_R},
        {QStringLiteral("START"), Qt::Key_Pause}, {QStringLiteral("SELECT"), Qt::Key_Print},
        {QStringLiteral("Esc"), Qt::Key_Escape}, {QStringLiteral("Enter"), Qt::Key_Return},
        {QStringLiteral("↵"), Qt::Key_Return}, {QStringLiteral("Tab"), Qt::Key_Tab},
        {QStringLiteral("F2"), Qt::Key_F2}, {QStringLiteral("F10"), Qt::Key_F10},
        {QStringLiteral("F11"), Qt::Key_F11}, {QStringLiteral("/"), Qt::Key_Slash},
        {QStringLiteral("ScrollLock"), Qt::Key_ScrollLock},
    };
    return keys.value(name, 0);
}

} // namespace

bool KeyTap::canSend(const QString &key)
{
    return qtKey(key) != 0;
}

bool KeyTap::send(const QString &key)
{
    const int code = qtKey(key);
    if (code == 0)
        return false;

    QWindow *window = QGuiApplication::focusWindow();
    if (!window && !QGuiApplication::topLevelWindows().isEmpty())
        window = QGuiApplication::topLevelWindows().constFirst();
    if (!window)
        return false;

    // The text stays empty, so that letter keys do not type into a text box.
    const QString text = code == Qt::Key_Return ? QStringLiteral("\r") : QString();
    QCoreApplication::postEvent(window, new QKeyEvent(QEvent::KeyPress, code, Qt::NoModifier, text));
    QCoreApplication::postEvent(window, new QKeyEvent(QEvent::KeyRelease, code, Qt::NoModifier, text));
    return true;
}
