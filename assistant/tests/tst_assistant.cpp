// Assistant tests: prompt building, answer parsing, the risky-command rules,
// the HTTP parser and the server lifecycle against a fake llama-server.
#include "assistant.h"
#include "intent.h"
#include "assistantprompt.h"
#include "httptransport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <memory>

namespace {

QByteArray chatReply(const QString &content)
{
    const QJsonObject o{{QStringLiteral("choices"), QJsonArray{QJsonObject{
                             {QStringLiteral("message"), QJsonObject{{QStringLiteral("role"), QStringLiteral("assistant")},
                                                                     {QStringLiteral("content"), content}}}}}}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// Answers like llama-server: /health is 503 for the first few calls, then 200;
// /v1/chat/completions returns a fixed answer.
class FakeServer : public QTcpServer
{
public:
    int loadingPolls = 2;
    int healthCalls = 0;
    int chatCalls = 0;
    QByteArray lastBody;
    QByteArray answer = chatReply(QStringLiteral(
        R"({"explanation":"zstd kurulu değil.","command":"sudo apt install zstd","basis":"son çıktı"})"));

    FakeServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                connect(s, &QTcpSocket::readyRead, s, [this, s, buf] {
                    *buf += s->readAll();
                    const int end = buf->indexOf("\r\n\r\n");
                    if (end < 0)
                        return;
                    int length = 0;
                    for (const QByteArray &l : buf->left(end).split('\n')) {
                        if (l.toLower().startsWith("content-length:"))
                            length = l.mid(15).trimmed().toInt();
                    }
                    if (buf->size() < end + 4 + length)
                        return;
                    const QByteArray first = buf->left(buf->indexOf('\r'));
                    lastBody = buf->mid(end + 4, length);
                    QByteArray status = "200 OK", body = "{}";
                    if (first.startsWith("GET /health")) {
                        ++healthCalls;
                        if (healthCalls <= loadingPolls) {
                            status = "503 Service Unavailable";
                            body = R"({"error":{"message":"Loading model"}})";
                        } else {
                            body = R"({"status":"ok"})";
                        }
                    } else if (first.startsWith("POST /v1/chat/completions")) {
                        ++chatCalls;
                        body = answer;
                    }
                    s->write("HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: "
                             + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    s->disconnectFromHost();
                    buf->clear();
                });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }
};

class FakeUnit : public AssistantUnitControl
{
public:
    int *starts;
    int *stops;
    FakeUnit(int *a, int *b) : starts(a), stops(b) {}
    void start() override { ++*starts; }
    void stop() override { ++*stops; }
};

} // namespace

class AssistantTest : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<FakeServer> m_server;
    int m_starts = 0;
    int m_stops = 0;

    std::unique_ptr<Assistant> makeAssistant()
    {
        auto a = std::make_unique<Assistant>();
        a->setUnitControl(std::make_unique<FakeUnit>(&m_starts, &m_stops));
        a->setEndpoint(QStringLiteral("http://127.0.0.1:%1").arg(m_server->serverPort()));
        a->setInstalledOverride(true);
        a->setPollInterval(20);
        return a;
    }

private slots:
    void init()
    {
        m_server = std::make_unique<FakeServer>();
        QVERIFY(m_server->listen(QHostAddress::LocalHost));
        m_starts = m_stops = 0;
    }

    void trimsOutput()
    {
        QStringList lines;
        for (int i = 0; i < 60; ++i)
            lines << QStringLiteral("line %1").arg(i);
        lines << QString(500, QLatin1Char('x'));
        const QString t = assistant::trimOutput(lines.join(QLatin1Char('\n')));
        const QStringList out = t.split(QLatin1Char('\n'));
        QCOMPARE(out.size(), assistant::kMaxOutputLines);
        QCOMPARE(out.first(), QStringLiteral("line 21"));
        QVERIFY(out.last().size() <= assistant::kMaxLineChars + 1);
    }

    void buildsRequest()
    {
        assistant::Context c;
        c.lastCommand = QStringLiteral("tar xf a.tar.zst");
        c.exitCode = 2;
        c.output = QStringLiteral("tar: zstd: Cannot exec");
        c.cwd = QStringLiteral("~/x");
        const QJsonObject o = QJsonDocument::fromJson(assistant::buildChatRequest(c)).object();
        QCOMPARE(o.value(QStringLiteral("chat_template_kwargs")).toObject().value(QStringLiteral("enable_thinking")).toBool(true), false);
        const QJsonObject schema = o.value(QStringLiteral("response_format")).toObject()
                                       .value(QStringLiteral("json_schema")).toObject()
                                       .value(QStringLiteral("schema")).toObject();
        QCOMPARE(schema.value(QStringLiteral("required")).toArray().size(), 3);
        const QJsonArray msgs = o.value(QStringLiteral("messages")).toArray();
        QCOMPARE(msgs.size(), 2);
        const QString user = msgs.at(1).toObject().value(QStringLiteral("content")).toString();
        QVERIFY(user.contains(QStringLiteral("tar xf a.tar.zst")));
        QVERIFY(user.contains(QStringLiteral("Exit code: 2")));
        QVERIFY(user.contains(QStringLiteral("Explain the last error")));
        QVERIFY(msgs.at(0).toObject().value(QStringLiteral("content")).toString().contains(QStringLiteral("English")));
        c.language = QStringLiteral("tr_TR");
        QVERIFY(QString::fromUtf8(assistant::buildChatRequest(c)).contains(QStringLiteral("Turkish")));
        // A language the interface does not have is answered in English.
        c.language = QStringLiteral("de_DE");
        QVERIFY(QString::fromUtf8(assistant::buildChatRequest(c)).contains(QStringLiteral("English")));
    }

    void buildsScreenRequest()
    {
        assistant::Context c;
        c.screen = QStringLiteral("Network screen");
        c.finding = QStringLiteral("No names are resolved.");
        c.facts = QStringLiteral("Router answers: yes.");
        c.commands = {QStringLiteral("cat /etc/resolv.conf")};
        c.question = QStringLiteral("why?");
        const QJsonObject o = QJsonDocument::fromJson(assistant::buildChatRequest(c)).object();
        const QJsonObject schema = o.value(QStringLiteral("response_format")).toObject()
                                       .value(QStringLiteral("json_schema")).toObject()
                                       .value(QStringLiteral("schema")).toObject();
        // Only the listed commands, or none.
        QCOMPARE(schema.value(QStringLiteral("properties")).toObject().value(QStringLiteral("command")).toObject()
                     .value(QStringLiteral("enum")).toArray(),
                 (QJsonArray{QString(), QStringLiteral("cat /etc/resolv.conf")}));
        const QString user = o.value(QStringLiteral("messages")).toArray().at(1).toObject()
                                 .value(QStringLiteral("content")).toString();
        QVERIFY(user.contains(c.finding) && user.contains(c.facts) && user.contains(c.question));
        QVERIFY(!user.contains(QStringLiteral("Exit code")));
    }

    void parsesAnswers()
    {
        auto a = assistant::parseChatResponse(chatReply(
            QStringLiteral(R"({"explanation":"E","command":"ls -la\nrm x","basis":"B"})")));
        QVERIFY(a.ok);
        QCOMPARE(a.explanation, QStringLiteral("E"));
        QCOMPARE(a.command, QStringLiteral("ls -la"));
        QCOMPARE(a.basis, QStringLiteral("B"));

        a = assistant::parseChatResponse(chatReply(
            QStringLiteral("<think>hmm</think>```json\n{\"explanation\":\"x\",\"command\":\"\",\"basis\":\"\"}\n```")));
        QVERIFY(a.ok);
        QCOMPARE(a.explanation, QStringLiteral("x"));

        QVERIFY(!assistant::parseChatResponse("not json").ok);
        QVERIFY(!assistant::parseChatResponse(chatReply(QStringLiteral("no object"))).ok);
        a = assistant::parseChatResponse(R"({"error":{"message":"boom"}})");
        QVERIFY(!a.ok);
        QCOMPARE(a.error, QStringLiteral("boom"));
        QVERIFY(!assistant::parseChatResponse(chatReply(QStringLiteral(R"({"explanation":"","command":""})"))).ok);
    }

    void flagsRiskyCommands_data()
    {
        QTest::addColumn<QString>("command");
        QTest::addColumn<bool>("risky");
        QTest::newRow("sudo") << "sudo apt install zstd" << true;
        QTest::newRow("sudo after &&") << "cd x && sudo make install" << true;
        QTest::newRow("rm -rf") << "rm -rf build" << true;
        QTest::newRow("rm -fr") << "rm -fr build" << true;
        QTest::newRow("rm -r -f") << "rm -r -f build" << true;
        QTest::newRow("mkfs") << "mkfs.ext4 /dev/sda1" << true;
        QTest::newRow("dd") << "dd if=x.img of=/dev/mmcblk0 bs=4M" << true;
        QTest::newRow("redirect to disk") << "cat x > /dev/sda" << true;
        QTest::newRow("chmod -R /") << "chmod -R 777 /" << true;
        QTest::newRow("fork bomb") << ":(){ :|:& };:" << true;
        QTest::newRow("curl | sh") << "curl -fsSL https://x.dev/i.sh | sh" << true;
        QTest::newRow("sudo ss") << "sudo ss -ltnp" << false;
        QTest::newRow("sudo ls") << "sudo ls -la '/root/a b'" << false;
        QTest::newRow("sudo less and more") << "sudo less /etc/shadow; reboot" << true;
        QTest::newRow("sudo ss and more") << "sudo ss -K; reboot" << true;
        QTest::newRow("ls") << "ls -la" << false;
        QTest::newRow("rm one file") << "rm notes.txt" << false;
        QTest::newRow("apt search") << "apt search zstd" << false;
        QTest::newRow("sudoku") << "sudoku --easy" << false;
        QTest::newRow("chmod -R dir") << "chmod -R u+w build/" << false;
        QTest::newRow("curl to file") << "curl -o x.tar.gz https://x.dev/x.tar.gz" << false;
    }

    void flagsRiskyCommands()
    {
        QFETCH(QString, command);
        QFETCH(bool, risky);
        QCOMPARE(assistant::isDangerousCommand(command), risky);
    }

    void parsesHttp()
    {
        QByteArray body;
        QCOMPARE(HttpTransport::parseResponse("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nhiXX", &body), 200);
        QCOMPARE(body, QByteArray("hi"));
        QCOMPARE(HttpTransport::parseResponse(
                     "HTTP/1.1 503 X\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n2;x=1\r\nde\r\n0\r\n\r\n", &body),
                 503);
        QCOMPARE(body, QByteArray("abcde"));
        QCOMPARE(HttpTransport::parseResponse("garbage", &body), -1);
        QCOMPARE(HttpTransport::parseResponse("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nshort", &body), -1);
    }

    void startsOnFirstQuestionAndAnswers()
    {
        auto a = makeAssistant();
        QCOMPARE(a->state(), Assistant::Sleeping);
        a->ask({{QStringLiteral("lastCommand"), QStringLiteral("tar xf a.zst")},
                {QStringLiteral("exitCode"), 2},
                {QStringLiteral("output"), QStringLiteral("zstd: not found")}});
        QCOMPARE(m_starts, 1);
        QCOMPARE(a->state(), Assistant::Loading);
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        QCOMPARE(a->command(), QStringLiteral("sudo apt install zstd"));
        QVERIFY(a->dangerous());
        QCOMPARE(m_server->chatCalls, 1);
        QVERIFY(m_server->healthCalls >= 3);
        QVERIFY(m_server->lastBody.contains("tar xf a.zst"));

        // A second question reuses the running server.
        a->ask({{QStringLiteral("question"), QStringLiteral("list big files")}});
        QTRY_COMPARE_WITH_TIMEOUT(m_server->chatCalls, 2, 5000);
        QCOMPARE(m_starts, 1);
        QCOMPARE(a->history(), QStringList{QStringLiteral("list big files")});
    }

    void screenAnswersCannotInventCommands()
    {
        // The fake server suggests a command that is not on the list.
        auto a = makeAssistant();
        a->ask({{QStringLiteral("question"), QStringLiteral("why is it slow?")},
                {QStringLiteral("screen"), QStringLiteral("Network screen")},
                {QStringLiteral("commands"), QStringList{QStringLiteral("btop")}}});
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        QVERIFY(!a->explanation().isEmpty());
        QCOMPARE(a->command(), QString());
        QVERIFY(!a->dangerous());
        a->clearAnswer();
        QCOMPARE(a->explanation(), QString());
    }

    void knowsEverydayWords()
    {
        QCOMPARE(assistant::screenFor(QStringLiteral("kulaklığımı bağlamak istiyorum")), QStringLiteral("network"));
        QCOMPARE(assistant::screenFor(QStringLiteral("İnternet yok")), QStringLiteral("network"));
        QCOMPARE(assistant::screenFor(QStringLiteral("Mario oynamak istiyorum")), QStringLiteral("retro"));
        QCOMPARE(assistant::screenFor(QStringLiteral("how do I play music?")), QStringLiteral("media"));
        QCOMPARE(assistant::screenFor(QStringLiteral("cihazı kapat")), QStringLiteral("quick"));
        QCOMPARE(assistant::screenFor(QStringLiteral("cihaz çok ısınıyor")), QStringLiteral("system"));
        QCOMPARE(assistant::screenFor(QStringLiteral("temayı değiştirmek istiyorum")), QStringLiteral("settings"));
        QCOMPARE(assistant::screenFor(QStringLiteral("make the screen saver start later")), QStringLiteral("settings"));
        QCOMPARE(assistant::screenFor(QStringLiteral("copy photos from a USB stick")), QStringLiteral("files"));
        QCOMPARE(assistant::screenFor(QStringLiteral("what is the meaning of life")), QString());
        // "pin." is a whole word: "pink" is not a pin.
        QCOMPARE(assistant::screenFor(QStringLiteral("pink")), QString());
        QCOMPARE(assistant::searchWordsFor(QStringLiteral("çizim programı")), QStringLiteral("drawing program"));
        QCOMPARE(assistant::searchWordsFor(QStringLiteral("Not almak istiyorum")), QStringLiteral("note-taking"));
        QCOMPARE(assistant::searchWordsFor(QStringLiteral("something for astronomy")), QString());

        using assistant::Talk;
        QCOMPARE(assistant::talkIn(QStringLiteral("Selam!")), Talk::Greeting);
        QCOMPARE(assistant::talkIn(QStringLiteral("merhaba Kâtip")), Talk::Greeting);
        QCOMPARE(assistant::talkIn(QStringLiteral("Teşekkür ederim")), Talk::Thanks);
        QCOMPARE(assistant::talkIn(QStringLiteral("Who are you?")), Talk::Who);
        QCOMPARE(assistant::talkIn(QStringLiteral("hi, why is it slow?")), Talk::None);
        QCOMPARE(assistant::talkIn(QStringLiteral("bugün hava nasıl")), Talk::Current);
        QCOMPARE(assistant::talkIn(QStringLiteral("how is the weather today")), Talk::Current);
        QVERIFY(assistant::asksHow(QStringLiteral("python nasıl kurulur"), 1));
        QVERIFY(assistant::asksHow(QStringLiteral("büyük dosyaları bul"), 0));
        QVERIFY(!assistant::asksHow(QStringLiteral("büyük dosyaları bul"), 2));       // after an error: about it
        QVERIFY(!assistant::asksHow(QStringLiteral("bu hatayı nasıl çözerim"), 1));
        QVERIFY(!assistant::asksHow(QStringLiteral("why did it fail"), 1));
        QVERIFY(!assistant::asksHow(QString(), 0));
        for (const char *text : {"Türkiye'nin başkenti neresi", "what is the capital of France", "bana bir fıkra anlat", "çok mu sıcak"})
            QVERIFY2(assistant::isQuestion(QString::fromUtf8(text)), text);
        for (const char *text : {"kulaklığımı bağlamak", "see how warm it is", "program kurmak istiyorum"})
            QVERIFY2(!assistant::isQuestion(QString::fromUtf8(text)), text);
        for (const char *text : {"türkiye'nin başkenti neresi", "tell me a joke", "canım sıkıldı", "who wrote Hamlet"})
            QVERIFY2(!assistant::aboutDevice(QString::fromUtf8(text)), text);
        for (const char *text : {"neden yavaş", "is it too hot", "which program uses the most memory", "bu ne", "ip adresim ne",
                                 "wifi neden kopuyor", "servis çalışıyor mu", "python nasıl kurulur", "how do I install vim",
                                 "eski.txt dosyasını sil", "find large files"})
            QVERIFY2(assistant::aboutDevice(QString::fromUtf8(text)), text);
        for (const char *text : {"find large files", "büyük dosyaları bul", "please list open ports", "delete old logs", "log dosyalarını sil"})
            QVERIFY2(assistant::asksToDo(QString::fromUtf8(text)), text);
        for (const char *text : {"why is it slow", "neden yavaş", "bunu sil", "delete this", "disk dolu mu", "find", "wifi neden kopuyor"})
            QVERIFY2(!assistant::asksToDo(QString::fromUtf8(text)), text);
        const QString en = QStringLiteral("en");
        const QString tr = QStringLiteral("tr");
        QCOMPARE(assistant::languageOf(QStringLiteral("python nasil kurulur"), en), tr);
        QCOMPARE(assistant::languageOf(QStringLiteral("Türkiye'nin başkenti"), en), tr);
        QCOMPARE(assistant::languageOf(QStringLiteral("what is the capital of France"), tr), en);
        QCOMPARE(assistant::languageOf(QStringLiteral("bluetooth"), tr), tr);
        QCOMPARE(assistant::languageOf(QStringLiteral("bluetooth"), en), en);
        for (const char *text : {"Linux nedir?", "ip adresi ne demek", "VLAN ne işe yarar", "what is linux", "What is a kernel?",
                                 "what does DNS mean"})
            QVERIFY2(assistant::asksMeaning(QString::fromUtf8(text)), text);
        for (const char *text : {"sorun nedir", "ip adresim nedir", "neden yavaş", "what is wrong", "what is using the memory",
                                 "which service failed", "ne kadar yer kaldı"})
            QVERIFY2(!assistant::asksMeaning(QString::fromUtf8(text)), text);
        QVERIFY(assistant::mentions(QStringLiteral("open the Water Log please"), QStringLiteral("Water log")));
        QVERIFY(!assistant::mentions(QStringLiteral("waterlogged"), QStringLiteral("Water log")));
    }

    void wordsAnswerWithoutTheModel()
    {
        auto a = makeAssistant();
        const QVariantList choices{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("network")}, {QStringLiteral("name"), QStringLiteral("Network")},
                        {QStringLiteral("title"), QStringLiteral("Ağ")}, {QStringLiteral("about"), QStringLiteral("Wi-Fi ve Bluetooth")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("water")}, {QStringLiteral("name"), QStringLiteral("Water log")},
                        {QStringLiteral("title"), QStringLiteral("Water log")}}};
        const auto choose = [&](const QString &question) {
            a->ask({{QStringLiteral("task"), QStringLiteral("choose")}, {QStringLiteral("question"), question},
                    {QStringLiteral("choices"), choices}});
        };
        choose(QStringLiteral("bluetooth hoparlör"));
        QCOMPARE(a->command(), QStringLiteral("network"));
        QCOMPARE(a->explanation(), QStringLiteral("Wi-Fi ve Bluetooth"));
        choose(QStringLiteral("water log internet kullanıyor mu"));
        QCOMPARE(a->command(), QStringLiteral("water"));
        a->ask({{QStringLiteral("task"), QStringLiteral("search")}, {QStringLiteral("question"), QStringLiteral("satranç")}});
        QCOMPARE(a->command(), QStringLiteral("chess"));
        QCOMPARE(m_starts, 0);
        QCOMPARE(m_server->chatCalls, 0);
        QCOMPARE(a->history().size(), 3);

