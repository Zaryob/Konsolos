#include <QtTest/QtTest>

#include <QClipboard>
#include <QColor>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQuickItem>
#include <QQuickWindow>

#include <string>

#include "boxdraw.h"
#include "terminalsession.h"
#include "terminalview.h"

namespace {

QColor pixelAt(const QImage &image, qreal x, qreal y)
{
    const qreal dpr = image.devicePixelRatio() > 0.0 ? image.devicePixelRatio() : 1.0;
    const int px = qBound(0, static_cast<int>(x * dpr), image.width() - 1);
    const int py = qBound(0, static_cast<int>(y * dpr), image.height() - 1);
    return image.pixelColor(px, py);
}

bool colorNear(const QColor &a, const QColor &b, int tolerance = 8)
{
    return qAbs(a.red() - b.red()) <= tolerance
        && qAbs(a.green() - b.green()) <= tolerance
        && qAbs(a.blue() - b.blue()) <= tolerance;
}

} // namespace

class ViewTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void grid();
    void rendering();
    void scrolling();
    void boxDraw();
    void cursorStyles();
    void themeSwitch();
    void selection();
};

void ViewTest::initTestCase()
{
    const QByteArray directory = qgetenv("KONSOLOS_TERM_FONT_DIR");
    if (directory.isEmpty())
        return;
    const QDir fontDir(QString::fromLocal8Bit(directory));
    const QStringList files = fontDir.entryList({QStringLiteral("*.ttf")}, QDir::Files);
    for (const QString &file : files)
        QFontDatabase::addApplicationFont(fontDir.absoluteFilePath(file));
}

void ViewTest::grid()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));
    window.show();

    QTRY_COMPARE(view->gridRows(), 24);
    QCOMPARE(view->gridColumns(), static_cast<int>(624.0 / view->cellWidth()));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("sleep 2")});
    view->setSession(session);
    QVERIFY(session->start());

    QTRY_COMPARE(session->rows(), view->gridRows());
    QTRY_COMPARE(session->columns(), view->gridColumns());
}

void ViewTest::rendering()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("printf '\\033[41m   \\033[0m\\033[32mYESIL\\033[0m\\n'; sleep 5")});
    view->setSession(session);
    window.show();
    QVERIFY(session->start());

    QTRY_VERIFY_WITH_TIMEOUT(session->screen().lineText(0).find("YESIL") != std::string::npos, 5000);

    const QImage image = window.grabWindow();
    QVERIFY(!image.isNull());

    const qreal cw = view->cellWidth();
    const qreal lh = view->lineHeight();
    const konsolosterm::VtScreen::Palette pal = session->screen().palette();
    const QColor red = QColor::fromRgb(pal.ansi[1]);
    const QColor green = QColor::fromRgb(pal.ansi[2]);

    // The background of cell (0,1) must be red
    const QColor background = pixelAt(image, cw * 1.5, lh * 0.5);
    QVERIFY2(colorNear(background, red), qPrintable(background.name()));
    QVERIFY(background.red() > background.green());
    QVERIFY(background.red() > background.blue());

    // There must be a green text pixel in cells (0,3..7)
    bool greenFound = false;
    const int x0 = static_cast<int>(3 * cw);
    const int x1 = static_cast<int>(8 * cw);
    const int y1 = static_cast<int>(lh);
    for (int y = 0; y < y1 && !greenFound; ++y) {
        for (int x = x0; x < x1 && !greenFound; ++x) {
            const QColor pixel = pixelAt(image, x + 0.5, y + 0.5);
            if (pixel.green() > pixel.red() + 20 && pixel.green() > pixel.blue() + 20)
                greenFound = true;
        }
    }
    QVERIFY2(greenFound, "no green text pixel found");
    QVERIFY(green.green() > green.red());

    // The far right of row 0 must have the default background colour
    const QColor farRight = pixelAt(image, 610.0, lh * 0.5);
    QVERIFY2(colorNear(farRight, view->backgroundColor()), qPrintable(farRight.name()));

    // The block cursor must be drawn again with focus
    view->forceActiveFocus();
    window.requestActivate();
    QTRY_VERIFY_WITH_TIMEOUT(view->hasActiveFocus(), 2000);

    const QImage focused = window.grabWindow();
    const QColor cursor = pixelAt(focused, cw * 0.5, lh * 1.5);
    QVERIFY2(colorNear(cursor, view->cursorColor()), qPrintable(cursor.name()));
}

