#include "themecolors.h"

#include <QJsonValue>
#include <QRegularExpression>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

const QStringList &shellCoreTokens()
{
    static const QStringList tokens = {
        QStringLiteral("bg"),     QStringLiteral("panel"),  QStringLiteral("border"),
        QStringLiteral("text"),   QStringLiteral("muted"),  QStringLiteral("accent"),
        QStringLiteral("danger"), QStringLiteral("ok"),     QStringLiteral("blue"),
        QStringLiteral("sky"),    QStringLiteral("violet"), QStringLiteral("teal"),
        QStringLiteral("orange"), QStringLiteral("pink"),   QStringLiteral("yellow"),
        QStringLiteral("ink")};
    return tokens;
}

const QStringList &consoleCoreTokens()
{
    static const QStringList tokens = {
        QStringLiteral("bg"),     QStringLiteral("panel"),  QStringLiteral("accent"),
        QStringLiteral("accentText"), QStringLiteral("text"), QStringLiteral("quiet"),
        QStringLiteral("teal"),   QStringLiteral("star")};
    return tokens;
}

struct ShellRule {
    const char *token;
    const char *a;
    const char *b;
    double t;
};

const ShellRule shellRules[] = {
    {"panelActive", "bg", "accent", 0.10},     {"divider", "bg", "border", 0.85},
    {"bar", "bg", "panel", 0.50},              {"keycap", "panel", "text", 0.10},
    {"textSoft", "text", "muted", 0.25},       {"textDim", "text", "muted", 0.60},
    {"accentSoft", "accent", "muted", 0.45},   {"sheetBg", "bg", "panel", 0.60},
    {"chipBg", "bg", "ok", 0.16},              {"chipText", "ok", "text", 0.35},
    {"dangerTint", "bg", "danger", 0.14},      {"raised", "panel", "text", 0.04},
    {"accentTint", "bg", "accent", 0.22},      {"accentText", "accent", "text", 0.40},
    {"warnTint", "bg", "yellow", 0.14},        {"warnText", "yellow", "text", 0.35},
    {"warnBorder", "bg", "yellow", 0.30},      {"dangerBorder", "bg", "danger", 0.35},
    {"infoTint", "bg", "blue", 0.25},          {"infoText", "blue", "text", 0.50},
    {"inactive", "panel", "text", 0.18},       {"faint", "panel", "text", 0.26},
    {"tintSsh", "bg", "blue", 0.12},           {"tintFiles", "bg", "ok", 0.12},
    {"tintSystem", "bg", "violet", 0.12},      {"tintNetwork", "bg", "sky", 0.12},
    {"tintMedia", "bg", "teal", 0.12},         {"tintPins", "bg", "orange", 0.12},
    {"tintStore", "bg", "pink", 0.12}};

enum class Mode { Always, Dark, Light, Copy };

struct ConsoleRule {
    const char *token;
    const char *a;
    const char *b;
    double t;
    Mode mode;
};

const ConsoleRule consoleRules[] = {
    {"accentSoft", "accent", "text", 0.20, Mode::Always},
    {"exit", "accent", "text", 0.35, Mode::Always},
    {"soft", "text", "quiet", 0.50, Mode::Always},
    {"chip", "panel", "quiet", 0.15, Mode::Always},
    {"bar", "bg", "black", 0.35, Mode::Dark},
    {"bar", "bg", "panel", 0.50, Mode::Light},
    {"dim", "panel", "quiet", 0.35, Mode::Always},
    {"thumb", "panel", "quiet", 0.25, Mode::Always},
    {"accentLight", "accent", "text", 0.50, Mode::Dark},
    {"accentLight", "accent", "accentText", 0.35, Mode::Light},
    {"tealText", "accentText", nullptr, 0.0, Mode::Copy}};

bool isHexColor(const QJsonValue &value)
{
    if (!value.isString())
        return false;
    static const QRegularExpression re(QStringLiteral("\\A#[0-9A-Fa-f]{6}\\z"));
    return re.match(value.toString()).hasMatch();
}

QString consoleKey(const QString &token)
{
    QString key = QStringLiteral("retro");
    if (!token.isEmpty())
        key += token.at(0).toUpper() + token.mid(1);
    return key;
}

// A console token, or plain black.
QColor consoleColor(const QMap<QString, QColor> &colors, const char *token)
{
    if (qstrcmp(token, "black") == 0)
        return QColor(Qt::black);
    return colors.value(consoleKey(QLatin1String(token)));
}

} // namespace

QColor mixColors(const QColor &a, const QColor &b, double t)
{
    const auto blend = [t](int from, int to) {
        return qRound(from * (1.0 - t) + to * t);
    };
    return QColor(blend(a.red(), b.red()), blend(a.green(), b.green()),
                  blend(a.blue(), b.blue()), blend(a.alpha(), b.alpha()));
}

