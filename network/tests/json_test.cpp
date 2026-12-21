#include "nettools.h"
#include "tailscalestatus.h"

#include <QCoreApplication>
#include <QDebug>

#include <cmath>

using namespace konsolosnet;

static int g_failures = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            qWarning("FAIL %s:%d: %s", __FILE__, __LINE__, #cond);                   \
            ++g_failures;                                                            \
        }                                                                            \
    } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    // iperf3 JSON
    const QByteArray iperf = R"({
        "start": {"test_start": {"protocol": "TCP"}},
        "end": {
            "sum_received": {"bits_per_second": 433000000.0},
            "sum": {"bits_per_second": 432000000.0},
            "sum_sent": {"bits_per_second": 431000000.0}
        }
    })";

    bool ok = false;
    CHECK(std::fabs(iperf3BitsPerSecond(iperf, &ok) - 433000000.0) < 1.0);
    CHECK(ok);

    const QByteArray iperfFallback = R"({
        "end": {"sum": {"bits_per_second": 95000000.0}}
    })";
    CHECK(std::fabs(iperf3BitsPerSecond(iperfFallback, &ok) - 95000000.0) < 1.0);
    CHECK(ok);

    CHECK(iperf3BitsPerSecond(QByteArray("bozuk"), &ok) == 0.0);
    CHECK(!ok);

    // Hız biçimi
    CHECK(formatBitrate(433.0e6) == QStringLiteral("433 Mb/sn"));
    CHECK(formatBitrate(1.5e9) == QStringLiteral("1.50 Gb/sn"));
    CHECK(formatBitrate(9000.0) == QStringLiteral("9 kb/sn"));
    CHECK(formatBitrate(42.0) == QStringLiteral("42 b/sn"));

    // Tailscale JSON
    const QByteArray tailscale = R"({
        "BackendState": "Running",
        "Self": {"TailscaleIPs": ["100.101.12.7", "fd7a:115c::1"]},
        "Peer": {
            "node-a": {"HostName": "pi"},
            "node-b": {"HostName": "mac"},
            "node-c": {"HostName": "telefon"}
        }
    })";

    const TailscaleInfo info = parseTailscaleJson(tailscale);
    CHECK(info.valid);
    CHECK(info.backendState == QStringLiteral("Running"));
    CHECK(info.selfIp == QStringLiteral("100.101.12.7"));
    CHECK(info.peerCount == 3);

    const TailscaleInfo empty = parseTailscaleJson(QByteArray());
    CHECK(!empty.valid);

    CHECK(tailscaleStateText(QStringLiteral("Running")) == QStringLiteral("bağlı"));
    CHECK(tailscaleStateText(QStringLiteral("NeedsLogin")) == QStringLiteral("giriş gerekli"));
    CHECK(tailscaleStateText(QStringLiteral("Stopped")) == QStringLiteral("kapalı"));

    if (g_failures == 0)
        qInfo("net_json: tüm denetimler geçti");
    return g_failures == 0 ? 0 : 1;
}