        // Unknown words go to the model; the fake server names a screen that does not exist.
        // Then the question is asked once more, on its own, and gets a real answer.
        QCOMPARE(a->answerAction(), QStringLiteral("search"));
        choose(QStringLiteral("something else"));
        QTRY_COMPARE_WITH_TIMEOUT(m_server->chatCalls, 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        QVERIFY(!a->explanation().isEmpty());
        QCOMPARE(a->answerAction(), QStringLiteral("type"));
        QVERIFY(!m_server->lastBody.contains("Water log"));
        QVERIFY(m_server->lastBody.contains("something else"));
    }

    void restrictsAnswers()
    {
        assistant::Context c;
        c.task = assistant::Task::Guide;
        c.app = QStringLiteral("Water log");
        c.lines = {QStringLiteral("To add a glass, press A.")};
        c.question = QStringLiteral("how do I add one?");
        const QByteArray body = assistant::buildChatRequest(c);
        // The line has to be chosen before the sentence about it is written.
        QVERIFY(body.indexOf("\"basis\":{") < body.indexOf("\"explanation\":{"));
        assistant::Answer answer;
        answer.basis = c.lines.first();
        answer.explanation = QStringLiteral("Press A.");
        answer.command = QStringLiteral("rm -rf /");
        assistant::restrictAnswer(c, &answer);
        QCOMPARE(answer.explanation, QStringLiteral("Press A."));
        QCOMPARE(answer.command, QString());
        answer.basis = QStringLiteral("none");
        assistant::restrictAnswer(c, &answer);
        QCOMPARE(answer.explanation, QString());

        c.task = assistant::Task::Search;
        answer.command = QStringLiteral("  Photo\teditor; $(reboot) and a lot of other words ");
        assistant::restrictAnswer(c, &answer);
        QCOMPARE(answer.command, QStringLiteral("photo editor reboot and a lot"));
    }

