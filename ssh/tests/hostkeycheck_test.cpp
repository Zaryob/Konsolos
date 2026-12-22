#include "hostkeycheck.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariantMap>

#include <cstdio>

namespace {

// Qt reports the owner's permissions in both the Owner and the User bits; User, group and other are enough.
constexpr QFileDevice::Permissions kIzinMaskesi(QFileDevice::ReadUser | QFileDevice::WriteUser
    | QFileDevice::ExeUser | QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
    | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther);

int g_failures = 0;

void verifyCheck(bool ok, const char *expr, int line)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL hostkeycheck_test.cpp:%d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) verifyCheck((expr), #expr, __LINE__)

const QByteArray kEd25519A =
    "AAAAC3NzaC1lZDI1NTE5AAAAIB7Vb2a1F0dEtestKeyA000000000000000000";
const QByteArray kEd25519B =
    "AAAAC3NzaC1lZDI1NTE5AAAAIB7Vb2a1F0dEtestKeyB111111111111111111";

bool writeScript(const QString &path, const QByteArray &body)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write("#!/bin/sh\n");
    file.write(body);
    file.close();
    return QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                        | QFileDevice::ExeOwner);
}

bool writeAll(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const qint64 written = file.write(data);
    file.close();
    return written == data.size();
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.readAll();
}

QByteArray sshGScript(const QString &host, int port, const QString &jump,
                      const QString &command, const QString &alias,
                      const QString &userFiles)
{
    QByteArray body = "cat <<'SSHEOF'\n";
    body += "hostname " + host.toUtf8() + "\n";
    body += "port " + QByteArray::number(port) + "\n";
    body += "proxyjump " + jump.toUtf8() + "\n";
    body += "proxycommand " + command.toUtf8() + "\n";
    if (!alias.isEmpty())
        body += "hostkeyalias " + alias.toUtf8() + "\n";
    if (!userFiles.isEmpty())
        body += "userknownhostsfile " + userFiles.toUtf8() + "\n";
    body += "SSHEOF\n";
    return body;
}

QByteArray echoScript(const QByteArray &line)
{
    return "echo '" + line + "'\n";
}

QByteArray scanScript(const QByteArray &host,
                      const QList<QPair<QByteArray, QByteArray>> &keys)
{
    if (keys.isEmpty())
        return "exit 1\n";
    QByteArray body;
    for (const auto &key : keys)
        body += "echo '" + host + " " + key.first + " " + key.second + "'\n";
    return body;
}

struct Fakes
{
    QTemporaryDir bin;
    QTemporaryDir home;
    QTemporaryDir log;

    QString knownHostsPath() const
    {
        return home.filePath(QStringLiteral(".ssh/known_hosts"));
    }

    bool write(const QString &name, const QByteArray &body) const
    {
        return writeScript(bin.filePath(name), body);
    }

    void wire(HostKeyCheck &check) const
    {
        check.setProgram(QStringLiteral("ssh"), bin.filePath(QStringLiteral("ssh")));
        check.setProgram(QStringLiteral("ssh-keygen"),
                         bin.filePath(QStringLiteral("ssh-keygen")));
        check.setProgram(QStringLiteral("ssh-keyscan"),
                         bin.filePath(QStringLiteral("ssh-keyscan")));
        check.setHomePath(home.path());
    }
};

bool runCheck(HostKeyCheck &check, const QString &alias,
              QString *verdict, QVariantMap *info)
{
    QEventLoop loop;
    bool done = false;
    const auto connection = QObject::connect(
        &check, &HostKeyCheck::result, &loop,
        [&](const QString &a, const QString &v, const QVariantMap &i) {
            if (a != alias)
                return;
            if (verdict)
                *verdict = v;
            if (info)
                *info = i;
            done = true;
            loop.quit();
        });

    QTimer::singleShot(8000, &loop, &QEventLoop::quit);
    check.check(alias);
    if (!done)
        loop.exec();
    QObject::disconnect(connection);
    return done;
}

