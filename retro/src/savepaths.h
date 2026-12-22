// Save paths: the single source for SRAM and state files (Qt Core only).
#pragma once

#include <QString>

namespace konsolos::savepaths {

QString safeName(const QString &name);
QString slotName(int slot);

// New layout: the system id is added as a subfolder (empty id -> no subfolder).
QString sramPath(const QString &dataDir, const QString &systemId, const QString &title);
QString stateDir(const QString &dataDir, const QString &systemId, const QString &title);
QString slotBase(const QString &dataDir, const QString &systemId, const QString &title, int slot);

// Old layout: no subfolder for the system.
QString legacySramPath(const QString &dataDir, const QString &title);
QString legacyStateDir(const QString &dataDir, const QString &title);
QString legacySlotBase(const QString &dataDir, const QString &title, int slot);

// Reading: the new file if it exists, otherwise the old one only if its size matches.
QString readableSramPath(const QString &dataDir, const QString &systemId,
                         const QString &title, qint64 expectedSize);
// Reading: the new state if it exists, otherwise the old one only if "core" in the json matches.
QString readableSlotBase(const QString &dataDir, const QString &systemId,
                         const QString &title, int slot, const QString &coreName);

} // namespace konsolos::savepaths
