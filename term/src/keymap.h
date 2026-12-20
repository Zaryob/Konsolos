#ifndef PT35TERM_KEYMAP_H
#define PT35TERM_KEYMAP_H

#include <QString>
#include <Qt>

#include "vtscreen.h"

namespace pt35term {

// Qt tuş olayını libvterm girdisine çevirir. Bir şey gönderildiyse true döner.
bool sendQtKey(VtScreen &vt, int qtKey, Qt::KeyboardModifiers mods, const QString &text);

} // namespace pt35term

#endif
