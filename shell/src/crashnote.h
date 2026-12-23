#pragma once

// When the shell crashes, writes the signal and the call stack to stderr, which the session
// script keeps in ~/.local/state/konsolos/shell.log. The crash itself goes on as before.
void installCrashNote();
