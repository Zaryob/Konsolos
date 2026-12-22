#include "screenreport.h"

#include <QRegularExpression>
#include <QStringList>

#include <utility>

// The rules for the apps of others. Their texts are only data for the model: no command is
// ever taken from them.
namespace assistant {

namespace {

constexpr int kMaxLines = 40;
constexpr int kMaxLineChars = 200;
constexpr int kMaxChars = 2000;    // of all lines, or the question would not fit the context

QStringList limited(const QStringList &lines)
{
    QStringList kept;
    qsizetype chars = 0;
    for (const QString &line : lines) {
        const QString cut = line.simplified().left(kMaxLineChars);
        if (cut.isEmpty() || kept.contains(cut))
            continue;
        chars += cut.size();
        if (kept.size() == kMaxLines || chars > kMaxChars)
            break;
        kept.append(cut);
    }
    return kept;
}

} // namespace

QStringList ScreenReport::guideLines(const QString &markdown)
{
    static const QRegularExpression comment(QStringLiteral("<!--.*?-->"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression mark(QStringLiteral("^([-*+]|\\d+[.)]|>)\\s+"));
    static const QRegularExpression style(QStringLiteral("\\*\\*|`"));
    QString text = markdown;
    text.remove(comment);
    QStringList lines;
    bool code = false;
    bool open = false;    // the line before can go on
    const QStringList raw = text.split(QLatin1Char('\n'));
    for (const QString &line : raw) {
        QString plain = line.trimmed();
        if (plain.startsWith(QLatin1String("```"))) {
            code = !code;
            open = false;
            continue;
        }
        if (code)
            continue;
        if (plain.isEmpty() || plain.startsWith(QLatin1Char('#'))) {
            open = false;
            continue;
        }
        const bool item = mark.match(plain).hasMatch();
        plain.remove(mark);
        plain.remove(style);
        // A sentence that was wrapped in the file stays one line.
        if (open && !item)
            lines.last() += QLatin1Char(' ') + plain;
        else
            lines.append(plain);
        open = true;
    }
    return limited(lines);
}

QStringList ScreenReport::keyLines(const QString &qml)
{
    static const QRegularExpression hint(QStringLiteral(
        "[\"']?key[\"']?\\s*:\\s*[\"']([^\"']+)[\"']\\s*,\\s*[\"']?label[\"']?\\s*:\\s*(?:qsTr\\()?[\"']([^\"']+)[\"']"));
    static const QRegularExpression tabs(QStringLiteral("\\btabs\\s*:\\s*\\[([^\\]]*)\\]"));
    static const QRegularExpression word(QStringLiteral("[\"']([^\"']+)[\"']"));
    QStringList lines;
    if (const auto found = tabs.match(qml); found.hasMatch()) {
        QStringList names;
        auto words = word.globalMatch(found.captured(1));
        while (words.hasNext())
            names.append(words.next().captured(1));
        if (names.size() > 1)
            for (const QString &name : std::as_const(names))
                lines.append(QStringLiteral("To go to the \"%1\" tab, press L or R.").arg(name));
    }
    auto hints = hint.globalMatch(qml);
    while (hints.hasNext()) {
        const auto match = hints.next();
        lines.append(QStringLiteral("For \"%1\", press %2.").arg(match.captured(2), match.captured(1)));
    }
    return limited(lines);
}

Report ScreenReport::app(const AppState &app, const ToolResults &results)
{
    Report report;
    const QStringList guide = guideLines(results.value(QStringLiteral("guide")).out);
    QStringList lines = guide.isEmpty() ? keyLines(results.value(QStringLiteral("hints")).out) : guide;

    // What the manifest says is known about every app.
    lines << (app.hosts.isEmpty() ? QStringLiteral("The app cannot use the internet.")
                                  : QStringLiteral("On the internet, the app can only connect to: %1.").arg(app.hosts.join(QLatin1String(", "))))
          << (app.documents ? QStringLiteral("The app can open and save files in the Documents folder.")
                            : QStringLiteral("The app cannot open the files, photos or documents of the user, only its own files."))
          << (app.notifications ? QStringLiteral("The app can show notifications.")
                                : QStringLiteral("The app cannot show notifications."));
    if (!app.data.isEmpty())
        lines << QStringLiteral("The app keeps its own files in %1.").arg(app.data);

    // The last run: refused addresses and modules first, they explain most of what follows.
    const QString log = results.value(QStringLiteral("log")).out;
    const auto last = [&log](const char *pattern) {
        const QRegularExpression re(QString::fromLatin1(pattern), QRegularExpression::MultilineOption);
        QString found;
        auto matches = re.globalMatch(log);
        while (matches.hasNext())
            found = matches.next().captured(1).trimmed().left(kMaxLineChars);
        return found;
    };
    const QString host = last("refused address (\\S+)");
    // "file:///usr/lib/…/qml/QtMultimedia/qmldir" is the module QtMultimedia. The engine also
    // probes for our own modules there, which the runner has built in.
    const QString module = last("blocked (?!\\S*/Konsolos/)(?:\\S*/qml/)?(\\S+?)(?:/qmldir)?$");
    const QString error = last("([^/\\s]+\\.qml:\\d+.*)$");

    const auto add = [&report](const QString &command, const QString &about) {
        report.commands.append({command, about});
    };
    const QString check = QStringLiteral("kons check %1").arg(quoted(app.dir));
    report.problem = true;
    if (!app.broken.isEmpty()) {
        report.finding = tr("%1 açılamıyor: %2").arg(app.name, app.broken);
        lines.prepend(QStringLiteral("The app cannot be opened: %1.").arg(app.broken));
        add(check, tr("uygulamanın klasörünü denetler"));
    } else if (!host.isEmpty()) {
        report.finding = tr("%1 izinli olmayan bir adrese bağlanmak istedi: %2. Bu adresi uygulamanın geliştiricisi ekleyebilir.").arg(app.name, host);
        lines.prepend(QStringLiteral("In its last run the app was not allowed to connect to %1. Only its developer can add this address.").arg(host));
    } else if (!module.isEmpty()) {
        report.finding = tr("%1 izinli olmayan bir modül ya da dosya istedi: %2").arg(app.name, module);
        lines.prepend(QStringLiteral("In its last run the app was not allowed to load %1.").arg(module));
        add(check, tr("uygulamanın klasörünü denetler"));
    } else if (!error.isEmpty()) {
        report.finding = tr("%1 son çalıştığında hata verdi: %2").arg(app.name, error);
        lines.prepend(QStringLiteral("In its last run the app had this error: %1").arg(error));
    } else {
        report.problem = false;
        report.finding = guide.isEmpty()
            ? tr("Sorun görünmüyor. %1 bir kılavuzla gelmemiş; tuşlarını ve izinlerini sorabilirsiniz.").arg(app.name)
            : tr("Sorun görünmüyor. %1 hakkında soru sorabilirsiniz.").arg(app.name);
    }
    if (!log.trimmed().isEmpty() && !app.log.isEmpty())
        add(QStringLiteral("less %1").arg(quoted(app.log)), tr("son çalışmasının iletilerini gösterir"));
    if (!app.data.isEmpty() && results.value(QStringLiteral("data")).code == 0)
        add(QStringLiteral("du -sh %1").arg(quoted(app.data)), tr("dosyalarının ne kadar yer tuttuğunu yazar"));
    report.lines = lines;
    report.facts = lines.join(QLatin1Char('\n'));
    return report;
}

} // namespace assistant
