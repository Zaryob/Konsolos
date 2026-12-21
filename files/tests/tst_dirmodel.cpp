#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "dirmodel.h"

namespace {

bool writeFile(const QString &path, const QByteArray &data = QByteArrayLiteral("x"))
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(data) == data.size();
}

QString nameAt(const konsolosfiles::DirModel &model, int row)
{
    return model.data(model.index(row), konsolosfiles::DirModel::NameRole).toString();
}

bool markedAt(const konsolosfiles::DirModel &model, int row)
{
    return model.data(model.index(row), konsolosfiles::DirModel::MarkedRole).toBool();
}

} // namespace

class DirModelTest : public QObject
{
    Q_OBJECT

private slots:
    void listingOrder();
    void marksSurviveRefresh();
    void hiddenFiles();
    void navigation();
};

void DirModelTest::listingOrder()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir dir(temp.path());
    QVERIFY(dir.mkdir(QStringLiteral("b")));
    QVERIFY(dir.mkdir(QStringLiteral("a")));
    QVERIFY(writeFile(dir.filePath(QStringLiteral("a10.txt"))));
    QVERIFY(writeFile(dir.filePath(QStringLiteral("a2.txt"))));
    QVERIFY(writeFile(dir.filePath(QStringLiteral("a1.txt"))));

    konsolosfiles::DirModel model;
    model.setPath(temp.path());

    QCOMPARE(model.rowCount(), 6);
    QCOMPARE(model.count(), 6);
    QCOMPARE(nameAt(model, 0), QStringLiteral(".."));
    QCOMPARE(nameAt(model, 1), QStringLiteral("a"));
    QCOMPARE(nameAt(model, 2), QStringLiteral("b"));
    QCOMPARE(nameAt(model, 3), QStringLiteral("a1.txt"));
    QCOMPARE(nameAt(model, 4), QStringLiteral("a2.txt"));
    QCOMPARE(nameAt(model, 5), QStringLiteral("a10.txt"));

    const QModelIndex first = model.index(3);
    QCOMPARE(model.data(first, konsolosfiles::DirModel::SizeTextRole).toString(),
             QStringLiteral("1 B"));
}

void DirModelTest::marksSurviveRefresh()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir dir(temp.path());
    QVERIFY(writeFile(dir.filePath(QStringLiteral("a.txt")), QByteArrayLiteral("aaa")));
    QVERIFY(writeFile(dir.filePath(QStringLiteral("b.txt")), QByteArrayLiteral("bb")));

    konsolosfiles::DirModel model;
    model.setPath(temp.path());

    const int row = model.indexOfName(QStringLiteral("a.txt"));
    QVERIFY(row >= 0);
    model.toggleMark(row);
    QCOMPARE(model.markedCount(), 1);
    QVERIFY(markedAt(model, row));
    QCOMPARE(model.markedPaths(), QStringList{dir.filePath(QStringLiteral("a.txt"))});

    model.setCurrentName(QStringLiteral("a.txt"));
    model.refresh();

    QCOMPARE(model.markedCount(), 1);
    const int again = model.indexOfName(QStringLiteral("a.txt"));
    QVERIFY(again >= 0);
    QVERIFY(markedAt(model, again));
    QCOMPARE(model.currentName(), QStringLiteral("a.txt"));

    model.toggleMark(again);
    QCOMPARE(model.markedCount(), 0);

    model.mark(model.indexOfName(QStringLiteral("b.txt")), true);
    QCOMPARE(model.markedCount(), 1);
    model.clearMarks();
    QCOMPARE(model.markedCount(), 0);
}

void DirModelTest::hiddenFiles()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir dir(temp.path());
    QVERIFY(writeFile(dir.filePath(QStringLiteral(".gizli"))));
    QVERIFY(writeFile(dir.filePath(QStringLiteral("gorunur.txt"))));

    konsolosfiles::DirModel model;
    model.setPath(temp.path());
    QCOMPARE(model.indexOfName(QStringLiteral(".gizli")), -1);
    QCOMPARE(model.indexOfName(QStringLiteral("gorunur.txt")), 1);

    model.setShowHidden(true);
    QVERIFY(model.indexOfName(QStringLiteral(".gizli")) >= 0);
}

void DirModelTest::navigation()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir dir(temp.path());
    QVERIFY(dir.mkpath(QStringLiteral("alt/derin")));

    konsolosfiles::DirModel model;
    model.setPath(dir.filePath(QStringLiteral("alt/derin")));
    QVERIFY(!model.breadcrumb().isEmpty());
    QCOMPARE(model.breadcrumb().last(), QStringLiteral("derin"));
    QCOMPARE(model.indexOfName(QStringLiteral("..")), 0);

    model.cdUp();
    QCOMPARE(model.path(), dir.filePath(QStringLiteral("alt")));
}

QTEST_GUILESS_MAIN(DirModelTest)

#include "tst_dirmodel.moc"
