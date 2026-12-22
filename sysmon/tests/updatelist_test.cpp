#include "updatelist.h"

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char *message)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++g_failures;
    }
}

void testUpgradable()
{
    const auto updates = konsolossysmon::parseUpgradable(QStringLiteral(
        "Listing...\n"
        "libc6/stable 2.41-12+deb13u2 arm64 [upgradable from: 2.41-12]\n"
        "sudo/stable-security,stable 1.9.16p2-3+deb13u8 arm64 [upgradable from: 1.9.16p2-3]\n"
        "N: There is 1 additional version.\n"));
    check(updates.size() == 2, "two packages");
    if (updates.size() != 2)
        return;
    check(updates[0].name == QLatin1String("libc6"), "name");
    check(updates[1].newVersion == QLatin1String("1.9.16p2-3+deb13u8"), "new version");
    check(updates[1].oldVersion == QLatin1String("1.9.16p2-3"), "old version");
    check(konsolossysmon::parseUpgradable(QStringLiteral("Listing...\n")).isEmpty(), "nothing waiting");
}

} // namespace

int main()
{
    testUpgradable();
    if (g_failures == 0)
        std::puts("updatelist_test: ok");
    return g_failures == 0 ? 0 : 1;
}
