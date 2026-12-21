#include "ptyprocess.h"
#include "testutil.h"
#include "vtscreen.h"

#include <chrono>
#include <poll.h>
#include <string>

using namespace konsolosterm;

namespace {

void feed(VtScreen &screen, const std::string &data) {
    screen.feed(data.data(), data.size());
}

struct PumpResult {
    bool eof = false;
    bool exited = false;
    int status = -1;
};

PumpResult pump(Pty &pty, VtScreen &screen, int timeoutMs = 5000) {
    PumpResult result;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);

    while ((!result.eof || !result.exited) && std::chrono::steady_clock::now() < deadline) {
        pollfd pfd{};
        pfd.fd = pty.fd();
        pfd.events = POLLIN;

        const int ready = ::poll(&pfd, 1, 50);
        if (ready > 0) {
            char buffer[4096];
            const long readCount = pty.read(buffer, sizeof(buffer));
            if (readCount > 0) screen.feed(buffer, static_cast<size_t>(readCount));
            else if (readCount < 0) result.eof = true;
        }

        int status = 0;
        if (!result.exited && pty.reap(&status)) {
            result.exited = true;
            result.status = status;
        }
    }

    return result;
}

void testPtyEcho() {
    Pty pty;
    std::string error;
    const bool started = pty.start({"/bin/sh", "-c", "printf '\\033[31mkirmizi\\033[0m tamam\\n'"},
                                   24, 80, {}, "", &error);
    CHECK(started);
    if (!started) return;

    VtScreen screen(24, 80);
    const PumpResult result = pump(pty, screen);

    CHECK(result.eof);
    CHECK(result.exited);
    CHECK_EQ(result.status, 0);
    CHECK_EQ(screen.lineText(0), std::string("kirmizi tamam"));

    const Cell first = screen.cell(0, 0);
    CHECK_EQ(first.fg, 0xFF7B72u);
    CHECK(!first.defaultFg);
    CHECK(screen.cell(0, 8).defaultFg);
}

void testResize() {
    Pty pty;
    std::string error;
    const bool started = pty.start({"/bin/sh", "-c", "sleep 0.3; stty size"},
                                   24, 80, {}, "", &error);
    CHECK(started);
    if (!started) return;

    VtScreen screen(24, 80);
    pty.resize(30, 100);
    screen.resize(30, 100);

    const PumpResult result = pump(pty, screen);
    CHECK(result.eof);
    CHECK(result.exited);
    CHECK_EQ(screen.lineText(0), std::string("30 100"));
}

void testColors() {
    VtScreen screen(24, 80);
    feed(screen, "\033[38;2;1;2;3mA\033[48;5;196mB");

    CHECK_EQ(screen.cell(0, 0).fg, 0x010203u);
    CHECK_EQ(screen.cell(0, 1).bg, 0xFF0000u);
}

void testAttributes() {
    VtScreen screen(24, 80);
    feed(screen, "\033[1;4;7mX");

    const Cell value = screen.cell(0, 0);
    CHECK(value.bold);
    CHECK(value.underline);
    CHECK(value.reverse);
}

void testWideChar() {
    VtScreen screen(24, 80);
    feed(screen, "界a");

    CHECK_EQ(int(screen.cell(0, 0).width), 2);
    CHECK_EQ(int(screen.cell(0, 1).width), 0);
    CHECK_EQ(screen.cell(0, 2).ch[0], uint32_t('a'));
    CHECK_EQ(screen.lineText(0), std::string("界a"));
}

void testAltScreen() {
    VtScreen screen(24, 80);

    feed(screen, "ana\r\n");
    feed(screen, "\033[?1049h\033[2J\033[Halt");
    CHECK(screen.altScreen());
    CHECK_EQ(screen.lineText(0), std::string("alt"));

    feed(screen, "\033[?1049l");
    CHECK(!screen.altScreen());
    CHECK_EQ(screen.lineText(0), std::string("ana"));
}

void testScrollback() {
    std::string input;
    for (int i = 0; i < 30; ++i) input += "satir " + std::to_string(i) + "\r\n";

    VtScreen screen(5, 20, 100);
    feed(screen, input);
    CHECK_EQ(screen.scrollbackSize(), 26);
    CHECK_EQ(screen.lineText(-1), std::string("satir 25"));
    CHECK_EQ(screen.lineText(-26), std::string("satir 0"));
    CHECK_EQ(screen.lineText(0), std::string("satir 26"));

    VtScreen capped(5, 20, 10);
    feed(capped, input);
    CHECK_EQ(capped.scrollbackSize(), 10);

    VtScreen standard(5, 20);
    feed(standard, input);
    CHECK_EQ(standard.scrollbackSize(), 26);
}

