#include "themestore.h"
#include "logintheme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QtQml/QQmlEngine>

#include <algorithm>

namespace {

constexpr qint64 maxUserThemeSize = 64 * 1024;

const QStringList &builtinIds()
{
    static const QStringList ids = {QStringLiteral("night"), QStringLiteral("amber"),
                                    QStringLiteral("phosphor"), QStringLiteral("raspberry"),
                                    QStringLiteral("raspberry-light"), QStringLiteral("paper")};
    return ids;
}

QString resourcePath(const QString &id)
{
    return QStringLiteral(":/qt/qml/Konsolos/Common/themes/") + id + QStringLiteral(".json");
}

QString defaultSettingsPath()
{
    const QByteArray custom = qgetenv("KONSOLOS_CONFIG");
    if (!custom.isEmpty())
        return QString::fromLocal8Bit(custom);
    const QByteArray xdg = qgetenv("XDG_CONFIG_HOME");
    if (!xdg.isEmpty())
        return QString::fromLocal8Bit(xdg) + QStringLiteral("/konsolos/konsolos.conf");
    return QDir::homePath() + QStringLiteral("/.config/konsolos/konsolos.conf");
}

QJsonObject readJsonFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return {};
    return document.object();
}

bool isValidUserId(const QString &id)
{
    static const QRegularExpression re(QStringLiteral("\\A[a-z0-9][a-z0-9_-]{0,31}\\z"));
    return re.match(id).hasMatch();
}

QVariantMap themePreview(const ThemeData &data, bool user, const QString &name)
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), data.id);
    map.insert(QStringLiteral("name"), name);
    map.insert(QStringLiteral("user"), user);
    map.insert(QStringLiteral("dark"), data.dark);
    for (const char *token : {"bg", "panel", "border", "text", "muted", "accent"})
        map.insert(QLatin1String(token), data.colors.value(QLatin1String(token)));
    return map;
}

} // namespace

ThemeStore::ThemeStore(QObject *parent)
    : QObject(parent)
    , m_settingsPath(defaultSettingsPath())
{
    loadBuiltins();

    m_watcher = new QFileSystemWatcher(this);
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, &ThemeStore::scheduleRefresh);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &ThemeStore::scheduleRefresh);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(150);
    connect(m_timer, &QTimer::timeout, this, &ThemeStore::refresh);

    refresh();
}

ThemeStore *ThemeStore::instance()
{
    static ThemeStore *store = new ThemeStore;
    return store;
}

ThemeStore *ThemeStore::create(QQmlEngine *, QJSEngine *jsEngine)
{
    ThemeStore *store = instance();
    if (jsEngine)
        QJSEngine::setObjectOwnership(store, QJSEngine::CppOwnership);
    return store;
}

QString ThemeStore::builtinName(const QString &id)
{
    if (id == QLatin1String("night"))
        return tr("Gece");
    if (id == QLatin1String("amber"))
        return tr("Kehribar");
    if (id == QLatin1String("phosphor"))
        return tr("Fosfor");
    if (id == QLatin1String("raspberry"))
        return tr("Ahududu");
    if (id == QLatin1String("raspberry-light"))
        return tr("Açık ahududu");
    if (id == QLatin1String("paper"))
        return tr("Kâğıt");
    return id;
}

bool ThemeStore::select(const QString &id)
{
    if (!m_builtins.contains(id) && !m_userThemes.contains(id))
        return false;

    QDir().mkpath(QFileInfo(m_settingsPath).absolutePath());
    {
        QSettings settings(m_settingsPath, QSettings::IniFormat);
        settings.setValue(QStringLiteral("appearance/theme"), id);
        settings.sync();
    }
    refresh();
    return true;
}

void ThemeStore::refresh()
{
    loadUserThemes();
    rebuildThemes();

    QString id;
    {
        QSettings settings(m_settingsPath, QSettings::IniFormat);
        id = settings.value(QStringLiteral("appearance/theme")).toString().trimmed();
    }
    apply(id);
    updateWatchers();
    if (m_shared)
        writeForLogin();
}

void ThemeStore::shareWithLogin()
{
    m_shared = true;
    writeForLogin();
}

void ThemeStore::writeForLogin()
{
    QJsonObject theme{{QStringLiteral("id"), m_current}};
    if (m_userSources.contains(m_current))
        theme.insert(QStringLiteral("theme"), m_userSources.value(m_current));
    QString error;
    if (!logintheme::write(theme, &error) && !error.isEmpty())
        report(QStringLiteral("cannot leave the theme for the login screen: ") + error);
}

void ThemeStore::showThemeOf(const QString &user)
{
    const QJsonObject theme = logintheme::read(user);
    const QString id = theme.value(QStringLiteral("id")).toString();
    const QJsonObject own = theme.value(QStringLiteral("theme")).toObject();
    if (own.isEmpty() || m_builtins.contains(id)) {
        apply(id);
        return;
    }
    QStringList warnings;
    show(themeFromJson(id, own, m_base, &warnings));
}

