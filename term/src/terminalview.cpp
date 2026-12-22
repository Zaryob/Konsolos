#include "terminalview.h"

#include "boxdraw.h"
#include "terminalsession.h"

#include <QClipboard>
#include <QFocusEvent>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <vector>

using konsolosterm::Cell;
using konsolosterm::CursorState;
using konsolosterm::VtScreen;

#if defined(Q_OS_MACOS)
constexpr Qt::KeyboardModifier kPlatformCtrl = Qt::MetaModifier;
#else
constexpr Qt::KeyboardModifier kPlatformCtrl = Qt::ControlModifier;
#endif

namespace {

struct CellPaint {
    QColor fg;
    QColor bg;
    bool fill = false;
};

// Converts a 0xRRGGBB value to an opaque QColor
QColor resolvedColor(uint32_t value)
{
    return QColor::fromRgb(QRgb(0xFF000000u | value));
}

CellPaint resolveCell(const Cell &cell, const VtScreen::Palette &pal, bool screenReverse,
                      const QColor &fallbackBg)
{
    const QColor fg = resolvedColor(cell.defaultFg ? pal.fg : cell.fg);
    const QColor bg = resolvedColor(cell.defaultBg ? pal.bg : cell.bg);

    CellPaint out;
    if (cell.reverse != screenReverse) {
        out.fg = bg;
        out.bg = fg;
        out.fill = true;
    } else {
        out.fg = fg;
        out.bg = bg;
        out.fill = !cell.defaultBg;
    }
    if (cell.conceal)
        out.fg = out.fill ? out.bg : fallbackBg;
    return out;
}

QString cellText(const Cell &cell)
{
    QString text;
    for (int i = 0; i < 4 && cell.ch[i] != 0; ++i)
        text.append(QString::fromUcs4(reinterpret_cast<const char32_t *>(&cell.ch[i]), 1));
    return text;
}

void fillRun(QPainter *p, int fromCol, int toCol, int row, qreal cw, qreal lh, const QColor &color)
{
    const int x0 = static_cast<int>(std::lround(fromCol * cw));
    const int x1 = static_cast<int>(std::lround(toCol * cw));
    const int y0 = static_cast<int>(std::lround(row * lh));
    const int y1 = static_cast<int>(std::lround((row + 1) * lh));
    if (x1 > x0 && y1 > y0)
        p->fillRect(QRect(x0, y0, x1 - x0, y1 - y0), color);
}

void drawDecorations(QPainter *p, const Cell &cell, int col, int row, qreal cw, qreal lh,
                     qreal baseline, const QColor &fg)
{
    if (!cell.underline && !cell.strike)
        return;
    const int width = cell.width >= 2 ? 2 : 1;
    const int x0 = static_cast<int>(std::lround(col * cw));
    const int x1 = static_cast<int>(std::lround((col + width) * cw));
    if (x1 <= x0)
        return;
    if (cell.underline)
        p->fillRect(QRect(x0, static_cast<int>(baseline) + 2, x1 - x0, 1), fg);
    if (cell.strike)
        p->fillRect(QRect(x0, static_cast<int>(std::lround(row * lh + lh / 2.0)), x1 - x0, 1), fg);
}

VTermModifier toVTermModifier(Qt::KeyboardModifiers mods)
{
    int value = VTERM_MOD_NONE;
    if (mods.testFlag(Qt::ShiftModifier))
        value |= VTERM_MOD_SHIFT;
    if (mods.testFlag(Qt::ControlModifier))
        value |= VTERM_MOD_CTRL;
    if (mods.testFlag(Qt::AltModifier))
        value |= VTERM_MOD_ALT;
    return static_cast<VTermModifier>(value);
}

int mouseButtonNumber(Qt::MouseButton button)
{
    switch (button) {
    case Qt::LeftButton:
        return 1;
    case Qt::MiddleButton:
        return 2;
    case Qt::RightButton:
        return 3;
    default:
        return 0;
    }
}

} // namespace

