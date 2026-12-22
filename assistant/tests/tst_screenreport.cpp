#include <QTest>

#include "screenreport.h"

using namespace assistant;

namespace {

ToolResult ok(const QString &out) { return {0, out, {}}; }
ToolResult failed(const QString &err, int code = 1) { return {code, {}, err}; }

QString topRound(const QString &idle, const QString &row)
{
    return QStringLiteral("top - 21:52:07 up  2:39,  3 users,  load average: 0.92, 1.22, 0.92\n"
                          "%Cpu(s):  0.3 us,  0.0 sy,  0.0 ni, %1 id,  0.0 wa,  0.0 hi,  0.0 si,  0.0 st \n\n"
                          "    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND\n%2\n")
        .arg(idle, row);
}

ToolResults healthy()
{
    return {{QStringLiteral("top"), ok(topRound(QStringLiteral("10.0"), QStringLiteral("     1 root      20   0   25920  15632  10416 S  99.0   0.1   0:22.90 systemd"))
                                       + QLatin1Char('\n')
                                       + topRound(QStringLiteral("97.0"), QStringLiteral("  1234 pocket    20   0  325920  15632  10416 S   2.0   0.1   0:22.90 konsolos-shell")))},
            {QStringLiteral("memory"), ok(QStringLiteral("MemTotal:       16606412 kB\nMemFree: 1 kB\nMemAvailable:   15000000 kB\n"))},
            {QStringLiteral("temperature"), ok(QStringLiteral("58200\n"))},
            {QStringLiteral("throttled"), ok(QStringLiteral("throttled=0x50000\n"))},    // in the past, not now
            {QStringLiteral("disk"), ok(QStringLiteral("22 97000000000"))},
            {QStringLiteral("failed"), ok(QString())}};
}

QStringList commandsOf(const Report &report)
{
    QStringList list;
    for (const Suggestion &suggestion : report.commands)
        list << suggestion.command;
    return list;
}

} // namespace

class ScreenReportTest : public QObject
{
    Q_OBJECT

private slots:
    void healthySystem()
    {
        const Report report = ScreenReport::system(healthy(), QStringLiteral("pocket"));
        QVERIFY2(!report.problem, qPrintable(report.finding));
        QCOMPARE(commandsOf(report), QStringList{QStringLiteral("btop")});
        QVERIFY(report.facts.contains(QStringLiteral("Processor in use: 3%")));    // the second round
    }

    void busySystem()
    {
        ToolResults results = healthy();
        results[QStringLiteral("top")] = ok(topRound(QStringLiteral("3.0"),
            QStringLiteral("  4211 pocket    20   0  325920  15632  10416 R 361.0   0.1   0:22.90 ffmpeg")));
        Report report = ScreenReport::system(results, QStringLiteral("pocket"));
        QVERIFY(report.problem);
        QVERIFY(report.finding.contains(QStringLiteral("ffmpeg")));
        QCOMPARE(commandsOf(report).first(), QStringLiteral("kill 4211"));

        // Never offers to stop a program of someone else, or the shell itself.
        report = ScreenReport::system(results, QStringLiteral("pocketsize"));
        QVERIFY(!commandsOf(report).contains(QStringLiteral("kill 4211")));
        results[QStringLiteral("top")] = ok(topRound(QStringLiteral("3.0"),
            QStringLiteral("  4211 pocket    20   0  325920  15632  10416 R 361.0   0.1   0:22.90 konsolos-shell")));
        QVERIFY(!commandsOf(ScreenReport::system(results, QStringLiteral("pocket"))).contains(QStringLiteral("kill 4211")));

        // top cuts long user names.
        results[QStringLiteral("top")] = ok(topRound(QStringLiteral("3.0"),
            QStringLiteral("  4211 pocketu+  20   0  325920  15632  10416 R 361.0   0.1   0:22.90 ffmpeg")));
        QVERIFY(commandsOf(ScreenReport::system(results, QStringLiteral("pocketuser"))).contains(QStringLiteral("kill 4211")));
    }

    void otherSystemProblems()
    {
        ToolResults results = healthy();
        results[QStringLiteral("throttled")] = ok(QStringLiteral("throttled=0x50005\n"));
        results[QStringLiteral("disk")] = ok(QStringLiteral("97 3000000000"));
        QVERIFY(commandsOf(ScreenReport::system(results, QStringLiteral("pocket"))).contains(QStringLiteral("ncdu -x /")));
        results = healthy();
        results[QStringLiteral("failed")] = ok(QStringLiteral("mpd.service loaded failed failed Music Player Daemon\n"));
        const Report report = ScreenReport::system(results, QStringLiteral("pocket"));
        QVERIFY(report.finding.contains(QStringLiteral("mpd.service")));
        QVERIFY(commandsOf(report).contains(QStringLiteral("journalctl -u mpd.service -n 50 --no-pager")));
        // Nothing could be read: no crash, and no false alarm.
        QVERIFY(!ScreenReport::system({}, QStringLiteral("pocket")).problem);
    }

