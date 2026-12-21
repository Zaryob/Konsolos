#include <QDateTime>
#include <QTest>

#include "dirmodel.h"

class TextTest : public QObject
{
    Q_OBJECT

private slots:
    void sizeText();
    void modifiedText();
};

void TextTest::sizeText()
{
    QCOMPARE(konsolosfiles::formatSizeText(0, false), QStringLiteral("0 B"));
    QCOMPARE(konsolosfiles::formatSizeText(512, false), QStringLiteral("512 B"));
    QCOMPARE(konsolosfiles::formatSizeText(22 * 1024, false), QStringLiteral("22 KB"));
    QCOMPARE(konsolosfiles::formatSizeText(2936013, false), QStringLiteral("2,8 MB"));
    QCOMPARE(konsolosfiles::formatSizeText(4300000, false), QStringLiteral("4,1 MB"));
    QCOMPARE(konsolosfiles::formatSizeText(1024, true), QStringLiteral("—"));
    QCOMPARE(konsolosfiles::formatSizeText(-1, false), QStringLiteral("—"));
}

void TextTest::modifiedText()
{
    const QDateTime now = QDateTime::fromString(QStringLiteral("2026-03-10T12:00:00"),
                                                Qt::ISODate);
    QVERIFY(now.isValid());

    QCOMPARE(konsolosfiles::formatModifiedText(now.addSecs(-30), now), QStringLiteral("şimdi"));
    QCOMPARE(konsolosfiles::formatModifiedText(now.addSecs(-5 * 60), now), QStringLiteral("5 dk"));
    QCOMPARE(konsolosfiles::formatModifiedText(now.addSecs(-2 * 3600), now), QStringLiteral("2 sa"));
    QCOMPARE(konsolosfiles::formatModifiedText(now.addDays(-1), now), QStringLiteral("dün"));
    QCOMPARE(konsolosfiles::formatModifiedText(now.addDays(-3), now), QStringLiteral("3 gün"));
    QCOMPARE(konsolosfiles::formatModifiedText(now.addDays(-10), now), QStringLiteral("1 hf"));
    QCOMPARE(konsolosfiles::formatModifiedText(QDateTime(QDate(2024, 5, 4), QTime(10, 0)), now),
             QStringLiteral("04.05.2024"));
    QCOMPARE(konsolosfiles::formatModifiedText(QDateTime(), now), QString());
}

QTEST_GUILESS_MAIN(TextTest)

#include "tst_text.moc"
