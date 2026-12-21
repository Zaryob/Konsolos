#ifndef KONSOLOSTERM_BOXDRAW_H
#define KONSOLOSTERM_BOXDRAW_H

#include <QColor>
#include <QRectF>

#include <cstdint>

class QPainter;

namespace konsolosterm {

// Kutu çizimi (U+2500-U+257F) ve blok (U+2580-U+259F) karakterlerini çizer.
// Karakter desteklenmiyorsa false döner; çağıran metni kendisi çizer.
bool drawBoxChar(QPainter *p, const QRectF &cell, uint32_t ch, const QColor &color);

} // namespace konsolosterm

#endif
