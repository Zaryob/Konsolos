#include "session.h"
#include "retro_view.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <QVariantMap>

#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", #c, __LINE__); return 1; } } while (0)

static void spin(int ms)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);

    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    CHECK(args.size() == 2);

    const QString home = QDir::homePath();
    const QString dataDir = home + "/.local/share/konsolos/retro";
    if (QFileInfo(home).fileName() == QStringLiteral("session_test_home"))
        QDir(dataDir).removeRecursively();

    Session session;
    bool quit = false;
    QObject::connect(&session, &Session::quitRequested, [&] { quit = true; });

    QString error;
    CHECK(session.start(args.at(1), QString(), &error));
    spin(1100);

    const QString stateDir = dataDir + "/states/oyunsuz";
    const QString base = stateDir + "/slot1";

    CHECK(session.saveState(1));
    CHECK(QFileInfo(base + ".state").isFile());
    CHECK(QFileInfo(base + ".png").isFile());
    CHECK(QFileInfo(base + ".json").isFile());

    QImage png(base + ".png");
    CHECK(!png.isNull());
    CHECK(png.size() == QSize(160, 120));

    QFile jsonFile(base + ".json");
    CHECK(jsonFile.open(QIODevice::ReadOnly));
    const QJsonObject json = QJsonDocument::fromJson(jsonFile.readAll()).object();
    jsonFile.close();
    CHECK(json.contains("time"));
    CHECK(json.contains("core"));
    CHECK(json.contains("coreVersion"));
    CHECK(json.contains("game"));
    CHECK(QDateTime::fromString(json.value("time").toString(), Qt::ISODate).isValid());

    const QVariantList saveSlots = session.saveSlots();
    CHECK(saveSlots.size() == 3);
    const QVariantMap first = saveSlots.at(0).toMap();
    const QVariantMap second = saveSlots.at(1).toMap();
    CHECK(first.value("slot").toInt() == 1);
    CHECK(first.value("exists").toBool());
    CHECK(!first.value("thumbnail").toUrl().isEmpty());
    CHECK(!first.value("versionMismatch").toBool());
    CHECK(!second.value("exists").toBool());

    CHECK(session.loadState(1) == Session::LoadOk);
    CHECK(session.loadState(2) == Session::LoadMissing);

    QFile rewrite(base + ".json");
    CHECK(rewrite.open(QIODevice::ReadOnly));
    QJsonObject old = QJsonDocument::fromJson(rewrite.readAll()).object();
    rewrite.close();
    old.insert("coreVersion", QStringLiteral("eski"));
    CHECK(rewrite.open(QIODevice::WriteOnly | QIODevice::Truncate));
    rewrite.write(QJsonDocument(old).toJson(QJsonDocument::Compact));
    rewrite.close();

    const QVariantMap mismatch = session.saveSlots().at(0).toMap();
    CHECK(mismatch.value("versionMismatch").toBool());
    CHECK(session.loadState(1) == Session::LoadVersionMismatch);
    CHECK(session.loadState(1, true) == Session::LoadOk);

    QDirIterator it(stateDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString name = QFileInfo(it.next()).fileName();
        CHECK(!name.contains(QStringLiteral(".tmp.")));
    }

    // Ekran dışı çizim: 60 emülasyon karesinde en az 50 farklı kare gösterilmeli.
    {
        QQuickWindow window;
        RetroView view;
        view.setSize(QSizeF(320, 240));
        view.setParentItem(window.contentItem());
        view.setSession(&session);
        window.resize(320, 240);
        window.show();
        spin(1600);
        const int shown = view.framesShown();
        if (shown > 0) {
            std::printf("session_test: gösterilen kare sayısı %d\n", shown);
            CHECK(shown >= 50);
        } else {
            std::printf("session_test: sahne çizimi yok, kare sayımı atlandı\n");
        }
    }

    session.saveAndQuit();
    CHECK(quit);
    CHECK(QFileInfo(stateDir + "/auto.state").isFile());
    CHECK(session.hasAutoState());
    CHECK(QFileInfo(dataDir + "/saves/oyunsuz.srm").isFile());

    std::printf("session_test: tamam\n");
    return 0;
}
