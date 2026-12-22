#pragma once

class QCoreApplication;

// Loads the translation for KONSOLOS_LANG or the system locale.
// Turkish is the source language and needs no loading. Any language without a
// catalogue gets English; the default QLocale follows the interface.
void installTranslations(QCoreApplication *app);
