// Opening a .kpk package (a zip) safely: the listing is checked before
// anything is extracted (no absolute paths, no "..", no links, size cap),
// then the result is walked again.
#pragma once

#include "manifest.h"

#include <QString>
#include <QStringList>

namespace apps {

constexpr qint64 kMaxUnpackedBytes = 64LL * 1024 * 1024;
constexpr int kMaxEntries = 2000;
constexpr qint64 kMaxGuideBytes = 8 * 1024;    // agent.md, read by Katip

struct ZipEntry {
    QString path;
    qint64 size = 0;
    bool isLink = false;
    bool isDir = false;
};

// Parses `unzip -Z` (zipinfo) output.
QList<ZipEntry> parseZipInfo(const QString &output);
// Checks a listing against the rules above. Returns an error or "".
QString checkEntries(const QList<ZipEntry> &entries);

struct Unpacked {
    QString dir;            // staging directory with the files
    Manifest manifest;
    bool signedPackage = false;   // a .minisig next to the package verified
    QString signer;
};

// Unpacks into a fresh directory under stagingRoot and reads the manifest.
bool unpack(const QString &kpkPath, const QString &stagingRoot, Unpacked *out, QString *error);

// Checks a directory that already holds an app (the developer path):
// manifest, entry file, no links leaving the folder.
bool checkAppDir(const QString &dir, Manifest *out, QString *error);

// The messages of the last run of an app, written by konsolos-app-runner.
QString logPath(const QString &id);

} // namespace apps
