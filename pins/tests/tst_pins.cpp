// Pins tests: the header table, pinctrl parsing, I2C helpers, and (on a
// Raspberry Pi only) reading the real header without driving any pin.
#include "i2cscanner.h"
#include "pinboard.h"
#include "pinheader.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class PinsTest : public QObject
{
    Q_OBJECT

private slots:
    void headerTable()
    {
        const auto &h = pins::header();
        QCOMPARE(h.size(), 40);
        int gpios = 0;
        for (int i = 0; i < h.size(); ++i) {
            QCOMPARE(h.at(i).physical, i + 1);
            if (h.at(i).kind == pins::Kind::Gpio)
                ++gpios;
        }
        QCOMPARE(gpios, 28);
        QCOMPARE(pins::physicalFor(17), 11);
        QCOMPARE(pins::physicalFor(18), 12);
        QCOMPARE(pins::physicalFor(21), 40);
        QCOMPARE(pins::physicalFor(99), -1);
        QVERIFY(pins::reservedByDevice(2));
        QVERIFY(pins::reservedByDevice(0));
        QVERIFY(!pins::reservedByDevice(17));
    }

    void pinctrl()
    {
        const QString out = QStringLiteral(
            " 2: a3    pu | hi // GPIO2 = SDA1\n"
            " 4: ip    pu | hi // GPIO4 = input\n"
            "17: no    pd | -- // GPIO17 = none\n"
            "28: op dh pd | hi // PCIE_RP1_WAKE/GPIO28 = output\n"
            "102: a7    pn | hi // 2712_BOOT_MISO/GPIO2 = VC_SPI0_MISO\n");
        const auto m = pins::parsePinctrl(out);
        QCOMPARE(m.size(), 4);   // the SoC's own bank is ignored
        QCOMPARE(m.value(2).func, QStringLiteral("a3"));
        QCOMPARE(m.value(2).name, QStringLiteral("SDA1"));
        QVERIFY(m.value(2).high);
        QCOMPARE(m.value(4).pull, QStringLiteral("pu"));
        QVERIFY(!m.value(17).high);
        QCOMPARE(m.value(28).func, QStringLiteral("op"));
        QVERIFY(pins::isAltFunction(QStringLiteral("a3")));
        QVERIFY(!pins::isAltFunction(QStringLiteral("ip")));
        QVERIFY(!pins::isAltFunction(QStringLiteral("no")));
    }

    void i2cHelpers()
    {
        QCOMPARE(pins::guessI2cDevice(0x3C), QStringLiteral("SSD1306"));
        QVERIFY(pins::guessI2cDevice(0x11).isEmpty());
        QVERIFY(pins::probeWithRead(0x50));
        QVERIFY(pins::probeWithRead(0x34));
        QVERIFY(!pins::probeWithRead(0x3C));
    }

    void scannerReportsMissingBus()
    {
        QTemporaryDir dir;
        I2cScanner s;
        s.setDevDir(dir.path());
        s.setBus(7);
        QSignalSpy done(&s, &I2cScanner::resultsChanged);
        s.scan();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 3000);
        QVERIFY(!s.lastError().isEmpty());
        QVERIFY(!s.scanned());
        QCOMPARE(s.cells().size(), 128);
    }

    // Reads the real header on a Raspberry Pi; never sets a pin as output.
    void realHeader()
    {
        if (!QFile::exists(QStringLiteral("/dev/gpiochip0")))
            QSKIP("no GPIO chip here");
        PinBoard b;
        if (!b.available())
            QSKIP("GPIO chip not accessible");
        QVERIFY(b.chipName().contains(QStringLiteral("gpiochip")));
        QCOMPARE(b.pins().size(), 40);
        QVERIFY(b.isLocked(2));          // I2C1 SDA
        QVERIFY(!b.watch(2, true));      // refused
        QVERIFY(!b.isLocked(17));
        QVERIFY(b.watch(17, true));
        QCOMPARE(b.watchedCount(), 1);
        b.setSelectedGpio(17);
        QVERIFY(b.selected().value(QStringLiteral("watched")).toBool());
        QVERIFY(b.trace().size() >= 2);
        QVERIFY(b.setBias(17, QStringLiteral("up")));
        QTRY_VERIFY_WITH_TIMEOUT(b.selected().value(QStringLiteral("high")).toBool(), 1000);
        QVERIFY(b.setBias(17, QStringLiteral("down")));
        QTRY_VERIFY_WITH_TIMEOUT(!b.selected().value(QStringLiteral("high")).toBool(), 1000);
        b.releaseAll();
        QCOMPARE(b.watchedCount(), 0);
    }
};

QTEST_MAIN(PinsTest)
#include "tst_pins.moc"
