#include "keymap.h"

#include <QList>

#include <vterm_keycodes.h>

namespace konsolosterm {

namespace {

VTermModifier vtModifiers(Qt::KeyboardModifiers mods)
{
    int out = VTERM_MOD_NONE;
    if (mods & Qt::ShiftModifier)
        out |= VTERM_MOD_SHIFT;
    if (mods & Qt::AltModifier)
        out |= VTERM_MOD_ALT;
#ifdef Q_OS_MACOS
    if (mods & Qt::MetaModifier)
        out |= VTERM_MOD_CTRL;
#else
    if (mods & Qt::ControlModifier)
        out |= VTERM_MOD_CTRL;
#endif
    return static_cast<VTermModifier>(out);
}

bool ctrlPressed(Qt::KeyboardModifiers mods)
{
#ifdef Q_OS_MACOS
    return mods & Qt::MetaModifier;
#else
    return mods & Qt::ControlModifier;
#endif
}

VTermKey specialKey(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return VTERM_KEY_ENTER;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        return VTERM_KEY_TAB;
    case Qt::Key_Backspace:
        return VTERM_KEY_BACKSPACE;
    case Qt::Key_Escape:
        return VTERM_KEY_ESCAPE;
    case Qt::Key_Up:
        return VTERM_KEY_UP;
    case Qt::Key_Down:
        return VTERM_KEY_DOWN;
    case Qt::Key_Left:
        return VTERM_KEY_LEFT;
    case Qt::Key_Right:
        return VTERM_KEY_RIGHT;
    case Qt::Key_Insert:
        return VTERM_KEY_INS;
    case Qt::Key_Delete:
        return VTERM_KEY_DEL;
    case Qt::Key_Home:
        return VTERM_KEY_HOME;
    case Qt::Key_End:
        return VTERM_KEY_END;
    case Qt::Key_PageUp:
        return VTERM_KEY_PAGEUP;
    case Qt::Key_PageDown:
        return VTERM_KEY_PAGEDOWN;
    default:
        break;
    }

    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F12)
        return static_cast<VTermKey>(VTERM_KEY_FUNCTION(qtKey - Qt::Key_F1 + 1));

    return VTERM_KEY_NONE;
}

bool isModifierKey(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_Meta:
    case Qt::Key_AltGr:
    case Qt::Key_CapsLock:
    case Qt::Key_NumLock:
        return true;
    default:
        return false;
    }
}

} // namespace

bool sendQtKey(VtScreen &vt, int qtKey, Qt::KeyboardModifiers mods, const QString &text)
{
    if (isModifierKey(qtKey))
        return false;

    const VTermModifier vtMods = vtModifiers(mods);

    const VTermKey key = specialKey(qtKey);
    if (key != VTERM_KEY_NONE) {
        const int extra = (qtKey == Qt::Key_Backtab) ? VTERM_MOD_SHIFT : 0;
        vt.key(key, static_cast<VTermModifier>(static_cast<int>(vtMods) | extra));
        return true;
    }

    if (ctrlPressed(mods) && qtKey >= 0x20 && qtKey <= 0x7e) {
        uint32_t ch = static_cast<uint32_t>(qtKey);
        int m = static_cast<int>(vtMods);
        if (ch >= 'A' && ch <= 'Z') {
            ch = ch - 'A' + 'a';
            m &= ~VTERM_MOD_SHIFT;
        }
        vt.keyChar(ch, static_cast<VTermModifier>(m));
        return true;
    }

    if (text.isEmpty())
        return false;

    const int altOnly = static_cast<int>(vtMods) & VTERM_MOD_ALT;
    const QList<uint> codePoints = text.toUcs4();
    for (const uint ch : codePoints) {
        if (ch < 0x20 || ch == 0x7f)
            vt.keyChar(ch, VTERM_MOD_NONE);
        else
            vt.keyChar(ch, static_cast<VTermModifier>(altOnly));
    }
    return !codePoints.isEmpty();
}

} // namespace konsolosterm
