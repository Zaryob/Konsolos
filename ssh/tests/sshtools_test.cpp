#include "sshtools.h"

#include <QCoreApplication>

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char *expr, int line)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL sshtools_test.cpp:%d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    SshTools tools;
    tools.setHomePath(QStringLiteral("/home/test"));

    const QStringList command = tools.keygenCommand(QStringLiteral("nas"));
    CHECK(command.size() == 5);
    CHECK(command.value(0) == "ssh-keygen");
    CHECK(command.value(1) == "-t");
    CHECK(command.value(2) == "ed25519");
    CHECK(command.value(3) == "-f");
    CHECK(command.value(4) == "/home/test/.ssh/id_ed25519_nas");

    tools.setProgram(QStringLiteral("ssh-keygen"), QStringLiteral("/usr/local/bin/ssh-keygen"));
    CHECK(tools.keygenCommand(QStringLiteral("nas")).value(0) == "/usr/local/bin/ssh-keygen");
    CHECK(tools.program(QStringLiteral("ssh")) == "ssh");

    CHECK(SshTools::knownHostKey(QStringLiteral("host"), 22) == "host");
    CHECK(SshTools::knownHostKey(QStringLiteral("host"), 0) == "host");
    CHECK(SshTools::knownHostKey(QStringLiteral("host"), 2222) == "[host]:2222");

    const QString scanned =
        "256 SHA256:q3VtAAAA8kLw host (ED25519)\n"
        "521 SHA256:zzzz1111 host (ECDSA)\n"
        "\n";
    const QStringList prints = SshTools::parseFingerprints(scanned);
    CHECK(prints.size() == 2);
    CHECK(prints.value(0) == "SHA256:q3VtAAAA8kLw (ED25519)");
    CHECK(prints.value(1) == "SHA256:zzzz1111 (ECDSA)");

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("sshtools: ok\n");
    return 0;
}
