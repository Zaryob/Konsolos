#include "screenreport.h"

#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

namespace assistant {

namespace {

constexpr int kFullDiskPercent = 95;
constexpr int kLowMemoryPercent = 8;
constexpr int kHotCelsius = 80;
constexpr int kBusyCpuPercent = 85;      // of the whole processor
constexpr int kBusyProcessPercent = 90;  // of one core
constexpr int kWeakSignal = 35;
constexpr int kLogLines = 6;

QString capture(const QString &text, const QString &pattern)
{
    const QRegularExpression re(pattern, QRegularExpression::MultilineOption);
    return re.match(text).captured(1).trimmed();
}

QHash<QString, QString> keyValues(const QString &text, QLatin1Char separator)
{
    QHash<QString, QString> values;
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const qsizetype at = line.indexOf(separator);
        if (at > 0 && !values.contains(line.left(at)))
            values.insert(line.left(at), line.mid(at + 1).trimmed());
    }
    return values;
}

struct Process
{
    int pid = 0;
    QString user;
    double cpu = 0;
    QString name;
};

// The busiest process and the idle percentage in the last round of "top -b -n 2".
struct TopReading
{
    double busy = -1;
    Process first;
};

TopReading parseTop(const QString &text)
{
    TopReading reading;
    const qsizetype last = text.lastIndexOf(QLatin1String("\ntop - "));
    const QString round = last >= 0 ? text.mid(last + 1) : text;
    const QString idle = capture(round, QStringLiteral("^%Cpu.*?([0-9.]+) id"));
    const QString wait = capture(round, QStringLiteral("^%Cpu.*?([0-9.]+) wa"));
    if (!idle.isEmpty())
        reading.busy = qMax(0.0, 100.0 - idle.toDouble() - wait.toDouble());
    static const QRegularExpression row(
        QStringLiteral("^\\s*(\\d+)\\s+(\\S+)(?:\\s+\\S+){6}\\s+([0-9.]+)\\s+[0-9.]+\\s+\\S+\\s+(.+?)\\s*$"),
        QRegularExpression::MultilineOption);
    auto rows = row.globalMatch(round);
    while (rows.hasNext()) {
        const auto match = rows.next();
        const Process process{match.captured(1).toInt(), match.captured(2),
                              match.captured(3).toDouble(), match.captured(4)};
        if (process.name == QLatin1String("top"))
            continue;    // our own measurement
        reading.first = process;
        break;
    }
    return reading;
}

QString lastLines(const QString &text, int count)
{
    const QStringList lines = text.trimmed().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QStringList kept;
    for (const QString &line : lines.mid(qMax(0, lines.size() - count)))
        kept.append(line.left(200));
    return kept.join(QLatin1Char('\n'));
}

// The last line with one of the patterns.
QString lastLineWith(const QString &text, const QRegularExpression &pattern)
{
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (auto line = lines.crbegin(); line != lines.crend(); ++line) {
        if (pattern.match(*line).hasMatch())
            return line->trimmed();
    }
    return {};
}

} // namespace

QString ScreenReport::quoted(const QString &word)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9_@%+=:,./~-]+$"));
    if (plain.match(word).hasMatch())
        return word;
    QString copy = word;
    return QLatin1Char('\'') + copy.replace(QLatin1Char('\''), QLatin1String("'\\''")) + QLatin1Char('\'');
}

bool ScreenReport::isUnitName(const QString &unit)
{
    static const QRegularExpression name(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9:_.@\\\\-]*$"));
    return name.match(unit).hasMatch();
}

QString ScreenReport::gateway(const QString &route)
{
    return capture(route, QStringLiteral("^default via ([0-9.]+)"));
}

