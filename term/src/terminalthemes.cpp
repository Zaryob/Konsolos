#include "terminalthemes.h"

#include "themestore.h"

namespace konsolosterm {

namespace {

VtScreen::Palette makePalette(const uint32_t (&ansi)[16], uint32_t fg, uint32_t bg)
{
    VtScreen::Palette palette{};
    for (int i = 0; i < 16; ++i)
        palette.ansi[i] = ansi[i];
    palette.fg = fg;
    palette.bg = bg;
    return palette;
}

const std::vector<TerminalTheme> &themesStorage()
{
    static const std::vector<TerminalTheme> list = [] {
        std::vector<TerminalTheme> themes;
        themes.reserve(6);

        themes.push_back(TerminalTheme{
            "night",
            makePalette({0x2A323C, 0xFF7B72, 0x3FB950, 0xF5A524, 0x58A6FF, 0xD2A8FF,
                         0x39C5CF, 0xC9D1D9, 0x6E7681, 0xFFA198, 0x56D364, 0xFFC86B,
                         0x79C0FF, 0xE2C5FF, 0x56D4DD, 0xF0F6FC},
                        0xD0D7DE, 0x0D1013),
            0xF5A524,
            0x58A6FF});

        themes.push_back(TerminalTheme{
            "amber",
            makePalette({0x3A2A0A, 0xFF7A1A, 0xFFB000, 0xFFD27A, 0xFFD27A, 0xFF9E40,
                         0xFFE0A0, 0xFFB000, 0x6B4E16, 0xFF9A4D, 0xFFC84D, 0xFFE2A8,
                         0xFFE2A8, 0xFFB870, 0xFFF0CC, 0xFFE7B3},
                        0xFFB000, 0x140D02),
            0xFFB000,
            0xFFD27A});

        themes.push_back(TerminalTheme{
            "phosphor",
            makePalette({0x0F3A22, 0xA0FF80, 0x33FF88, 0xB6FFD0, 0xB6FFD0, 0x66FFAA,
                         0x99FFCC, 0x33FF88, 0x1E6B40, 0xC0FF9A, 0x66FFAA, 0xD6FFE6,
                         0xD6FFE6, 0x88FFBB, 0xC2FFE0, 0xE6FFF0},
                        0x33FF88, 0x04110A),
            0x33FF88,
            0xB6FFD0});

        themes.push_back(TerminalTheme{
            "raspberry",
            makePalette({0x3E1C2D, 0xFF6B6B, 0x7CC24A, 0xF2CC5E, 0x86B4FF, 0xF2527F,
                         0x6FD6B0, 0xE8C9D6, 0x8A5A70, 0xFF9A8A, 0x9EDC6E, 0xFFE08A,
                         0xA9CBFF, 0xFF94BC, 0x97E8CC, 0xFFF0F5},
                        0xF5DCE6, 0x140810),
            0xF2527F,
            0x86B4FF});

        themes.push_back(TerminalTheme{
            "raspberry-light",
            makePalette({0x33141F, 0xB3261E, 0x38701E, 0x8A5A00, 0x2A5DB0, 0xB8174A,
                         0x0F766E, 0x7D6670, 0x7D4F62, 0xD0402F, 0x4A8C2A, 0xA87000,
                         0x3F74CC, 0xD03468, 0x1F8F86, 0x9A8590},
                        0x33141F, 0xFBEDF2),
            0xB8174A,
            0x2A5DB0});

        themes.push_back(TerminalTheme{
            "paper",
            makePalette({0x22252A, 0xC4352B, 0x2F7D32, 0x9A6700, 0x1D5FBF, 0x8A3FB0,
                         0x1B7C83, 0x6E7681, 0x57606A, 0xE0483D, 0x3A9A3E, 0xB58200,
                         0x2F74D0, 0xA050C8, 0x2A939B, 0x8C959F},
                        0x22252A, 0xECE9E0),
            0x1D5FBF,
            0x1D5FBF});

        return themes;
    }();
    return list;
}

} // namespace

const std::vector<TerminalTheme> &terminalThemes()
{
    return themesStorage();
}

const TerminalTheme &terminalTheme(const QString &requested)
{
    const QString id = requested == QLatin1String(systemThemeId) ? ThemeStore::instance()->terminal()
                                                                 : requested;
    const std::vector<TerminalTheme> &themes = terminalThemes();
    for (const TerminalTheme &theme : themes) {
        if (id == QLatin1String(theme.id))
            return theme;
    }
    return themes.front();
}

} // namespace konsolosterm
