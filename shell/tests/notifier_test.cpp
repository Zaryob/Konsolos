// Notification queue rules: order, duplicates, game mode, priority, duration.
#include "notifier.h"

#include <QSignalSpy>
#include <QTest>

class NotifierTest : public QObject
{
    Q_OBJECT

private slots:
    void showsInOrder()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.post(QStringLiteral("one"));
        n.post(QStringLiteral("two"));
        QVERIFY(n.showing());
        QCOMPARE(n.text(), QStringLiteral("one"));
        QCOMPARE(n.pending(), 1);
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("two"));
        QCOMPARE(n.pending(), 0);
        n.dismiss();
        QVERIFY(!n.showing());
        QVERIFY(n.text().isEmpty());
    }

    void ignoresDuplicatesAndEmpty()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.post(QStringLiteral("same"));
        n.post(QStringLiteral("same"));
        n.post(QStringLiteral("  same  "));
        n.post(QStringLiteral("   "));
        QCOMPARE(n.pending(), 0);
        n.post(QStringLiteral("other"));
        n.post(QStringLiteral("other"));
        QCOMPARE(n.pending(), 1);
    }

    void criticalJumpsAhead()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.post(QStringLiteral("a"));
        n.post(QStringLiteral("b"));
        n.post(QStringLiteral("c"));
        n.post(QStringLiteral("Battery 20%"), QStringLiteral("warn"), QStringLiteral("battery"));
        n.post(QStringLiteral("80°C"), QStringLiteral("warn"), QStringLiteral("temperature"));
        QCOMPARE(n.text(), QStringLiteral("a"));
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("Battery 20%"));
        QCOMPARE(n.category(), QStringLiteral("battery"));
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("80°C"));
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("b"));
    }

    void gameModeHoldsOrdinary()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.post(QStringLiteral("before"));
        n.post(QStringLiteral("queued"));
        n.setGameMode(true);
        // The ordinary notification on screen is held too.
        QVERIFY(!n.showing());
        QCOMPARE(n.pending(), 0);

        n.post(QStringLiteral("in-game"));
        QVERIFY(!n.showing());
        n.post(QStringLiteral("Battery 10%"), QStringLiteral("warn"), QStringLiteral("battery"));
        QVERIFY(n.showing());
        QCOMPARE(n.text(), QStringLiteral("Battery 10%"));
        n.dismiss();
        QVERIFY(!n.showing());

        n.setGameMode(false);
        QCOMPARE(n.text(), QStringLiteral("before"));
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("queued"));
        n.dismiss();
        QCOMPARE(n.text(), QStringLiteral("in-game"));
    }

    void heldIsCapped()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.setGameMode(true);
        for (int i = 0; i < Notifier::kMaxHeld + 3; ++i)
            n.post(QStringLiteral("o%1").arg(i));
        n.setGameMode(false);
        // The oldest are dropped.
        QCOMPARE(n.text(), QStringLiteral("o3"));
        QCOMPARE(n.pending(), Notifier::kMaxHeld - 1);
    }

    void queueIsCapped()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        for (int i = 0; i < Notifier::kMaxQueue + 5; ++i)
            n.post(QStringLiteral("q%1").arg(i));
        QCOMPARE(n.pending(), Notifier::kMaxQueue);
    }

    void autoAdvances()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.setDuration(500);
        n.post(QStringLiteral("one"));
        n.post(QStringLiteral("two"));
        QTRY_COMPARE_WITH_TIMEOUT(n.text(), QStringLiteral("two"), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(!n.showing(), 2000);
    }

    void durationIsClamped()
    {
        auto holder = Notifier::createForTest();
        Notifier &n = *holder;
        n.setDuration(10);
        QCOMPARE(n.duration(), 500);
        n.setDuration(999999);
        QCOMPARE(n.duration(), 30000);
    }

    void instanceIsShared()
    {
        QCOMPARE(Notifier::instance(), Notifier::instance());
        QCOMPARE(Notifier::create(nullptr, nullptr), Notifier::instance());
    }
};

QTEST_MAIN(NotifierTest)
#include "notifier_test.moc"