Report ScreenReport::system(const ToolResults &results, const QString &user)
{
    Report report;
    QStringList findings;
    QStringList facts;

    // Under-voltage and throttling come from the firmware: bits 0 and 2.
    bool numberOk = false;
    const uint throttled = capture(results.value(QStringLiteral("throttled")).out,
                                   QStringLiteral("throttled=0x([0-9a-fA-F]+)")).toUInt(&numberOk, 16);
    if (numberOk && (throttled & 0x1))
        findings << tr("Cihaza yeterli güç gelmiyor. Pili şarj edin ya da daha güçlü bir adaptör kullanın.");
    if (numberOk)
        facts << QStringLiteral("Under-voltage: %1. Throttled: %2.")
                     .arg((throttled & 0x1) ? QStringLiteral("yes") : QStringLiteral("no"),
                          (throttled & 0x4) ? QStringLiteral("yes") : QStringLiteral("no"));

    const int celsius = qRound(results.value(QStringLiteral("temperature")).out.trimmed().toDouble() / 1000);
    if (celsius > 0) {
        const bool hot = celsius >= kHotCelsius || (numberOk && (throttled & 0x4));
        facts << QStringLiteral("Temperature: %1 C (%2).").arg(celsius).arg(hot ? QLatin1String("too hot") : QLatin1String("normal"));
        if (hot)
            findings << tr("İşlemci çok sıcak (%1 °C), bu yüzden yavaşlatılıyor olabilir.").arg(celsius);
    }

    const TopReading top = parseTop(results.value(QStringLiteral("top")).out);
    const Process &first = top.first;
    if (top.busy >= 0) {
        facts << QStringLiteral("Processor in use: %1% (%2).").arg(qRound(top.busy))
                     .arg(top.busy >= kBusyCpuPercent ? QLatin1String("overloaded") : QLatin1String("not overloaded"));
        if (first.pid > 0 && first.cpu >= 5)
            facts << QStringLiteral("Busiest program: %1, %2% of one core (process %3).")
                         .arg(first.name).arg(qRound(first.cpu)).arg(first.pid);
        if (top.busy >= kBusyCpuPercent && first.cpu >= kBusyProcessPercent)
            findings << tr("İşlemci dolu. En çok %1 yoruyor.").arg(first.name);
        else if (top.busy >= kBusyCpuPercent)
            findings << tr("İşlemci dolu; yükü birçok program paylaşıyor.");
        else if (first.cpu >= kBusyProcessPercent)
            findings << tr("%1 işlemciyi çok kullanıyor, ama öteki programlara da yer var.").arg(first.name);
    }

    const QHash<QString, QString> memory = keyValues(results.value(QStringLiteral("memory")).out, QLatin1Char(':'));
    const double totalKb = memory.value(QStringLiteral("MemTotal")).section(QLatin1Char(' '), 0, 0).toDouble();
    const double freeKb = memory.value(QStringLiteral("MemAvailable")).section(QLatin1Char(' '), 0, 0).toDouble();
    if (totalKb > 0) {
        const bool low = freeKb * 100 < totalKb * kLowMemoryPercent;
        facts << QStringLiteral("Memory: %1 of %2 GB available (%3).")
                     .arg(freeKb / 1e6, 0, 'f', 1).arg(totalKb / 1e6, 0, 'f', 1)
                     .arg(low ? QLatin1String("almost full") : QLatin1String("enough"));
        if (low)
            findings << tr("Bellek neredeyse dolu. Kullanmadığınız programları kapatın.");
    }

    const QStringList disk = results.value(QStringLiteral("disk")).out.split(QLatin1Char(' '));
    if (disk.size() == 2) {
        const int percent = disk.at(0).toInt();
        facts << QStringLiteral("Disk: %1% full, %2 GB free (%3).").arg(percent).arg(disk.at(1).toDouble() / 1e9, 0, 'f', 1)
                     .arg(percent >= kFullDiskPercent ? QLatin1String("almost full") : QLatin1String("enough"));
        if (percent >= kFullDiskPercent) {
            findings << tr("Disk neredeyse dolu (%%1).").arg(percent);
            report.commands.append({QStringLiteral("ncdu -x /"), tr("yer kaplayan klasörleri gösterir")});
        }
    }

    // top cuts long user names: "longna+".
    const QString owner = first.user.endsWith(QLatin1Char('+')) ? first.user.chopped(1) : first.user;
    const bool ownProcess = !owner.isEmpty() && (owner == user || (owner != first.user && user.startsWith(owner)));
    // Only a program of the user; the shell itself is not something to stop from here.
    if (first.cpu >= kBusyProcessPercent && first.pid > 1 && ownProcess && !first.name.startsWith(QLatin1String("konsolos")))
        report.commands.append({QStringLiteral("kill %1").arg(first.pid), tr("%1 programını durdurur").arg(first.name)});
    report.commands.append({QStringLiteral("btop"), tr("cihazı neyin yorduğunu canlı gösterir")});

    QStringList failed;
    const QStringList rows = results.value(QStringLiteral("failed")).out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &row : rows) {
        const QString unit = row.trimmed().section(QLatin1Char(' '), 0, 0);
        if (isUnitName(unit))
            failed << unit;
    }
    facts << QStringLiteral("Failed services: %1.")
                 .arg(failed.isEmpty() ? QStringLiteral("none") : failed.mid(0, 5).join(QLatin1String(", ")));
    if (!failed.isEmpty()) {
        findings << tr("Çalışmayan servis var: %1.").arg(failed.mid(0, 3).join(QLatin1String(", ")));
        report.commands.append({QStringLiteral("journalctl -u %1 -n 50 --no-pager").arg(quoted(failed.first())),
                                tr("%1 servisinin günlüğünü gösterir").arg(failed.first())});
    }

    report.problem = !findings.isEmpty();
    if (findings.isEmpty())
        findings << tr("Bir sorun görünmüyor: işlemci, bellek, disk ve sıcaklık normal.");
    report.finding = findings.mid(0, 3).join(QLatin1Char(' '));
    report.facts = facts.join(QLatin1Char('\n'));
    return report;
}

