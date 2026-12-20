#pragma once

#include <QDir>
#include <QString>
#include <QtGlobal>

// Shared data root: PT35_DATA_DIR when set, otherwise ~/.local/share/pt35/retro
inline QString pt35DataDir()
{
    QString dir = qEnvironmentVariable("PT35_DATA_DIR");
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.local/share/pt35/retro");
    while (dir.size() > 1 && dir.endsWith(QLatin1Char('/')))
        dir.chop(1);
    return dir;
}
