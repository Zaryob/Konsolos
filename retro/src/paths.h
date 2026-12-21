#pragma once

#include <QDir>
#include <QString>
#include <QtGlobal>

// Shared data root: KONSOLOS_DATA_DIR when set, otherwise ~/.local/share/konsolos/retro
inline QString konsolosDataDir()
{
    QString dir = qEnvironmentVariable("KONSOLOS_DATA_DIR");
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.local/share/konsolos/retro");
    while (dir.size() > 1 && dir.endsWith(QLatin1Char('/')))
        dir.chop(1);
    return dir;
}
