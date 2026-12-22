#include "serverstore.h"
#include "sshconfigfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char *expr, int line)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL serverstore_test.cpp:%d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(data) == data.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray data = file.readAll();
    file.close();
    return data;
}

bool ownerOnly(const QString &path, bool needExec)
{
    const QFileDevice::Permissions perms = QFile::permissions(path);
    const QFileDevice::Permissions forbidden =
        QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
        | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    if (perms & forbidden) {
        return false;
    }
    if (!(perms & QFileDevice::ReadOwner) || !(perms & QFileDevice::WriteOwner)) {
        return false;
    }
    if (needExec && !(perms & QFileDevice::ExeOwner)) {
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    // 1) Saving, folders, permissions, Include.
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString home = tmp.path();
    const QString configHome = home + "/.config";

    ServerStore store(home, configHome);

    SshEntry nas;
    nas.alias = "nas";
    nas.hostName = "192.168.1.20";
    nas.user = "admin";
    nas.port = 2222;
    nas.identityFile = "~/.ssh/id_ed25519_nas";
    nas.identityAgent = "SSH_AUTH_SOCK";
    nas.proxyJump = "gw";
    nas.localForwards << "8080 localhost:80";
    nas.remoteCommand = "tmux new -A -s konsolos";

    CHECK(store.save(nas));
    CHECK(QFileInfo(home + "/.ssh").isDir());
    CHECK(ownerOnly(home + "/.ssh", true));
    CHECK(QFileInfo(home + "/.ssh/config.d").isDir());
    CHECK(ownerOnly(home + "/.ssh/config.d", true));
    CHECK(ownerOnly(home + "/.ssh/config", false));
    CHECK(ownerOnly(home + "/.ssh/config.d/konsolos.conf", false));
    CHECK(readFile(home + "/.ssh/config") == QByteArray("Include config.d/*\n"));

    const QByteArray own = readFile(home + "/.ssh/config.d/konsolos.conf");
    CHECK(own.contains("Host nas\n"));
    CHECK(own.contains("    HostName 192.168.1.20\n"));
    CHECK(own.contains("    User admin\n"));
    CHECK(own.contains("    Port 2222\n"));
    CHECK(own.contains("    IdentityFile ~/.ssh/id_ed25519_nas\n"));
    CHECK(own.contains("    IdentitiesOnly yes\n"));
    CHECK(own.contains("    IdentityAgent SSH_AUTH_SOCK\n"));
    CHECK(own.contains("    ProxyJump gw\n"));
    CHECK(own.contains("    LocalForward 8080 localhost:80\n"));
    CHECK(own.contains("    RemoteCommand tmux new -A -s konsolos\n"));
    CHECK(own.contains("    RequestTTY yes\n"));

    CHECK(store.entries().size() == 1);
    CHECK(!store.entry("nas").readOnly);
    CHECK(store.entry("nas").source.endsWith("config.d/konsolos.conf"));
    CHECK(store.entry("nas").port == 2222);
    CHECK(store.lastError().isEmpty());

    // 2) A config written by hand is preserved; Include is added to the top once.
    QTemporaryDir tmp2;
    CHECK(tmp2.isValid());
    const QString home2 = tmp2.path();
    CHECK(QDir().mkpath(home2 + "/.ssh"));
    const QByteArray original("Host manuel\n    HostName 192.168.1.10\n    User pi\n");
    CHECK(writeFile(home2 + "/.ssh/config", original));
    CHECK(QFile::setPermissions(home2 + "/.ssh/config",
                                QFileDevice::ReadOwner | QFileDevice::WriteOwner));

    ServerStore s2(home2, home2 + "/.config");

    SshEntry yeni;
    yeni.alias = "yeni";
    yeni.hostName = "10.1.1.1";
    yeni.port = 22;
    CHECK(s2.save(yeni));

    const QByteArray cfg2 = readFile(home2 + "/.ssh/config");
    CHECK(cfg2 == QByteArray("Include config.d/*\n\n") + original);
    CHECK(s2.ensureInclude());
    CHECK(readFile(home2 + "/.ssh/config") == cfg2);

    const QByteArray own2 = readFile(home2 + "/.ssh/config.d/konsolos.conf");
    CHECK(!own2.contains("manuel"));
    CHECK(own2.contains("Host yeni\n"));
    CHECK(!own2.contains("Port 22"));

    const SshEntry manuel = s2.entry("manuel");
    CHECK(manuel.alias == "manuel");
    CHECK(manuel.readOnly);
    CHECK(manuel.hostName == "192.168.1.10");
    CHECK(!s2.entry("yeni").readOnly);

    // 3) Renaming carries the metadata over.
    s2.setGroup("yeni", "Ev");
    CHECK(s2.group("yeni") == "Ev");

    SshEntry renamed = s2.entry("yeni");
    renamed.alias = "yeni2";
    CHECK(s2.save(renamed, "yeni"));
    CHECK(s2.group("yeni2") == "Ev");
    CHECK(s2.group("yeni").isEmpty());
    CHECK(s2.entry("yeni").alias.isEmpty());
    CHECK(s2.entry("yeni2").alias == "yeni2");
    CHECK(!readFile(home2 + "/.ssh/config.d/konsolos.conf").contains("Host yeni\n"));

    // 4) List of groups.
    const QVariantList groups = s2.groups();
    CHECK(groups.size() == 2);
    CHECK(groups.first().toMap().value("name").toString() == QStringLiteral("Tümü"));
    CHECK(groups.first().toMap().value("count").toInt() == 2);
    CHECK(groups.at(1).toMap().value("name").toString() == "Ev");
    CHECK(groups.at(1).toMap().value("count").toInt() == 1);

    s2.touch("yeni2");
    CHECK(!s2.lastUsed("yeni2").isEmpty());
    CHECK(s2.recent(5).size() == 1);
    CHECK(s2.recent(5).first().toMap().value("alias").toString() == "yeni2");

    // 5) Validation.
    SshEntry bad;
    bad.alias = "a b";
    bad.port = 22;
    CHECK(!s2.save(bad));
    CHECK(!s2.lastError().isEmpty());

    bad.alias = "gecerli";
    bad.port = 70000;
    CHECK(!s2.save(bad));
    CHECK(!s2.lastError().isEmpty());

    bad.port = 22;
    CHECK(s2.save(bad));
    CHECK(!s2.save(bad));
    CHECK(!s2.lastError().isEmpty());

    bad.alias = "yeni2";
    CHECK(!s2.save(bad));

    // 6) Deleting.
    CHECK(s2.remove("gecerli"));
    CHECK(s2.entry("gecerli").alias.isEmpty());
    CHECK(!s2.remove("manuel"));
    CHECK(!s2.remove("yokboyle"));

    const QByteArray finalCfg = readFile(home2 + "/.ssh/config");
    CHECK(finalCfg.count(QByteArray("Include config.d/*")) == 1);
    CHECK(finalCfg.endsWith(original));

    // 7) Invalid values do not change the file; valid ones are quoted.
    const QString ownPath = home2 + "/.ssh/config.d/konsolos.conf";
    const QByteArray beforeBad = readFile(ownPath);

    SshEntry quotedAlias;
    quotedAlias.alias = QStringLiteral("a\"b");
    quotedAlias.port = 22;
    CHECK(!s2.save(quotedAlias));
    CHECK(!s2.lastError().isEmpty());

    SshEntry badIdentity = s2.entry(QStringLiteral("yeni2"));
    badIdentity.identityFile = QStringLiteral("/home/u/bo\"zuk");
    CHECK(!s2.save(badIdentity, QStringLiteral("yeni2")));
    CHECK(!s2.lastError().isEmpty());

    SshEntry badHost = s2.entry(QStringLiteral("yeni2"));
    badHost.hostName = QStringLiteral("-oProxyCommand=evil");
    CHECK(!s2.save(badHost, QStringLiteral("yeni2")));
    CHECK(!s2.lastError().isEmpty());

    SshEntry badForward = s2.entry(QStringLiteral("yeni2"));
    badForward.localForwards = {QStringLiteral("8080 localhost")};
    CHECK(!s2.save(badForward, QStringLiteral("yeni2")));
    CHECK(!s2.lastError().isEmpty());

    SshEntry badCommand = s2.entry(QStringLiteral("yeni2"));
    badCommand.remoteCommand = QStringLiteral("echo a\nb");
    CHECK(!s2.save(badCommand, QStringLiteral("yeni2")));
    CHECK(!s2.lastError().isEmpty());

    CHECK(readFile(ownPath) == beforeBad);

    // Round trip of a value with spaces and quotes.
    SshEntry spaced;
    spaced.alias = QStringLiteral("bosluk");
    spaced.hostName = QStringLiteral("b.local");
    spaced.identityFile = QStringLiteral("~/.ssh/iki kelime");
    spaced.remoteCommand = QStringLiteral("echo \"a b\"");
    spaced.port = 22;
    CHECK(s2.save(spaced));

    const QByteArray spacedData = readFile(ownPath);
    CHECK(spacedData.contains("IdentityFile \"~/.ssh/iki kelime\""));
    CHECK(spacedData.contains("RemoteCommand echo \"a b\""));

    const SshEntry reloaded = s2.entry(QStringLiteral("bosluk"));
    CHECK(reloaded.identityFile == QStringLiteral("~/.ssh/iki kelime"));
    CHECK(reloaded.remoteCommand == QStringLiteral("echo \"a b\""));

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("serverstore: ok\n");
    return 0;
}