void testInvalidAlias()
{
    HostKeyCheck check;
    QString verdict;
    QVariantMap info;

    CHECK(runCheck(check, QStringLiteral("-oProxyCommand=x"), &verdict, &info));
    CHECK(verdict == "invalid");

    CHECK(runCheck(check, QString(), &verdict, &info));
    CHECK(verdict == "invalid");

    CHECK(runCheck(check, QStringLiteral("bad host"), &verdict, &info));
    CHECK(verdict == "invalid");

    CHECK(HostKeyCheck::validAlias(QStringLiteral("ok")));
    CHECK(HostKeyCheck::validAlias(QStringLiteral("nas")));
}

void testNewAccept()
{
    Fakes fakes;
    const QByteArray line = "newhost ssh-ed25519 " + kEd25519A;
    fakes.write("ssh", sshGScript("newhost", 22, "none", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen", "exit 1\n");
    fakes.write("ssh-keyscan", scanScript("newhost", {{"ssh-ed25519", kEd25519A}}));

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "new");
    CHECK(info.value("host").toString() == "newhost");
    CHECK(info.value("port").toInt() == 22);

    const QVariantList keys = info.value("keys").toList();
    CHECK(keys.size() == 1);
    CHECK(keys.value(0).toMap().value("type").toString() == "ED25519");
    CHECK(keys.value(0).toMap().value("fingerprint").toString()
          == HostKeyCheck::fingerprint(QString::fromLatin1(kEd25519A)));

    CHECK(check.accept("alias1"));
    CHECK(QFileInfo::exists(fakes.knownHostsPath()));
    CHECK((QFile::permissions(fakes.knownHostsPath()) & kIzinMaskesi) == (QFileDevice::ReadUser | QFileDevice::WriteUser));
    CHECK((QFile::permissions(fakes.home.path() + "/.ssh") & kIzinMaskesi)
          == (QFileDevice::ReadUser | QFileDevice::WriteUser | QFileDevice::ExeUser));
    CHECK(readAll(fakes.knownHostsPath()) == line + "\n");

    CHECK(!check.accept("alias1"));

    CHECK(writeAll(fakes.knownHostsPath(), "existing line\n"));
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "new");
    CHECK(check.accept("alias1"));
    CHECK(readAll(fakes.knownHostsPath()) == "existing line\n" + line + "\n");

    CHECK(writeAll(fakes.knownHostsPath(), "existing line"));
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "new");
    CHECK(check.accept("alias1"));
    CHECK(readAll(fakes.knownHostsPath()) == "existing line\n" + line + "\n");
}

