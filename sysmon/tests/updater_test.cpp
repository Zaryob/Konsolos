#include "updater.h"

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

void testProgress()
{
    using konsolossysmon::parseProgress;
    using Phase = konsolossysmon::UpdateProgress::Phase;

    check(parseProgress(QString()).phase == Phase::None, "no lines yet");

    const auto download = parseProgress(QStringLiteral("dlstatus:1:10:Retrieving file 1 of 2\n"
                                                       "dlstatus:2:55.5:Retrieving file 2 of 2\n"));
    check(download.phase == Phase::Download && download.percent == 55.5, "download");

    const auto install = parseProgress(QStringLiteral("dlstatus:2:100:Retrieving file 2 of 2\n"
                                                      "pmstatus:libc6:arm64:40.25:Unpacking libc6\n"
                                                      "pmerror:other:41:broken\n"));
    check(install.phase == Phase::Install && install.percent == 40.25, "install");
    check(install.package == QLatin1String("libc6"), "package without its architecture");

    check(parseProgress(QStringLiteral("pmstatus:dpkg-exec:0:Running dpkg\n")).package.isEmpty(),
          "dpkg-exec is not a package");
    // The file may be read in the middle of a line.
    check(parseProgress(QStringLiteral("dlstatus:1:30:File\ndlstatus:1:4")).percent == 30, "half a line");
}

} // namespace

int main()
{
    testUpgradable();
    testProgress();
    if (g_failures == 0)
        std::puts("updater_test: ok");
    return g_failures == 0 ? 0 : 1;
}
