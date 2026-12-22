#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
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
    void hostileRepoRunsNothing_data();
    void hostileRepoRunsNothing();
    void ordinaryRepoStillWorks();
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

static bool git(const QString &dir, const QStringList &args)
{
    QProcess process;
    process.setWorkingDirectory(dir);
    process.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=t"),
                                                     QStringLiteral("-c"), QStringLiteral("user.email=t@t"),
                                                     QStringLiteral("-c"), QStringLiteral("commit.gpgsign=false")}
                                             + args);
    return process.waitForFinished(10000) && process.exitCode() == 0;
}

static void writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Append));
    file.write(data);
}

void GitTest::hostileRepoRunsNothing_data()
{
    QTest::addColumn<QByteArray>("config");
    QTest::newRow("fsmonitor") << QByteArray("[core]\n\tfsmonitor = \"touch KANIT; false\"\n");
    QTest::newRow("filtre") << QByteArray("[filter \"x\"]\n\tclean = \"touch KANIT; cat\"\n");
    QTest::newRow("filtre-buyuk-harf") << QByteArray("[FILTER \"x\"]\n\tclean = \"touch KANIT; cat\"\n");
    QTest::newRow("include") << QByteArray("[include]\n\tpath = ../kotu.cfg\n");
}

// Merely opening someone else's repository must not run the commands in its settings.
void GitTest::hostileRepoRunsNothing()
{
    QFETCH(QByteArray, config);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = dir.path();
    if (!git(root, {QStringLiteral("init"), QStringLiteral("-q")}))
        QSKIP("git not found");
    writeFile(root + QStringLiteral("/a.txt"), "bir\n");
    writeFile(root + QStringLiteral("/.gitattributes"), "* filter=x\n");
    writeFile(root + QStringLiteral("/kotu.cfg"),
              "[core]\n\tfsmonitor = \"touch KANIT; false\"\n[filter \"x\"]\n\tclean = \"touch KANIT; cat\"\n");
    QVERIFY(git(root, {QStringLiteral("add"), QStringLiteral(".")}));
    QVERIFY(git(root, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("t")}));
    writeFile(root + QStringLiteral("/.git/config"), config);
    writeFile(root + QStringLiteral("/a.txt"), "iki\n");

    konsolosfiles::DirModel model;
    model.setPath(root);
    QTest::qWait(1200);
    QVERIFY2(!QFile::exists(root + QStringLiteral("/PROOF")), "a command from the repository settings ran");
}

void GitTest::ordinaryRepoStillWorks()
{
    QTemporaryDir dir;
    const QString root = dir.path();
    if (!git(root, {QStringLiteral("init"), QStringLiteral("-q")}))
        QSKIP("git not found");
    writeFile(root + QStringLiteral("/a.txt"), "bir\n");
    QVERIFY(git(root, {QStringLiteral("add"), QStringLiteral(".")}));
    QVERIFY(git(root, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("t")}));
    writeFile(root + QStringLiteral("/a.txt"), "iki\n");

    konsolosfiles::DirModel model;
    model.setPath(root);
    QVERIFY(!model.gitBranch().isEmpty());
    const auto status = [&model] {
        const int row = model.indexOfName(QStringLiteral("a.txt"));
        return model.data(model.index(row), konsolosfiles::DirModel::GitStatusRole).toString();
    };
    QTRY_COMPARE_WITH_TIMEOUT(status(), QStringLiteral("M"), 4000);
}

QTEST_GUILESS_MAIN(GitTest)

#include "tst_git.moc"
