#include "terminalsettings.h"

#include <QByteArray>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QLatin1Char>
#include <QLatin1String>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

#include "terminalthemes.h"

namespace {

QString configFilePath()
{
    const QByteArray overridePath = qgetenv("KONSOLOS_CONFIG");
    if (!overridePath.isEmpty())
        return QString::fromLocal8Bit(overridePath);

    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty()) {
        const QString home = qEnvironmentVariable("HOME");
        if (!home.isEmpty())
            base = home + QStringLiteral("/.config");
    }
    if (base.isEmpty())
        base = QStringLiteral(".");
    return base + QStringLiteral("/konsolos/konsolos.conf");
}

QString colorText(uint32_t value)
{
    return QStringLiteral("#%1")
        .arg(value & 0xFFFFFFu, 6, 16, QLatin1Char('0'))
        .toUpper();
}

} // namespace

TerminalSettings::TerminalSettings(QObject *parent)
    : QObject(parent)
    , m_settings(configFilePath(), QSettings::IniFormat)
{
    m_settings.beginGroup(QStringLiteral("terminal"));

    m_fontFamilies = {QStringLiteral("JetBrains Mono"), QStringLiteral("Iosevka Term"),
                      QStringLiteral("Terminus")};
    // Kurulu olmayan yazı tipi seçenek olarak sunulmaz; varsayılan hep kalır.
    for (int k = int(m_fontFamilies.size()) - 1; k > 0; --k) {
        if (!fontAvailable(m_fontFamilies.at(k)))
            m_fontFamilies.removeAt(k);
    }
    m_fontSizes = {11, 12, 13, 15, 17};

    const QString storedFamily = m_settings.value(QStringLiteral("fontFamily")).toString();
    m_fontFamily = m_fontFamilies.contains(storedFamily) ? storedFamily
                                                        : QStringLiteral("JetBrains Mono");

    bool sizeOk = false;
    const int storedSize = m_settings.value(QStringLiteral("fontSize")).toInt(&sizeOk);
    m_fontSize = sizeOk ? qBound(11, storedSize, 17) : 13;

    const QString storedTheme = m_settings.value(QStringLiteral("theme")).toString();
    m_theme = themeValid(storedTheme) ? storedTheme : QStringLiteral("gece");

    const QString storedCursor = m_settings.value(QStringLiteral("cursorStyle")).toString();
    m_cursorStyle = (storedCursor == QLatin1String("bar")) ? QStringLiteral("bar")
                                                          : QStringLiteral("block");

    const QString storedKeybar = m_settings.value(QStringLiteral("keybarMode")).toString();
    if (storedKeybar == QLatin1String("show") || storedKeybar == QLatin1String("hide"))
        m_keybarMode = storedKeybar;
    else
        m_keybarMode = QStringLiteral("auto");

    m_themes = buildThemes();
}

void TerminalSettings::writeValue(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
    m_settings.sync();
}

bool TerminalSettings::themeValid(const QString &id) const
{
    for (const konsolosterm::TerminalTheme &theme : konsolosterm::terminalThemes()) {
        if (id == QLatin1String(theme.id))
            return true;
    }
    return false;
}

QString TerminalSettings::themeName(const QString &id) const
{
    if (id == QLatin1String("gece"))
        return tr("Gece");
    if (id == QLatin1String("kehribar"))
        return tr("Kehribar");
    if (id == QLatin1String("fosfor"))
        return tr("Fosfor");
    if (id == QLatin1String("kagit"))
        return tr("Kâğıt");
    return id;
}

QVariantList TerminalSettings::buildThemes() const
{
    QVariantList list;
    for (const konsolosterm::TerminalTheme &theme : konsolosterm::terminalThemes()) {
        const QString id = QString::fromLatin1(theme.id);
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), id);
        entry.insert(QStringLiteral("name"), themeName(id));
        entry.insert(QStringLiteral("bg"), colorText(theme.palette.bg));
        entry.insert(QStringLiteral("fg"), colorText(theme.palette.fg));
        entry.insert(QStringLiteral("accent"), colorText(theme.accent));
        entry.insert(QStringLiteral("cursor"), colorText(theme.cursor));
        list.append(entry);
    }
    return list;
}

void TerminalSettings::setFontFamily(const QString &family)
{
    if (!m_fontFamilies.contains(family))
        return;
    if (m_fontFamily == family)
        return;
    m_fontFamily = family;
    writeValue(QStringLiteral("fontFamily"), family);
    emit fontFamilyChanged();
}

void TerminalSettings::setFontSize(int size)
{
    const int value = qBound(11, size, 17);
    if (m_fontSize == value)
        return;
    m_fontSize = value;
    writeValue(QStringLiteral("fontSize"), value);
    emit fontSizeChanged();
}

void TerminalSettings::setTheme(const QString &theme)
{
    if (!themeValid(theme))
        return;
    if (m_theme == theme)
        return;
    m_theme = theme;
    writeValue(QStringLiteral("theme"), theme);
    emit themeChanged();
}

void TerminalSettings::setCursorStyle(const QString &style)
{
    const QString value = (style == QLatin1String("bar")) ? QStringLiteral("bar")
                                                          : QStringLiteral("block");
    if (m_cursorStyle == value)
        return;
    m_cursorStyle = value;
    writeValue(QStringLiteral("cursorStyle"), value);
    emit cursorStyleChanged();
}

void TerminalSettings::setKeybarMode(const QString &mode)
{
    if (mode != QLatin1String("auto") && mode != QLatin1String("show")
        && mode != QLatin1String("hide"))
        return;
    if (m_keybarMode == mode)
        return;
    m_keybarMode = mode;
    writeValue(QStringLiteral("keybarMode"), mode);
    emit keybarModeChanged();
}

bool TerminalSettings::fontAvailable(const QString &family) const
{
    const QStringList families = QFontDatabase::families();
    for (const QString &name : families) {
        if (name.compare(family, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

QString TerminalSettings::resolvedFamily(const QString &family) const
{
    if (fontAvailable(family))
        return family;
    if (fontAvailable(QStringLiteral("JetBrains Mono")))
        return QStringLiteral("JetBrains Mono");
    return QStringLiteral("monospace");
}

int TerminalSettings::lineHeightFor(int size) const
{
    if (size < 1)
        size = 1;
    return qRound(size * 1.23);
}

QSize TerminalSettings::gridFor(const QString &family, int size, int width, int height) const
{
    QFont font(resolvedFamily(family));
    font.setPixelSize(std::max(1, size));

    const QFontMetricsF metrics(font);
    const qreal advance = metrics.horizontalAdvance(QLatin1Char('M'));
    const int lineHeight = std::max(1, lineHeightFor(size));

    const int columns = advance > 0.0 ? static_cast<int>(std::floor(width / advance)) : 2;
    const int rows = static_cast<int>(std::floor(height / static_cast<qreal>(lineHeight)));
    return QSize(std::max(2, columns), std::max(2, rows));
}

QVariantMap TerminalSettings::themeInfo(const QString &id) const
{
    const konsolosterm::TerminalTheme &theme = konsolosterm::terminalTheme(id);
    const QString themeId = QString::fromLatin1(theme.id);

    QVariantMap map;
    map.insert(QStringLiteral("id"), themeId);
    map.insert(QStringLiteral("name"), themeName(themeId));
    map.insert(QStringLiteral("bg"), colorText(theme.palette.bg));
    map.insert(QStringLiteral("fg"), colorText(theme.palette.fg));
    map.insert(QStringLiteral("accent"), colorText(theme.accent));
    map.insert(QStringLiteral("cursor"), colorText(theme.cursor));
    return map;
}