TerminalView::TerminalView(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    m_font.setFamily(QStringLiteral("JetBrains Mono"));
    m_font.setPixelSize(13);

    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    setAcceptTouchEvents(false);
    setFlag(QQuickItem::ItemAcceptsInputMethod, false);
    setActiveFocusOnTab(true);
    setOpaquePainting(true);
    setAntialiasing(false);

    m_holdTimer = new QTimer(this);
    m_holdTimer->setSingleShot(true);
    m_holdTimer->setInterval(450);
    connect(m_holdTimer, &QTimer::timeout, this, [this]() {
        if (!m_dragging || m_pressMoved)
            return;
        beginSelection(m_pressCell);
    });

    updateGrid();
}

void TerminalView::setSession(TerminalSession *session)
{
    if (m_session == session)
        return;

    if (m_session != nullptr)
        disconnect(m_session, nullptr, this, nullptr);

    m_session = session;
    m_scrollOffset = 0;
    m_lastScrollback = 0;
    m_dragging = false;
    m_holdSelection = false;
    if (m_holdTimer)
        m_holdTimer->stop();
    if (m_selActive) {
        m_selActive = false;
        emit selectionChanged();
    }

    if (m_session != nullptr) {
        connect(m_session, &TerminalSession::screenChanged, this, &TerminalView::onScreenChanged);
        connect(m_session, &TerminalSession::sizeChanged, this, [this] { update(); });
        connect(m_session, &TerminalSession::altScreenChanged, this, &TerminalView::onAltScreenChanged);
        connect(m_session, &QObject::destroyed, this, [this] {
            m_session = nullptr;
            m_scrollOffset = 0;
            m_lastScrollback = 0;
            emit sessionChanged();
            emit scrollChanged();
            update();
        });
        m_lastScrollback = m_session->scrollbackSize();
        // Only a valid grid may resize the session.
        if (gridValid())
            m_session->resize(m_gridRows, m_gridColumns);
    }

    emit sessionChanged();
    emit scrollChanged();
    update();
}

void TerminalView::setFont(const QFont &font)
{
    if (m_font == font)
        return;
    m_font = font;
    updateGrid();
    emit fontChanged();
    update();
}

void TerminalView::setLineHeight(int lineHeight)
{
    const int value = std::max(1, lineHeight);
    if (m_lineHeight == value)
        return;
    m_lineHeight = value;
    updateGrid();
    emit fontChanged();
    update();
}

void TerminalView::setBackgroundColor(const QColor &color)
{
    if (m_backgroundColor == color)
        return;
    m_backgroundColor = color;
    emit colorsChanged();
    update();
}

void TerminalView::setCursorColor(const QColor &color)
{
    if (m_cursorColor == color)
        return;
    m_cursorColor = color;
    emit colorsChanged();
    update();
}

QColor TerminalView::cursorTextColor() const
{
    if (m_cursorTextExplicit)
        return m_cursorTextColor;
    if (m_session != nullptr)
        return resolvedColor(m_session->screen().palette().bg);
    return m_cursorTextColor;
}

void TerminalView::setCursorTextColor(const QColor &color)
{
    if (m_cursorTextExplicit && m_cursorTextColor == color)
        return;
    m_cursorTextColor = color;
    m_cursorTextExplicit = true;
    emit colorsChanged();
    update();
}

void TerminalView::setCursorStyle(const QString &style)
{
    if (m_cursorStyle == style)
        return;
    m_cursorStyle = style;
    emit cursorStyleChanged();
    update();
}

qreal TerminalView::cellWidth() const
{
    const qreal width = QFontMetricsF(m_font).horizontalAdvance(QLatin1Char('M'));
    return width > 0.0 ? width : 1.0;
}

int TerminalView::scrollbackSize() const
{
    if (m_session == nullptr)
        return 0;
    if (m_session->altScreen())
        return 0;
    return m_session->scrollbackSize();
}

