#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// A single Host block of an OpenSSH config file.
struct SshEntry
{
    QString alias;
    QString hostName;
    QString user;
    int port = 0;
    QString identityFile;
    bool identitiesOnly = false;
    QString identityAgent;
    QString proxyJump;
    QStringList localForwards;
    QString remoteCommand;
    bool requestTty = false;
    QString source;
    bool readOnly = false;
};

namespace SshConfigFile {

// Parses the text; Include lines are resolved relative to the folder of sourcePath.
QList<SshEntry> parse(const QString &text, const QString &sourcePath);

// Writes in the format of konsolos.conf.
QString serialize(const QList<SshEntry> &entries);

// Simple check of an alias (no spaces, wildcards or separators).
bool isPlainAlias(const QString &pattern);

} // namespace SshConfigFile
