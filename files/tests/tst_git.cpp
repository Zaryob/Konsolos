#include <QTest>

#include "dirmodel.h"

class GitTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesStates();
    void parsesRenames();
    void ignoresIgnored();
    void handlesEmptyInput();
};

void GitTest::parsesStates()
{
    QByteArray raw;
    const auto add = [&raw](const char *record) {
        raw.append(record);
        raw.append('\0');
    };
    add(" M a.txt");
    add("?? b.txt");
    add("A  c d.txt");
    add(" D e.txt");

    const QHash<QString, QString> map = konsolosfiles::parseGitPorcelainZ(raw);
    QCOMPARE(map.size(), 4);
    QCOMPARE(map.value(QStringLiteral("a.txt")), QStringLiteral("M"));
    QCOMPARE(map.value(QStringLiteral("b.txt")), QStringLiteral("?"));
    QCOMPARE(map.value(QStringLiteral("c d.txt")), QStringLiteral("A"));
    QCOMPARE(map.value(QStringLiteral("e.txt")), QStringLiteral("D"));
}

void GitTest::parsesRenames()
{
    QByteArray raw;
    raw.append("R  yeni.txt");
    raw.append('\0');
    raw.append("eski.txt");
    raw.append('\0');
    raw.append(" M diger.txt");
    raw.append('\0');

    const QHash<QString, QString> map = konsolosfiles::parseGitPorcelainZ(raw);
    QCOMPARE(map.size(), 2);
    QCOMPARE(map.value(QStringLiteral("yeni.txt")), QStringLiteral("R"));
    QVERIFY(!map.contains(QStringLiteral("eski.txt")));
    QCOMPARE(map.value(QStringLiteral("diger.txt")), QStringLiteral("M"));
}

void GitTest::ignoresIgnored()
{
    QByteArray raw;
    raw.append("!! derleme/");
    raw.append('\0');
    raw.append("?? yeni.txt");
    raw.append('\0');

    const QHash<QString, QString> map = konsolosfiles::parseGitPorcelainZ(raw);
    QCOMPARE(map.size(), 1);
    QCOMPARE(map.value(QStringLiteral("yeni.txt")), QStringLiteral("?"));
}

void GitTest::handlesEmptyInput()
{
    QVERIFY(konsolosfiles::parseGitPorcelainZ(QByteArray()).isEmpty());
    QVERIFY(konsolosfiles::parseGitPorcelainZ(QByteArray("\0\0", 2)).isEmpty());
}

QTEST_GUILESS_MAIN(GitTest)

#include "tst_git.moc"
