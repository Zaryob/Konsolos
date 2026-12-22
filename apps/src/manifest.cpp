#include "manifest.h"

#include <QRegularExpression>

namespace apps {

namespace {

// Value of one "key = value" line.
struct Value {
    enum Kind { String, Bool, Int, List } kind = String;
    QString string;
    bool boolean = false;
    qlonglong integer = 0;
    QStringList list;
};

bool parseString(const QString &src, int *pos, QString *out)
{
    // Basic TOML strings: "…" with \" \\ \n \t escapes.
    if (*pos >= src.size() || src.at(*pos) != QLatin1Char('"'))
        return false;
    ++*pos;
    QString s;
    while (*pos < src.size()) {
        const QChar c = src.at(*pos);
        if (c == QLatin1Char('"')) {
            ++*pos;
            *out = s;
            return true;
        }
        if (c == QLatin1Char('\\') && *pos + 1 < src.size()) {
            const QChar e = src.at(*pos + 1);
            if (e == QLatin1Char('n')) s += QLatin1Char('\n');
            else if (e == QLatin1Char('t')) s += QLatin1Char('\t');
            else if (e == QLatin1Char('"') || e == QLatin1Char('\\')) s += e;
            else return false;
            *pos += 2;
            continue;
        }
        s += c;
        ++*pos;
    }
    return false;
}

void skipSpace(const QString &src, int *pos)
{
    while (*pos < src.size() && (src.at(*pos) == QLatin1Char(' ') || src.at(*pos) == QLatin1Char('\t')))
        ++*pos;
}

bool atEndOrComment(const QString &src, int pos)
{
    while (pos < src.size() && (src.at(pos) == QLatin1Char(' ') || src.at(pos) == QLatin1Char('\t')))
        ++pos;
    return pos >= src.size() || src.at(pos) == QLatin1Char('#');
}

bool parseValue(const QString &src, Value *v)
{
    int pos = 0;
    skipSpace(src, &pos);
    if (pos >= src.size())
        return false;
    const QChar c = src.at(pos);
    if (c == QLatin1Char('"')) {
        v->kind = Value::String;
        return parseString(src, &pos, &v->string) && atEndOrComment(src, pos);
    }
    if (c == QLatin1Char('[')) {
        v->kind = Value::List;
        ++pos;
        while (true) {
            skipSpace(src, &pos);
            if (pos < src.size() && src.at(pos) == QLatin1Char(']')) {
                ++pos;
                return atEndOrComment(src, pos);
            }
            QString item;
            if (!parseString(src, &pos, &item))
                return false;
            v->list << item;
            skipSpace(src, &pos);
            if (pos < src.size() && src.at(pos) == QLatin1Char(','))
                ++pos;
            else if (!(pos < src.size() && src.at(pos) == QLatin1Char(']')))
                return false;
        }
    }
    static const QRegularExpression word(QStringLiteral(R"(^\s*(true|false|-?\d+)\s*(#.*)?$)"));
    const auto m = word.match(src);
    if (!m.hasMatch())
        return false;
    const QString w = m.captured(1);
    if (w == QLatin1String("true") || w == QLatin1String("false")) {
        v->kind = Value::Bool;
        v->boolean = w == QLatin1String("true");
    } else {
        v->kind = Value::Int;
        v->integer = w.toLongLong();
    }
    return true;
}

} // namespace

bool isValidId(const QString &id)
{
    static const QRegularExpression re(QStringLiteral(R"(^[a-z0-9_-]+(\.[a-z0-9_-]+)+$)"));
    return id.size() <= 128 && re.match(id).hasMatch();
}

bool isSafeRelativePath(const QString &path)
{
    if (path.isEmpty() || path.startsWith(QLatin1Char('/')) || path.contains(QLatin1Char('\\'))
        || path.contains(QLatin1Char(':')))
        return false;
    for (const QString &part : path.split(QLatin1Char('/'))) {
        if (part.isEmpty() || part == QLatin1String("..") || part == QLatin1String("."))
            return false;
    }
    return true;
}

bool isValidHost(const QString &host)
{
    static const QRegularExpression re(QStringLiteral(R"(^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)+$)"));
    return host.size() <= 253 && re.match(host).hasMatch();
}

bool parseManifest(const QByteArray &text, Manifest *out, QString *error)
{
    Manifest m;
    QString section;
    bool sawApp = false;
    const QStringList lines = QString::fromUtf8(text).split(QLatin1Char('\n'));
    for (int n = 0; n < lines.size(); ++n) {
        const QString line = lines.at(n).trimmed();
        const auto fail = [&](const QString &why) {
            *error = QStringLiteral("line %1: %2").arg(n + 1).arg(why);
            return false;
        };
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('['))) {
            static const QRegularExpression sec(QStringLiteral(R"(^\[([a-z_]+)\]\s*(#.*)?$)"));
            const auto mm = sec.match(line);
            if (!mm.hasMatch())
                return fail(QStringLiteral("bad section"));
            section = mm.captured(1);
            if (section != QLatin1String("app") && section != QLatin1String("permissions"))
                return fail(QStringLiteral("unknown section [%1]").arg(section));
            sawApp = sawApp || section == QLatin1String("app");
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0)
            return fail(QStringLiteral("expected key = value"));
        const QString key = line.left(eq).trimmed();
        Value v;
        if (!parseValue(line.mid(eq + 1), &v))
            return fail(QStringLiteral("bad value for %1").arg(key));

