#include "servicemodel.h"

#include <QCoreApplication>
#include <QString>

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

void testUnitNameFromPath()
{
    using konsolossysmon::unitNameFromPath;

    check(unitNameFromPath(QStringLiteral("/usr/lib/systemd/system/cron.service"))
              == QStringLiteral("cron.service"), "usr path to name");
    check(unitNameFromPath(QStringLiteral("/etc/systemd/system/demo.timer"))
              == QStringLiteral("demo.timer"), "etc path to name");
    check(unitNameFromPath(QStringLiteral("cron.service"))
              == QStringLiteral("cron.service"), "plain name untouched");
    check(unitNameFromPath(QString()).isEmpty(), "empty path stays empty");
    check(unitNameFromPath(QStringLiteral("/usr/lib/systemd/system/"))
              .isEmpty(), "trailing slash yields empty name");
}

void testStateMapping()
{
    using konsolossysmon::serviceStateKind;
    using konsolossysmon::serviceStateText;

    check(serviceStateKind("active", "running") == QStringLiteral("running"),
          "kind active/running");
    check(serviceStateKind("active", "waiting") == QStringLiteral("waiting"),
          "kind active/waiting");
    check(serviceStateKind("inactive", "dead") == QStringLiteral("stopped"),
          "kind inactive");
    check(serviceStateKind("failed", "failed") == QStringLiteral("failed"),
          "kind failed");
    check(serviceStateKind("activating", "start") == QStringLiteral("busy"),
          "kind activating");

    check(serviceStateText("active", "running") == QString::fromUtf8("çalışıyor"),
          "text running");
    check(serviceStateText("active", "waiting") == QString::fromUtf8("sırada"),
          "text waiting");
    check(serviceStateText("inactive", "dead") == QString::fromUtf8("durdu"),
          "text stopped");
    check(serviceStateText("failed", "failed") == QString::fromUtf8("hata"),
          "text failed");
    check(serviceStateText("activating", "start") == QString::fromUtf8("başlıyor"),
          "text busy");
}

void testNoise()
{
    using konsolossysmon::isNoiseUnit;

    check(isNoiseUnit("systemd-journald.service"), "noise systemd-");
    check(isNoiseUnit("getty@tty1.service"), "noise getty@");
    check(isNoiseUnit("user@1000.service"), "noise user@");
    check(isNoiseUnit("polkit.service"), "noise polkit");
    check(isNoiseUnit("rpi-resize.service"), "noise rpi-");
    check(!isNoiseUnit("ssh.service"), "keep ssh");
    check(!isNoiseUnit("NetworkManager.service"), "keep NetworkManager");
}

void testUnitType()
{
    using konsolossysmon::isServiceUnitType;

    check(isServiceUnitType("ssh.service"), "type service");
    check(isServiceUnitType("konsolos-backup.timer"), "type timer");
    check(!isServiceUnitType("dev-sda.device"), "not a service");
    check(!isServiceUnitType("basic.target"), "not a target");
}

void testManageableUnitName()
{
    using konsolossysmon::isManageableUnitName;

    check(isManageableUnitName(QStringLiteral("ssh.service")), "manageable service");
    check(isManageableUnitName(QStringLiteral("konsolos-backup.timer")), "manageable timer");
    check(isManageableUnitName(QStringLiteral("getty@tty1.service")), "manageable instance");
    check(isManageableUnitName(QStringLiteral("foo:bar_baz.service")), "manageable punctuation");
    check(!isManageableUnitName(QString()), "empty name rejected");
    check(!isManageableUnitName(QStringLiteral("ssh")), "missing suffix rejected");
    check(!isManageableUnitName(QStringLiteral("ssh.socket")), "wrong suffix rejected");
    check(!isManageableUnitName(QStringLiteral(".service")), "empty stem rejected");
    check(!isManageableUnitName(QStringLiteral("ssh.service/extra")), "slash rejected");
    check(!isManageableUnitName(QStringLiteral("ssh service")), "space rejected");
}

void testSorting()
{
    using konsolossysmon::serviceSortLess;
    using konsolossysmon::serviceSortRank;

    check(serviceSortRank("running") < serviceSortRank("waiting"), "running before waiting");
    check(serviceSortRank("waiting") < serviceSortRank("failed"), "waiting before failed");
    check(serviceSortRank("failed") < serviceSortRank("stopped"), "failed before stopped");
    check(serviceSortLess("running", "a", "running", "b"), "alphabetical inside rank");
    check(!serviceSortLess("running", "b", "running", "a"), "alphabetical reverse");
    check(serviceSortLess("running", "z", "stopped", "a"), "rank first");
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    Q_UNUSED(app);

    testUnitNameFromPath();
    testStateMapping();
    testNoise();
    testUnitType();
    testManageableUnitName();
    testSorting();

    if (g_failures == 0)
        std::printf("sysmon servicemodel: ok\n");
    return g_failures == 0 ? 0 : 1;
}