void TerminalView::setScrollOffset(int offset)
{
    const int next = qBound(0, offset, scrollbackSize());
    if (next == m_scrollOffset)
        return;
    m_scrollOffset = next;
    emit scrollChanged();
    update();
}

void TerminalView::scrollLines(int delta)
{
    setScrollOffset(m_scrollOffset + delta);
}

void TerminalView::pasteClipboard()
{
    if (m_session == nullptr)
        return;
    const QString text = QGuiApplication::clipboard()->text();
    if (text.isEmpty())
        return;
    m_session->paste(text);
}

bool TerminalView::gridValid() const
{
    // A grid needs at least 4 columns and 2 rows of space.
    return width() >= 4.0 * cellWidth() && height() >= 2.0 * static_cast<qreal>(m_lineHeight);
}

void TerminalView::updateGrid()
{
    if (!gridValid()) {
        // Report an empty grid and leave the session untouched.
        if (m_gridColumns != 0 || m_gridRows != 0) {
            m_gridColumns = 0;
            m_gridRows = 0;
            emit gridChanged();
        }
        return;
    }

    const qreal cw = cellWidth();
    const qreal lh = std::max(1, m_lineHeight);
    const int columns = std::max(2, cw > 0.0 ? static_cast<int>(width() / cw) : 2);
    const int rows = std::max(2, static_cast<int>(height() / lh));

    if (columns == m_gridColumns && rows == m_gridRows)
        return;

    m_gridColumns = columns;
    m_gridRows = rows;
    emit gridChanged();

    if (m_session != nullptr)
        m_session->resize(m_gridRows, m_gridColumns);
}

void TerminalView::onScreenChanged()
{
    if (m_session == nullptr) {
        update();
        return;
    }

    const int raw = m_session->scrollbackSize();
    const int added = raw - m_lastScrollback;
    m_lastScrollback = raw;

    bool changed = added != 0;
    if (added > 0 && m_scrollOffset > 0) {
        const int limit = m_session->altScreen() ? 0 : raw;
        const int next = std::min(m_scrollOffset + added, limit);
        if (next != m_scrollOffset) {
            m_scrollOffset = next;
            changed = true;
        }
    }
    if (changed)
        emit scrollChanged();
    update();
}

void TerminalView::onAltScreenChanged()
{
    if (m_session != nullptr)
        m_lastScrollback = m_session->scrollbackSize();
    if (m_scrollOffset != 0) {
        m_scrollOffset = 0;
        emit scrollChanged();
    }
    update();
}

QPoint TerminalView::cellAt(const QPointF &position) const
{
    const qreal cw = cellWidth();
    const int col = qBound(0, static_cast<int>(position.x() / cw), std::max(0, m_gridColumns - 1));
    const int row = qBound(0, static_cast<int>(position.y() / m_lineHeight), std::max(0, m_gridRows - 1));
    return QPoint(col, row);
}

void TerminalView::beginSelection(const QPoint &cell)
{
    m_holdSelection = true;
    m_selActive = true;
    m_selStartLine = cell.y() - m_scrollOffset;
    m_selStartCol = cell.x();
    m_selEndLine = m_selStartLine;
    m_selEndCol = m_selStartCol;
    emit selectionChanged();
    update();
}

void TerminalView::extendSelection(const QPoint &cell)
{
    const int line = cell.y() - m_scrollOffset;
    const int col = cell.x();
    if (line == m_selEndLine && col == m_selEndCol)
        return;
    m_selEndLine = line;
    m_selEndCol = col;
    emit selectionChanged();
    update();
}

void TerminalView::normalizeSelection(int *line0, int *col0, int *line1, int *col1) const
{
    *line0 = m_selStartLine;
    *col0 = m_selStartCol;
    *line1 = m_selEndLine;
    *col1 = m_selEndCol;
    if (*line1 < *line0 || (*line1 == *line0 && *col1 < *col0)) {
        std::swap(*line0, *line1);
        std::swap(*col0, *col1);
    }
}