Report ScreenReport::service(const QString &unit, const ToolResults &results)
{
    Report report;
    const QHash<QString, QString> show = keyValues(results.value(QStringLiteral("show")).out, QLatin1Char('='));
    const QString log = results.value(QStringLiteral("log")).out;
    const QString active = show.value(QStringLiteral("ActiveState"));
    const QString result = show.value(QStringLiteral("Result"));
    const QString enabled = show.value(QStringLiteral("UnitFileState"));
    const QString status = show.value(QStringLiteral("ExecMainStatus"));

    report.facts = QStringLiteral("Service: %1 (%2).\nState: %3, result: %4, exit status: %5, starts at boot: %6.\nLast log lines:\n%7")
                       .arg(unit, show.value(QStringLiteral("Description")), active, result, status, enabled,
                            lastLines(log, kLogLines));

    const auto add = [&](const QString &command, const QString &about) {
        if (isUnitName(unit))
            report.commands.append({command.arg(quoted(unit)), about});
    };
    const QString showLog = QStringLiteral("journalctl -u %1 -n 50 --no-pager");

    if (show.value(QStringLiteral("LoadState")) == QLatin1String("not-found")) {
        report.problem = true;
        report.finding = tr("Bu servis cihazda kurulu değil.");
        return report;
    }
    if (enabled == QLatin1String("masked")) {
        report.finding = tr("Servis bilerek kapatılmış (masked); bu hâldeyken başlatılamaz.");
        add(QStringLiteral("sudo systemctl unmask %1"), tr("servisin yeniden başlatılabilmesini sağlar"));
        return report;
    }
    if (active == QLatin1String("active") || active == QLatin1String("reloading")) {
        report.finding = show.value(QStringLiteral("SubState")) == QLatin1String("exited")
            ? tr("Servis işini yapıp bitirmiş; sorun yok.") : tr("Servis çalışıyor.");
        add(showLog, tr("servisin günlüğünü gösterir"));
        return report;
    }
    if (active == QLatin1String("activating")) {
        report.finding = tr("Servis başlatılıyor ya da kapanıp yeniden deneniyor.");
        add(showLog, tr("servisin günlüğünü gösterir"));
        return report;
    }
    if (active != QLatin1String("failed")) {
        report.finding = enabled == QLatin1String("enabled")
            ? tr("Servis şu an çalışmıyor, ama hata vermemiş. Cihaz açılırken başlatılır.")
            : tr("Servis çalışmıyor; açılışta başlatılmıyor ve hata vermemiş.");
        add(QStringLiteral("sudo systemctl start %1"), tr("servisi başlatır"));
        add(showLog, tr("servisin günlüğünü gösterir"));
        return report;
    }

    report.problem = true;
    struct Cause { const char *pattern; QString text; };
    const Cause causes[] = {
        {"address already in use", tr("Servis başlayamamış: kullanacağı ağ portu dolu, başka bir program kullanıyor.")},
        {"no space left on device", tr("Servis durmuş: diskte yer kalmamış.")},
        {"permission denied|operation not permitted", tr("Servis başlayamamış: gereken bir dosyaya ya da aygıta erişim izni yok.")},
        {"no such file or directory|not found|cannot open|can't open", tr("Servis başlayamamış: gereken bir dosya bulunamıyor.")},
        {"syntax error|parse error|invalid (option|argument|value)|unknown (option|parameter|directive)",
         tr("Servis başlayamamış: ayar dosyasında bir hata var.")}};
    QString line;
    if (result == QLatin1String("oom-kill")) {
        report.finding = tr("Servis durdurulmuş: bellek yetmemiş.");
    } else if (result == QLatin1String("timeout")) {
        report.finding = tr("Servis durdurulmuş: açılması ya da kapanması çok uzun sürmüş.");
    } else {
        for (const Cause &cause : causes) {
            line = lastLineWith(log, QRegularExpression(QLatin1String(cause.pattern),
                                                        QRegularExpression::CaseInsensitiveOption));
            if (!line.isEmpty()) {
                report.finding = cause.text;
                break;
            }
        }
        if (line.isEmpty()) {
            report.finding = result == QLatin1String("signal") || result == QLatin1String("core-dump")
                ? tr("Servis çökmüş.") : tr("Servis hata vererek kapanmış (kod %1).").arg(status);
            line = lastLineWith(log, QRegularExpression(QStringLiteral("error|fail|fatal|exception"),
                                                        QRegularExpression::CaseInsensitiveOption));
        }
    }
    if (!line.isEmpty())
        report.finding += QLatin1Char('\n') + line.left(160);
    if (line.contains(QLatin1String("in use"), Qt::CaseInsensitive))
        report.commands.append({QStringLiteral("sudo ss -ltnp"), tr("hangi programın hangi portu kullandığını gösterir")});
    add(showLog, tr("servisin günlüğünü gösterir"));
    add(QStringLiteral("sudo systemctl restart %1"), tr("servisi yeniden başlatır"));
    return report;
}

