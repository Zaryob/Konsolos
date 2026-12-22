#include <QtTest>

#include <QDir>
#include <QFontDatabase>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtQml/qqmlextensionplugin.h>

#include "terminalsession.h"
#include "terminaltabs.h"

#ifdef KONSOLOS_TERM_STATIC_PLUGINS
Q_IMPORT_QML_PLUGIN(Konsolos_TerminalPlugin)
Q_IMPORT_QML_PLUGIN(Konsolos_CommonPlugin)
#endif

namespace {

// Returns the text of a screen line through VtScreen.
QString screenRowText(TerminalSession *session, int row)
{
    if (!session)
        return QString();
    return QString::fromStdString(session->screen().lineText(row));
}

void saveImage(const QImage &image, const QString &name)
{
    const QString dir = qEnvironmentVariable("KONSOLOS_SHOT_DIR");
    if (dir.isEmpty() || image.isNull())
        return;
    QDir().mkpath(dir);
    image.save(QDir(dir).filePath(name));
}

} // namespace

class UiTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void terminalContent();
    void appearance();

private:
    QQmlApplicationEngine m_engine;
    QQuickWindow *m_window = nullptr;
    QObject *m_app = nullptr;
};

void UiTest::initTestCase()
{
    const QString fontDir = qEnvironmentVariable("KONSOLOS_TERM_FONT_DIR");
    if (!fontDir.isEmpty()) {
        const QDir dir(fontDir);
        const QStringList files = dir.entryList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files);
        for (const QString &file : files)
            QFontDatabase::addApplicationFont(dir.filePath(file));
    }

    static const char *const qml = R"(
import QtQuick
import Konsolos.Terminal
Window {
    width: 640; height: 456; visible: true
    TerminalApp {
        objectName: "app"
        anchors.fill: parent
        reopenOnLastClose: false
        initialCommand: ["/bin/sh", "-c", "printf '\\033[32mpi@konsolos\\033[0m:\\033[34m~\\033[0m $ ls\\n\\033[1;34mbelgeler\\033[0m  notlar.txt\\n'; sleep 30"]
    }
}
)";

    m_engine.loadData(QByteArray(qml));
    QVERIFY(!m_engine.rootObjects().isEmpty());

    m_window = qobject_cast<QQuickWindow *>(m_engine.rootObjects().constFirst());
    QVERIFY(m_window);
    QVERIFY(QTest::qWaitForWindowExposed(m_window));

    m_app = m_window->findChild<QObject *>(QStringLiteral("app"));
    QVERIFY(m_app);
}

void UiTest::terminalContent()
{
    auto *tabs = qobject_cast<TerminalTabs *>(m_app->property("tabs").value<QObject *>());
    QVERIFY(tabs);
    QTRY_COMPARE_WITH_TIMEOUT(tabs->count(), 1, 5000);

    TerminalSession *session = tabs->currentSession();
    QVERIFY(session);
    QTRY_VERIFY_WITH_TIMEOUT(screenRowText(session, 1).contains(QStringLiteral("belgeler")), 15000);

    QObject *view = m_app->findChild<QObject *>(QStringLiteral("terminalView"));
    QVERIFY(view);
    if (QFontDatabase::families().contains(QStringLiteral("JetBrains Mono"))) {
        QTRY_COMPARE_WITH_TIMEOUT(view->property("gridColumns").toInt(), 80, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(view->property("gridRows").toInt(), 21, 5000);
    }

    const QImage image = m_window->grabWindow();
    QVERIFY(!image.isNull());
    saveImage(image, QStringLiteral("terminal.png"));
}

void UiTest::appearance()
{
    QVERIFY(QMetaObject::invokeMethod(m_app, "openMenu"));
    QTRY_VERIFY_WITH_TIMEOUT(m_app->property("menuOpen").toBool(), 5000);
    QTest::qWait(300);

    QImage image = m_window->grabWindow();
    QVERIFY(!image.isNull());
    saveImage(image, QStringLiteral("appearance.png"));
    QVERIFY(m_app->property("menuOpen").toBool());

    QVariant closed;
    QVERIFY(QMetaObject::invokeMethod(m_app, "back", Q_RETURN_ARG(QVariant, closed)));
    QVERIFY(closed.toBool());
    QVERIFY(!m_app->property("menuOpen").toBool());
}

QTEST_MAIN(UiTest)
#include "ui_test.moc"
