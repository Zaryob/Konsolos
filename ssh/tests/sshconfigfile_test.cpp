#include "sshconfigfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char *expr, int line)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL sshconfigfile_test.cpp:%d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

SshEntry findEntry(const QList<SshEntry> &list, const QString &alias)
{
    for (const SshEntry &entry : list) {
        if (entry.alias == alias) {
            return entry;
        }
    }
    return {};
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(data) == data.size();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString basic =
        "# yorum satiri\n"
        "Host alpha\n"
        "    HostName 10.0.0.1\n"
        "    User root\n"
        "    Port 2222\n"
        "    IdentityFile ~/.ssh/id_alpha\n"
        "    IdentitiesOnly yes\n"
        "    LocalForward 8080 localhost:80\n"
        "    LocalForward 9090 localhost:90\n"
        "    RemoteCommand tmux new -A -s konsolos\n"
        "    RequestTTY yes\n";

    const QList<SshEntry> basicList = SshConfigFile::parse(basic, QStringLiteral("/tmp/config"));
    CHECK(basicList.size() == 1);
    const SshEntry alpha = findEntry(basicList, "alpha");
    CHECK(alpha.alias == "alpha");
    CHECK(alpha.hostName == "10.0.0.1");
    CHECK(alpha.user == "root");
    CHECK(alpha.port == 2222);
    CHECK(alpha.identityFile == "~/.ssh/id_alpha");
    CHECK(alpha.identitiesOnly);
    CHECK(alpha.localForwards.size() == 2);
    CHECK(alpha.localForwards.value(0) == "8080 localhost:80");
    CHECK(alpha.remoteCommand == "tmux new -A -s konsolos");
    CHECK(alpha.requestTty);
    CHECK(alpha.source == "/tmp/config");
    CHECK(!alpha.readOnly);

    // Blocks with wildcards are skipped.
    const QList<SshEntry> wild = SshConfigFile::parse(
        "Host *\n    User root\n"
        "Host a *\n    User q\n"
        "Host w\n    User w\n",
        QStringLiteral("/tmp/config"));
    CHECK(wild.size() == 1);
    CHECK(findEntry(wild, "w").user == "w");

    // Match blocks are skipped up to the next Host.
    const QList<SshEntry> matched = SshConfigFile::parse(
        "Host a\n    User u\nMatch host b\n    User v\nHost c\n    User x\n",
        QStringLiteral("/tmp/config"));
    CHECK(matched.size() == 2);
    CHECK(findEntry(matched, "a").user == "u");
    CHECK(findEntry(matched, "c").user == "x");

    // Several plain aliases.
    const QList<SshEntry> multi = SshConfigFile::parse(
        "Host x y\n    User z\n", QStringLiteral("/tmp/config"));
    CHECK(multi.size() == 2);
    CHECK(findEntry(multi, "x").user == "z");
    CHECK(findEntry(multi, "y").user == "z");

    // Quoted value and Key=value.
    const QList<SshEntry> quoted = SshConfigFile::parse(
        "Host=nas\n"
        "HostName=\"192.168.1.20\"\n"
        "User = admin\n"
        "RemoteCommand \"tmux new -A -s konsolos\"\n",
        QStringLiteral("/tmp/config"));
    CHECK(quoted.size() == 1);
    CHECK(quoted.first().alias == "nas");
    CHECK(quoted.first().hostName == "192.168.1.20");
    CHECK(quoted.first().user == "admin");
    CHECK(quoted.first().remoteCommand == "tmux new -A -s konsolos");

    // Include: glob, in order, protected against loops.
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString base = tmp.path();
    CHECK(QDir().mkpath(base + "/config.d"));
    CHECK(writeFile(base + "/config",
                    "Include config.d/*\n\nHost dogrudan\n    HostName d.local\n"));
    CHECK(writeFile(base + "/config.d/10-a.conf", "Host a\n    HostName a.local\n"));
    CHECK(writeFile(base + "/config.d/20-b.conf", "Host b\n    User bob\n"));
    CHECK(writeFile(base + "/config.d/30-dongu.conf",
                    "Include ../config\nHost c\n    HostName c.local\n"));

    QFile configFile(base + "/config");
    CHECK(configFile.open(QIODevice::ReadOnly));
    const QString configText = QString::fromUtf8(configFile.readAll());
    configFile.close();

    const QList<SshEntry> included = SshConfigFile::parse(configText, base + "/config");
    CHECK(included.size() == 4);
    CHECK(included.value(0).alias == "a");
    CHECK(included.value(1).alias == "b");
    CHECK(included.value(2).alias == "c");
    CHECK(included.value(3).alias == "dogrudan");
    CHECK(included.value(0).source == base + "/config.d/10-a.conf");
    CHECK(findEntry(included, "b").user == "bob");

    // Serialised fields.
    SshEntry nas;
    nas.alias = "nas";
    nas.hostName = "192.168.1.20";
    nas.user = "admin";
    nas.port = 22;
    nas.identityFile = "~/.ssh/id_ed25519_nas";
    nas.identitiesOnly = true;
    nas.identityAgent = "SSH_AUTH_SOCK";
    nas.proxyJump = "gw";
    nas.localForwards = {QStringLiteral("8080 localhost:80")};
    nas.remoteCommand = "tmux new -A -s konsolos";
    nas.requestTty = true;

    const QString text = SshConfigFile::serialize({nas});
    CHECK(text.startsWith(QStringLiteral("# Managed by Konsolos; do not edit by hand.\n")));
    CHECK(text.contains(QStringLiteral("Host nas\n")));
    CHECK(!text.contains(QStringLiteral("Port")));
    CHECK(text.contains(QStringLiteral("    IdentitiesOnly yes\n")));
    CHECK(text.contains(QStringLiteral("    RequestTTY yes\n")));
    CHECK(text.contains(QStringLiteral("    LocalForward 8080 localhost:80\n")));

    const QList<SshEntry> again = SshConfigFile::parse(text, QStringLiteral("/tmp/konsolos.conf"));
    CHECK(again.size() == 1);
    CHECK(again.first().alias == "nas");
    CHECK(again.first().hostName == "192.168.1.20");
    CHECK(again.first().port == 0);
    CHECK(again.first().identitiesOnly);
    CHECK(again.first().requestTty);
    CHECK(again.first().localForwards.size() == 1);
    CHECK(again.first().remoteCommand == "tmux new -A -s konsolos");
    CHECK(SshConfigFile::serialize(again) == text);

    // A path with spaces gets quoted; quoted free text is preserved (round trip).
    SshEntry spaced;
    spaced.alias = "sp";
    spaced.hostName = "sp.local";
    spaced.identityFile = "~/.ssh/my key";
    spaced.identityAgent = "/run/user/1000/agent sock";
    spaced.remoteCommand = "echo \"hello world\"";
    spaced.port = 22;

    const QString spacedText = SshConfigFile::serialize({spaced});
    CHECK(spacedText.contains(QStringLiteral("    IdentityFile \"~/.ssh/my key\"\n")));
    CHECK(spacedText.contains(QStringLiteral("    IdentityAgent \"/run/user/1000/agent sock\"\n")));
    CHECK(spacedText.contains(QStringLiteral("    RemoteCommand echo \"hello world\"\n")));

    const QList<SshEntry> spacedAgain =
        SshConfigFile::parse(spacedText, QStringLiteral("/tmp/konsolos.conf"));
    CHECK(spacedAgain.size() == 1);
    CHECK(spacedAgain.first().identityFile == "~/.ssh/my key");
    CHECK(spacedAgain.first().identityAgent == "/run/user/1000/agent sock");
    CHECK(spacedAgain.first().remoteCommand == "echo \"hello world\"");
    CHECK(SshConfigFile::serialize(spacedAgain) == spacedText);

    // An unquoted path damaged by that bug is read as the whole line and repaired.
    const QList<SshEntry> repaired = SshConfigFile::parse(
        "Host r\n    IdentityFile ~/.ssh/onarilacak yol\n",
        QStringLiteral("/tmp/konsolos.conf"));
    CHECK(repaired.size() == 1);
    CHECK(repaired.first().identityFile == "~/.ssh/onarilacak yol");
    CHECK(SshConfigFile::serialize(repaired)
              .contains(QStringLiteral("    IdentityFile \"~/.ssh/onarilacak yol\"\n")));

    // If ssh is there: a path with spaces on one line must not break the whole file.
    const QString sshExe = QStandardPaths::findExecutable(QStringLiteral("ssh"));
    if (!sshExe.isEmpty()) {
        SshEntry first;
        first.alias = "bir";
        first.hostName = "bir.local";
        first.identityFile = "/home/u/my key";

        SshEntry second;
        second.alias = "iki";
        second.hostName = "iki.local";

        QTemporaryDir cfgDir;
        CHECK(cfgDir.isValid());
        const QString cfgPath = cfgDir.path() + "/konsolos.conf";
        CHECK(writeFile(cfgPath, SshConfigFile::serialize({first, second}).toUtf8()));
        CHECK(QFile::setPermissions(cfgPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner));

        QProcess proc;
        proc.start(sshExe, {QStringLiteral("-G"), QStringLiteral("-F"), cfgPath,
                            QStringLiteral("iki")});
        CHECK(proc.waitForFinished(10000));
        CHECK(proc.exitStatus() == QProcess::NormalExit);
        CHECK(proc.exitCode() == 0);
    }

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("sshconfigfile: ok\n");
    return 0;
}
