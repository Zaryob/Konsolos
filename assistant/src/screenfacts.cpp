#include "screenfacts.h"

#include <QFile>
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

void ScreenFacts::collect(const QString &kind, const QString &subject)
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

    finish({});
}
