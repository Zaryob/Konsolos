#pragma once

#include <QJsonObject>
#include <QString>

// The login screen runs as its own user and cannot look into anybody's home folder. The shell
// leaves the theme of its user in a shared folder (tmpfiles.d/konsolos.conf), one file per user;
// like /tmp, everybody may write there and nobody can change the file of another user.
namespace logintheme {

// {"id": "amber"} for a built-in theme, {"id": "mine", "theme": {...}} for one of the user's own.
bool write(const QJsonObject &theme, QString *error = nullptr);

// Empty if there is none. A file that does not belong to `user`, a link and a file that is too
// big are not read.
QJsonObject read(const QString &user);

} // namespace logintheme
