#include "vtscreen.h"

#include <vterm.h>

#include <cstring>
#include <deque>
#include <utility>
#include <vector>

namespace konsolosterm {

struct VtScreen::Impl {
    VtScreen *owner = nullptr;
    VTerm *vt = nullptr;
    VTermScreen *screen = nullptr;
    VTermState *state = nullptr;
    int rows = 24;
    int cols = 80;
    int scrollbackLimit = 5000;
    std::deque<std::vector<Cell>> scrollback;
    CursorState cursorState;
    bool alt = false;
    bool reverse = false;
    int mouse = 0;
    std::string title;
    std::string titleFragment;
    std::string oscFragment;
    uint64_t gen = 0;
    bool dirty = false;
    Palette pal{};
};

namespace {

uint32_t colorToRgb(const VTermColor &color, const VTermScreen *screen) {
    VTermColor copy = color;
    vterm_screen_convert_color_to_rgb(screen, &copy);
    return (static_cast<uint32_t>(copy.rgb.red) << 16) |
           (static_cast<uint32_t>(copy.rgb.green) << 8) |
           static_cast<uint32_t>(copy.rgb.blue);
}

Cell blankCell(const VtScreen::Palette &palette) {
    Cell cell;
    cell.fg = palette.fg;
    cell.bg = palette.bg;
    return cell;
}

Cell convertCell(const VTermScreenCell &src, const VTermScreen *screen) {
    Cell dst;

    if (src.chars[0] == 0xFFFFFFFFu) {
        dst.width = 0;
    } else {
        dst.width = src.width > 0 ? static_cast<uint8_t>(src.width) : 1;
        int n = 0;
        for (int i = 0; i < VTERM_MAX_CHARS_PER_CELL && n < 4; ++i) {
            const uint32_t ch = src.chars[i];
            if (ch == 0) break;
            if (ch == 0xFFFFFFFFu) continue;
            dst.ch[n++] = ch;
        }
    }

    dst.defaultFg = VTERM_COLOR_IS_DEFAULT_FG(&src.fg);
    dst.defaultBg = VTERM_COLOR_IS_DEFAULT_BG(&src.bg);
    dst.fg = colorToRgb(src.fg, screen);
    dst.bg = colorToRgb(src.bg, screen);
    dst.bold = src.attrs.bold != 0;
    dst.italic = src.attrs.italic != 0;
    dst.underline = src.attrs.underline != 0;
    dst.reverse = src.attrs.reverse != 0;
    dst.strike = src.attrs.strike != 0;
    dst.blink = src.attrs.blink != 0;
    dst.conceal = src.attrs.conceal != 0;
    return dst;
}

void setDefaultColor(VTermColor *color, int flag) {
    vterm_color_indexed(color, 0);
    color->type = static_cast<uint8_t>(color->type | static_cast<uint8_t>(flag));
}

void appendUtf8(std::string &out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

int decodeUtf8(const std::string &text, size_t offset, uint32_t *cp) {
    const unsigned char lead = static_cast<unsigned char>(text[offset]);
    if (lead < 0x80) {
        *cp = lead;
        return 1;
    }

    int extra = 0;
    uint32_t value = 0;
    if ((lead & 0xE0) == 0xC0) {
        extra = 1;
        value = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        extra = 2;
        value = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        extra = 3;
        value = lead & 0x07;
    } else {
        *cp = 0xFFFD;
        return 1;
    }

    if (offset + static_cast<size_t>(extra) >= text.size()) {
        *cp = 0xFFFD;
        return 1;
    }

    for (int i = 1; i <= extra; ++i) {
        const unsigned char cc = static_cast<unsigned char>(text[offset + static_cast<size_t>(i)]);
        if ((cc & 0xC0) != 0x80) {
            *cp = 0xFFFD;
            return 1;
        }
        value = (value << 6) | (cc & 0x3F);
    }

    *cp = value;
    return extra + 1;
}

} // namespace

struct VtScreenCallbacks {
    static int damage(VTermRect rect, void *user) {
        (void)rect;
        static_cast<VtScreen::Impl *>(user)->dirty = true;
        return 1;
    }

