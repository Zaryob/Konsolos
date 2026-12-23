#include "bluetooth.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QVariantMap>

#include <cstdio>

using namespace konsolosnet;

namespace {

int g_failures = 0;

void check(bool cond, const char *expr, int line)
{
    if (!cond) {
        std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, line, expr);
        ++g_failures;
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

void testErrorMapping()
{
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.AuthenticationFailed"), QString())
              .contains(QStringLiteral("Kimlik")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.AuthenticationCanceled"), QString())
              .contains(QStringLiteral("iptal")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.AuthenticationRejected"), QString())
              .contains(QStringLiteral("reddedildi")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.AuthenticationTimeout"), QString())
              .contains(QStringLiteral("zaman")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.ConnectionAttemptFailed"), QString())
              .contains(QStringLiteral("Bağlantı")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.AlreadyExists"), QString())
              .contains(QStringLiteral("kayıtlı")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.NotReady"), QString())
              .contains(QStringLiteral("hazır")));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.InProgress"), QString())
              .contains(QStringLiteral("sürüyor")));
    CHECK(btErrorText(QStringLiteral("org.example.Unknown"), QStringLiteral("özel metin"))
              == QStringLiteral("özel metin"));
    CHECK(!btErrorText(QStringLiteral("org.example.Unknown"), QString()).isEmpty());
}

void testIconMapping()
{
    CHECK(btIconName(QStringLiteral("audio-card")) == QStringLiteral("speaker"));
    CHECK(btIconName(QStringLiteral("audio-headset")) == QStringLiteral("audio"));
    CHECK(btIconName(QStringLiteral("input-keyboard")) == QStringLiteral("keyboard"));
    CHECK(btIconName(QStringLiteral("input-mouse")) == QStringLiteral("mouse"));
    CHECK(btIconName(QStringLiteral("input-tablet")) == QStringLiteral("mouse"));
    CHECK(btIconName(QStringLiteral("phone")) == QStringLiteral("phone"));
    CHECK(btIconName(QStringLiteral("modem")) == QStringLiteral("phone"));
    CHECK(btIconName(QStringLiteral("computer")) == QStringLiteral("computer"));
    CHECK(btIconName(QStringLiteral("input-gaming")) == QStringLiteral("gamepad"));
    CHECK(btIconName(QStringLiteral("printer")) == QStringLiteral("other"));
    CHECK(btIconName(QString()) == QStringLiteral("other"));
}

void testPasskeyHelpers()
{
    CHECK(btFormatPasskey(0u) == QStringLiteral("000000"));
    CHECK(btFormatPasskey(42u) == QStringLiteral("000042"));
    CHECK(btFormatPasskey(123456u) == QStringLiteral("123456"));
    CHECK(btFormatPasskey(999999u) == QStringLiteral("999999"));

    CHECK(btValidPasskey(QStringLiteral("0")));
    CHECK(btValidPasskey(QStringLiteral("123456")));
    CHECK(btValidPasskey(QStringLiteral("000000")));
    CHECK(!btValidPasskey(QStringLiteral("")));
    CHECK(!btValidPasskey(QStringLiteral("1234567")));
    CHECK(!btValidPasskey(QStringLiteral("12a456")));
    CHECK(!btValidPasskey(QStringLiteral("-1")));
    CHECK(!btValidPasskey(QStringLiteral("1000000")));
}

void testPinHelper()
{
    CHECK(btValidPin(QStringLiteral("1")));
    CHECK(btValidPin(QStringLiteral("1234")));
    CHECK(btValidPin(QStringLiteral("1234567890123456")));
    CHECK(!btValidPin(QString()));
    CHECK(!btValidPin(QStringLiteral("12345678901234567")));
}

void testHasRealName()
{
    CHECK(btHasRealName(QStringLiteral("Ahmet'in Kulaklığı"),
                        QStringLiteral("AA:BB:CC:DD:EE:FF")));
    CHECK(!btHasRealName(QStringLiteral("AA-BB-CC-DD-EE-FF"),
                         QStringLiteral("AA:BB:CC:DD:EE:FF")));
    CHECK(!btHasRealName(QStringLiteral("aa:bb:cc:dd:ee:ff"),
                         QStringLiteral("AA:BB:CC:DD:EE:FF")));
    CHECK(!btHasRealName(QString(), QStringLiteral("AA:BB:CC:DD:EE:FF")));
}

QVariantMap makeDevice(const QString &name, bool connected, bool paired, int rssi,
                       const QString &address = QStringLiteral("AA:BB:CC:DD:EE:FF"))
{
    QVariantMap m;
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("address"), address);
    m.insert(QStringLiteral("connected"), connected);
    m.insert(QStringLiteral("paired"), paired);
    m.insert(QStringLiteral("rssi"), rssi);
    return m;
}

void testSortOrder()
{
    const QVariantMap connected = makeDevice(QStringLiteral("Kulaklık"), true, true, -50);
    const QVariantMap paired = makeDevice(QStringLiteral("Klavye"), false, true, -70);
    const QVariantMap unpairedNamed = makeDevice(QStringLiteral("Telefon"), false, false, -60);
    const QVariantMap anonymousHigh = makeDevice(QStringLiteral("AA-BB-CC-DD-EE-FF"), false, false, -40);
    const QVariantMap anonymousLow = makeDevice(QStringLiteral("11-22-33-44-55-66"), false, false, -80,
                                                QStringLiteral("11:22:33:44:55:66"));

    CHECK(btSortLess(connected, paired));
    CHECK(btSortLess(connected, unpairedNamed));
    CHECK(btSortLess(paired, unpairedNamed));
    CHECK(btSortLess(unpairedNamed, anonymousHigh));
    CHECK(btSortLess(unpairedNamed, anonymousLow));
}

void testConnectionErrors()
{
    const QString failed = QStringLiteral("org.bluez.Error.Failed");
    CHECK(btErrorText(failed, QStringLiteral("br-connection-page-timeout")).contains(QStringLiteral("yanıt")));
    CHECK(btErrorText(failed, QStringLiteral("br-connection-key-missing")).contains(QStringLiteral("unutmuş")));
    CHECK(btErrorText(failed, QStringLiteral("br-connection-profile-unavailable")).contains(QStringLiteral("ses")));
    CHECK(btErrorText(failed, QStringLiteral("br-connection-unknown")) == QStringLiteral("Bağlantı kurulamadı"));
    CHECK(btErrorText(QStringLiteral("org.bluez.Error.Blocked"), QStringLiteral("Blocked"))
              .contains(QStringLiteral("engelli")));
}

void testAudioServices()
{
    CHECK(btIsAudioService(QStringLiteral("0000110b-0000-1000-8000-00805f9b34fb")));
    CHECK(btIsAudioService(QStringLiteral("0000110E-0000-1000-8000-00805F9B34FB")));
    CHECK(btIsAudioService(QStringLiteral("0000111e-0000-1000-8000-00805f9b34fb")));
    // Keyboards and file transfer still ask.
    CHECK(!btIsAudioService(QStringLiteral("00001124-0000-1000-8000-00805f9b34fb")));
    CHECK(!btIsAudioService(QStringLiteral("00001106-0000-1000-8000-00805f9b34fb")));
    CHECK(!btIsAudioService(QStringLiteral("0000110b-1111-1000-8000-00805f9b34fb")));
    CHECK(!btIsAudioService(QString()));
}

void writeSwitch(const QString &dir, const QByteArray &type, const QByteArray &soft, const QByteArray &hard)
{
    QDir().mkpath(dir);
    const QList<QPair<QString, QByteArray>> files{{QStringLiteral("type"), type}, {QStringLiteral("soft"), soft},
                                                  {QStringLiteral("hard"), hard}};
    for (const auto &entry : files) {
        QFile file(dir + QLatin1Char('/') + entry.first);
        CHECK(file.open(QIODevice::WriteOnly));
        file.write(entry.second + "\n");
    }
}

void testRfkill()
{
    QTemporaryDir dir;
    CHECK(btRfkillState(dir.path()) == 0);
    writeSwitch(dir.filePath(QStringLiteral("rfkill0")), "wlan", "1", "1");
    writeSwitch(dir.filePath(QStringLiteral("rfkill1")), "bluetooth", "0", "0");
    CHECK(btRfkillState(dir.path()) == 0);
    writeSwitch(dir.filePath(QStringLiteral("rfkill1")), "bluetooth", "1", "0");
    CHECK(btRfkillState(dir.path()) == 1);
    writeSwitch(dir.filePath(QStringLiteral("rfkill1")), "bluetooth", "1", "1");
    CHECK(btRfkillState(dir.path()) == 2);
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    testErrorMapping();
    testIconMapping();
    testPasskeyHelpers();
    testPinHelper();
    testHasRealName();
    testSortOrder();
    testConnectionErrors();
    testAudioServices();
    testRfkill();

    if (g_failures > 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("bluetooth helpers: ok\n");
    return 0;
}