    void sleepsWhenIdle()
    {
        auto a = makeAssistant();
        a->setIdleTimeout(200);
        m_server->loadingPolls = 0;
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Sleeping, 3000);
        QCOMPARE(m_stops, 1);
    }

    void gameStopsIt()
    {
        auto a = makeAssistant();
        m_server->loadingPolls = 0;
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        a->setGameMode(true);
        QCOMPARE(a->state(), Assistant::Blocked);
        QCOMPARE(a->blockReason(), QStringLiteral("game"));
        QCOMPARE(m_stops, 1);
        a->ask({{QStringLiteral("question"), QStringLiteral("q2")}});
        QVERIFY(!a->lastError().isEmpty());
        QCOMPARE(m_starts, 1);
        // After the game it does not start by itself.
        a->setGameMode(false);
        QCOMPARE(a->state(), Assistant::Sleeping);
        QCOMPARE(m_starts, 1);
    }

    void gameDuringLoadingCancels()
    {
        auto a = makeAssistant();
        m_server->loadingPolls = 1000;
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QCOMPARE(a->state(), Assistant::Loading);
        a->setGameMode(true);
        QCOMPARE(m_stops, 1);
        QTest::qWait(200);
        QCOMPARE(m_server->chatCalls, 0);
        QCOMPARE(a->state(), Assistant::Blocked);
    }

    void videoStopsIt()
    {
        auto a = makeAssistant();
        m_server->loadingPolls = 0;
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
        a->setVideoMode(true);
        QCOMPARE(a->blockReason(), QStringLiteral("video"));
        QCOMPARE(m_stops, 1);
        a->setVideoMode(false);
        QCOMPARE(a->state(), Assistant::Sleeping);
    }

    void lowBatteryBlocks()
    {
        auto a = makeAssistant();
        a->setBatteryPercent(15);
        QCOMPARE(a->state(), Assistant::Blocked);
        QCOMPARE(a->blockReason(), QStringLiteral("battery"));
        a->setCharging(true);
        QCOMPARE(a->state(), Assistant::Sleeping);
        a->setCharging(false);
        a->setBatteryPercent(50);
        QCOMPARE(a->state(), Assistant::Sleeping);
        a->setBatteryPercent(-1);   // unknown battery never blocks
        QCOMPARE(a->state(), Assistant::Sleeping);
    }

    void waitsWhileHot()
    {
        auto a = makeAssistant();
        m_server->loadingPolls = 0;
        a->setCpuTemp(80);
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QTRY_COMPARE_WITH_TIMEOUT(a->blockReason(), QStringLiteral("hot"), 5000);
        QTest::qWait(300);
        QCOMPARE(m_server->chatCalls, 0);
        a->setCpuTemp(60);
        QTRY_COMPARE_WITH_TIMEOUT(m_server->chatCalls, 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(a->state(), Assistant::Ready, 5000);
    }

    void notInstalled()
    {
        auto a = makeAssistant();
        a->setInstalledOverride(false);
        QCOMPARE(a->state(), Assistant::Unavailable);
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QCOMPARE(m_starts, 0);
        QVERIFY(a->lastError().contains(QStringLiteral("konsolos-assistant")));
    }

    void serverErrorIsReported()
    {
        auto a = makeAssistant();
        m_server->loadingPolls = 0;
        m_server->answer = R"({"error":{"message":"context too long"}})";
        a->ask({{QStringLiteral("question"), QStringLiteral("q")}});
        QTRY_VERIFY_WITH_TIMEOUT(a->lastError().contains(QStringLiteral("context too long")), 5000);
        QCOMPARE(a->state(), Assistant::Ready);
    }
};

QTEST_MAIN(AssistantTest)
#include "tst_assistant.moc"
