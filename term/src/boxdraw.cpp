#include "boxdraw.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace konsolosterm {
namespace {

struct LineEntry {
    uint16_t ch;
    uint8_t up;
    uint8_t down;
    uint8_t left;
    uint8_t right;
};

// 0 = none, 1 = thin, 2 = thick, 3 = double
const LineEntry kLines[] = {
    {0x2500, 0, 0, 1, 1}, {0x2501, 0, 0, 2, 2},
    {0x2502, 1, 1, 0, 0}, {0x2503, 2, 2, 0, 0},
    {0x2504, 0, 0, 1, 1}, {0x2505, 0, 0, 2, 2},
    {0x2506, 1, 1, 0, 0}, {0x2507, 2, 2, 0, 0},
    {0x2508, 0, 0, 1, 1}, {0x2509, 0, 0, 2, 2},
    {0x250A, 1, 1, 0, 0}, {0x250B, 2, 2, 0, 0},
    {0x250C, 0, 1, 0, 1}, {0x250D, 0, 1, 0, 2},
    {0x250E, 0, 2, 0, 1}, {0x250F, 0, 2, 0, 2},
    {0x2510, 0, 1, 1, 0}, {0x2511, 0, 1, 2, 0},
    {0x2512, 0, 2, 1, 0}, {0x2513, 0, 2, 2, 0},
    {0x2514, 1, 0, 0, 1}, {0x2515, 1, 0, 0, 2},
    {0x2516, 2, 0, 0, 1}, {0x2517, 2, 0, 0, 2},
    {0x2518, 1, 0, 1, 0}, {0x2519, 1, 0, 2, 0},
    {0x251A, 2, 0, 1, 0}, {0x251B, 2, 0, 2, 0},
    {0x251C, 1, 1, 0, 1}, {0x251D, 1, 1, 0, 2},
    {0x251E, 2, 1, 0, 1}, {0x251F, 1, 2, 0, 1},
    {0x2520, 2, 2, 0, 1}, {0x2521, 1, 2, 0, 2},
    {0x2522, 2, 1, 0, 2}, {0x2523, 2, 2, 0, 2},
    {0x2524, 1, 1, 1, 0}, {0x2525, 1, 1, 2, 0},
    {0x2526, 2, 1, 1, 0}, {0x2527, 1, 2, 1, 0},
    {0x2528, 2, 2, 1, 0}, {0x2529, 1, 2, 2, 0},
    {0x252A, 2, 1, 2, 0}, {0x252B, 2, 2, 2, 0},
    {0x252C, 0, 1, 1, 1}, {0x252D, 0, 1, 2, 1},
    {0x252E, 0, 1, 1, 2}, {0x252F, 0, 1, 2, 2},
    {0x2530, 0, 2, 1, 1}, {0x2531, 0, 2, 2, 1},
    {0x2532, 0, 2, 1, 2}, {0x2533, 0, 2, 2, 2},
    {0x2534, 1, 0, 1, 1}, {0x2535, 1, 0, 2, 1},
    {0x2536, 1, 0, 1, 2}, {0x2537, 1, 0, 2, 2},
    {0x2538, 2, 0, 1, 1}, {0x2539, 2, 0, 2, 1},
    {0x253A, 2, 0, 1, 2}, {0x253B, 2, 0, 2, 2},
    {0x253C, 1, 1, 1, 1}, {0x253D, 1, 1, 2, 1},
    {0x253E, 1, 1, 1, 2}, {0x253F, 1, 1, 2, 2},
    {0x2540, 2, 1, 1, 1}, {0x2541, 1, 2, 1, 1},
    {0x2542, 2, 2, 1, 1}, {0x2543, 2, 1, 1, 1},
    {0x2544, 2, 1, 1, 1}, {0x2545, 1, 2, 1, 1},
    {0x2546, 1, 2, 1, 1}, {0x2547, 1, 1, 2, 2},
    {0x2548, 1, 1, 2, 2}, {0x2549, 2, 2, 1, 1},
    {0x254A, 2, 2, 1, 1}, {0x254B, 2, 2, 2, 2},
    {0x254C, 0, 0, 1, 1}, {0x254D, 0, 0, 2, 2},
    {0x254E, 1, 1, 0, 0}, {0x254F, 2, 2, 0, 0},
    {0x2550, 0, 0, 3, 3}, {0x2551, 3, 3, 0, 0},
    {0x2552, 0, 1, 0, 3}, {0x2553, 0, 3, 0, 1},
    {0x2554, 0, 3, 0, 3}, {0x2555, 0, 1, 3, 0},
    {0x2556, 0, 3, 1, 0}, {0x2557, 0, 3, 3, 0},
    {0x2558, 1, 0, 0, 3}, {0x2559, 3, 0, 0, 1},
    {0x255A, 3, 0, 0, 3}, {0x255B, 1, 0, 3, 0},
    {0x255C, 3, 0, 1, 0}, {0x255D, 3, 0, 3, 0},
    {0x255E, 1, 1, 0, 3}, {0x255F, 3, 3, 0, 1},
    {0x2560, 3, 3, 0, 3}, {0x2561, 1, 1, 3, 0},
    {0x2562, 3, 3, 1, 0}, {0x2563, 3, 3, 3, 0},
    {0x2564, 0, 1, 3, 3}, {0x2565, 0, 3, 1, 1},
    {0x2566, 0, 3, 3, 3}, {0x2567, 1, 0, 3, 3},
    {0x2568, 3, 0, 1, 1}, {0x2569, 3, 0, 3, 3},
    {0x256A, 1, 1, 3, 3}, {0x256B, 3, 3, 1, 1},
    {0x256C, 3, 3, 3, 3},
    {0x256D, 0, 1, 0, 1}, {0x256E, 0, 1, 1, 0},
    {0x256F, 1, 0, 1, 0}, {0x2570, 1, 0, 0, 1},
    {0x2574, 0, 0, 1, 0}, {0x2575, 1, 0, 0, 0},
    {0x2576, 0, 0, 0, 1}, {0x2577, 0, 1, 0, 0},
    {0x2578, 0, 0, 2, 0}, {0x2579, 2, 0, 0, 0},
    {0x257A, 0, 0, 0, 2}, {0x257B, 0, 2, 0, 0},
    {0x257C, 0, 0, 1, 2}, {0x257D, 1, 2, 0, 0},
    {0x257E, 0, 0, 2, 1}, {0x257F, 2, 1, 0, 0},
};

void paintBar(QPainter *p, bool vertical, int from, int to, int pos, int thickness, const QColor &color)
{
    if (vertical)
        p->fillRect(QRect(pos, from, thickness, to - from), color);
    else
        p->fillRect(QRect(from, pos, to - from, thickness), color);
}

void drawArm(QPainter *p, bool vertical, int cross, int from, int to, int weight,
             int light, const QColor &color)
{
    if (weight == 0 || to <= from)
        return;
    if (weight == 3) {
        const int total = light * 3;
        const int first = cross - total / 2;
        paintBar(p, vertical, from, to, first, light, color);
        paintBar(p, vertical, from, to, first + light * 2, light, color);
        return;
    }
    const int thickness = (weight == 2) ? light * 2 : light;
    paintBar(p, vertical, from, to, cross - thickness / 2, thickness, color);
}

void drawLines(QPainter *p, const QRectF &cell, const LineEntry &entry, const QColor &color)
{
    const int xl = static_cast<int>(std::lround(cell.x()));
    const int xr = static_cast<int>(std::lround(cell.right()));
    const int yt = static_cast<int>(std::lround(cell.y()));
    const int yb = static_cast<int>(std::lround(cell.bottom()));
    const int cx = xl + (xr - xl) / 2;
    const int cy = yt + (yb - yt) / 2;
    const int light = std::max(1, static_cast<int>(std::lround((xr - xl) / 8.0)));

    const int vWeight = std::max<int>(entry.up, entry.down);
    const int hWeight = std::max<int>(entry.left, entry.right);
    const int vThick = (vWeight == 3) ? light * 3 : (vWeight == 2 ? light * 2 : light);
    const int hThick = (hWeight == 3) ? light * 3 : (hWeight == 2 ? light * 2 : light);
    const int extendV = std::max(1, hThick) / 2;
    const int extendH = std::max(1, vThick) / 2;

    if (entry.up && entry.down)
        drawArm(p, true, cx, yt, yb, vWeight, light, color);
    else if (entry.up)
        drawArm(p, true, cx, yt, cy + extendV, vWeight, light, color);
    else if (entry.down)
        drawArm(p, true, cx, cy - extendV, yb, vWeight, light, color);

    if (entry.left && entry.right)
        drawArm(p, false, cy, xl, xr, hWeight, light, color);
    else if (entry.left)
        drawArm(p, false, cy, xl, cx + extendH, hWeight, light, color);
    else if (entry.right)
        drawArm(p, false, cy, cx - extendH, xr, hWeight, light, color);
}

void drawBlock(QPainter *p, const QRectF &cell, uint32_t ch, const QColor &color)
{
    const int xl = static_cast<int>(std::lround(cell.x()));
    const int xr = static_cast<int>(std::lround(cell.right()));
    const int yt = static_cast<int>(std::lround(cell.y()));
    const int yb = static_cast<int>(std::lround(cell.bottom()));

    const qreal w = xr - xl;
    const qreal h = yb - yt;

    const auto px = [xl, w](qreal f) { return static_cast<int>(std::lround(xl + w * f)); };
    const auto py = [yt, h](qreal f) { return static_cast<int>(std::lround(yt + h * f)); };
    const auto part = [p, px, py, &color](qreal fx, qreal fy, qreal fw, qreal fh) {
        const int x0 = px(fx);
        const int x1 = px(fx + fw);
        const int y0 = py(fy);
        const int y1 = py(fy + fh);
        if (x1 > x0 && y1 > y0)
            p->fillRect(QRect(x0, y0, x1 - x0, y1 - y0), color);
    };
    const auto shade = [p, xl, yt, xr, yb, &color](qreal alpha) {
        QColor faded = color;
        faded.setAlphaF(alpha);
        p->fillRect(QRect(xl, yt, xr - xl, yb - yt), faded);
    };

    switch (ch) {
    case 0x2580: part(0, 0, 1, 0.5); break;
    case 0x2581: part(0, 7.0 / 8, 1, 1.0 / 8); break;
    case 0x2582: part(0, 6.0 / 8, 1, 2.0 / 8); break;
    case 0x2583: part(0, 5.0 / 8, 1, 3.0 / 8); break;
    case 0x2584: part(0, 4.0 / 8, 1, 4.0 / 8); break;
    case 0x2585: part(0, 3.0 / 8, 1, 5.0 / 8); break;
    case 0x2586: part(0, 2.0 / 8, 1, 6.0 / 8); break;
    case 0x2587: part(0, 1.0 / 8, 1, 7.0 / 8); break;
    case 0x2588: part(0, 0, 1, 1); break;
    case 0x2589: part(0, 0, 7.0 / 8, 1); break;
    case 0x258A: part(0, 0, 6.0 / 8, 1); break;
    case 0x258B: part(0, 0, 5.0 / 8, 1); break;
    case 0x258C: part(0, 0, 4.0 / 8, 1); break;
    case 0x258D: part(0, 0, 3.0 / 8, 1); break;
    case 0x258E: part(0, 0, 2.0 / 8, 1); break;
    case 0x258F: part(0, 0, 1.0 / 8, 1); break;
    case 0x2590: part(0.5, 0, 0.5, 1); break;
    case 0x2591: shade(0.25); break;
    case 0x2592: shade(0.5); break;
    case 0x2593: shade(0.75); break;
    case 0x2594: part(0, 0, 1, 1.0 / 8); break;
    case 0x2595: part(7.0 / 8, 0, 1.0 / 8, 1); break;
    case 0x2596: part(0, 0.5, 0.5, 0.5); break;
    case 0x2597: part(0.5, 0.5, 0.5, 0.5); break;
    case 0x2598: part(0, 0, 0.5, 0.5); break;
    case 0x2599: part(0, 0, 1, 1); break;
    case 0x259A: part(0, 0, 0.5, 0.5); part(0.5, 0.5, 0.5, 0.5); break;
    case 0x259B: part(0, 0, 1, 0.5); part(0, 0.5, 0.5, 0.5); break;
    case 0x259C: part(0, 0, 1, 0.5); part(0.5, 0.5, 0.5, 0.5); break;
    case 0x259D: part(0.5, 0, 0.5, 0.5); break;
    case 0x259E: part(0.5, 0, 0.5, 0.5); part(0, 0.5, 0.5, 0.5); break;
    case 0x259F: part(0, 0.5, 1, 0.5); part(0.5, 0, 0.5, 0.5); break;
    default: break;
    }
}

bool findLine(uint32_t ch, LineEntry *out)
{
    for (const LineEntry &entry : kLines) {
        if (entry.ch == ch) {
            *out = entry;
            return true;
        }
    }
    return false;
}

} // namespace

bool drawBoxChar(QPainter *p, const QRectF &cell, uint32_t ch, const QColor &color)
{
    if (p == nullptr)
        return false;

    if (ch >= 0x2580 && ch <= 0x259F) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, false);
        p->setPen(Qt::NoPen);
        drawBlock(p, cell, ch, color);
        p->restore();
        return true;
    }

    LineEntry entry{};
    if (!findLine(ch, &entry))
        return false;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, false);
    p->setPen(Qt::NoPen);
    drawLines(p, cell, entry, color);
    p->restore();
    return true;
}

} // namespace konsolosterm