void ThemeStore::loadBuiltins()
{
    m_base = readJsonFile(resourcePath(QStringLiteral("night")));
    for (const QString &id : builtinIds()) {
        const QJsonObject json =
            m_base.isEmpty() || id != QLatin1String("night") ? readJsonFile(resourcePath(id))
                                                             : m_base;
        if (json.isEmpty()) {
            qWarning("ThemeStore: built-in theme \"%s\" is missing", qPrintable(id));
            continue;
        }
        const QJsonObject base = m_base.isEmpty() ? json : m_base;
        QStringList warnings;
        const ThemeData data = themeFromJson(id, json, base, &warnings);
        for (const QString &warning : warnings)
            qWarning("ThemeStore: %s", qPrintable(warning));
        m_builtins.insert(id, data);
    }
}

// The folder is read again after every change; each problem is logged only once.
void ThemeStore::report(const QString &problem)
{
    if (m_reported.contains(problem))
        return;
    m_reported.insert(problem);
    qWarning("ThemeStore: %s", qPrintable(problem));
}

void ThemeStore::loadUserThemes()
{
    m_userThemes.clear();
    m_userSources.clear();

    const QString folder =
        QFileInfo(m_settingsPath).absolutePath() + QStringLiteral("/themes");
    QDir dir(folder);
    if (!dir.exists())
        return;

    const QFileInfoList files =
        dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QFileInfo &info : files) {
        const QString id = info.completeBaseName();
        if (builtinIds().contains(id))
            continue;
        if (!isValidUserId(id)) {
            report(QStringLiteral("skipping theme with a bad id: ") + info.absoluteFilePath());
            continue;
        }
        if (info.size() > maxUserThemeSize) {
            report(QStringLiteral("skipping oversized theme: ") + info.absoluteFilePath());
            continue;
        }
        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly)) {
            report(QStringLiteral("cannot read theme: ") + info.absoluteFilePath());
            continue;
        }
        QJsonParseError error{};
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !document.isObject()) {
            report(QStringLiteral("broken theme JSON: ") + info.absoluteFilePath());
            continue;
        }
        QStringList warnings;
        const ThemeData data = themeFromJson(id, document.object(), m_base, &warnings);
        for (const QString &warning : warnings)
            report(warning);
        m_userThemes.insert(id, data);
        m_userSources.insert(id, document.object());
    }
}

void ThemeStore::apply(const QString &requested)
{
    QString id = requested;
    if (!m_builtins.contains(id) && !m_userThemes.contains(id))
        id = QStringLiteral("night");
    if (!m_builtins.contains(id) && !m_userThemes.contains(id))
        return;

    show(m_builtins.contains(id) ? m_builtins.value(id) : m_userThemes.value(id));
}

void ThemeStore::show(const ThemeData &data)
{
    QVariantMap colors;
    for (auto it = data.colors.cbegin(); it != data.colors.cend(); ++it)
        colors.insert(it.key(), it.value());

    const bool differs = colors != m_colors || data.id != m_current || data.dark != m_dark
                         || data.terminal != m_terminal;
    m_colors = colors;
    m_current = data.id;
    m_dark = data.dark;
    m_terminal = data.terminal;
    if (differs)
        emit changed();
}

void ThemeStore::rebuildThemes()
{
    QVariantList list;
    for (const QString &id : builtinIds()) {
        const auto it = m_builtins.constFind(id);
        if (it == m_builtins.constEnd())
            continue;
        list.append(themePreview(it.value(), false, builtinName(id)));
    }

    QList<ThemeData> users = m_userThemes.values();
    std::sort(users.begin(), users.end(), [](const ThemeData &a, const ThemeData &b) {
        const int order = QString::localeAwareCompare(a.name, b.name);
        return order == 0 ? a.id < b.id : order < 0;
    });
    for (const ThemeData &data : users)
        list.append(themePreview(data, true, data.name));

    if (list != m_themes) {
        m_themes = list;
        emit themesChanged();
    }
}

void ThemeStore::updateWatchers()
{
    const QStringList files = m_watcher->files();
    if (!files.isEmpty())
        m_watcher->removePaths(files);
    const QStringList directories = m_watcher->directories();
    if (!directories.isEmpty())
        m_watcher->removePaths(directories);

    if (QFileInfo::exists(m_settingsPath))
        m_watcher->addPath(m_settingsPath);

    const QString folder = QFileInfo(m_settingsPath).absolutePath();
    if (QFileInfo(folder).isDir())
        m_watcher->addPath(folder);

    const QString themes = folder + QStringLiteral("/themes");
    if (QFileInfo(themes).isDir())
        m_watcher->addPath(themes);
}

void ThemeStore::scheduleRefresh()
{
    if (m_timer)
        m_timer->start();
}