    static int moverect(VTermRect dest, VTermRect src, void *user) {
        (void)dest;
        (void)src;
        static_cast<VtScreen::Impl *>(user)->dirty = true;
        return 1;
    }

    static int movecursor(VTermPos pos, VTermPos oldpos, int visible, void *user) {
        (void)oldpos;
        auto *impl = static_cast<VtScreen::Impl *>(user);
        impl->cursorState.row = pos.row;
        impl->cursorState.col = pos.col;
        impl->cursorState.visible = visible != 0;
        impl->dirty = true;
        return 1;
    }

    static int settermprop(VTermProp prop, VTermValue *val, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        switch (prop) {
        case VTERM_PROP_CURSORVISIBLE:
            impl->cursorState.visible = val->boolean != 0;
            impl->dirty = true;
            break;
        case VTERM_PROP_CURSORBLINK:
            impl->cursorState.blink = val->boolean != 0;
            impl->dirty = true;
            break;
        case VTERM_PROP_CURSORSHAPE:
            impl->cursorState.shape = val->number;
            impl->dirty = true;
            break;
        case VTERM_PROP_ALTSCREEN:
            impl->alt = val->boolean != 0;
            impl->dirty = true;
            if (impl->owner->onAltScreen) impl->owner->onAltScreen(impl->alt);
            break;
        case VTERM_PROP_TITLE: {
            const VTermStringFragment &fragment = val->string;
            if (fragment.initial) impl->titleFragment.clear();
            if (fragment.str && fragment.len != 0) impl->titleFragment.append(fragment.str, fragment.len);
            if (fragment.final) {
                impl->title = impl->titleFragment;
                impl->titleFragment.clear();
                if (impl->owner->onTitle) impl->owner->onTitle(impl->title);
            }
            break;
        }
        case VTERM_PROP_REVERSE:
            impl->reverse = val->boolean != 0;
            impl->dirty = true;
            break;
        case VTERM_PROP_MOUSE:
            impl->mouse = val->number;
            impl->dirty = true;
            break;
        default:
            break;
        }
        return 1;
    }

    static int osc(int command, VTermStringFragment fragment, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        if (fragment.initial) impl->oscFragment.clear();
        if (fragment.str && fragment.len != 0) impl->oscFragment.append(fragment.str, fragment.len);
        if (fragment.final) {
            if (impl->owner->onOsc) impl->owner->onOsc(command, impl->oscFragment);
            impl->oscFragment.clear();
        }
        return 1;
    }

    static int bell(void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        if (impl->owner->onBell) impl->owner->onBell();
        return 1;
    }

    static int resize(int rows, int cols, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        impl->rows = rows;
        impl->cols = cols;
        impl->dirty = true;
        return 1;
    }

    static int sb_pushline(int cols, const VTermScreenCell *cells, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        if (impl->scrollbackLimit <= 0) return 1;

        std::vector<Cell> line;
        line.reserve(static_cast<size_t>(cols > 0 ? cols : 0));
        for (int i = 0; i < cols; ++i) line.push_back(convertCell(cells[i], impl->screen));

        impl->scrollback.push_back(std::move(line));
        while (static_cast<int>(impl->scrollback.size()) > impl->scrollbackLimit)
            impl->scrollback.pop_front();
        return 1;
    }