        const auto wantString = [&](QString *dst) {
            if (v.kind != Value::String)
                return fail(QStringLiteral("%1 must be a string").arg(key));
            *dst = v.string;
            return true;
        };
        const auto wantBool = [&](bool *dst) {
            if (v.kind != Value::Bool)
                return fail(QStringLiteral("%1 must be true or false").arg(key));
            *dst = v.boolean;
            return true;
        };

        if (section == QLatin1String("app")) {
            if (key == QLatin1String("id")) { if (!wantString(&m.id)) return false; }
            else if (key == QLatin1String("name")) { if (!wantString(&m.name)) return false; }
            else if (key == QLatin1String("version")) { if (!wantString(&m.version)) return false; }
            else if (key == QLatin1String("entry")) { if (!wantString(&m.entry)) return false; }
            else if (key == QLatin1String("icon")) { if (!wantString(&m.icon)) return false; }
            else if (key == QLatin1String("accent")) { if (!wantString(&m.accent)) return false; }
            else if (key == QLatin1String("framework")) { if (!wantString(&m.framework)) return false; }
            else return fail(QStringLiteral("unknown key %1").arg(key));
        } else if (section == QLatin1String("permissions")) {
            if (key == QLatin1String("network")) {
                if (v.kind != Value::List)
                    return fail(QStringLiteral("network must be a list of host names"));
                m.permissions.network = v.list;
            } else if (key == QLatin1String("notifications")) { if (!wantBool(&m.permissions.notifications)) return false; }
            else if (key == QLatin1String("gpio")) { if (!wantBool(&m.permissions.gpio)) return false; }
            else if (key == QLatin1String("background")) { if (!wantBool(&m.permissions.background)) return false; }
            else if (key == QLatin1String("files")) { if (!wantString(&m.permissions.files)) return false; }
            else return fail(QStringLiteral("unknown permission %1").arg(key));
        } else {
            return fail(QStringLiteral("key outside a section"));
        }
    }

    if (!sawApp)
        return *error = QStringLiteral("missing [app]"), false;
    if (!isValidId(m.id))
        return *error = QStringLiteral("id must be a reverse domain name (io.example.app)"), false;
    if (m.name.trimmed().isEmpty() || m.name.size() > 40)
        return *error = QStringLiteral("name is required (at most 40 characters)"), false;
    static const QRegularExpression ver(QStringLiteral(R"(^\d+(\.\d+){0,2}$)"));
    if (!ver.match(m.version).hasMatch())
        return *error = QStringLiteral("version must look like 1.2.0"), false;
    if (!isSafeRelativePath(m.entry) || !m.entry.endsWith(QLatin1String(".qml")))
        return *error = QStringLiteral("entry must be a .qml path inside the package"), false;
    if (!m.icon.isEmpty() && (!isSafeRelativePath(m.icon) || !m.icon.endsWith(QLatin1String(".svg"))))
        return *error = QStringLiteral("icon must be an .svg path inside the package"), false;
    static const QRegularExpression color(QStringLiteral(R"(^#[0-9A-Fa-f]{6}$)"));
    if (!m.accent.isEmpty() && !color.match(m.accent).hasMatch())
        return *error = QStringLiteral("accent must be a colour like #E3B341"), false;
    if (m.framework != QLatin1String("1.0"))
        return *error = QStringLiteral("framework %1 is not supported").arg(m.framework), false;
    if (m.permissions.files != QLatin1String("own") && m.permissions.files != QLatin1String("documents"))
        return *error = QStringLiteral("files must be \"own\" or \"documents\""), false;
    for (const QString &h : m.permissions.network) {
        if (!isValidHost(h))
            return *error = QStringLiteral("network host %1 is not a plain host name").arg(h), false;
    }
    *out = m;
    return true;
}

QVariantMap toVariant(const Manifest &m)
{
    return {
        {QStringLiteral("id"), m.id},
        {QStringLiteral("name"), m.name},
        {QStringLiteral("version"), m.version},
        {QStringLiteral("entry"), m.entry},
        {QStringLiteral("icon"), m.icon},
        {QStringLiteral("accent"), m.accent},
        {QStringLiteral("network"), m.permissions.network},
        {QStringLiteral("notifications"), m.permissions.notifications},
        {QStringLiteral("files"), m.permissions.files},
        {QStringLiteral("gpio"), m.permissions.gpio},
        {QStringLiteral("background"), m.permissions.background},
    };
}

} // namespace apps
