#include <QtTest>

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

#include <pwd.h>
#include <unistd.h>

#include "themecolors.h"
#include "themestore.h"

class ThemeTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void nightMatchesResource();
    void builtinsShareKeys();
    void derivedToken();
    void badColourFallsBack();
    void selectPersists();
    void unknownIdStaysNight();
    void userThemes();
    void externalChange();
    void loginScreen();
    void contrast();

private:
    void checkContrast(const QString &theme, const QString &pair, const QColor &a,
                       const QColor &b, double minimum);
    QJsonObject resourceJson(const QString &id) const;
    bool writeFile(const QString &path, const QByteArray &content) const;
    QByteArray readFile(const QString &path) const;

    QTemporaryDir *m_dir = nullptr;
    QString m_config;
};

void ThemeTest::init()
{
    m_dir = new QTemporaryDir;
    QVERIFY(m_dir->isValid());
    m_config = m_dir->filePath(QStringLiteral("konsolos.conf"));
    qputenv("KONSOLOS_CONFIG", m_config.toLocal8Bit());
}

void ThemeTest::cleanup()
{
    qunsetenv("KONSOLOS_CONFIG");
    delete m_dir;
    m_dir = nullptr;
}

QJsonObject ThemeTest::resourceJson(const QString &id) const
{
    QFile file(QStringLiteral(":/qt/qml/Konsolos/Common/themes/%1.json").arg(id));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool ThemeTest::writeFile(const QString &path, const QByteArray &content) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return file.write(content) == content.size();
}

QByteArray ThemeTest::readFile(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void ThemeTest::nightMatchesResource()
{
    const QJsonObject json = resourceJson(QStringLiteral("night"));
    QVERIFY(!json.isEmpty());

    ThemeStore store;
    QCOMPARE(store.current(), QStringLiteral("night"));
    QVERIFY(store.dark());
    QCOMPARE(store.terminal(), QStringLiteral("night"));

    const QVariantMap colors = store.colors();
    const QJsonObject shell = json.value(QStringLiteral("shell")).toObject();
    for (auto it = shell.begin(); it != shell.end(); ++it) {
        QVERIFY2(colors.contains(it.key()), qPrintable(it.key()));
        QCOMPARE(colors.value(it.key()).value<QColor>(), QColor(it.value().toString()));
    }

    const QJsonObject console = json.value(QStringLiteral("console")).toObject();
    for (auto it = console.begin(); it != console.end(); ++it) {
        const QString key =
            QStringLiteral("retro") + it.key().left(1).toUpper() + it.key().mid(1);
        QVERIFY2(colors.contains(key), qPrintable(key));
        QCOMPARE(colors.value(key).value<QColor>(), QColor(it.value().toString()));
    }
}

void ThemeTest::builtinsShareKeys()
{
    const QJsonObject night = resourceJson(QStringLiteral("night"));
    QVERIFY(!night.isEmpty());

    ThemeStore store;
    const QStringList reference = store.colors().keys();
    QVERIFY(!reference.isEmpty());

    QStringList ids;
    const QVariantList themes = store.themes();
    for (const QVariant &value : themes) {
        const QVariantMap theme = value.toMap();
        if (theme.value(QStringLiteral("user")).toBool())
            continue;
        const QString id = theme.value(QStringLiteral("id")).toString();
        ids << id;
        QVERIFY2(store.select(id), qPrintable(id));
        QCOMPARE(store.colors().keys(), reference);
        QCOMPARE(theme.value(QStringLiteral("dark")).toBool(), store.dark());
        QVERIFY(!theme.value(QStringLiteral("name")).toString().isEmpty());
    }
    QCOMPARE(ids, (QStringList{QStringLiteral("night"), QStringLiteral("amber"),
                               QStringLiteral("phosphor"), QStringLiteral("raspberry"),
                               QStringLiteral("raspberry-light"), QStringLiteral("paper")}));
}

void ThemeTest::derivedToken()
{
    QJsonObject shell;
    shell.insert(QStringLiteral("bg"), QStringLiteral("#000000"));
    shell.insert(QStringLiteral("accent"), QStringLiteral("#FF0000"));
    QJsonObject json;
    json.insert(QStringLiteral("shell"), shell);

    QStringList warnings;
    const ThemeData data =
        themeFromJson(QStringLiteral("probe"), json, resourceJson(QStringLiteral("night")),
                      &warnings);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('|'))));
    QCOMPARE(data.name, QStringLiteral("probe"));
    QCOMPARE(data.terminal, QStringLiteral("night"));
    QCOMPARE(data.colors.value(QStringLiteral("bg")), QColor(0, 0, 0));
    QCOMPARE(data.colors.value(QStringLiteral("panel")), QColor(QStringLiteral("#161B21")));
    QCOMPARE(data.colors.value(QStringLiteral("panelActive")), QColor(26, 0, 0));
    QCOMPARE(data.colors.value(QStringLiteral("divider")),
             mixColors(QColor(0, 0, 0), QColor(QStringLiteral("#262E37")), 0.85));
    QCOMPARE(data.colors.value(QStringLiteral("retroBar")), QColor(QStringLiteral("#0C0D1A")));
}