    static int sb_popline(int cols, VTermScreenCell *cells, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        if (impl->scrollback.empty()) return 0;

        std::vector<Cell> line = std::move(impl->scrollback.back());
        impl->scrollback.pop_back();

        for (int i = 0; i < cols; ++i) {
            VTermScreenCell &out = cells[i];
            std::memset(&out, 0, sizeof(out));

            const Cell *src = i < static_cast<int>(line.size())
                                  ? &line[static_cast<size_t>(i)]
                                  : nullptr;
            if (!src) {
                out.chars[0] = 0;
                out.width = 1;
                setDefaultColor(&out.fg, VTERM_COLOR_DEFAULT_FG);
                setDefaultColor(&out.bg, VTERM_COLOR_DEFAULT_BG);
                continue;
            }

            if (src->width == 0) {
                out.chars[0] = 0xFFFFFFFFu;
                out.width = 0;
            } else {
                for (int k = 0; k < 4; ++k) out.chars[k] = src->ch[k];
                out.width = static_cast<char>(src->width != 0 ? src->width : 1);
            }

            out.attrs.bold = src->bold ? 1u : 0u;
            out.attrs.italic = src->italic ? 1u : 0u;
            out.attrs.blink = src->blink ? 1u : 0u;
            out.attrs.reverse = src->reverse ? 1u : 0u;
            out.attrs.conceal = src->conceal ? 1u : 0u;
            out.attrs.strike = src->strike ? 1u : 0u;
            out.attrs.underline = src->underline ? VTERM_UNDERLINE_SINGLE : VTERM_UNDERLINE_OFF;

            if (src->defaultFg) {
                setDefaultColor(&out.fg, VTERM_COLOR_DEFAULT_FG);
            } else {
                vterm_color_rgb(&out.fg,
                                static_cast<uint8_t>((src->fg >> 16) & 0xFF),
                                static_cast<uint8_t>((src->fg >> 8) & 0xFF),
                                static_cast<uint8_t>(src->fg & 0xFF));
            }
            if (src->defaultBg) {
                setDefaultColor(&out.bg, VTERM_COLOR_DEFAULT_BG);
            } else {
                vterm_color_rgb(&out.bg,
                                static_cast<uint8_t>((src->bg >> 16) & 0xFF),
                                static_cast<uint8_t>((src->bg >> 8) & 0xFF),
                                static_cast<uint8_t>(src->bg & 0xFF));
            }
        }

        return 1;
    }

    static int sb_clear(void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        impl->scrollback.clear();
        impl->dirty = true;
        return 1;
    }