void testResizeKeepsContent() {
    VtScreen screen(5, 20);
    feed(screen, "abc");
    screen.resize(10, 40);

    CHECK_EQ(screen.rows(), 10);
    CHECK_EQ(screen.cols(), 40);

    bool found = false;
    for (int row = -screen.scrollbackSize(); row < screen.rows(); ++row) {
        if (screen.lineText(row).find("abc") != std::string::npos) {
            found = true;
            break;
        }
    }
    CHECK(found);
}

void testTitle() {
    VtScreen screen(24, 80);
    std::string received;

    screen.onTitle = [&received](const std::string &title) { received = title; };

    feed(screen, "\033]0;merhaba\007");
    CHECK_EQ(screen.title(), std::string("merhaba"));
    CHECK_EQ(received, std::string("merhaba"));

    feed(screen, "\033]2;ikinci\033\\");
    CHECK_EQ(screen.title(), std::string("ikinci"));
    CHECK_EQ(received, std::string("ikinci"));
}

void testOscFallback() {
    VtScreen screen(24, 80);
    int calls = 0;
    int command = -1;
    std::string payload;

    screen.onOsc = [&calls, &command, &payload](int cmd, const std::string &data) {
        ++calls;
        command = cmd;
        payload = data;
    };

    feed(screen, "\033]7;file://konsolos/home/pi/proje%20x\007");
    CHECK_EQ(calls, 1);
    CHECK_EQ(command, 7);
    CHECK_EQ(payload, std::string("file://konsolos/home/pi/proje%20x"));

    feed(screen, "\033]133;D;2\033\\");
    CHECK_EQ(calls, 2);
    CHECK_EQ(command, 133);
    CHECK_EQ(payload, std::string("D;2"));

    feed(screen, "\033]0;baslik\007");
    CHECK_EQ(calls, 2);
    CHECK_EQ(screen.title(), std::string("baslik"));
}

void testKeyboard() {
    VtScreen screen(24, 80);
    std::string output;
    screen.onOutput = [&output](const char *data, size_t len) { output.append(data, len); };

    screen.key(VTERM_KEY_UP, VTERM_MOD_NONE);
    CHECK_EQ(output, std::string("\033[A"));
    output.clear();

    screen.keyChar('c', VTERM_MOD_CTRL);
    CHECK_EQ(output, std::string("\x03", 1));
    output.clear();

    screen.key(VTERM_KEY_ENTER, VTERM_MOD_NONE);
    CHECK_EQ(output, std::string("\r"));
    output.clear();

    screen.keyChar('x', VTERM_MOD_ALT);
    CHECK_EQ(output, std::string("\033x"));
    output.clear();

    feed(screen, "\033[?1h");
    screen.key(VTERM_KEY_UP, VTERM_MOD_NONE);
    CHECK_EQ(output, std::string("\033OA"));
}

void testBracketedPaste() {
    VtScreen screen(24, 80);
    std::string output;
    screen.onOutput = [&output](const char *data, size_t len) { output.append(data, len); };

    screen.paste("ab");
    CHECK_EQ(output, std::string("ab"));
    output.clear();

    feed(screen, "\033[?2004h");
    screen.paste("a\nb");
    CHECK_EQ(output, std::string("\033[200~a\rb\033[201~"));
}

void testCursor() {
    VtScreen screen(24, 80);

    feed(screen, "\033[3;5H");
    CHECK_EQ(screen.cursor().row, 2);
    CHECK_EQ(screen.cursor().col, 4);

    feed(screen, "\033[?25l");
    CHECK(!screen.cursor().visible);
}

void testFullRedrawProgram() {
    Pty pty;
    std::string error;
    const bool started = pty.start({"/bin/sh", "-c",
            "printf '\\033[?1049h\\033[2J\\033[1;1HUST'; sleep 0.2; printf '\\033[?1049l'"},
            24, 80, {}, "", &error);
    CHECK(started);
    if (!started) return;

    VtScreen screen(24, 80);
    bool sawAlt = false;
    screen.onAltScreen = [&sawAlt](bool on) {
        if (on) sawAlt = true;
    };

    const PumpResult result = pump(pty, screen);
    CHECK(result.eof);
    CHECK(result.exited);
    CHECK(sawAlt);
    CHECK(!screen.altScreen());
}

} // namespace

int main() {
    testPtyEcho();
    testResize();
    testColors();
    testAttributes();
    testWideChar();
    testAltScreen();
    testScrollback();
    testResizeKeepsContent();
    testTitle();
    testOscFallback();
    testKeyboard();
    testBracketedPaste();
    testCursor();
    testFullRedrawProgram();
    return testutil::finish();
}