    void services()
    {
        const auto state = [](const char *active, const char *result) {
            return ok(QStringLiteral("Description=Demo\nLoadState=loaded\nActiveState=%1\nSubState=x\nResult=%2\n"
                                     "ExecMainStatus=1\nUnitFileState=enabled\n")
                          .arg(QLatin1String(active), QLatin1String(result)));
        };
        const QString unit = QStringLiteral("demo.service");
        QVERIFY(!ScreenReport::service(unit, {{QStringLiteral("show"), state("active", "success")}}).problem);
        QVERIFY(!ScreenReport::service(unit, {{QStringLiteral("show"), state("inactive", "success")}}).problem);

        const Report port = ScreenReport::service(unit, {{QStringLiteral("show"), state("failed", "exit-code")},
            {QStringLiteral("log"), ok(QStringLiteral("starting\nbind() to 0.0.0.0:80: Address already in use\nstopped\n"))}});
        QVERIFY(port.problem);
        QVERIFY(port.finding.contains(QStringLiteral("0.0.0.0:80")));
        QCOMPARE(commandsOf(port).first(), QStringLiteral("sudo ss -ltnp"));

        // A strange name never gets into a command.
        for (const Suggestion &s : ScreenReport::service(QStringLiteral("a;reboot"), {{QStringLiteral("show"), state("failed", "signal")}}).commands)
            QVERIFY(!s.command.contains(QStringLiteral("reboot")));
    }

    void networkWithoutRoute()
    {
        ToolResults results{{QStringLiteral("radio"), ok(QStringLiteral("enabled\n"))},
                            {QStringLiteral("route"), ok(QString())},
                            {QStringLiteral("log"), ok(QStringLiteral(
                                "device (wlan0): state change: need-auth -> failed (reason 'no-secrets', managed-type: 'full')\n"
                                "device (wlan0): Activation: failed for connection 'Home'\n"))}};
        QVERIFY(ScreenReport::network(results).finding.startsWith(QStringLiteral("Home")));
        // An old failure before a good connection is not the reason.
        results[QStringLiteral("log")].out += QStringLiteral("device (wlan0): Activation: successful, device activated.\n");
        QVERIFY(!ScreenReport::network(results).finding.contains(QStringLiteral("Home")));
        results[QStringLiteral("radio")] = ok(QStringLiteral("disabled\n"));
        QCOMPARE(commandsOf(ScreenReport::network(results)), QStringList{QStringLiteral("nmcli radio wifi on")});
    }

    void networkWithRoute()
    {
        ToolResults results{{QStringLiteral("radio"), ok(QStringLiteral("enabled\n"))},
                            {QStringLiteral("route"), ok(QStringLiteral("default via 10.0.0.1 dev wlan0 proto dhcp src 10.0.0.5 metric 600\n"))},
                            {QStringLiteral("devices"), ok(QStringLiteral("wlan0:wifi:connected:Bob's\\: net\nlo:loopback:connected (externally):lo\n"))},
                            {QStringLiteral("wifi"), ok(QStringLiteral(" :90\n*:78\n"))},
                            {QStringLiteral("gateway"), ok(QString())},
                            {QStringLiteral("internet"), ok(QString())},
                            {QStringLiteral("dns"), ok(QString())}};
        QVERIFY(!ScreenReport::network(results).problem);
        results[QStringLiteral("dns")] = failed(QString(), 2);
        const Report dns = ScreenReport::network(results);
        QVERIFY(dns.problem);
        QVERIFY(dns.finding.contains(QStringLiteral("DNS")));
        QVERIFY(dns.facts.contains(QStringLiteral("signal 78%")));
        QVERIFY(commandsOf(dns).contains(QStringLiteral("nmcli connection up 'Bob'\\''s: net'")));
        results[QStringLiteral("internet")] = failed(QString());
        QVERIFY(ScreenReport::network(results).facts.contains(QStringLiteral("Router 10.0.0.1 answers: yes")));
    }

    void ssh()
    {
        const auto report = [](const ToolResult &test, const QString &alias = QStringLiteral("nas")) {
            return ScreenReport::ssh(alias, {{QStringLiteral("config"), ok(QStringLiteral("user admin\nhostname 10.0.0.9\nport 2222\n"))},
                                             {QStringLiteral("test"), test}});
        };
        QVERIFY(!report(ok(QString())).problem);
        QVERIFY(report(failed(QStringLiteral("ssh: connect to host 10.0.0.9 port 2222: Connection refused"), 255)).finding.contains(QStringLiteral("2222")));
        QVERIFY(commandsOf(report(failed(QStringLiteral("admin@10.0.0.9: Permission denied (publickey,password)."), 255)))
                    .contains(QStringLiteral("ssh-copy-id nas")));
        // Without a password login ssh-copy-id cannot work.
        QVERIFY(!commandsOf(report(failed(QStringLiteral("admin@10.0.0.9: Permission denied (publickey)."), 255)))
                     .contains(QStringLiteral("ssh-copy-id nas")));
        // A changed identity: nothing that would help to connect anyway.
        QVERIFY(report(failed(QStringLiteral("@ WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED! @"), 255)).commands.isEmpty());
        QVERIFY(commandsOf(report(failed(QStringLiteral("x"), 255), QStringLiteral("my nas"))).contains(QStringLiteral("ssh -v 'my nas'")));
    }
};

QTEST_GUILESS_MAIN(ScreenReportTest)
#include "tst_screenreport.moc"