Report ScreenReport::network(const ToolResults &results)
{
    Report report;
    report.problem = true;
    const QString route = results.value(QStringLiteral("route")).out;
    const QString log = results.value(QStringLiteral("log")).out;
    const bool wifiOn = results.value(QStringLiteral("radio")).out.trimmed() != QLatin1String("disabled");
    const QString device = capture(route, QStringLiteral("^default .*?dev (\\S+)"));

    // DEVICE:TYPE:STATE:CONNECTION
    QString connection;
    QString type;
    const QStringList devices = results.value(QStringLiteral("devices")).out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &row : devices) {
        const QStringList fields = row.split(QLatin1Char(':'));
        if (fields.size() < 4 || fields.at(0) != device || !fields.at(2).startsWith(QLatin1String("connected")))
            continue;
        type = fields.at(1);
        // nmcli writes a colon in the name as "\:".
        connection = fields.mid(3).join(QLatin1Char(':')).replace(QLatin1String("\\:"), QLatin1String(":"));
    }
    const QString signalText = capture(results.value(QStringLiteral("wifi")).out, QStringLiteral("^\\*:(\\d+)"));
    const int signal = type == QLatin1String("wifi") && !signalText.isEmpty() ? signalText.toInt() : -1;

    QStringList facts;
    facts << QStringLiteral("Wi-Fi radio: %1.").arg(wifiOn ? QStringLiteral("on") : QStringLiteral("off"));

    if (gateway(route).isEmpty()) {
        facts << QStringLiteral("Not connected to a network.");
        const Suggestion list{QStringLiteral("nmcli device wifi list"), tr("yakındaki ağları listeler")};
        // Only what happened after the last good connection counts.
        const qsizetype good = log.lastIndexOf(QLatin1String("Activation: successful"));
        const QString recent = good >= 0 ? log.mid(good) : log;
        const QString failed = lastLineWith(recent, QRegularExpression(QStringLiteral(
            "no-secrets|supplicant-disconnect|supplicant-timeout|ssid-not-found|ip-config-unavailable")));
        const QString name = capture(recent, QStringLiteral("Activation: failed for connection '([^']+)'"));
        if (!wifiOn) {
            report.finding = tr("Wi-Fi kapalı. Sağ üstteki düğmeyle açın.");
            report.commands.append({QStringLiteral("nmcli radio wifi on"), tr("Wi-Fi'yi açar")});
        } else if (failed.contains(QLatin1String("ssid-not-found"))) {
            report.finding = tr("Ağ bulunamadı: kapsama alanının dışında ya da kapalı.");
            report.commands.append(list);
        } else if (failed.contains(QLatin1String("ip-config"))) {
            report.finding = tr("Ağa bağlanıldı ama adres alınamadı. Yönlendiriciyi yeniden başlatmayı deneyin.");
            report.commands.append(list);
        } else if (!failed.isEmpty()) {
            report.finding = name.isEmpty()
                ? tr("Ağ bağlantıyı kabul etmedi; parola yanlış olabilir. Ağı seçip parolayı yeniden yazın.")
                : tr("%1 bağlantıyı kabul etmedi; parola yanlış olabilir. Ağı seçip parolayı yeniden yazın.").arg(name);
            report.commands.append(list);
        } else {
            report.finding = tr("Hiçbir ağa bağlı değil. Listeden bir ağ seçin.");
            report.commands.append(list);
        }
        if (!failed.isEmpty())
            facts << QStringLiteral("Log: %1").arg(failed.left(200));
        report.facts = facts.join(QLatin1Char('\n'));
        return report;
    }

    const bool internet = results.value(QStringLiteral("internet")).code == 0;
    const bool router = results.value(QStringLiteral("gateway")).code == 0;
    const bool names = results.value(QStringLiteral("dns")).code == 0;
    const auto yesNo = [](bool yes) { return yes ? QStringLiteral("yes") : QStringLiteral("no"); };
    facts << QStringLiteral("Connected to \"%1\" (%2)%3.")
                 .arg(connection, type, signal >= 0 ? QStringLiteral(", signal %1%").arg(signal) : QString());
    facts << QStringLiteral("Router %1 answers: %2.").arg(gateway(route), yesNo(router));
    facts << QStringLiteral("An address on the internet answers: %1.").arg(yesNo(internet));
    facts << QStringLiteral("Names such as debian.org are resolved: %1.").arg(yesNo(names));
    report.facts = facts.join(QLatin1Char('\n'));

    const QString weak = signal >= 0 && signal < kWeakSignal
        ? QLatin1Char(' ') + tr("Sinyal zayıf (%%1); yönlendiriciye yaklaşın.").arg(signal) : QString();
    const Suggestion reconnect{QStringLiteral("nmcli connection up %1").arg(quoted(connection)),
                               tr("ağa yeniden bağlanır")};
    if (internet && names) {
        report.problem = !weak.isEmpty();
        report.finding = tr("Bağlantı çalışıyor, internete ulaşılıyor.") + weak;
    } else if (names) {
        // Some networks drop ping, but a resolved name came from somewhere.
        report.finding = tr("Ad çözümleme çalışıyor ama internetteki adres yanıt vermiyor. Ağ bunu engelliyor olabilir.") + weak;
    } else if (internet) {
        report.finding = tr("İnternete ulaşılıyor ama site adları çözülemiyor (DNS). Ağa yeniden bağlanmayı deneyin.");
        report.facts += QStringLiteral("\nWhy names are not resolved is not known; the DNS server may be down.");
        report.commands.append({QStringLiteral("cat /etc/resolv.conf"), tr("kullanılan DNS sunucusunu gösterir")});
    } else if (router) {
        report.finding = tr("Yönlendirici yanıt veriyor ama internet yok. Sorun büyük olasılıkla modemde ya da internet sağlayıcıda.");
    } else {
        report.finding = tr("Ağa bağlı ama yönlendirici yanıt vermiyor.") + weak;
    }
    if (!connection.isEmpty() && !(internet && names))
        report.commands.append(reconnect);
    report.commands.append({QStringLiteral("ping -c 4 %1").arg(gateway(route)), tr("yönlendiriciye ulaşılıyor mu, bakar")});
    return report;
}

