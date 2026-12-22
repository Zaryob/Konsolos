#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "homelayout.h"

class HomeLayoutTest : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        m_file = m_dir.filePath(QStringLiteral("%1.conf").arg(++m_count));
        qputenv("KONSOLOS_CONFIG", m_file.toLocal8Bit());
    }

    void firstSixByDefault()
    {
        const HomeLayout layout;
        QCOMPARE(layout.resolve(m_all), m_all.mid(0, 6));
        QCOMPARE(layout.resolve({QStringLiteral("a"), QStringLiteral("b")}).size(), 2);
    }

    void placeStoresTheChoice()
    {
        HomeLayout layout;
        QSignalSpy spy(&layout, &HomeLayout::chosenChanged);
        layout.place(layout.resolve(m_all), 1, QStringLiteral("h"));
        QCOMPARE(spy.count(), 1);
        const QStringList want{"a", "h", "c", "d", "e", "f"};
        QCOMPARE(layout.resolve(m_all), want);
        QCOMPARE(HomeLayout().resolve(m_all), want);
    }

    void placeSwapsShownApps()
    {
        HomeLayout layout;
        layout.place(layout.resolve(m_all), 0, QStringLiteral("d"));
        QCOMPARE(layout.resolve(m_all), (QStringList{"d", "b", "c", "a", "e", "f"}));
    }

    void removedAppLeavesItsPlace()
    {
        HomeLayout layout;
        const QString app = QStringLiteral("app:io.example.x");
        layout.place(layout.resolve(m_all), 2, app);
        // "c" is the first app that is not shown, so it comes back.
        QCOMPARE(layout.resolve(m_all), m_all.mid(0, 6));
        // Installed again: back in its place.
        QCOMPARE(layout.resolve(m_all + QStringList{app}).at(2), app);
    }

    void badCallsChangeNothing()
    {
        HomeLayout layout;
        QSignalSpy spy(&layout, &HomeLayout::chosenChanged);
        const QStringList shown = layout.resolve(m_all);
        layout.place(shown, 6, QStringLiteral("h"));
        layout.place(shown, -1, QStringLiteral("h"));
        layout.place(shown, 0, QString());
        layout.place(shown, 0, QStringLiteral("a"));
        QCOMPARE(spy.count(), 0);
        QVERIFY(!QFile::exists(m_file));
    }

private:
    const QStringList m_all{"a", "b", "c", "d", "e", "f", "g", "h"};
    QTemporaryDir m_dir;
    QString m_file;
    int m_count = 0;
};

QTEST_GUILESS_MAIN(HomeLayoutTest)
#include "homelayout_test.moc"