QString TerminalView::selectedText() const
{
    if (!m_selActive || m_session == nullptr)
        return QString();

    int l0 = 0;
    int c0 = 0;
    int l1 = 0;
    int c1 = 0;
    normalizeSelection(&l0, &c0, &l1, &c1);

    const VtScreen &screen = m_session->screen();
    const int cols = screen.cols();
    if (cols <= 0)
        return QString();

    QStringList lines;
    for (int line = l0; line <= l1; ++line) {
        const int first = (line == l0) ? std::max(0, c0) : 0;
        const int last = (line == l1) ? std::min(c1, cols - 1) : cols - 1;

        QString text;
        for (int col = first; col <= last; ++col) {
            const Cell cell = screen.cell(line, col);
            if (cell.width == 0)
                continue;
            if (cell.ch[0] == 0)
                text.append(QLatin1Char(' '));
            else
                text.append(cellText(cell));
        }
        while (text.endsWith(QLatin1Char(' ')))
            text.chop(1);
        lines.append(text);
    }
    return lines.join(QLatin1Char('\n'));
}

void TerminalView::clearSelection()
{
    if (!m_selActive)
        return;
    m_selActive = false;
    m_holdSelection = false;
    emit selectionChanged();
    update();
}

void TerminalView::paintSelection(QPainter *painter, int rows, int cols, qreal cw, qreal lh) const
{
    if (!m_selActive)
        return;

    int l0 = 0;
    int c0 = 0;
    int l1 = 0;
    int c1 = 0;
    normalizeSelection(&l0, &c0, &l1, &c1);

    QColor color = m_cursorColor;
    color.setAlphaF(0.35);

    for (int r = 0; r < rows; ++r) {
        const int line = r - m_scrollOffset;
        if (line < l0 || line > l1)
            continue;
        const int first = (line == l0) ? std::max(0, c0) : 0;
        const int last = (line == l1) ? std::min(c1, cols - 1) : cols - 1;
        if (first > last)
            continue;
        fillRun(painter, first, last + 1, r, cw, lh, color);
    }
}

void TerminalView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    updateGrid();
}

void TerminalView::focusInEvent(QFocusEvent *event)
{
    QQuickItem::focusInEvent(event);
    update();
}

void TerminalView::focusOutEvent(QFocusEvent *event)
{
    QQuickItem::focusOutEvent(event);
    update();
}

