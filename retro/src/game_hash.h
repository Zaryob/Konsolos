// The number by which RetroAchievements knows a game: an MD5 of its contents, made
// differently for each console. Needs librcheevos; discs in CHD files also need libchdr.
#pragma once

#include <cstdint>
#include <string>

namespace konsolos {

// Number of the console at RetroAchievements, 0 if there is none for this system.
uint32_t achievementConsole(const std::string &systemId);

// Empty if the file cannot be read or is not a game of this console.
std::string achievementHash(uint32_t console, const std::string &path);

} // namespace konsolos
