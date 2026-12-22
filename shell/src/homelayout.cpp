#include "homelayout.h"

#include <QDir>
#include <QSettings>

namespace {

const QString kKey = QStringLiteral("home/tiles");

QString configFilePath()
{
    const QString overridePath = qEnvironmentVariable("KONSOLOS_CONFIG");
    if (!overridePath.isEmpty())
        return overridePath;
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    return base + QStringLiteral("/konsolos/konsolos.conf");
}

} // namespace

HomeLayout::HomeLayout(QObject *parent)
    : QObject(parent)
{
    const QSettings settings(configFilePath(), QSettings::IniFormat);
    m_chosen = settings.value(kKey).toStringList().mid(0, kSlots);
}

QStringList HomeLayout::resolve(const QStringList &available) const
{
    QStringList shown;
    for (const QString &id : m_chosen)
        shown << (available.contains(id) && !shown.contains(id) ? id : QString());
    while (shown.size() < kSlots)
        shown << QString();

    for (QString &place : shown) {
        if (!place.isEmpty())
            continue;
        for (const QString &id : available) {
            if (!shown.contains(id)) {
                place = id;
                break;
            }
        }
    }
    shown.removeAll(QString());
    return shown;
}

void HomeLayout::place(const QStringList &shown, int slot, const QString &id)
{
    if (id.isEmpty() || slot < 0 || slot >= shown.size())
        return;
    QStringList next = shown;
    const int old = int(next.indexOf(id));
    if (old == slot)
        return;
    if (old >= 0)
        next.swapItemsAt(old, slot);
    else
        next[slot] = id;

    m_chosen = next;
    QSettings settings(configFilePath(), QSettings::IniFormat);
    settings.setValue(kKey, m_chosen);
    settings.sync();
    emit chosenChanged();
}