double contrastRatio(const QColor &a, const QColor &b)
{
    const auto linear = [](double channel) {
        return channel <= 0.03928 ? channel / 12.92
                                  : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    const auto luminance = [&linear](const QColor &c) {
        return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF())
               + 0.0722 * linear(c.blueF());
    };
    const double la = luminance(a);
    const double lb = luminance(b);
    const double high = std::max(la, lb);
    const double low = std::min(la, lb);
    return (high + 0.05) / (low + 0.05);
}

ThemeData themeFromJson(const QString &id, const QJsonObject &json, const QJsonObject &base,
                        QStringList *warnings)
{
    ThemeData data;
    data.id = id;
    data.dark = json.value(QStringLiteral("dark")).toBool(true);

    QString name = json.value(QStringLiteral("name")).toString().trimmed();
    if (name.size() > 40)
        name.truncate(40);
    data.name = name.isEmpty() ? id : name;

    static const QStringList terminals = {QStringLiteral("night"), QStringLiteral("amber"),
                                          QStringLiteral("phosphor"), QStringLiteral("raspberry"),
                                          QStringLiteral("raspberry-light"), QStringLiteral("paper")};
    const QString terminal = json.value(QStringLiteral("terminal")).toString();
    data.terminal = terminals.contains(terminal)
                        ? terminal
                        : (data.dark ? QStringLiteral("night") : QStringLiteral("paper"));

    const QJsonObject shell = json.value(QStringLiteral("shell")).toObject();
    const QJsonObject console = json.value(QStringLiteral("console")).toObject();
    const QJsonObject baseShell = base.value(QStringLiteral("shell")).toObject();
    const QJsonObject baseConsole = base.value(QStringLiteral("console")).toObject();
    const QJsonObject noFallback;

    const auto warn = [warnings, &id](const QString &token) {
        if (warnings)
            warnings->append(QStringLiteral("%1: invalid colour for \"%2\"").arg(id, token));
    };
    const auto missing = [warnings, &id](const QString &token) {
        if (warnings)
            warnings->append(QStringLiteral("%1: missing colour for \"%2\"").arg(id, token));
    };
    const auto read = [&warn](const QJsonObject &primary, const QJsonObject &fallback,
                              const QString &token, QColor *out) {
        if (primary.contains(token)) {
            const QJsonValue value = primary.value(token);
            if (isHexColor(value)) {
                *out = QColor(value.toString());
                return true;
            }
            warn(token);
        }
        if (fallback.contains(token)) {
            const QJsonValue value = fallback.value(token);
            if (isHexColor(value)) {
                *out = QColor(value.toString());
                return true;
            }
        }
        return false;
    };

    // Shell core colours.
    for (const QString &token : shellCoreTokens()) {
        QColor color;
        if (read(shell, baseShell, token, &color))
            data.colors.insert(token, color);
        else
            missing(token);
    }

    // Shell derived colours: an explicit value wins, otherwise it is mixed from core tokens.
    for (const ShellRule &rule : shellRules) {
        const QString token = QLatin1String(rule.token);
        QColor color;
        if (read(shell, noFallback, token, &color)) {
            data.colors.insert(token, color);
            continue;
        }
        const QColor a = data.colors.value(QLatin1String(rule.a));
        const QColor b = data.colors.value(QLatin1String(rule.b));
        if (a.isValid() && b.isValid())
            data.colors.insert(token, mixColors(a, b, rule.t));
    }

    // Console core colours.
    for (const QString &token : consoleCoreTokens()) {
        QColor color;
        if (read(console, baseConsole, token, &color))
            data.colors.insert(consoleKey(token), color);
        else
            missing(token);
    }

    // Console derived colours.
    QSet<QString> explicitDone;
    for (const ConsoleRule &rule : consoleRules) {
        const QString raw = QLatin1String(rule.token);
        const QString key = consoleKey(raw);
        if (explicitDone.contains(key))
            continue;
        explicitDone.insert(key);
        QColor color;
        if (read(console, noFallback, raw, &color))
            data.colors.insert(key, color);
    }
    for (const ConsoleRule &rule : consoleRules) {
        const QString key = consoleKey(QLatin1String(rule.token));
        if (data.colors.contains(key))
            continue;
        if (rule.mode == Mode::Dark && !data.dark)
            continue;
        if (rule.mode == Mode::Light && data.dark)
            continue;
        const QColor a = consoleColor(data.colors, rule.a);
        if (rule.mode == Mode::Copy) {
            if (a.isValid())
                data.colors.insert(key, a);
            continue;
        }
        const QColor b = consoleColor(data.colors, rule.b);
        if (a.isValid() && b.isValid())
            data.colors.insert(key, mixColors(a, b, rule.t));
    }

    return data;
}