void ThemeTest::badColourFallsBack()
{
    QJsonObject shell;
    shell.insert(QStringLiteral("bg"), QStringLiteral("#12345"));
    shell.insert(QStringLiteral("accent"), QStringLiteral("red"));
    shell.insert(QStringLiteral("danger"), QStringLiteral("#GGGGGG"));
    QJsonObject console;
    console.insert(QStringLiteral("bg"), QStringLiteral("#1122334"));
    QJsonObject json;
    json.insert(QStringLiteral("shell"), shell);
    json.insert(QStringLiteral("console"), console);

    QStringList warnings;
    const ThemeData data =
        themeFromJson(QStringLiteral("bad"), json, resourceJson(QStringLiteral("night")),
                      &warnings);
    QCOMPARE(warnings.size(), 4);
    QCOMPARE(data.colors.value(QStringLiteral("bg")), QColor(QStringLiteral("#0D1013")));
    QCOMPARE(data.colors.value(QStringLiteral("accent")), QColor(QStringLiteral("#F5A524")));
    QCOMPARE(data.colors.value(QStringLiteral("danger")), QColor(QStringLiteral("#FF7B72")));
    QCOMPARE(data.colors.value(QStringLiteral("retroBg")), QColor(QStringLiteral("#121428")));
}

void ThemeTest::selectPersists()
{
    ThemeStore first;
    QCOMPARE(first.current(), QStringLiteral("night"));
    QVERIFY(first.select(QStringLiteral("paper")));
    QCOMPARE(first.current(), QStringLiteral("paper"));
    QVERIFY(!first.dark());
    QCOMPARE(first.terminal(), QStringLiteral("paper"));

    ThemeStore second;
    QCOMPARE(second.current(), QStringLiteral("paper"));
    QVERIFY(!second.dark());
    QCOMPARE(second.terminal(), QStringLiteral("paper"));
    QVERIFY(second.colors().contains(QStringLiteral("ink")));

    QSettings settings(m_config, QSettings::IniFormat);
    QCOMPARE(settings.value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("paper"));
}

void ThemeTest::unknownIdStaysNight()
{
    {
        QSettings settings(m_config, QSettings::IniFormat);
        settings.setValue(QStringLiteral("appearance/theme"), QStringLiteral("nonsense"));
        settings.sync();
    }
    const QByteArray before = readFile(m_config);
    QVERIFY(!before.isEmpty());

    ThemeStore store;
    QCOMPARE(store.current(), QStringLiteral("night"));
    QVERIFY(store.dark());
    QCOMPARE(store.terminal(), QStringLiteral("night"));

    store.refresh();
    QCOMPARE(store.current(), QStringLiteral("night"));
    QVERIFY(!store.select(QStringLiteral("nonsense")));
    QCOMPARE(store.current(), QStringLiteral("night"));
    QCOMPARE(readFile(m_config), before);
}