void TerminalView::paint(QPainter *painter)
{
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    if (m_session == nullptr) {
        painter->fillRect(boundingRect(), m_backgroundColor);
        return;
    }

    const VtScreen &screen = m_session->screen();
    const VtScreen::Palette pal = screen.palette();
    const QColor background = resolvedColor(pal.bg);
    painter->fillRect(boundingRect(), background);

    const bool screenReverse = screen.reverseVideo();

    const int cols = std::min(m_gridColumns, screen.cols());
    const int rows = std::min(m_gridRows, screen.rows());
    if (cols <= 0 || rows <= 0)
        return;

    const qreal cw = cellWidth();
    const qreal lh = m_lineHeight;

    std::vector<Cell> cells(static_cast<size_t>(rows) * static_cast<size_t>(cols));
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
            cells[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)] =
                screen.cell(r - m_scrollOffset, c);

    const auto at = [&cells, cols](int r, int c) -> const Cell & {
        return cells[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)];
    };

    // Backgrounds
    for (int r = 0; r < rows; ++r) {
        int runStart = -1;
        QColor runColor;
        for (int c = 0; c < cols; ++c) {
            const CellPaint cp = resolveCell(at(r, c), pal, screenReverse, background);
            if (cp.fill) {
                if (runStart < 0) {
                    runStart = c;
                    runColor = cp.bg;
                } else if (runColor != cp.bg) {
                    fillRun(painter, runStart, c, r, cw, lh, runColor);
                    runStart = c;
                    runColor = cp.bg;
                }
            } else if (runStart >= 0) {
                fillRun(painter, runStart, c, r, cw, lh, runColor);
                runStart = -1;
            }
        }
        if (runStart >= 0)
            fillRun(painter, runStart, cols, r, cw, lh, runColor);
    }

    paintSelection(painter, rows, cols, cw, lh);

    QFont fonts[4] = {m_font, m_font, m_font, m_font};
    fonts[1].setBold(true);
    fonts[2].setItalic(true);
    fonts[3].setBold(true);
    fonts[3].setItalic(true);

    const QFontMetricsF metrics(m_font);
    const qreal baseOffset =
        std::round((lh - (metrics.ascent() + metrics.descent())) / 2.0 + metrics.ascent());

    // Text
    for (int r = 0; r < rows; ++r) {
        const qreal baseline = std::round(r * lh + baseOffset);
        int c = 0;
        while (c < cols) {
            const Cell &cell = at(r, c);
            if (cell.width == 0) {
                ++c;
                continue;
            }

            const CellPaint cp = resolveCell(cell, pal, screenReverse, background);
            const int fontIndex = (cell.bold ? 1 : 0) | (cell.italic ? 2 : 0);
            const bool blank = cell.ch[0] == 0 || cell.ch[0] == ' ';

            if (!blank && cell.ch[0] >= 0x21 && cell.ch[0] <= 0x7E) {
                char buffer[128];
                int length = 0;
                int end = c;
                while (end < cols && length < static_cast<int>(sizeof(buffer))) {
                    const Cell &next = at(r, end);
                    if (next.width != 1 || next.ch[0] < 0x21 || next.ch[0] > 0x7E)
                        break;
                    if (next.bold != cell.bold || next.italic != cell.italic)
                        break;
                    if (resolveCell(next, pal, screenReverse, background).fg != cp.fg)
                        break;
                    buffer[length++] = static_cast<char>(next.ch[0]);
                    ++end;
                }
                painter->setFont(fonts[fontIndex]);
                painter->setPen(cp.fg);
                painter->drawText(QPointF(std::round(c * cw), baseline),
                                  QString::fromLatin1(buffer, length));
                for (int i = c; i < end; ++i)
                    drawDecorations(painter, at(r, i), i, r, cw, lh, baseline, cp.fg);
                c = end;
                continue;
            }

            if (!blank) {
                const int span = cell.width >= 2 ? 2 : 1;
                const int x0 = static_cast<int>(std::lround(c * cw));
                const int x1 = static_cast<int>(std::lround((c + span) * cw));
                const int y0 = static_cast<int>(std::lround(r * lh));
                const int y1 = static_cast<int>(std::lround((r + 1) * lh));
                const QRectF rect(x0, y0, x1 - x0, y1 - y0);
                if (!konsolosterm::drawBoxChar(painter, rect, cell.ch[0], cp.fg)) {
                    painter->setFont(fonts[fontIndex]);
                    painter->setPen(cp.fg);
                    painter->drawText(QPointF(std::round(c * cw), baseline), cellText(cell));
                }
            }
            drawDecorations(painter, cell, c, r, cw, lh, baseline, cp.fg);
            ++c;
        }
    }

    // Cursor
    if (m_scrollOffset == 0 && m_session->isRunning()) {
        const CursorState cur = screen.cursor();
        if (cur.visible && cur.row >= 0 && cur.row < rows && cur.col >= 0 && cur.col < cols) {
            int shape = cur.shape;
            if (m_cursorStyle == QLatin1String("block"))
                shape = 1;
            else if (m_cursorStyle == QLatin1String("underline"))
                shape = 2;
            else if (m_cursorStyle == QLatin1String("bar"))
                shape = 3;

            const Cell &cell = at(cur.row, cur.col);
            const int span = cell.width >= 2 ? 2 : 1;
            const int x0 = static_cast<int>(std::lround(cur.col * cw));
            const int x1 = static_cast<int>(std::lround((cur.col + span) * cw));
            const int y0 = static_cast<int>(std::lround(cur.row * lh));
            const int y1 = static_cast<int>(std::lround((cur.row + 1) * lh));
            const int w = std::max(1, x1 - x0);
            const int h = std::max(1, y1 - y0);

            const QColor cursorText =
                m_cursorTextExplicit ? m_cursorTextColor : background;

            if (shape == 1) {
                if (hasActiveFocus()) {
                    painter->fillRect(QRect(x0, y0, w, h), m_cursorColor);
                    if (cell.ch[0] != 0 && cell.ch[0] != ' ') {
                        const int fontIndex = (cell.bold ? 1 : 0) | (cell.italic ? 2 : 0);
                        painter->setFont(fonts[fontIndex]);
                        painter->setPen(cursorText);
                        painter->drawText(QPointF(x0, std::round(cur.row * lh + baseOffset)),
                                          cellText(cell));
                    }
                } else {
                    painter->setPen(QPen(m_cursorColor, 1));
                    painter->setBrush(Qt::NoBrush);
                    painter->drawRect(QRect(x0, y0, w - 1, h - 1));
                }
            } else if (shape == 2) {
                painter->fillRect(QRect(x0, y0 + h - 2, w, 2), m_cursorColor);
            } else if (shape == 3) {
                painter->fillRect(QRect(x0, y0, 2, h), m_cursorColor);
            }
        }
    }
}

