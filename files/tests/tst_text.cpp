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
    QCOMPARE(pt35files::formatSizeText(0, false), QStringLiteral("0 B"));
    QCOMPARE(pt35files::formatSizeText(512, false), QStringLiteral("512 B"));
    QCOMPARE(pt35files::formatSizeText(22 * 1024, false), QStringLiteral("22 KB"));
    QCOMPARE(pt35files::formatSizeText(2936013, false), QStringLiteral("2,8 MB"));
    QCOMPARE(pt35files::formatSizeText(4300000, false), QStringLiteral("4,1 MB"));
    QCOMPARE(pt35files::formatSizeText(1024, true), QStringLiteral("—"));
    QCOMPARE(pt35files::formatSizeText(-1, false), QStringLiteral("—"));
}

void TextTest::modifiedText()
{
    const QDateTime now = QDateTime::fromString(QStringLiteral("2026-03-10T12:00:00"),
                                                Qt::ISODate);
    QVERIFY(now.isValid());

    QCOMPARE(pt35files::formatModifiedText(now.addSecs(-30), now), QStringLiteral("şimdi"));
    QCOMPARE(pt35files::formatModifiedText(now.addSecs(-5 * 60), now), QStringLiteral("5 dk"));
    QCOMPARE(pt35files::formatModifiedText(now.addSecs(-2 * 3600), now), QStringLiteral("2 sa"));
    QCOMPARE(pt35files::formatModifiedText(now.addDays(-1), now), QStringLiteral("dün"));
    QCOMPARE(pt35files::formatModifiedText(now.addDays(-3), now), QStringLiteral("3 gün"));
    QCOMPARE(pt35files::formatModifiedText(now.addDays(-10), now), QStringLiteral("1 hf"));
    QCOMPARE(pt35files::formatModifiedText(QDateTime(QDate(2024, 5, 4), QTime(10, 0)), now),
             QStringLiteral("04.05.2024"));
    QCOMPARE(pt35files::formatModifiedText(QDateTime(), now), QString());
}

QTEST_GUILESS_MAIN(TextTest)

#include "tst_text.moc"
