// Kayıt yolları: SRAM ve durum dosyalarının tek kaynağı (yalnız Qt Core).
#pragma once

#include <QString>

namespace konsolos::savepaths {

QString safeName(const QString &name);
QString slotName(int slot);

// Yeni düzen: sistem kimliği alt klasör olarak eklenir (boş kimlik -> alt klasör yok).
QString sramPath(const QString &dataDir, const QString &systemId, const QString &title);
QString stateDir(const QString &dataDir, const QString &systemId, const QString &title);
QString slotBase(const QString &dataDir, const QString &systemId, const QString &title, int slot);

// Eski düzen: sistem alt klasörü yok.
QString legacySramPath(const QString &dataDir, const QString &title);
QString legacyStateDir(const QString &dataDir, const QString &title);
QString legacySlotBase(const QString &dataDir, const QString &title, int slot);

// Okuma: yeni dosya varsa o; yoksa eski dosya yalnızca boyutu eşleşiyorsa.
QString readableSramPath(const QString &dataDir, const QString &systemId,
                         const QString &title, qint64 expectedSize);
// Okuma: yeni durum varsa o; yoksa eski durum yalnızca json "core" eşleşiyorsa.
QString readableSlotBase(const QString &dataDir, const QString &systemId,
                         const QString &title, int slot, const QString &coreName);

} // namespace konsolos::savepaths