Report ScreenReport::ssh(const QString &alias, const ToolResults &results)
{
    Report report;
    const QHash<QString, QString> config = keyValues(results.value(QStringLiteral("config")).out, QLatin1Char(' '));
    const ToolResult test = results.value(QStringLiteral("test"));
    const QString host = config.value(QStringLiteral("hostname"));
    const QString port = config.value(QStringLiteral("port"));
    const QString error = test.err;
    const auto has = [&error](const char *text) { return error.contains(QLatin1String(text), Qt::CaseInsensitive); };

    report.facts = QStringLiteral("Server: %1, address %2, port %3, user %4.\nConnection test: %5")
                       .arg(alias, host, port, config.value(QStringLiteral("user")),
                            test.code == 0 ? QStringLiteral("works") : QStringLiteral("failed: ") + lastLines(error, 3));

    const QString name = quoted(alias);
    const bool safeName = !alias.startsWith(QLatin1Char('-'));
    const auto add = [&](const QString &command, const QString &about) {
        if (safeName)
            report.commands.append({command.arg(name), about});
    };

    report.problem = test.code != 0;
    if (test.code == 0) {
        report.finding = tr("Bağlantı çalışıyor; anahtarınız kabul ediliyor.");
    } else if (has("REMOTE HOST IDENTIFICATION HAS CHANGED")) {
        report.finding = tr("Sunucunun kimliği değişmiş. Yeniden kurulduysa normaldir; değilse bağlanmayın, araya başka bir bilgisayar girmiş olabilir.");
        return report;    // nothing to offer: the user has to find out first
    } else if (has("Host key verification failed") || has("host key is known")) {
        report.finding = tr("Bu sunucuya daha önce bağlanılmamış. Listeden bağlanın; parmak izini onaylamanız istenir.");
    } else if (has("Could not resolve hostname")) {
        report.finding = tr("%1 adı bulunamadı. Adres yanlış yazılmış olabilir ya da ağ bağlantısı yok.").arg(host);
    } else if (has("Connection refused")) {
        report.finding = tr("Bilgisayara ulaşılıyor ama %1 numaralı portta SSH çalışmıyor. SSH kapalı ya da başka portta.").arg(port);
    } else if (has("timed out") || has("No route to host") || has("Network is unreachable")) {
        report.finding = tr("Bilgisayar yanıt vermiyor: kapalı, başka bir ağda ya da güvenlik duvarının arkasında.");
        report.commands.append({QStringLiteral("ping -c 4 %1").arg(quoted(host)), tr("bilgisayara ulaşılıyor mu, bakar")});
    } else if (has("UNPROTECTED PRIVATE KEY") || has("bad permissions")) {
        report.finding = tr("Anahtar dosyasını başkaları da okuyabiliyor; SSH bu yüzden kullanmıyor.");
        const QString key = capture(error, QStringLiteral("Load key \"([^\"]+)\""));
        if (!key.isEmpty())
            report.commands.append({QStringLiteral("chmod 600 %1").arg(quoted(key)), tr("anahtarı yalnız size açar")});
    } else if (has("Too many authentication failures")) {
        report.finding = tr("Sunucu çok fazla anahtar denendiği için bağlantıyı kesti. Sunucunun ayarında hangi anahtarın kullanılacağını seçin.");
    } else if (has("Permission denied")) {
        const bool password = has("password") || has("keyboard-interactive");
        report.finding = password
            ? tr("Sunucu çalışıyor ve parola istiyor; anahtarınız orada kayıtlı değil.")
            : tr("Sunucu yalnız anahtar kabul ediyor ve sizin anahtarınız orada kayıtlı değil, ya da kullanıcı adı yanlış.");
        if (password)
            add(QStringLiteral("ssh-copy-id %1"), tr("anahtarınızı sunucuya ekler; parolayı bir kez sorar"));
    } else {
        report.finding = tr("Bağlantı kurulamadı.");
        const QString line = lastLines(error, 1);
        if (!line.isEmpty())
            report.finding += QLatin1Char('\n') + line.left(160);
    }
    add(QStringLiteral("ssh -v %1"), tr("bağlanırken her adımı yazar"));
    return report;
}

} // namespace assistant