void ThemeTest::userThemes()
{
    const QString folder =
        QFileInfo(m_config).absolutePath() + QStringLiteral("/themes");
    QVERIFY(QDir().mkpath(folder));
    QVERIFY(writeFile(folder + QStringLiteral("/ocean.json"), QByteArrayLiteral(R"({
        "name": "Ocean",
        "dark": true,
        "terminal": "phosphor",
        "shell": { "bg": "#001122", "panel": "#002233", "accent": "#00CCFF" }
    })")));
    QVERIFY(writeFile(folder + QStringLiteral("/night.json"),
                      QByteArrayLiteral(R"({ "name": "Fake", "shell": { "bg": "#FF0000" } })")));

    ThemeStore store;

    QVariantMap ocean;
    QVariantMap night;
    int nightCount = 0;
    const QVariantList themes = store.themes();
    QVERIFY(themes.size() >= 2);
    for (const QVariant &value : themes) {
        const QVariantMap theme = value.toMap();
        const QString id = theme.value(QStringLiteral("id")).toString();
        if (id == QLatin1String("ocean"))
            ocean = theme;
        if (id == QLatin1String("night")) {
            night = theme;
            ++nightCount;
        }
    }
    QVERIFY(!ocean.isEmpty());
    QCOMPARE(ocean.value(QStringLiteral("name")).toString(), QStringLiteral("Ocean"));
    QVERIFY(ocean.value(QStringLiteral("user")).toBool());
    QCOMPARE(ocean.value(QStringLiteral("bg")).value<QColor>(), QColor(QStringLiteral("#001122")));
    QCOMPARE(nightCount, 1);
    QVERIFY(!night.value(QStringLiteral("name")).toString().isEmpty());
    QVERIFY(!night.value(QStringLiteral("user")).toBool());
    QCOMPARE(night.value(QStringLiteral("bg")).value<QColor>(),
             QColor(QStringLiteral("#0D1013")));

    QVERIFY(store.select(QStringLiteral("ocean")));
    QCOMPARE(store.current(), QStringLiteral("ocean"));
    QCOMPARE(store.terminal(), QStringLiteral("phosphor"));
    QCOMPARE(store.colors().value(QStringLiteral("bg")).value<QColor>(),
             QColor(QStringLiteral("#001122")));
    QCOMPARE(store.colors().value(QStringLiteral("panelActive")).value<QColor>(),
             mixColors(QColor(QStringLiteral("#001122")), QColor(QStringLiteral("#00CCFF")), 0.10));
}

void ThemeTest::externalChange()
{
    ThemeStore store;
    QCOMPARE(store.current(), QStringLiteral("night"));

    {
        QSettings other(m_config, QSettings::IniFormat);
        other.setValue(QStringLiteral("appearance/theme"), QStringLiteral("paper"));
        other.sync();
    }

    QTRY_COMPARE_WITH_TIMEOUT(store.current(), QStringLiteral("paper"), 5000);
    QVERIFY(!store.dark());
}

void ThemeTest::checkContrast(const QString &theme, const QString &pair, const QColor &a,
                              const QColor &b, double minimum)
{
    QVERIFY2(a.isValid(), qPrintable(QStringLiteral("%1 %2: colour a is missing").arg(theme, pair)));
    QVERIFY2(b.isValid(), qPrintable(QStringLiteral("%1 %2: colour b is missing").arg(theme, pair)));
    const double ratio = contrastRatio(a, b);
    QVERIFY2(ratio >= minimum,
             qPrintable(QStringLiteral("%1 %2 ratio %3 < %4")
                            .arg(theme, pair)
                            .arg(ratio, 0, 'f', 2)
                            .arg(minimum, 0, 'f', 1)));
}

void ThemeTest::contrast()
{
    ThemeStore store;
    int checked = 0;
    for (const QVariant &value : store.themes()) {
        const QVariantMap theme = value.toMap();
        if (theme.value(QStringLiteral("user")).toBool())
            continue;
        const QString id = theme.value(QStringLiteral("id")).toString();
        QVERIFY2(store.select(id), qPrintable(id));
        ++checked;

        const QVariantMap c = store.colors();
        const auto col = [&c](const char *token) {
            return c.value(QLatin1String(token)).value<QColor>();
        };

        checkContrast(id, QStringLiteral("text/bg"), col("text"), col("bg"), 7.0);
        checkContrast(id, QStringLiteral("text/panel"), col("text"), col("panel"), 7.0);
        checkContrast(id, QStringLiteral("text/panelActive"), col("text"), col("panelActive"), 7.0);
        checkContrast(id, QStringLiteral("muted/bg"), col("muted"), col("bg"), 4.5);
        checkContrast(id, QStringLiteral("muted/panel"), col("muted"), col("panel"), 4.5);
        checkContrast(id, QStringLiteral("ink/accent"), col("ink"), col("accent"), 4.5);
        checkContrast(id, QStringLiteral("ink/ok"), col("ink"), col("ok"), 4.5);
        checkContrast(id, QStringLiteral("ink/blue"), col("ink"), col("blue"), 4.5);
        checkContrast(id, QStringLiteral("ink/sky"), col("ink"), col("sky"), 4.5);
        checkContrast(id, QStringLiteral("ink/violet"), col("ink"), col("violet"), 4.5);
        checkContrast(id, QStringLiteral("accent/bg"), col("accent"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("danger/bg"), col("danger"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("ok/bg"), col("ok"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("blue/bg"), col("blue"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("violet/bg"), col("violet"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("orange/bg"), col("orange"), col("bg"), 3.0);
        checkContrast(id, QStringLiteral("retroText/retroBg"), col("retroText"), col("retroBg"), 7.0);
        checkContrast(id, QStringLiteral("retroAccentText/retroAccent"), col("retroAccentText"),
                      col("retroAccent"), 3.0);
        checkContrast(id, QStringLiteral("retroQuiet/retroPanel"), col("retroQuiet"),
                      col("retroPanel"), 4.5);
    }
    QCOMPARE(checked, 6);
}

// What the shell leaves is what the login screen shows, a theme of the user's own included.
void ThemeTest::loginScreen()
{
    const QString me = QString::fromLocal8Bit(::getpwuid(::getuid())->pw_name);
    const QString shared = m_dir->filePath(QStringLiteral("shared"));
    const QString left = shared + QLatin1Char('/') + me;
    qputenv("KONSOLOS_LOGIN_THEMES", shared.toLocal8Bit());

    ThemeStore shell;
    shell.shareWithLogin();   // no such folder: nothing happens
    QVERIFY(!QFileInfo::exists(shared));

    QVERIFY(QDir().mkpath(shared));
    QVERIFY(shell.select(QStringLiteral("raspberry")));
    QVERIFY(QFileInfo::exists(left));
    QVERIFY(QFileInfo(left).permissions() & QFile::ReadOther);

    // The login screen has settings of its own.
    qputenv("KONSOLOS_CONFIG", m_dir->filePath(QStringLiteral("greeter.conf")).toLocal8Bit());
    ThemeStore login;
    QCOMPARE(login.current(), QStringLiteral("night"));
    login.showThemeOf(me);
    QCOMPARE(login.current(), QStringLiteral("raspberry"));
    QCOMPARE(login.colors(), shell.colors());
    login.showThemeOf(QStringLiteral("no-such-user"));
    QCOMPARE(login.current(), QStringLiteral("night"));

    QVERIFY(QDir().mkpath(m_dir->filePath(QStringLiteral("themes"))));
    QVERIFY(writeFile(m_dir->filePath(QStringLiteral("themes/mine.json")),
                      R"({"name": "Mine", "dark": false, "shell": {"bg": "#fff8f0", "accent": "#804000"}})"));
    shell.refresh();
    QVERIFY(shell.select(QStringLiteral("mine")));
    // The login screen cannot read that folder; the file has the colours in it.
    qputenv("KONSOLOS_CONFIG", shared.toLocal8Bit() + "/elsewhere/greeter.conf");
    ThemeStore other;
    other.showThemeOf(me);
    QCOMPARE(other.current(), QStringLiteral("mine"));
    QCOMPARE(other.colors(), shell.colors());
    QCOMPARE(other.dark(), shell.dark());

    // A link could point anywhere, and rubbish is not a theme.
    QVERIFY(QFile::rename(left, shared + QStringLiteral("/real")));
    QVERIFY(QFile::link(shared + QStringLiteral("/real"), left));
    other.showThemeOf(me);
    QCOMPARE(other.current(), QStringLiteral("night"));
    QVERIFY(QFile::remove(left));
    QVERIFY(writeFile(left, "{{{"));
    other.showThemeOf(me);
    QCOMPARE(other.current(), QStringLiteral("night"));
    qunsetenv("KONSOLOS_LOGIN_THEMES");
}

QTEST_GUILESS_MAIN(ThemeTest)
#include "theme_test.moc"