    static void output(const char *data, size_t len, void *user) {
        auto *impl = static_cast<VtScreen::Impl *>(user);
        if (impl->owner->onOutput) impl->owner->onOutput(data, len);
    }
};

namespace {

const VTermScreenCallbacks kScreenCallbacks = {
    &VtScreenCallbacks::damage,
    &VtScreenCallbacks::moverect,
    &VtScreenCallbacks::movecursor,
    &VtScreenCallbacks::settermprop,
    &VtScreenCallbacks::bell,
    &VtScreenCallbacks::resize,
    &VtScreenCallbacks::sb_pushline,
    &VtScreenCallbacks::sb_popline,
    &VtScreenCallbacks::sb_clear,
};

const VTermStateFallbacks kStateFallbacks = {
    nullptr,
    nullptr,
    &VtScreenCallbacks::osc,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};

} // namespace

VtScreen::VtScreen(int rows, int cols, int scrollbackLines)
    : m_impl(std::make_unique<Impl>()) {
    Impl &impl = *m_impl;
    impl.owner = this;
    impl.rows = rows > 0 ? rows : 24;
    impl.cols = cols > 0 ? cols : 80;
    impl.scrollbackLimit = scrollbackLines > 0 ? scrollbackLines : 0;
    impl.pal = defaultPalette();

    impl.vt = vterm_new(impl.rows, impl.cols);
    if (!impl.vt) return;

    vterm_set_utf8(impl.vt, 1);
    impl.screen = vterm_obtain_screen(impl.vt);
    impl.state = vterm_obtain_state(impl.vt);

    vterm_screen_enable_altscreen(impl.screen, 1);
    vterm_screen_set_damage_merge(impl.screen, VTERM_DAMAGE_SCROLL);
    vterm_screen_set_callbacks(impl.screen, &kScreenCallbacks, &impl);
    vterm_screen_set_unrecognised_fallbacks(impl.screen, &kStateFallbacks, &impl);
    vterm_output_set_callback(impl.vt, &VtScreenCallbacks::output, &impl);

    setPalette(impl.pal);
    vterm_screen_reset(impl.screen, 1);
    impl.dirty = false;
}

VtScreen::~VtScreen() {
    if (!m_impl || !m_impl->vt) return;
    vterm_output_set_callback(m_impl->vt, nullptr, nullptr);
    vterm_free(m_impl->vt);
    m_impl->vt = nullptr;
    m_impl->screen = nullptr;
    m_impl->state = nullptr;
}

void VtScreen::feed(const char *data, size_t len) {
    if (!m_impl->vt || !m_impl->screen) return;
    if (len != 0) vterm_input_write(m_impl->vt, data, len);
    vterm_screen_flush_damage(m_impl->screen);
    if (m_impl->dirty) {
        m_impl->dirty = false;
        ++m_impl->gen;
        if (onDamage) onDamage();
    }
}

void VtScreen::resize(int rows, int cols) {
    if (!m_impl->vt || !m_impl->screen) return;
    if (rows < 2) rows = 2;
    if (cols < 2) cols = 2;
    if (rows == m_impl->rows && cols == m_impl->cols) return;

    m_impl->rows = rows;
    m_impl->cols = cols;
    vterm_set_size(m_impl->vt, rows, cols);
    vterm_screen_flush_damage(m_impl->screen);
    m_impl->dirty = false;
    ++m_impl->gen;
    if (onDamage) onDamage();
}

int VtScreen::rows() const {
    return m_impl->rows;
}

int VtScreen::cols() const {
    return m_impl->cols;
}

Cell VtScreen::cell(int row, int col) const {
    const Impl &impl = *m_impl;
    if (col < 0 || col >= impl.cols) return blankCell(impl.pal);

    if (row >= 0) {
        if (row >= impl.rows || !impl.screen) return blankCell(impl.pal);
        VTermPos pos{row, col};
        VTermScreenCell source;
        std::memset(&source, 0, sizeof(source));
        if (!vterm_screen_get_cell(impl.screen, pos, &source)) return blankCell(impl.pal);
        return convertCell(source, impl.screen);
    }

    const long index = static_cast<long>(impl.scrollback.size()) + row;
    if (index < 0 || index >= static_cast<long>(impl.scrollback.size())) return blankCell(impl.pal);

    const std::vector<Cell> &line = impl.scrollback[static_cast<size_t>(index)];
    if (col >= static_cast<int>(line.size())) return blankCell(impl.pal);
    return line[static_cast<size_t>(col)];
}

int VtScreen::scrollbackSize() const {
    return static_cast<int>(m_impl->scrollback.size());
}

std::string VtScreen::lineText(int row) const {
    std::string out;
    if (row < -scrollbackSize() || row >= m_impl->rows) return out;

    out.reserve(static_cast<size_t>(m_impl->cols));
    for (int col = 0; col < m_impl->cols; ++col) {
        const Cell value = cell(row, col);
        if (value.width == 0) continue;
        if (value.ch[0] == 0) {
            out.push_back(' ');
            continue;
        }
        for (int k = 0; k < 4 && value.ch[k] != 0; ++k) appendUtf8(out, value.ch[k]);
    }

    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

CursorState VtScreen::cursor() const {
    return m_impl->cursorState;
}

bool VtScreen::altScreen() const {
    return m_impl->alt;
}

bool VtScreen::reverseVideo() const {
    return m_impl->reverse;
}

int VtScreen::mouseMode() const {
    return m_impl->mouse;
}

const std::string &VtScreen::title() const {
    return m_impl->title;
}

uint64_t VtScreen::generation() const {
    return m_impl->gen;
}

void VtScreen::keyChar(uint32_t c, VTermModifier mod) {
    if (m_impl->vt) vterm_keyboard_unichar(m_impl->vt, c, mod);
}

void VtScreen::key(VTermKey key, VTermModifier mod) {
    if (m_impl->vt) vterm_keyboard_key(m_impl->vt, key, mod);
}

void VtScreen::paste(const std::string &utf8) {
    VTerm *vt = m_impl->vt;
    if (!vt) return;

    vterm_keyboard_start_paste(vt);
    size_t offset = 0;
    while (offset < utf8.size()) {
        uint32_t cp = 0;
        const int n = decodeUtf8(utf8, offset, &cp);
        offset += static_cast<size_t>(n > 0 ? n : 1);

        if (cp == '\r') {
            if (offset < utf8.size() && utf8[offset] == '\n') ++offset;
            vterm_keyboard_unichar(vt, '\r', VTERM_MOD_NONE);
        } else if (cp == '\n') {
            vterm_keyboard_unichar(vt, '\r', VTERM_MOD_NONE);
        } else {
            vterm_keyboard_unichar(vt, cp, VTERM_MOD_NONE);
        }
    }
    vterm_keyboard_end_paste(vt);
}

void VtScreen::mouseMove(int row, int col, VTermModifier mod) {
    if (m_impl->vt) vterm_mouse_move(m_impl->vt, row, col, mod);
}

void VtScreen::mouseButton(int button, bool pressed, VTermModifier mod) {
    if (m_impl->vt) vterm_mouse_button(m_impl->vt, button, pressed, mod);
}

VtScreen::Palette VtScreen::defaultPalette() {
    static const uint32_t ansi[16] = {
        0x2A323C, 0xFF7B72, 0x3FB950, 0xF5A524,
        0x58A6FF, 0xD2A8FF, 0x39C5CF, 0xC9D1D9,
        0x6E7681, 0xFFA198, 0x56D364, 0xFFC86B,
        0x79C0FF, 0xE2C5FF, 0x56D4DD, 0xF0F6FC,
    };

    Palette p{};
    for (int i = 0; i < 16; ++i) p.ansi[i] = ansi[i];
    p.fg = 0xD0D7DE;
    p.bg = 0x0D1013;
    return p;
}

void VtScreen::setPalette(const Palette &p) {
    m_impl->pal = p;
    if (!m_impl->vt || !m_impl->screen) return;

    VTermState *state = m_impl->state;
    if (!state) {
        state = vterm_obtain_state(m_impl->vt);
        m_impl->state = state;
    }

    for (int i = 0; i < 16; ++i) {
        VTermColor color;
        vterm_color_rgb(&color,
                        static_cast<uint8_t>((p.ansi[i] >> 16) & 0xFF),
                        static_cast<uint8_t>((p.ansi[i] >> 8) & 0xFF),
                        static_cast<uint8_t>(p.ansi[i] & 0xFF));
        vterm_state_set_palette_color(state, i, &color);
    }

    VTermColor fg;
    VTermColor bg;
    vterm_color_rgb(&fg,
                    static_cast<uint8_t>((p.fg >> 16) & 0xFF),
                    static_cast<uint8_t>((p.fg >> 8) & 0xFF),
                    static_cast<uint8_t>(p.fg & 0xFF));
    vterm_color_rgb(&bg,
                    static_cast<uint8_t>((p.bg >> 16) & 0xFF),
                    static_cast<uint8_t>((p.bg >> 8) & 0xFF),
                    static_cast<uint8_t>(p.bg & 0xFF));
    vterm_screen_set_default_colors(m_impl->screen, &fg, &bg);

    vterm_screen_flush_damage(m_impl->screen);
    m_impl->dirty = false;
    ++m_impl->gen;
    if (onDamage) onDamage();
}

const VtScreen::Palette &VtScreen::palette() const {
    return m_impl->pal;
}

} // namespace konsolosterm