void testKnown()
{
    Fakes fakes;
    const QByteArray line = "newhost ssh-ed25519 " + kEd25519A;
    CHECK(writeAll(fakes.knownHostsPath(), line + "\n"));
    fakes.write("ssh", sshGScript("newhost", 22, "none", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen", echoScript(line));
    fakes.write("ssh-keyscan", scanScript("newhost", {{"ssh-ed25519", kEd25519A}}));

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "known");
    CHECK(!check.accept("alias1"));
}

void testChanged()
{
    Fakes fakes;
    const QByteArray oldLine = "newhost ssh-ed25519 " + kEd25519A;
    const QByteArray newLine = "newhost ssh-ed25519 " + kEd25519B;
    CHECK(writeAll(fakes.knownHostsPath(), oldLine + "\n"));
    fakes.write("ssh", sshGScript("newhost", 22, "none", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen", echoScript(oldLine));
    fakes.write("ssh-keyscan", scanScript("newhost", {{"ssh-ed25519", kEd25519B}}));

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "changed");
    CHECK(info.value("oldFingerprint").toString()
          == HostKeyCheck::fingerprint(QString::fromLatin1(kEd25519A)));
    CHECK(info.value("newFingerprint").toString()
          == HostKeyCheck::fingerprint(QString::fromLatin1(kEd25519B)));
    CHECK(info.value("removeCommand").toString() == "ssh-keygen -R 'newhost'");

    CHECK(!check.accept("alias1"));
    CHECK(readAll(fakes.knownHostsPath()) == oldLine + "\n");
}

void testProxyJump()
{
    Fakes fakes;
    fakes.write("ssh", sshGScript("newhost", 22, "bastion", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen", "touch '" + fakes.log.filePath("keygen").toUtf8() + "'\n");
    fakes.write("ssh-keyscan", "touch '" + fakes.log.filePath("scan").toUtf8() + "'\n");

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "skip");
    CHECK(!QFileInfo::exists(fakes.log.filePath("keygen")));
    CHECK(!QFileInfo::exists(fakes.log.filePath("scan")));
}

void testScanEmpty()
{
    Fakes fakes;
    fakes.write("ssh", sshGScript("newhost", 22, "none", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen", "exit 1\n");
    fakes.write("ssh-keyscan", "exit 1\n");

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "skip");
    CHECK(!check.accept("alias1"));
}

void testPort()
{
    Fakes fakes;
    const QByteArray line = "newhost ssh-ed25519 " + kEd25519A;
    CHECK(writeAll(fakes.knownHostsPath(), line + "\n"));
    fakes.write("ssh", sshGScript("newhost", 2222, "none", "none",
                                 QString(), fakes.knownHostsPath()));
    fakes.write("ssh-keygen",
                "printf '%s\\n' \"$@\" > '" + fakes.log.filePath("keygen").toUtf8()
                    + "'\n"
                      "if [ \"$2\" = \"[newhost]:2222\" ]; then echo '" + line
                    + "'; fi\n");
    fakes.write("ssh-keyscan",
                "printf '%s\\n' \"$@\" > '" + fakes.log.filePath("scan").toUtf8()
                    + "'\n"
                      "echo 'newhost ssh-ed25519 " + kEd25519A + "'\n");

    HostKeyCheck check;
    fakes.wire(check);

    QString verdict;
    QVariantMap info;
    CHECK(runCheck(check, "alias1", &verdict, &info));
    CHECK(verdict == "known");
    CHECK(info.value("port").toInt() == 2222);
    CHECK(readAll(fakes.log.filePath("keygen")).contains("[newhost]:2222"));
    CHECK(readAll(fakes.log.filePath("scan")).contains("2222"));
}

void testFingerprintVector()
{
    QTemporaryDir dir;
    if (!dir.isValid())
        return;
    const QString keyPath = dir.filePath("id_ed25519");

    QProcess generator;
    generator.start("ssh-keygen", {"-q", "-t", "ed25519", "-N", "", "-f", keyPath});
    if (!generator.waitForFinished(5000) || generator.exitCode() != 0) {
        std::printf("hostkeycheck: fingerprint vector skipped\n");
        return;
    }

    QFile pub(keyPath + ".pub");
    if (!pub.open(QIODevice::ReadOnly))
        return;
    const QByteArray line = pub.readAll().trimmed();
    pub.close();
    const QList<QByteArray> parts = line.split(' ');
    if (parts.size() < 2) {
        CHECK(false);
        return;
    }

    const QString ours = HostKeyCheck::fingerprint(QString::fromLatin1(parts.at(1)));
    CHECK(ours.startsWith("SHA256:"));

    QProcess lister;
    lister.start("ssh-keygen", {"-lf", keyPath + ".pub"});
    if (!lister.waitForFinished(5000) || lister.exitCode() != 0) {
        std::printf("hostkeycheck: fingerprint vector skipped\n");
        return;
    }

    bool matched = false;
    const QString text = QString::fromLatin1(lister.readAllStandardOutput());
    for (const QString &token : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        if (token.startsWith(QLatin1String("SHA256:"))) {
            matched = token == ours;
            break;
        }
    }
    CHECK(matched);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testInvalidAlias();
    testNewAccept();
    testKnown();
    testChanged();
    testProxyJump();
    testScanEmpty();
    testPort();
    testFingerprintVector();

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("hostkeycheck: ok\n");
    return 0;
}
