#ifndef PT35TERM_TERMINALTHEMES_H
#define PT35TERM_TERMINALTHEMES_H

#include <QString>

#include <cstdint>
#include <vector>

#include "vtscreen.h"

namespace pt35term {

struct TerminalTheme {
    const char *id;
    VtScreen::Palette palette;
    uint32_t cursor;
    uint32_t accent;
};

const std::vector<TerminalTheme> &terminalThemes();
const TerminalTheme &terminalTheme(const QString &id);

} // namespace pt35term

#endif
