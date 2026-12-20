#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// OpenSSH config dosyasındaki tek bir Host bloğu.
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

// Metni ayrıştırır; Include satırları sourcePath'in dizinine göre çözülür.
QList<SshEntry> parse(const QString &text, const QString &sourcePath);

// konsolos.conf biçiminde yazar.
QString serialize(const QList<SshEntry> &entries);

// Basit takma ad denetimi (boşluk, joker ve ayırıcı yok).
bool isPlainAlias(const QString &pattern);

} // namespace SshConfigFile