void TerminalView::keyPressEvent(QKeyEvent *event)
{
    emit keyboardUsed();
    if (m_selActive)
        clearSelection();

    if (m_session == nullptr) {
        event->ignore();
        return;
    }

    const Qt::KeyboardModifiers mods = event->modifiers();
    const bool shift = mods.testFlag(Qt::ShiftModifier);
    const bool ctrl = mods.testFlag(kPlatformCtrl);
    const int key = event->key();

    if (key == Qt::Key_PageUp) {
        if (ctrl) {
            event->ignore();
            return;
        }
        if (shift) {
            scrollLines(std::max(1, m_gridRows - 1));
            event->accept();
            return;
        }
    }
    if (key == Qt::Key_PageDown) {
        if (ctrl) {
            event->ignore();
            return;
        }
        if (shift) {
            scrollLines(-std::max(1, m_gridRows - 1));
            event->accept();
            return;
        }
    }
    if (shift && key == Qt::Key_Home) {
        setScrollOffset(scrollbackSize());
        event->accept();
        return;
    }
    if (shift && key == Qt::Key_End) {
        setScrollOffset(0);
        event->accept();
        return;
    }
    if (ctrl && shift && key == Qt::Key_V) {
        pasteClipboard();
        event->accept();
        return;
    }
    if (ctrl && shift && (key == Qt::Key_T || key == Qt::Key_S || key == Qt::Key_W)) {
        event->ignore();
        return;
    }

    if (m_session->sendKey(key, static_cast<int>(mods), event->text())) {
        if (m_scrollOffset != 0)
            setScrollOffset(0);
        event->accept();
        return;
    }
    event->ignore();
}

void TerminalView::keyReleaseEvent(QKeyEvent *event)
{
    if (m_session != nullptr) {
        event->accept();
        return;
    }
    event->ignore();
}

void TerminalView::mousePressEvent(QMouseEvent *event)
{
    if (m_session == nullptr) {
        event->ignore();
        return;
    }

    VtScreen &screen = m_session->screen();
    const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);

    if (screen.mouseMode() != 0 && !shift) {
        const QPoint cell = cellAt(event->position());
        const VTermModifier mod = toVTermModifier(event->modifiers());
        screen.mouseMove(cell.y(), cell.x(), mod);
        const int button = mouseButtonNumber(event->button());
        if (button != 0) {
            screen.mouseButton(button, true, mod);
            event->accept();
            return;
        }
        event->ignore();
        return;
    }

    if (event->button() == Qt::LeftButton) {
        forceActiveFocus();
        m_dragging = true;
        m_lastDragY = event->position().y();
        m_dragDistance = 0.0;
        m_pressPos = event->position();
        m_pressCell = cellAt(event->position());
        m_pressMoved = false;
        m_holdSelection = false;
        m_pressElapsed.restart();
        m_holdTimer->start();
        event->accept();
        return;
    }
    event->ignore();
}

