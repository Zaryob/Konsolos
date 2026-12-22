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

ToolResults file(const QString &stat, const QString &access, const QString &disk = QStringLiteral("Use%  Avail\n 22% 97000000000\n"),
                 const QString &options = QStringLiteral("rw,noatime"))
{
    return {{QStringLiteral("stat"), ok(stat)},
            {QStringLiteral("link"), ok(QStringLiteral("/gone\n"))},
            {QStringLiteral("access"), ok(access)},
            {QStringLiteral("mount"), ok(QStringLiteral("TARGET=\"/\" FSTYPE=\"ext4\" OPTIONS=\"%1\"\n").arg(options))},
            {QStringLiteral("disk"), ok(disk)}};
}

Report fileReport(const QString &path, const ToolResults &results)
{
    return ScreenReport::files(path, results, QStringLiteral("pocket"), QStringLiteral("/home/pocket"));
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

    void files()
    {
        const QString mine = QStringLiteral("-rw-r--r--\npocket\npocket\n1200\nregular file\n");
        const QString roots = QStringLiteral("-rw-------\nroot\nroot\n1200\nregular file\n");
        const QString folder = QStringLiteral("drwxr-xr-x\npocket\npocket\n4096\ndirectory\n");
        const QString open = QStringLiteral("readable\nwritable\n");
        const QString openFolder = QStringLiteral("readable\nwritable\nexecutable\nfolder\n");

        const Report fine = fileReport(QStringLiteral("/home/pocket/a b.txt"), file(mine, open));
        QVERIFY(!fine.problem);
        QVERIFY(commandsOf(fine).contains(QStringLiteral("file '/home/pocket/a b.txt'")));
        QVERIFY(fine.facts.contains(QStringLiteral("a b.txt, a file")));

        const Report closed = fileReport(QStringLiteral("/home/pocket/key"), file(roots, QString()));
        QVERIFY(closed.problem);
        QVERIFY(closed.finding.contains(QStringLiteral("root")));
        QVERIFY(commandsOf(closed).contains(QStringLiteral("sudo less /home/pocket/key")));

        QCOMPARE(commandsOf(fileReport(QStringLiteral("/home/pocket/key"), file(mine, QString()))),
                 QStringList{QStringLiteral("chmod u+rwX /home/pocket/key")});

        // Something of root's in the home folder can be taken back, elsewhere it is only edited.
        const QString readOnlyForUs = QStringLiteral("readable\n");
        QVERIFY(commandsOf(fileReport(QStringLiteral("/home/pocket/key"), file(roots, readOnlyForUs)))
                    .contains(QStringLiteral("sudo chown pocket: /home/pocket/key")));
        QVERIFY(commandsOf(fileReport(QStringLiteral("/etc/hosts"), file(roots, readOnlyForUs)))
                    .contains(QStringLiteral("sudo nano /etc/hosts")));

        QVERIFY(!fileReport(QStringLiteral("/home/pocket"), file(folder, openFolder)).problem);
        const Report full = fileReport(QStringLiteral("/home/pocket"),
                                       file(folder, openFolder, QStringLiteral("Use%  Avail\n 98% 900000000\n")));
        QVERIFY(full.problem);
        QVERIFY(commandsOf(full).contains(QStringLiteral("du -xh --max-depth=1 /home/pocket | sort -h")));
        // A full disk is searched around the file.
        QVERIFY(commandsOf(fileReport(QStringLiteral("/data/x/film.mkv"),
                                      file(mine, open, QStringLiteral("Use%  Avail\n100% 0\n"))))
                    .contains(QStringLiteral("find /data/x -xdev -type f -size +100M")));

        const Report locked = fileReport(QStringLiteral("/media/stick/a"),
                                         file(mine, readOnlyForUs, QStringLiteral("Use%  Avail\n 22% 97000000000\n"),
                                              QStringLiteral("ro,relatime")));
        QVERIFY(locked.problem);
        QVERIFY(locked.facts.contains(QStringLiteral("read-only")));

        const Report broken = fileReport(QStringLiteral("/home/pocket/l"),
                                         file(QStringLiteral("lrwxrwxrwx\npocket\npocket\n5\nsymbolic link\n"), QStringLiteral("missing\n")));
        QVERIFY(broken.problem);
        QVERIFY(broken.finding.contains(QStringLiteral("/gone")));
        QVERIFY(fileReport(QStringLiteral("/x"), {{QStringLiteral("stat"), failed(QString())}}).problem);

        const auto archive = [&](const QString &path) { return commandsOf(fileReport(path, file(mine, open))).first(); };
        QCOMPARE(archive(QStringLiteral("/home/pocket/my.photos.tar.gz")),
                 QStringLiteral("mkdir -p /home/pocket/my.photos && tar xf /home/pocket/my.photos.tar.gz -C /home/pocket/my.photos"));
        QCOMPARE(archive(QStringLiteral("/home/pocket/a b.zip")), QStringLiteral("unzip '/home/pocket/a b.zip' -d '/home/pocket/a b'"));
        QCOMPARE(archive(QStringLiteral("/home/pocket/a.7z")), QStringLiteral("7z x /home/pocket/a.7z -o/home/pocket/a"));

        const Report script = fileReport(QStringLiteral("/home/pocket/run.sh"), file(mine, open + QStringLiteral("script\n")));
        QVERIFY(commandsOf(script).contains(QStringLiteral("chmod u+x /home/pocket/run.sh")));
        QVERIFY(!commandsOf(fileReport(QStringLiteral("/home/pocket/run.sh"), file(mine, open + QStringLiteral("script\nexecutable\n"))))
                     .contains(QStringLiteral("chmod u+x /home/pocket/run.sh")));
    }

    void package()
    {
        const QString show = QStringLiteral("Package: sl\nInstalled-Size: 100\nDescription-en: Correct you\n Sl is a program\n that animates.\nHomepage: x\n");
        const QString disk = QStringLiteral("Use%  Avail\n 22% 97000000000\n");
        const auto policy = [](const QString &candidate) {
            return ok(QStringLiteral("sl:\n  Installed: (none)\n  Candidate: %1\n").arg(candidate));
        };
        ToolResults results{{QStringLiteral("status"), failed(QStringLiteral("no packages found"))},
                            {QStringLiteral("policy"), policy(QStringLiteral("5.02-1"))},
                            {QStringLiteral("show"), ok(show)},
                            {QStringLiteral("audit"), ok(QString())},
                            {QStringLiteral("disk"), ok(disk)}};
        const QString name = QStringLiteral("sl");
        const Report absent = ScreenReport::package(name, results);
        QVERIFY(!absent.problem);
        QVERIFY(absent.facts.contains(QStringLiteral("Correct you Sl is a program that animates.")));
        QVERIFY(!absent.facts.contains(QStringLiteral("Homepage")));
        QVERIFY(commandsOf(absent).contains(QStringLiteral("apt show sl")));

        results[QStringLiteral("status")] = ok(QStringLiteral("installed|5.02-1|100\n"));
        QVERIFY(commandsOf(ScreenReport::package(name, results)).contains(QStringLiteral("dpkg -L sl | grep bin/")));
        results[QStringLiteral("policy")] = policy(QStringLiteral("5.03-1"));
        QVERIFY(commandsOf(ScreenReport::package(name, results)).contains(QStringLiteral("sudo apt install --only-upgrade sl")));

        results[QStringLiteral("status")] = failed(QString());
        results[QStringLiteral("policy")] = policy(QStringLiteral("(none)"));
        QVERIFY(ScreenReport::package(name, results).problem);
        results[QStringLiteral("disk")] = ok(QStringLiteral("Use%  Avail\n 97% 90000\n"));
        QVERIFY(commandsOf(ScreenReport::package(name, results)).contains(QStringLiteral("sudo apt clean")));
        // An interrupted installation comes before everything else.
        results[QStringLiteral("audit")] = ok(QStringLiteral("The following packages are only half configured\n"));
        QCOMPARE(commandsOf(ScreenReport::package(name, results)).first(), QStringLiteral("sudo dpkg --configure -a"));

        QVERIFY(!ScreenReport::package(QString(), {{QStringLiteral("disk"), ok(disk)}}).problem);
        QVERIFY(ScreenReport::isPackageName(QStringLiteral("libstdc++6")));
        QVERIFY(!ScreenReport::isPackageName(QStringLiteral("-a")));
        QVERIFY(!ScreenReport::isPackageName(QStringLiteral("a; reboot")));
    }

    void app()
    {
        AppState water;
        water.name = QStringLiteral("Water log");
        water.dir = QStringLiteral("/apps/water");
        water.data = QStringLiteral("/data/water");
        water.log = QStringLiteral("/logs/water.log");
        const QString guide = QStringLiteral("# Water log\n\n<!-- for Katip -->\n- To add a glass,\n  press **A**.\n- To undo, press `X`.\n\nThe day starts at 04:00.\n");
        const Report known = ScreenReport::app(water, {{QStringLiteral("guide"), ok(guide)}});
        QVERIFY(!known.problem);
        QCOMPARE(known.lines.mid(0, 3), (QStringList{QStringLiteral("To add a glass, press A."), QStringLiteral("To undo, press X."),
                                                     QStringLiteral("The day starts at 04:00.")}));
        QVERIFY(known.lines.contains(QStringLiteral("The app cannot use the internet.")));

        const QString qml = QStringLiteral("tabs: [\"Day\", \"Week\"]\nhints: [ { \"key\": \"A\", \"label\": \"Add one\" }, { key: 'X', label: qsTr(\"Undo\") } ]");
        const Report guessed = ScreenReport::app(water, {{QStringLiteral("hints"), ok(qml)}});
        QVERIFY(guessed.lines.contains(QStringLiteral("For \"Add one\", press A.")));
        QVERIFY(guessed.lines.contains(QStringLiteral("For \"Undo\", press X.")));
        QVERIFY(guessed.lines.contains(QStringLiteral("To go to the \"Week\" tab, press L or R.")));
        QVERIFY(guessed.finding != known.finding);

        const auto logged = [&water](const QString &log) {
            return ScreenReport::app(water, {{QStringLiteral("log"), ok(log)}});
        };
        QVERIFY(logged(QStringLiteral("konsolos-app-runner: refused address api.example.org\n")).finding.contains(QStringLiteral("api.example.org")));
        QVERIFY(logged(QStringLiteral("file:///apps/water/Main.qml:12:3: ReferenceError: x is not defined\n"))
                    .finding.contains(QStringLiteral("Main.qml:12:3: ReferenceError")));
        QVERIFY(commandsOf(logged(QStringLiteral("hello\n"))).contains(QStringLiteral("less /logs/water.log")));
        QVERIFY(!logged(QStringLiteral("hello\n")).problem);

        // The runner looks for its own modules in the system folder too; that is no trouble.
        QVERIFY(!logged(QStringLiteral("konsolos-app-runner: blocked file:///usr/lib/qt6/qml/Konsolos/UI/qmldir\n")).problem);
        QVERIFY(logged(QStringLiteral("konsolos-app-runner: blocked file:///usr/lib/qt6/qml/QtMultimedia/qmldir\n"))
                    .finding.endsWith(QStringLiteral(": QtMultimedia")));

        water.broken = QStringLiteral("manifest.toml not found");
        QVERIFY(commandsOf(ScreenReport::app(water, {})).contains(QStringLiteral("kons check /apps/water")));

        // A long guide does not push the question out of the context of the model.
        QString numbered;
        for (int i = 0; i < 500; ++i)
            numbered += QStringLiteral("- line %1 says something about the app\n").arg(i);
        const Report full = ScreenReport::app(water, {{QStringLiteral("guide"), ok(numbered)}});
        QVERIFY(full.facts.size() < 3500);
    }
};

QTEST_GUILESS_MAIN(ScreenReportTest)
#include "tst_screenreport.moc"