void ViewTest::scrolling()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("i=0; while [ $i -lt 60 ]; do echo satir$i; i=$((i+1)); done; sleep 5")});
    view->setSession(session);
    window.show();
    QVERIFY(session->start());

    QTRY_VERIFY_WITH_TIMEOUT(view->scrollbackSize() > 30, 10000);

    view->scrollLines(5);
    QCOMPARE(view->scrollOffset(), 5);
    view->scrollLines(-100);
    QCOMPARE(view->scrollOffset(), 0);
    view->scrollLines(100000);
    QCOMPARE(view->scrollOffset(), view->scrollbackSize());
}

void ViewTest::boxDraw()
{
    QImage image(8, 17, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    QPainter painter(&image);
    QVERIFY(konsolosterm::drawBoxChar(&painter, QRectF(0, 0, 8, 17), 0x2502, Qt::white));
    QVERIFY(!konsolosterm::drawBoxChar(&painter, QRectF(0, 0, 8, 17), 'A', Qt::white));
    painter.end();

    bool top = false;
    bool bottom = false;
    for (int x = 0; x < image.width(); ++x) {
        if (qAlpha(image.pixel(x, 0)) > 0)
            top = true;
        if (qAlpha(image.pixel(x, image.height() - 1)) > 0)
            bottom = true;
    }
    QVERIFY(top);
    QVERIFY(bottom);
}

void ViewTest::cursorStyles()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("sleep 3")});
    view->setSession(session);
    window.show();
    QVERIFY(session->start());

    view->setCursorStyle(QStringLiteral("bar"));
    QCOMPARE(view->cursorStyle(), QStringLiteral("bar"));

    QTest::qWait(100);
    const QImage image = window.grabWindow();
    QVERIFY(!image.isNull());

    const qreal cw = view->cellWidth();
    const qreal lh = view->lineHeight();
    const QColor cursorColor = view->cursorColor();

    // Line cursor: filled at the left edge of the cell
    const QColor left = pixelAt(image, 0.5, lh * 0.5);
    QVERIFY2(colorNear(left, cursorColor), qPrintable(left.name()));

    // The centre of the cell must not have the cursor's colour
    const QColor centre = pixelAt(image, cw * 0.5, lh * 0.5);
    QVERIFY2(!colorNear(centre, cursorColor), qPrintable(centre.name()));
}

void ViewTest::themeSwitch()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("sleep 3")});
    view->setSession(session);
    window.show();
    QVERIFY(session->start());

    QTest::qWait(100);
    session->setTheme(QStringLiteral("paper"));
    QTest::qWait(100);

    const QImage image = window.grabWindow();
    QVERIFY(!image.isNull());

    const qreal lh = view->lineHeight();
    const QColor farRight = pixelAt(image, 610.0, lh * 0.5);
    QVERIFY2(colorNear(farRight, QColor(0xEC, 0xE9, 0xE0)), qPrintable(farRight.name()));
}

void ViewTest::selection()
{
    QQuickWindow window;
    window.resize(640, 416);

    auto *view = new TerminalView(window.contentItem());
    view->setSize(QSizeF(624, 408));

    auto *session = new TerminalSession(&window);
    session->setCommand({QStringLiteral("/bin/sh"), QStringLiteral("-c"),
                         QStringLiteral("printf 'secilecek metin\\n'; sleep 5")});
    view->setSession(session);
    window.show();
    QVERIFY(session->start());

    QTRY_VERIFY_WITH_TIMEOUT(session->screen().lineText(0).find("secilecek") != std::string::npos,
                             5000);

    QGuiApplication::clipboard()->clear();

    const qreal cw = view->cellWidth();
    const qreal lh = view->lineHeight();
    const QPoint start(static_cast<int>(cw * 0.5), static_cast<int>(lh * 0.5));
    const QPoint finish(static_cast<int>(cw * 8.5), static_cast<int>(lh * 0.5));

    QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::qWait(600);
    QTest::mouseMove(&window, finish);
    QTest::qWait(50);
    QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, finish);

    QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("secilecek"));
    QVERIFY(view->hasSelection());

    // A key press clears the selection
    QTest::keyClick(&window, Qt::Key_Shift);
    QVERIFY(!view->hasSelection());
}

QTEST_MAIN(ViewTest)
#include "view_test.moc"
