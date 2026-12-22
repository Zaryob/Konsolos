#ifndef KONSOLOSTERM_BOXDRAW_H
#define KONSOLOSTERM_BOXDRAW_H

#include <QColor>
#include <QRectF>

#include <cstdint>

class QPainter;

namespace konsolosterm {

// Draws box drawing (U+2500-U+257F) and block (U+2580-U+259F) characters.
// Returns false for an unsupported character; the caller then draws the text itself.
bool drawBoxChar(QPainter *p, const QRectF &cell, uint32_t ch, const QColor &color);

} // namespace konsolosterm

#endif
