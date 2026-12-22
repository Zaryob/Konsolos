// App package manifest (manifest.toml) and its validation.
//
// Only the small TOML subset a manifest needs is read: [sections], and
// key = "string" | true/false | integer | ["string", ...]. Anything else is
// an error, so a manifest never means more than the installer shows.
//
//   [app]
//   id = "io.github.zaryob.weather"   # reverse domain
//   name = "Weather"
//   version = "1.2.0"
//   entry = "qml/Main.qml"
//   icon = "icon.svg"
//   accent = "#E3B341"
//   framework = "1.0"
//
//   [permissions]
//   network = ["api.example.dev"]   # host names the app may reach
//   notifications = true
//   files = "own"                   # "own" (default) or "documents"
//   gpio = false
//   background = false
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace apps {

struct Permissions {
    QStringList network;          // allowed host names; empty = no network
    bool notifications = false;
    QString files = QStringLiteral("own");
    bool gpio = false;
    bool background = false;
};

struct Manifest {
    QString id;
    QString name;
    QString version;
    QString entry = QStringLiteral("qml/Main.qml");
    QString icon;
    QString accent;
    QString framework = QStringLiteral("1.0");
    Permissions permissions;
};

// Parses and validates. On failure returns false and sets *error.
bool parseManifest(const QByteArray &text, Manifest *out, QString *error);

// Reverse-domain id: at least two dot-separated parts of [a-z0-9_-].
bool isValidId(const QString &id);
// A relative path that stays inside the package (no "..", not absolute).
bool isSafeRelativePath(const QString &path);
// Host name as written in a manifest: letters, digits, dots, dashes; no scheme.
bool isValidHost(const QString &host);

// For QML: the manifest as a map (id, name, version, permissions…).
QVariantMap toVariant(const Manifest &m);

} // namespace apps