void TerminalView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_session == nullptr) {
        event->ignore();
        return;
    }

    m_holdTimer->stop();

    VtScreen &screen = m_session->screen();
    const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);

    if (screen.mouseMode() != 0 && !shift) {
        const int button = mouseButtonNumber(event->button());
        if (button != 0) {
            const QPoint cell = cellAt(event->position());
            const VTermModifier mod = toVTermModifier(event->modifiers());
            screen.mouseMove(cell.y(), cell.x(), mod);
            screen.mouseButton(button, false, mod);
            event->accept();
            return;
        }
        event->ignore();
        return;
    }

    if (event->button() == Qt::LeftButton) {
        const bool wasHolding = m_holdSelection;
        m_holdSelection = false;
        m_dragging = false;
        m_dragDistance = 0.0;

        if (wasHolding) {
            const QString text = selectedText();
            if (!text.isEmpty())
                QGuiApplication::clipboard()->setText(text);
            emit copied(text);
            event->accept();
            return;
        }

        if (!m_pressMoved && m_pressElapsed.elapsed() < 450) {
            forceActiveFocus();
            clearSelection();
            emit tapped();
        }
        event->accept();
        return;
    }
    event->ignore();
}

void TerminalView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_session == nullptr) {
        event->ignore();
        return;
    }

    if (m_holdSelection) {
        extendSelection(cellAt(event->position()));
        event->accept();
        return;
    }

    VtScreen &screen = m_session->screen();
    const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);

    if (screen.mouseMode() != 0 && !shift && event->buttons() != Qt::NoButton) {
        const QPoint cell = cellAt(event->position());
        screen.mouseMove(cell.y(), cell.x(), toVTermModifier(event->modifiers()));
        event->accept();
        return;
    }

    if (m_dragging) {
        if (!m_pressMoved) {
            const QPointF delta = event->position() - m_pressPos;
            if (qAbs(delta.x()) > 8.0 || qAbs(delta.y()) > 8.0) {
                m_pressMoved = true;
                m_holdTimer->stop();
            }
        }

        if (m_pressMoved) {
            const qreal lh = std::max(1, m_lineHeight);
            m_dragDistance += event->position().y() - m_lastDragY;
            m_lastDragY = event->position().y();
            while (m_dragDistance >= lh) {
                m_dragDistance -= lh;
                scrollLines(1);
            }
            while (m_dragDistance <= -lh) {
                m_dragDistance += lh;
                scrollLines(-1);
            }
        } else {
            m_lastDragY = event->position().y();
        }
        event->accept();
        return;
    }
    event->ignore();
}

void TerminalView::wheelEvent(QWheelEvent *event)
{
    if (m_session == nullptr || m_holdSelection) {
        event->accept();
        return;
    }

    const int steps = event->angleDelta().y() / 120;
    if (steps == 0) {
        event->ignore();
        return;
    }

    VtScreen &screen = m_session->screen();
    const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);
    const int count = std::abs(steps);

    if (screen.mouseMode() != 0 && !shift) {
        const int button = steps > 0 ? 4 : 5;
        const VTermModifier mod = toVTermModifier(event->modifiers());
        for (int i = 0; i < count; ++i) {
            screen.mouseButton(button, true, mod);
            screen.mouseButton(button, false, mod);
        }
        event->accept();
        return;
    }

    if (screen.altScreen()) {
        const VTermKey key = steps > 0 ? VTERM_KEY_UP : VTERM_KEY_DOWN;
        for (int i = 0; i < 3 * count; ++i)
            screen.key(key, VTERM_MOD_NONE);
        event->accept();
        return;
    }

    scrollLines(steps * 3);
    event->accept();
}
