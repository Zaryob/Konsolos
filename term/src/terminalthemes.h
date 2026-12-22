#ifndef KONSOLOSTERM_TERMINALTHEMES_H
#define KONSOLOSTERM_TERMINALTHEMES_H

#include <QString>

#include <cstdint>
#include <vector>

#include "vtscreen.h"

namespace konsolosterm {

struct TerminalTheme {
    const char *id;
    VtScreen::Palette palette;
    uint32_t cursor;
    uint32_t accent;
};

const std::vector<TerminalTheme> &terminalThemes();
// "system" stands for the terminal theme named by the current system theme.
inline constexpr const char *systemThemeId = "system";
const TerminalTheme &terminalTheme(const QString &requested);

} // namespace konsolosterm

#endif
