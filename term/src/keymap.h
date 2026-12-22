#ifndef KONSOLOSTERM_KEYMAP_H
#define KONSOLOSTERM_KEYMAP_H

#include <QString>
#include <Qt>

#include "vtscreen.h"

namespace konsolosterm {

// Converts a Qt key event to libvterm input. Returns true if something was sent.
bool sendQtKey(VtScreen &vt, int qtKey, Qt::KeyboardModifiers mods, const QString &text);

} // namespace konsolosterm

#endif
