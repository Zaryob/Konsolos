// NetworkConfig: what is typed becomes what nmcli expects, and its answer is read correctly.
#include "networkconfig.h"

#include <cstdio>

using namespace konsolosnet;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main()
{
    CHECK(normalAddress(QStringLiteral("192.168.1.50")) == QLatin1String("192.168.1.50/24"));
    CHECK(normalAddress(QStringLiteral(" 10.0.0.2/8 ")) == QLatin1String("10.0.0.2/8"));
    CHECK(normalAddress(QStringLiteral("10.0.0")).isEmpty());        // Qt alone would accept this
    CHECK(normalAddress(QStringLiteral("10.0.0.300")).isEmpty());
    CHECK(normalAddress(QStringLiteral("10.0.0.2/33")).isEmpty());
    CHECK(normalAddress(QStringLiteral("10.0.0.2/x")).isEmpty());
    CHECK(normalAddress(QStringLiteral("--help")).isEmpty());

    bool ok = false;
    CHECK(normalServers(QStringLiteral("1.1.1.1, 8.8.8.8"), &ok) == QLatin1String("1.1.1.1,8.8.8.8") && ok);
    CHECK(normalServers(QString(), &ok).isEmpty() && ok);
    normalServers(QStringLiteral("1.1.1.1 dns.example"), &ok);
    CHECK(!ok);

    const auto fields = parseNmcli(QStringLiteral(
        "GENERAL.CONNECTION:Home: upstairs\nIP4.ADDRESS[1]:192.168.1.50/24\nIP4.ADDRESS[2]:10.0.0.1/8\n"
        "IP4.GATEWAY:\nIP6.ADDRESS[1]:fe80::1/64\nDHCP4.OPTION[3]:expiry = 1798054957\n"));
    CHECK(fields.value(QStringLiteral("GENERAL.CONNECTION")).value(0) == QLatin1String("Home: upstairs"));
    CHECK(fields.value(QStringLiteral("IP4.ADDRESS")).size() == 2);
    CHECK(!fields.contains(QStringLiteral("IP4.GATEWAY")));
    CHECK(fields.value(QStringLiteral("IP6.ADDRESS")).value(0) == QLatin1String("fe80::1/64"));
    return failures == 0 ? 0 : 1;
}
