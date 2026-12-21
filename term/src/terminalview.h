#ifndef KONSOLOSTERM_TERMINALVIEW_H
#define KONSOLOSTERM_TERMINALVIEW_H

#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QPoint>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QString>
#include <QtQml/qqmlregistration.h>

class TerminalSession;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPainter;
class QTimer;
class QWheelEvent;

class TerminalView : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(TerminalSession *session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY fontChanged)
    Q_PROPERTY(int lineHeight READ lineHeight WRITE setLineHeight NOTIFY fontChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor cursorColor READ cursorColor WRITE setCursorColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor cursorTextColor READ cursorTextColor WRITE setCursorTextColor NOTIFY colorsChanged)
    Q_PROPERTY(QString cursorStyle READ cursorStyle WRITE setCursorStyle NOTIFY cursorStyleChanged)
    Q_PROPERTY(qreal cellWidth READ cellWidth NOTIFY fontChanged)
    Q_PROPERTY(int gridColumns READ gridColumns NOTIFY gridChanged)
    Q_PROPERTY(int gridRows READ gridRows NOTIFY gridChanged)
    Q_PROPERTY(int scrollOffset READ scrollOffset WRITE setScrollOffset NOTIFY scrollChanged)
    Q_PROPERTY(int scrollbackSize READ scrollbackSize NOTIFY scrollChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    // Kabuk bu bayrağa bakarak A/B/L/R tuşlarını uygulamaya mı göndereceğine karar verir.
    Q_PROPERTY(bool acceptsText READ acceptsText WRITE setAcceptsText NOTIFY acceptsTextChanged)

public:
    explicit TerminalView(QQuickItem *parent = nullptr);

    TerminalSession *session() const { return m_session; }
    void setSession(TerminalSession *session);

    QFont font() const { return m_font; }
    void setFont(const QFont &font);

    int lineHeight() const { return m_lineHeight; }
    void setLineHeight(int lineHeight);

    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor &color);

    QColor cursorColor() const { return m_cursorColor; }
    void setCursorColor(const QColor &color);

    QColor cursorTextColor() const;
    void setCursorTextColor(const QColor &color);

    QString cursorStyle() const { return m_cursorStyle; }
    void setCursorStyle(const QString &style);

    qreal cellWidth() const;
    int gridColumns() const { return m_gridColumns; }
    int gridRows() const { return m_gridRows; }
    int scrollOffset() const { return m_scrollOffset; }
    void setScrollOffset(int offset);
    int scrollbackSize() const;

    bool hasSelection() const { return m_selActive; }
    Q_INVOKABLE QString selectedText() const;
    Q_INVOKABLE void clearSelection();

    bool acceptsText() const { return m_acceptsText; }
    void setAcceptsText(bool acceptsText)
    {
        if (m_acceptsText == acceptsText)
            return;
        m_acceptsText = acceptsText;
        emit acceptsTextChanged();
    }

    Q_INVOKABLE void scrollLines(int delta);
    Q_INVOKABLE void pasteClipboard();

    void paint(QPainter *painter) override;

signals:
    void sessionChanged();
    void fontChanged();
    void colorsChanged();
    void cursorStyleChanged();
    void gridChanged();
    void scrollChanged();
    void selectionChanged();
    void acceptsTextChanged();
    void copied(const QString &text);
    void tapped();
    void keyboardUsed();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    bool gridValid() const;
    void updateGrid();
    void onScreenChanged();
    void onAltScreenChanged();
    QPoint cellAt(const QPointF &position) const;
    void beginSelection(const QPoint &cell);
    void extendSelection(const QPoint &cell);
    void normalizeSelection(int *line0, int *col0, int *line1, int *col1) const;
    void paintSelection(QPainter *painter, int rows, int cols, qreal cw, qreal lh) const;

    TerminalSession *m_session = nullptr;
    QFont m_font;
    QColor m_backgroundColor{0x0D, 0x10, 0x13};
    QColor m_cursorColor{0xF5, 0xA5, 0x24};
    QColor m_cursorTextColor{0x0D, 0x10, 0x13};
    QString m_cursorStyle;
    int m_lineHeight = 17;
    int m_gridColumns = 0;
    int m_gridRows = 0;
    int m_scrollOffset = 0;
    int m_lastScrollback = 0;
    bool m_dragging = false;
    qreal m_lastDragY = 0.0;
    qreal m_dragDistance = 0.0;
    bool m_cursorTextExplicit = false;
    bool m_acceptsText = true;

    QTimer *m_holdTimer = nullptr;
    QElapsedTimer m_pressElapsed;
    QPointF m_pressPos;
    QPoint m_pressCell;
    bool m_pressMoved = false;
    bool m_holdSelection = false;
    bool m_selActive = false;
    int m_selStartLine = 0;
    int m_selStartCol = 0;
    int m_selEndLine = 0;
    int m_selEndCol = 0;
};

#endif
