#ifndef KONSOLOSTERM_VTSCREEN_H
#define KONSOLOSTERM_VTSCREEN_H

#include <vterm_keycodes.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

struct VTerm;
struct VTermScreen;

namespace konsolosterm {

struct VtScreenCallbacks;

struct Cell {
    uint32_t ch[4] = {0, 0, 0, 0};
    uint32_t fg = 0;
    uint32_t bg = 0;
    uint8_t width = 1;
    bool defaultFg = true;
    bool defaultBg = true;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool reverse = false;
    bool strike = false;
    bool blink = false;
    bool conceal = false;
};

struct CursorState {
    int row = 0;
    int col = 0;
    bool visible = true;
    bool blink = true;
    int shape = 1;
};

class VtScreen {
public:
    struct Palette {
        uint32_t ansi[16];
        uint32_t fg;
        uint32_t bg;
    };

    VtScreen(int rows, int cols, int scrollbackLines = 5000);
    ~VtScreen();
    VtScreen(const VtScreen &) = delete;
    VtScreen &operator=(const VtScreen &) = delete;

    void feed(const char *data, size_t len);
    void resize(int rows, int cols);
    int rows() const;
    int cols() const;

    Cell cell(int row, int col) const;
    int scrollbackSize() const;
    std::string lineText(int row) const;

    CursorState cursor() const;
    bool altScreen() const;
    bool reverseVideo() const;
    int mouseMode() const;
    const std::string &title() const;
    uint64_t generation() const;

    void keyChar(uint32_t c, VTermModifier mod);
    void key(VTermKey key, VTermModifier mod);
    void paste(const std::string &utf8);
    void mouseMove(int row, int col, VTermModifier mod);
    void mouseButton(int button, bool pressed, VTermModifier mod);

    static Palette defaultPalette();
    void setPalette(const Palette &p);
    const Palette &palette() const;

    std::function<void(const char *, size_t)> onOutput;
    std::function<void()> onDamage;
    std::function<void(const std::string &)> onTitle;
    std::function<void(int command, const std::string &payload)> onOsc;
    std::function<void()> onBell;
    std::function<void(bool)> onAltScreen;

private:
    struct Impl;
    friend struct VtScreenCallbacks;
    std::unique_ptr<Impl> m_impl;
};

} // namespace konsolosterm

#endif
