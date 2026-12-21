#include "nettools.h"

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

    // Normal yanıt
    PingReply reply = parsePingLine(
        QStringLiteral("64 bytes from 192.168.1.1: icmp_seq=1 ttl=64 time=0.432 ms"));
    CHECK(reply.valid);
    CHECK(reply.answered);
    CHECK(!reply.timeout);
    CHECK(reply.seq == 1);
    CHECK(std::fabs(reply.timeMs - 0.432) < 1e-6);

    // Türkçe yerel ayar: ondalık virgül
    reply = parsePingLine(QStringLiteral(
        "64 bytes from nas.local (192.168.1.10): icmp_seq=7 ttl=63 time=12,3 ms"));
    CHECK(reply.valid);
    CHECK(reply.answered);
    CHECK(reply.seq == 7);
    CHECK(std::fabs(reply.timeMs - 12.3) < 1e-6);

    // Çok küçük gecikme: time<1 ms
    reply = parsePingLine(
        QStringLiteral("64 bytes from 10.0.0.1: icmp_seq=2 ttl=64 time<1 ms"));
    CHECK(reply.valid);
    CHECK(reply.answered);
    CHECK(std::fabs(reply.timeMs - 1.0) < 1e-6);

    // Ulaşılamıyor
    reply = parsePingLine(
        QStringLiteral("From 192.168.1.1 icmp_seq=3 Destination Host Unreachable"));
    CHECK(reply.valid);
    CHECK(!reply.answered);
    CHECK(reply.timeout);
    CHECK(reply.seq == 3);

    // Zaman aşımı satırı
    reply = parsePingLine(QStringLiteral("no answer yet for icmp_seq=2"));
    CHECK(reply.valid);
    CHECK(reply.timeout);
    CHECK(reply.seq == 2);

    // İlgisiz satır
    reply = parsePingLine(
        QStringLiteral("PING nas.local (192.168.1.10) 56(84) bytes of data."));
    CHECK(!reply.valid);

    // ss ayrıştırma
    bool ok = false;
    PortRow row = parseSsLine(
        QStringLiteral("udp UNCONN 0 0 0.0.0.0:68 0.0.0.0:* "
                       "users:((\"dhclient\",pid=812,fd=6))"),
        &ok);
    CHECK(ok);
    CHECK(row.proto == QStringLiteral("udp"));
    CHECK(row.local == QStringLiteral("0.0.0.0:68"));
    CHECK(row.process == QStringLiteral("dhclient"));

    row = parseSsLine(QStringLiteral("tcp LISTEN 0 4096 127.0.0.1:631 0.0.0.0:*"), &ok);
    CHECK(ok);
    CHECK(row.proto == QStringLiteral("tcp"));
    CHECK(row.local == QStringLiteral("127.0.0.1:631"));
    CHECK(row.process.isEmpty());

    row = parseSsLine(QStringLiteral("tcp LISTEN 0 128 [::]:22 [::]:* "
                                     "users:((\"sshd\",pid=700,fd=3))"),
                      &ok);
    CHECK(ok);
    CHECK(row.local == QStringLiteral("[::]:22"));
    CHECK(row.process == QStringLiteral("sshd"));

    row = parseSsLine(QStringLiteral("bozuk satır"), &ok);
    CHECK(!ok);

    CHECK(processNameFromSs(QStringLiteral("users:((\"avahi-daemon\",pid=5,fd=12))"))
          == QStringLiteral("avahi-daemon"));

    // Kayıp hesabı için sıra boşluğu mantığı
    CHECK(parsePingLine(QStringLiteral("64 bytes from a: icmp_seq=5 ttl=64 time=3 ms")).seq == 5);

    if (g_failures == 0)
        qInfo("net_ping: tüm denetimler geçti");
    return g_failures == 0 ? 0 : 1;
}
