#include "displaysettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QQmlEngine>
#include <QSettings>

static const QStringList kSavers{QStringLiteral("clock"), QStringLiteral("stars"), QStringLiteral("rain")};

static QString configFilePath()
{
    const QString overridePath = qEnvironmentVariable("KONSOLOS_CONFIG");
    if (!overridePath.isEmpty())
        return overridePath;
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty())
        base = QDir::homePath() + QStringLiteral("/.config");
    return base + QStringLiteral("/konsolos/konsolos.conf");
}

DisplaySettings::DisplaySettings(QObject *parent)
    : QObject(parent)
    , m_path(configFilePath())
{
    const QSettings settings(m_path, QSettings::IniFormat);
    const QString saver = settings.value(QStringLiteral("display/saver"), kSavers.first()).toString();
    m_saver = kSavers.contains(saver) ? saver : QString();
    m_saverMinutes = qMax(0.0, settings.value(QStringLiteral("display/saver_after_minutes"), 5).toDouble());
    // [ekran] kapanma_dk is its earlier name.
    m_offMinutes = qMax(0.0, settings.value(QStringLiteral("display/off_after_minutes"),
                                            settings.value(QStringLiteral("ekran/kapanma_dk"), 0)).toDouble());
    m_lock = settings.value(QStringLiteral("display/lock"), false).toBool();
}

DisplaySettings *DisplaySettings::instance()
{
    static auto *settings = new DisplaySettings(QCoreApplication::instance());
    return settings;
}

DisplaySettings *DisplaySettings::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

void DisplaySettings::write(const char *key, const QVariant &value)
{
    QSettings settings(m_path, QSettings::IniFormat);
    settings.setValue(QLatin1String("display/") + QLatin1String(key), value);
    emit changed();
}

void DisplaySettings::setSaver(const QString &saver)
{
    if (m_saver == saver || !(saver.isEmpty() || kSavers.contains(saver)))
        return;
    m_saver = saver;
    write("saver", saver.isEmpty() ? QStringLiteral("none") : saver);
}

void DisplaySettings::setSaverMinutes(double minutes)
{
    if (minutes < 0 || qFuzzyCompare(m_saverMinutes + 1, minutes + 1))
        return;
    m_saverMinutes = minutes;
    write("saver_after_minutes", minutes);
}

void DisplaySettings::setOffMinutes(double minutes)
{
    if (minutes < 0 || qFuzzyCompare(m_offMinutes + 1, minutes + 1))
        return;
    m_offMinutes = minutes;
    write("off_after_minutes", minutes);
}

void DisplaySettings::setLock(bool lock)
{
    if (m_lock == lock)
        return;
    m_lock = lock;
    write("lock", lock);
}
