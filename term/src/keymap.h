#ifndef KONSOLOSTERM_KEYMAP_H
#define KONSOLOSTERM_KEYMAP_H

#include <QString>
#include <Qt>

#include "vtscreen.h"

namespace konsolosterm {

// Qt tuş olayını libvterm girdisine çevirir. Bir şey gönderildiyse true döner.
bool sendQtKey(VtScreen &vt, int qtKey, Qt::KeyboardModifiers mods, const QString &text);

} // namespace konsolosterm

#endif
