#include "reachability.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>

#include <cstdio>
#include <functional>

namespace {

int g_failures = 0;

void check(bool ok, const char *expr, int line)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL reachability_test.cpp:%d: %s\n", line, expr);
        ++g_failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

bool waitFor(const std::function<bool()> &predicate, int timeoutMs = 5000)
{
    QElapsedTimer clock;
    clock.start();
    while (!predicate() && clock.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return predicate();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost, 0));
    const quint16 openPort = server.serverPort();

    Reachability reach;
    QString lastAlias;
    QString lastState;
    int lastLatency = -1;
    QObject::connect(&reach, &Reachability::result, &reach,
                     [&](const QString &alias, const QString &state, int latency) {
                         lastAlias = alias;
                         lastState = state;
                         lastLatency = latency;
                     });

    reach.probe("lokal", "127.0.0.1", openPort, false);
    CHECK(waitFor([&] { return !lastState.isEmpty(); }));
    CHECK(lastAlias == "lokal");
    CHECK(lastState == "up");
    CHECK(lastLatency >= 0);

    QTcpServer closedServer;
    CHECK(closedServer.listen(QHostAddress::LocalHost, 0));
    const quint16 closedPort = closedServer.serverPort();
    closedServer.close();

    lastAlias.clear();
    lastState.clear();
    lastLatency = -1;
    reach.probe("kapali", "127.0.0.1", closedPort, false);
    CHECK(waitFor([&] { return !lastState.isEmpty(); }));
    CHECK(lastState == "down");
    CHECK(lastLatency < 0);

    lastAlias.clear();
    lastState.clear();
    reach.probe("atlama", "127.0.0.1", openPort, true);
    CHECK(lastAlias == "atlama");
    CHECK(lastState == "skipped");

    // ProxyJump'li sunucu hedeflerde atlanmis isaretlenir.
    SshEntry entry;
    entry.alias = "vekil";
    entry.hostName = "10.0.0.5";
    entry.proxyJump = "gw";
    reach.setEntries({entry});
    CHECK(reach.targets().size() == 1);
    CHECK(reach.targets().first().skip);

    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("reachability: ok\n");
    return 0;
}
