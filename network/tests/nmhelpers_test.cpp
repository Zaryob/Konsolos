#include "nmclient.h"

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

    // SSID bytes -> text
    CHECK(ssidToString(QByteArray("ev-5G")) == QStringLiteral("ev-5G"));
    CHECK(ssidToString(QByteArray()).isEmpty());
    CHECK(ssidToString(QByteArray("\0\0\0", 3)).isEmpty());
    CHECK(ssidToString(QStringLiteral("Türkçe").toUtf8()) == QStringLiteral("Türkçe"));

    // Signal strength -> bars
    CHECK(strengthToBars(100) == 4);
    CHECK(strengthToBars(75) == 4);
    CHECK(strengthToBars(74) == 3);
    CHECK(strengthToBars(50) == 3);
    CHECK(strengthToBars(49) == 2);
    CHECK(strengthToBars(25) == 2);
    CHECK(strengthToBars(24) == 1);
    CHECK(strengthToBars(10) == 1);
    CHECK(strengthToBars(9) == 0);
    CHECK(strengthToBars(0) == 0);

    // Frequency -> band text
    CHECK(frequencyToBand(2412) == QStringLiteral("2,4 GHz"));
    CHECK(frequencyToBand(5180) == QStringLiteral("5 GHz"));
    CHECK(frequencyToBand(6135) == QStringLiteral("6 GHz"));
    CHECK(frequencyToBand(0).isEmpty());

    // Flags -> security text
    CHECK(securityFromFlags(0, 0, 0) == QStringLiteral("açık"));
    CHECK(securityFromFlags(0x1, 0, 0) == QStringLiteral("WEP"));
    CHECK(securityFromFlags(0x1, 0, 0x108) == QStringLiteral("WPA2"));
    CHECK(securityFromFlags(0x1, 0, 0x408) == QStringLiteral("WPA3"));
    CHECK(securityFromFlags(0x1, 0x104, 0) == QStringLiteral("WPA"));

    // WPA3 -> sae, others -> wpa-psk
    CHECK(keyMgmtForSecurity(QStringLiteral("WPA3")) == QStringLiteral("sae"));
    CHECK(keyMgmtForSecurity(QStringLiteral("WPA2")) == QStringLiteral("wpa-psk"));
    CHECK(keyMgmtForSecurity(QStringLiteral("WPA")) == QStringLiteral("wpa-psk"));
    CHECK(keyMgmtForSecurity(QStringLiteral("WEP")) == QStringLiteral("wpa-psk"));
    CHECK(keyMgmtForSecurity(QStringLiteral("açık")) == QStringLiteral("wpa-psk"));
    CHECK(keyMgmtForSecurity(QString()) == QStringLiteral("wpa-psk"));

    // Device state
    CHECK(netDeviceStateText(100) == QStringLiteral("bağlı"));
    CHECK(netDeviceStateText(70) == QStringLiteral("bağlanıyor"));
    CHECK(netDeviceStateText(30) == QStringLiteral("bağlı değil"));
    CHECK(netDeviceStateText(20) == QStringLiteral("kablo takılı değil"));
    CHECK(netDeviceStateText(0) == QStringLiteral("yok"));

    CHECK(!netDeviceConnecting(30));
    CHECK(netDeviceConnecting(40));
    CHECK(netDeviceConnecting(90));
    CHECK(!netDeviceConnecting(100));
    CHECK(!netDeviceConnecting(110));

    // Address/prefix
    CHECK(ipv4WithPrefix(QStringLiteral("192.168.1.42"), 24)
          == QStringLiteral("192.168.1.42/24"));
    CHECK(ipv4WithPrefix(QString(), 24).isEmpty());

    // Device type
    CHECK(deviceTypeName(1) == QStringLiteral("ethernet"));
    CHECK(deviceTypeName(2) == QStringLiteral("wifi"));
    CHECK(deviceTypeName(16) == QStringLiteral("tun"));
    CHECK(deviceTypeName(30) == QStringLiteral("wifi-p2p"));
    CHECK(deviceTypeName(32) == QStringLiteral("loopback"));

    if (g_failures == 0)
        qInfo("net_helpers: all checks passed");
    return g_failures == 0 ? 0 : 1;
}
