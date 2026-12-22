#include "screenfacts.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStorageInfo>
#include <QTimer>
#include <QVariantMap>

#include <memory>
#include <utility>

#include <pwd.h>
#include <unistd.h>

using namespace assistant;

namespace {

constexpr int kToolTimeoutMs = 8000;
constexpr qint64 kMaxGuideBytes = 8 * 1024;
constexpr qint64 kMaxQmlBytes = 64 * 1024;
constexpr qint64 kMaxLogBytes = 16 * 1024;
constexpr int kMaxQmlFiles = 20;

ToolResult fileContent(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return {0, QString::fromUtf8(file.readAll()), {}};
}

QString userName()
{
    const passwd *entry = getpwuid(getuid());
    return entry ? QString::fromLocal8Bit(entry->pw_name) : QString();
}

// A small text file, or its end. No links: an app must not point outside its folder.
ToolResult contents(const QString &path, qint64 most, bool end = false)
{
    QFile file(path);
    if (QFileInfo(path).isSymLink() || !QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
        return {};
    if (end && file.size() > most)
        file.seek(file.size() - most);
    return {0, QString::fromUtf8(file.read(most)), {}};
}

AppState appState(const QString &dir, const QVariantMap &details)
{
    AppState app;
    app.dir = dir;
    app.name = details.value(QStringLiteral("name")).toString();
    app.data = details.value(QStringLiteral("data")).toString();
    app.log = details.value(QStringLiteral("log")).toString();
    app.broken = details.value(QStringLiteral("broken")).toString();
    app.hosts = details.value(QStringLiteral("network")).toStringList();
    app.documents = details.value(QStringLiteral("files")).toString() == QLatin1String("documents");
    app.notifications = details.value(QStringLiteral("notifications")).toBool();
    return app;
}

ToolResults appFiles(const QString &dir, const QVariantMap &details)
{
    ToolResults results;
    const QString language = details.value(QStringLiteral("language")).toString().left(2);
    ToolResult guide = contents(dir + QStringLiteral("/agent.%1.md").arg(language), kMaxGuideBytes);
    if (guide.code != 0)
        guide = contents(dir + QStringLiteral("/agent.md"), kMaxGuideBytes);
    results.insert(QStringLiteral("guide"), guide);
    if (guide.code != 0) {
        QString qml;
        QDirIterator files(dir, {QStringLiteral("*.qml")}, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        for (int i = 0; i < kMaxQmlFiles && files.hasNext(); ++i)
            qml += contents(files.next(), kMaxQmlBytes).out + QLatin1Char('\n');
        results.insert(QStringLiteral("hints"), {0, qml, {}});
    }
    results.insert(QStringLiteral("log"), contents(details.value(QStringLiteral("log")).toString(), kMaxLogBytes, true));
    const QString data = details.value(QStringLiteral("data")).toString();
    results.insert(QStringLiteral("data"), {!data.isEmpty() && QDir(data).exists() ? 0 : 1, {}, {}});
    return results;
}

} // namespace

ScreenFacts::ScreenFacts(QObject *parent)
    : QObject(parent)
{
}

ScreenFacts::~ScreenFacts()
{
    const auto processes = findChildren<QProcess *>();
    for (QProcess *process : processes) {
        process->disconnect();
        process->kill();
        process->waitForFinished(500);
    }
}

QVariantList ScreenFacts::commands() const
{
    QVariantList list;
    for (const Suggestion &suggestion : m_report.commands)
        list.append(QVariantMap{{QStringLiteral("command"), suggestion.command},
                                {QStringLiteral("about"), suggestion.about}});
    return list;
}

void ScreenFacts::run(const QList<Tool> &tools, std::function<void()> done)
{
    const int round = m_round;
    auto left = std::make_shared<int>(int(tools.size()));
    // The output is parsed; it must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));

    for (const Tool &tool : tools) {
        auto *process = new QProcess(this);
        process->setProcessEnvironment(environment);
        process->setStandardInputFile(QProcess::nullDevice());
        const auto end = [this, process, round, left, done, key = tool.key](int code) {
            process->disconnect(this);
            process->deleteLater();
            if (round != m_round)
                return;
            m_results.insert(key, {code, QString::fromUtf8(process->readAllStandardOutput()),
                                   QString::fromUtf8(process->readAllStandardError())});
            if (--*left == 0)
                done();
        };
        connect(process, &QProcess::finished, this, [end](int code, QProcess::ExitStatus status) {
            end(status == QProcess::NormalExit ? code : -1);
        });
        connect(process, &QProcess::errorOccurred, this, [end](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                end(-1);
        });
        QTimer::singleShot(kToolTimeoutMs, process, [process] { process->kill(); });
        process->start(tool.program, tool.arguments);
    }
}

void ScreenFacts::finish(const Report &report)
{
    m_report = report;
    m_busy = false;
    emit changed();
}

void ScreenFacts::collect(const QString &kind, const QString &subject, const QVariantMap &details)
{
    ++m_round;
    m_results.clear();
    m_report = {};
    m_busy = true;
    emit changed();

    const auto text = [](const char *value) { return QString::fromLatin1(value); };

    if (kind == QLatin1String("system")) {
        m_results.insert(text("memory"), fileContent(text("/proc/meminfo")));
        m_results.insert(text("temperature"), fileContent(text("/sys/class/thermal/thermal_zone0/temp")));
        const QStorageInfo disk = QStorageInfo::root();
        if (disk.isValid() && disk.bytesTotal() > 0) {
            const qint64 used = disk.bytesTotal() - disk.bytesFree();
            const qint64 usable = used + disk.bytesAvailable();
            m_results.insert(text("disk"), {0, QStringLiteral("%1 %2").arg(used * 100 / usable).arg(disk.bytesAvailable()), {}});
        }
        // The first round of top counts since boot; the second one is the present.
        run({{text("top"), text("top"), {text("-b"), text("-n"), text("2"), text("-d"), text("0.7"),
                                         text("-o"), text("%CPU"), text("-w"), text("200")}},
             {text("throttled"), text("vcgencmd"), {text("get_throttled")}},
             {text("failed"), text("systemctl"), {text("--failed"), text("--plain"), text("--no-legend")}}},
            [this] { finish(ScreenReport::system(m_results, userName())); });
        return;
    }

    if (kind == QLatin1String("service") && ScreenReport::isUnitName(subject)) {
        run({{text("show"), text("systemctl"),
              {text("show"), subject, text("-p"),
               text("Description,LoadState,ActiveState,SubState,Result,ExecMainStatus,UnitFileState")}},
             {text("log"), text("journalctl"),
              {text("-u"), subject, text("-n"), text("30"), text("--no-pager"), text("-o"), text("cat")}}},
            [this, subject] { finish(ScreenReport::service(subject, m_results)); });
        return;
    }

    if (kind == QLatin1String("network")) {
        run({{text("devices"), text("nmcli"), {text("-t"), text("-f"), text("DEVICE,TYPE,STATE,CONNECTION"), text("device")}},
             {text("radio"), text("nmcli"), {text("-t"), text("-f"), text("WIFI"), text("radio")}},
             {text("wifi"), text("nmcli"), {text("-t"), text("-f"), text("IN-USE,SIGNAL"), text("device"),
                                            text("wifi"), text("list"), text("--rescan"), text("no")}},
             {text("route"), text("ip"), {text("-4"), text("route"), text("show"), text("default")}},
             {text("log"), text("journalctl"), {text("-u"), text("NetworkManager"), text("--since"), text("-15min"),
                                                text("-n"), text("80"), text("--no-pager"), text("-o"), text("cat")}}},
            [this, text] {
                const QString gateway = ScreenReport::gateway(m_results.value(text("route")).out);
                if (gateway.isEmpty()) {
                    finish(ScreenReport::network(m_results));
                    return;
                }
                run({{text("gateway"), text("ping"), {text("-c"), text("2"), text("-i"), text("0.3"), text("-W"), text("2"), gateway}},
                     {text("internet"), text("ping"), {text("-c"), text("2"), text("-i"), text("0.3"), text("-W"), text("2"), text("1.1.1.1")}},
                     {text("dns"), text("getent"), {text("ahostsv4"), text("debian.org")}}},
                    [this] { finish(ScreenReport::network(m_results)); });
            });
        return;
    }

    if (kind == QLatin1String("ssh") && !subject.isEmpty() && !subject.startsWith(QLatin1Char('-'))) {
        run({{text("config"), text("ssh"), {text("-G"), subject}},
             // The same test as "Test connection"; accepts no new host key and forwards nothing.
             {text("test"), text("ssh"),
              {text("-o"), text("BatchMode=yes"), text("-o"), text("ConnectTimeout=5"),
               text("-o"), text("StrictHostKeyChecking=yes"), text("-o"), text("ClearAllForwardings=yes"),
               text("-o"), text("RemoteCommand=none"), text("-o"), text("RequestTTY=no"),
               subject, text("true")}}},
            [this, subject] { finish(ScreenReport::ssh(subject, m_results)); });
        return;
    }

    if (kind == QLatin1String("files") && subject.startsWith(QLatin1Char('/'))) {
        // The answers of the shell's own tests, one word per line.
        const QString access = text(
            "p=$1; [ -r \"$p\" ] && echo readable; [ -w \"$p\" ] && echo writable; [ -x \"$p\" ] && echo executable; "
            "[ -e \"$p\" ] || echo missing; [ -d \"$p\" ] && echo folder; "
            "[ -f \"$p\" ] && [ -r \"$p\" ] && [ \"$(head -c 2 -- \"$p\" | tr -d '\\0')\" = '#!' ] && echo script; true");
        run({{text("stat"), text("stat"), {text("--printf=%A\\n%U\\n%G\\n%s\\n%F\\n"), text("--"), subject}},
             {text("link"), text("readlink"), {text("--"), subject}},
             {text("access"), text("sh"), {text("-c"), access, text("sh"), subject}},
             {text("mount"), text("findmnt"), {text("-P"), text("-n"), text("-o"), text("TARGET,FSTYPE,OPTIONS"), text("-T"), subject}},
             {text("disk"), text("df"), {text("-B1"), text("--output=pcent,avail"), text("--"), subject}}},
            [this, subject] { finish(ScreenReport::files(subject, m_results, userName(), QDir::homePath())); });
        return;
    }

    if (kind == QLatin1String("package") && (subject.isEmpty() || ScreenReport::isPackageName(subject))) {
        QList<Tool> tools{{text("audit"), text("dpkg"), {text("--audit")}},
                          {text("disk"), text("df"), {text("-B1"), text("--output=pcent,avail"), text("/")}}};
        if (!subject.isEmpty()) {
            tools.append({text("status"), text("dpkg-query"),
                          {text("-W"), text("-f"), text("${db:Status-Status}|${Version}|${Installed-Size}\\n"), subject}});
            tools.append({text("policy"), text("apt-cache"), {text("policy"), subject}});
            tools.append({text("show"), text("apt-cache"), {text("show"), text("--no-all-versions"), subject}});
        }
        run(tools, [this, subject] { finish(ScreenReport::package(subject, m_results)); });
        return;
    }

    if (kind == QLatin1String("app") && !subject.isEmpty()) {
        finish(ScreenReport::app(appState(subject, details), appFiles(subject, details)));
        return;
    }

    finish({});
}
