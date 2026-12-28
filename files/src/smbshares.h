#pragma once

#include <QList>
#include <QProcessEnvironment>
#include <QString>

namespace konsolosfiles {

// A shared folder of a Windows computer (SMB), or the whole computer with all it shares.
struct SmbShare
{
    QString name;        // of the folder in ~/Network
    QString host;
    QString path;        // empty: everything the computer shares
    QString user;        // empty: a guest
    QString domain;
    QString secret;      // the password as "rclone obscure" writes it: not readable at a glance,
                         // but no protection either; the file is for its owner only

    bool operator==(const SmbShare &) const = default;
    QString address() const { return path.isEmpty() ? host : host + QLatin1Char('/') + path; }
};

// "\\PC\Music", "smb://pc/Music", "pc/Music", "pc" or an address. The host is empty if it is none.
SmbShare parseSmbAddress(const QString &text);
// "DOMAIN\user" or "user"
void setSmbUser(SmbShare *share, const QString &text);
// A folder name that is not in `taken`
QString smbName(const SmbShare &share, const QStringList &taken);

QList<SmbShare> loadSmbShares(const QString &file);
bool saveSmbShares(const QString &file, const QList<SmbShare> &shares);

// rclone gets everything in its environment, where other users cannot read it. `address` is
// the host as an IP address: rclone does not know the names of the local network.
QProcessEnvironment smbEnvironment(const SmbShare &share, const QString &address);
QString smbErrorText(const QString &rcloneOutput);

} // namespace konsolosfiles
