#pragma once

class QCoreApplication;

// Installs the translation selected by PT35_LANG or by the system locale.
// Turkish is the source language, so it loads nothing.
void installTranslations(QCoreApplication *app);
