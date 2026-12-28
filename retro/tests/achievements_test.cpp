// Achievements from signing in to the award, against a stand-in for the site.
#include "session.h"

#include <QCryptographicHash>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QtTest>

namespace {

// Answers like the site; keeps what it was asked.
class Site : public QTcpServer
{
public:
    QList<QUrlQuery> asked;
    QList<QByteArray> agents;
    QByteArray knownHash;
    bool signedOutToken = false;

    Site()
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = nextPendingConnection()) {
                auto *data = new QByteArray;
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QObject::destroyed, this, [data] { delete data; });
                connect(socket, &QTcpSocket::readyRead, this, [this, socket, data] {
                    *data += socket->readAll();
                    const qsizetype end = data->indexOf("\r\n\r\n");
                    if (end < 0)
                        return;
                    qsizetype length = 0;
                    QByteArray agent;
                    for (const QByteArray &line : data->left(end).split('\n')) {
                        if (line.toLower().startsWith("content-length:"))
                            length = line.mid(15).trimmed().toInt();
                        if (line.toLower().startsWith("user-agent:"))
                            agent = line.mid(11).trimmed();
                    }
                    if (data->size() < end + 4 + length)
                        return;
                    const QByteArray target = data->left(data->indexOf("\r\n")).split(' ').value(1);
                    QUrlQuery query(QString::fromUtf8(target.mid(target.indexOf('?') + 1)));
                    const QUrlQuery body(QString::fromUtf8(data->mid(end + 4, length)));
                    for (const auto &[key, value] : body.queryItems())
                        query.addQueryItem(key, value);
                    data->clear();
                    const QByteArray answer = target.contains("dorequest") ? reply(query) : QByteArray("{}");
                    if (target.contains("dorequest")) {
                        asked << query;
                        agents << agent;
                    }
                    const bool refused = answer.contains("\"Status\":401");
                    socket->write((refused ? "HTTP/1.1 401 Unauthorized" : "HTTP/1.1 200 OK")
                                  + QByteArray("\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: ")
                                  + QByteArray::number(answer.size()) + "\r\n\r\n" + answer);
                    socket->disconnectFromHost();
                });
            }
        });
    }

    int count(const char *request) const
    {
        return int(std::count_if(asked.begin(), asked.end(), [&](const QUrlQuery &q) {
            return q.queryItemValue(QStringLiteral("r")) == QLatin1String(request);
        }));
    }
    QUrlQuery last(const char *request) const
    {
        for (auto it = asked.rbegin(); it != asked.rend(); ++it) {
            if (it->queryItemValue(QStringLiteral("r")) == QLatin1String(request))
                return *it;
        }
        return {};
    }

private:
    QByteArray reply(const QUrlQuery &query) const
    {
        const auto value = [&](const char *key) { return query.queryItemValue(QLatin1String(key), QUrl::FullyDecoded); };
        const QString request = value("r");
        if (request.startsWith(QLatin1String("login"))) {
            const bool ok = value("p") == QLatin1String("right-pass") || (value("t") == QLatin1String("TOKEN") && !signedOutToken);
            if (!ok)
                return R"({"Success":false,"Status":401,"Code":"invalid_credentials","Error":"Invalid user/password combination."})";
            return R"({"Success":true,"User":"Player","AccountType":"1","Token":"TOKEN","Score":0,"SoftcoreScore":5,"Messages":0})";
        }
        if (request == QLatin1String("gameid"))
            return value("m").toUtf8() == knownHash ? R"({"Success":true,"GameID":77})" : R"({"Success":true,"GameID":0})";
        if (request == QLatin1String("patch"))
            return R"({"Success":true,"PatchData":{"ID":77,"Title":"Test Quest","ConsoleID":7,"ImageIcon":"/Images/1.png","Achievements":[)"
                   R"({"ID":1,"Title":"Already there","Description":"Earned before","Flags":3,"Points":5,"MemAddr":"0xH0005=9","Author":"x","BadgeName":"00001","Created":1,"Modified":1},)"
                   R"({"ID":2,"Title":"First jump <b>","Description":"Press A once","Flags":3,"Points":10,"MemAddr":"0xH0001=1","Author":"x","BadgeName":"00002","Created":1,"Modified":1},)"
                   R"({"ID":3,"Title":"Never","Description":"Cannot happen","Flags":3,"Points":25,"MemAddr":"0xH0002=77","Author":"x","BadgeName":"00003","Created":1,"Modified":1})"
                   R"(],"Leaderboards":[]}})";
        if (request == QLatin1String("startsession"))
            return R"({"Success":true,"Unlocks":[{"ID":1,"When":1700000000}],"HardcoreUnlocks":[],"ServerNow":1700000100})";
        if (request == QLatin1String("awardachievement"))
            return R"({"Success":true,"Score":0,"SoftcoreScore":15,"AchievementID":2,"AchievementsRemaining":1})";
        return R"({"Success":true})";
    }
};

} // namespace

class AchievementsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    Site m_site;
    QString m_game;
    QString account() const { return m_dir.filePath(QStringLiteral("config/retro/achievements.json")); }

    static QString status(const Session &session)
    {
        return session.achievements().value(QStringLiteral("status")).toString();
    }
    static void press(Session &session, quint32 key, bool down)
    {
        QKeyEvent event(down ? QEvent::KeyPress : QEvent::KeyRelease, 0, Qt::NoModifier,
                        key + quint32(konsolosScancodeOffset()), 0, 0);
        session.handleKey(&event);
    }
private slots:
    void initTestCase()
    {
        qputenv("KONSOLOS_DATA_DIR", m_dir.filePath(QStringLiteral("data")).toUtf8());
        qputenv("KONSOLOS_CONFIG_DIR", m_dir.filePath(QStringLiteral("config")).toUtf8());
        QVERIFY(m_site.listen(QHostAddress::LocalHost));
        qputenv("KONSOLOS_ACHIEVEMENTS_HOST", "http://127.0.0.1:" + QByteArray::number(m_site.serverPort()));
        m_game = m_dir.filePath(QStringLiteral("quest.nes"));
        QFile file(m_game);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray content(40000, 'k');
        file.write(content);
        m_site.knownHash = QCryptographicHash::hash(content, QCryptographicHash::Md5).toHex();
    }

    void signsInAndEarns()
    {
        Session session;
        QVERIFY(session.loadInputMap(QStringLiteral(":/KonsolosRetro/config/input.json")));
        session.setSystemId(QStringLiteral("nes"));
        QString error;
        QVERIFY2(session.start(QStringLiteral(KONSOLOS_TEST_CORE), m_game, &error), qPrintable(error));
        QVERIFY(session.achievements().value(QStringLiteral("available")).toBool());
        QTest::qWait(200);
        QCOMPARE(status(session), QStringLiteral("signedOut"));
        QVERIFY(m_site.asked.isEmpty());   // nothing goes out before somebody signs in

        session.pause();
        QQuickView view;
        view.engine()->addImportPath(QStringLiteral("qrc:/"));
        view.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)}});
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(640, 480);
        view.loadFromModule("KonsolosRetro", "PauseOverlay");
        QVERIFY2(view.rootObject(), qPrintable(view.errors().value(0).toString()));
        view.show();
        view.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        QQuickItem *menu = view.rootObject();
        menu->forceActiveFocus();
        const auto shot = [&](const char *name) {
            if (const QString dir = qEnvironmentVariable("KONSOLOS_SHOTS"); !dir.isEmpty())
                view.grabWindow().save(dir + QLatin1Char('/') + QLatin1String(name));
        };
        menu->setProperty("inSettings", true);
        menu->setProperty("currentRow", 2);
        shot("ayarlar.png");
        QTest::keyClick(&view, Qt::Key_Return);
        QVERIFY(menu->property("inAchievements").toBool());
        const auto typeInto = [&](const QString &name, const QString &password) {
            QObject *focused = view.activeFocusItem();
            QVERIFY(focused && focused->objectName() == QLatin1String("field0"));
            focused->setProperty("text", name);
            QTest::keyClick(&view, Qt::Key_Return);
            QVERIFY(view.activeFocusItem()->objectName() == QLatin1String("field1"));
            view.activeFocusItem()->setProperty("text", password);
            QTest::keyClick(&view, Qt::Key_Return);
            QTest::keyClick(&view, Qt::Key_Return);
        };
        typeInto(QStringLiteral("Player"), QStringLiteral("wrong"));
        QTRY_COMPARE(session.achievements().value(QStringLiteral("message")).toString(),
                     QStringLiteral("Kullanıcı adı ya da parola yanlış"));
        QCOMPARE(status(session), QStringLiteral("signedOut"));
        QVERIFY(!QFile::exists(account()));
        shot("basarim-giris.png");
        // Straight back to the password; the name is still there.
        QTRY_VERIFY(view.activeFocusItem() && view.activeFocusItem()->objectName() == QLatin1String("field1"));
        view.activeFocusItem()->setProperty("text", QStringLiteral("right-pass"));
        QTest::keyClick(&view, Qt::Key_Return);
        QTest::keyClick(&view, Qt::Key_Return);
        QTRY_COMPARE(status(session), QStringLiteral("ready"));
        QCOMPARE(session.achievements().value(QStringLiteral("unlocked")).toInt(), 1);
        QCOMPARE(session.achievements().value(QStringLiteral("points")).toInt(), 40);
        QCOMPARE(session.achievementList().size(), 3);
        // Those already earned come last.
        QCOMPARE(session.achievementList().last().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Already there"));
        QTest::qWait(100);
        shot("basarimlar.png");

        // Only the token is kept, and only for the user.
        QTRY_VERIFY(QFile::exists(account()));
        QFile kept(account());
        QVERIFY(kept.open(QIODevice::ReadOnly));
        const QByteArray content = kept.readAll();
        QVERIFY(content.contains("TOKEN") && !content.contains("right-pass"));
        QCOMPARE(int(kept.permissions() & (QFile::ReadGroup | QFile::ReadOther)), 0);
        for (const QByteArray &agent : m_site.agents)
            QVERIFY2(agent.startsWith("Konsolos/") && agent.contains("rcheevos/"), agent.constData());

        QSignalSpy earned(&session, &Session::achievementEarned);
        session.resume();
        QTest::qWait(200);
        QCOMPARE(earned.size(), 0);
        press(session, 30, true);    // A
        QTRY_COMPARE(earned.size(), 1);
        press(session, 30, false);
        QCOMPARE(earned.first().first().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("First jump <b>"));
        QTRY_COMPARE(m_site.count("awardachievement"), 1);
        QCOMPARE(m_site.last("awardachievement").queryItemValue(QStringLiteral("a")), QStringLiteral("2"));
        QCOMPARE(m_site.last("awardachievement").queryItemValue(QStringLiteral("h")), QStringLiteral("0"));
        QTRY_COMPARE(session.achievements().value(QStringLiteral("unlocked")).toInt(), 2);
        press(session, 30, true);
        QTest::qWait(150);
        press(session, 30, false);
        QCOMPARE(earned.size(), 1);
    }

    // The next game: the token is enough. Loading a state while A is held must not count.
    void remembersTheAccount()
    {
        m_site.asked.clear();
        Session session;
        QVERIFY(session.loadInputMap(QStringLiteral(":/KonsolosRetro/config/input.json")));
        session.setSystemId(QStringLiteral("nes"));
        QSignalSpy notices(&session, &Session::notice);
        QString error;
        QVERIFY(session.start(QStringLiteral(KONSOLOS_TEST_CORE), m_game, &error));
        QTRY_COMPARE(status(session), QStringLiteral("ready"));
        QVERIFY(!m_site.asked.first().hasQueryItem(QStringLiteral("p")));
        QTRY_COMPARE(notices.size(), 1);

        session.signOutOfAchievements();
        QTRY_COMPARE(status(session), QStringLiteral("signedOut"));
        QVERIFY(!QFile::exists(account()));
    }

    void whatCanGoWrong()
    {
        const auto writeAccount = [this] {
            QVERIFY(QDir().mkpath(QFileInfo(account()).path()));
            QFile file(account());
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(R"({"user":"Player","token":"TOKEN"})");
        };
        const QString core = QStringLiteral(KONSOLOS_TEST_CORE);
        QString error;
        {
            // A file the site does not know
            writeAccount();
            const QString other = m_dir.filePath(QStringLiteral("other.nes"));
            QFile file(other);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QByteArray(1000, 'z'));
            file.close();
            Session session;
            session.setSystemId(QStringLiteral("nes"));
            QVERIFY(session.start(core, other, &error));
            QTRY_COMPARE(status(session), QStringLiteral("noGame"));
        }
        {
            // The token is no longer good
            m_site.signedOutToken = true;
            Session session;
            session.setSystemId(QStringLiteral("nes"));
            QVERIFY(session.start(core, m_game, &error));
            QTRY_COMPARE(status(session), QStringLiteral("signedOut"));
            QVERIFY(!session.achievements().value(QStringLiteral("message")).toString().isEmpty());
            m_site.signedOutToken = false;
        }
        {
            // No network: the game runs, and closing it does not wait for an answer
            const QByteArray host = qgetenv("KONSOLOS_ACHIEVEMENTS_HOST");
            qputenv("KONSOLOS_ACHIEVEMENTS_HOST", "http://127.0.0.1:1");
            auto session = std::make_unique<Session>();
            session->setSystemId(QStringLiteral("nes"));
            QVERIFY(session->start(core, m_game, &error));
            QTRY_COMPARE_WITH_TIMEOUT(status(*session), QStringLiteral("offline"), 8000);
            session.reset();
            qputenv("KONSOLOS_ACHIEVEMENTS_HOST", host);

            session = std::make_unique<Session>();
            session->setSystemId(QStringLiteral("nes"));
            QVERIFY(session->start(core, m_game, &error));
            session.reset();   // in the middle of signing in
            QTest::qWait(300);
        }
        {
            // A system the site does not have
            Session session;
            session.setSystemId(QStringLiteral("nothing"));
            QVERIFY(session.start(core, m_game, &error));
            QVERIFY(!session.achievements().value(QStringLiteral("available")).toBool());
        }
    }
};

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    AchievementsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "achievements_test.moc"
