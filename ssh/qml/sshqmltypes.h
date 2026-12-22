#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include "hostkeycheck.h"
#include "serverlistmodel.h"
#include "sshtools.h"

namespace konsolosssh::qml {

// List model; konsolosssh_core stays independent of QtQml.
class ServerListModelItem : public ServerListModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ServerListModel)

public:
    explicit ServerListModelItem(QObject *parent = nullptr);
};

// Connection test: busy state and a signal for QML.
class SshToolsItem : public SshTools
{
    Q_OBJECT
    QML_NAMED_ELEMENT(SshTools)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit SshToolsItem(QObject *parent = nullptr);

    bool busy() const;

    Q_INVOKABLE void test(const QString &alias);
    Q_INVOKABLE QStringList keygenCommand(const QString &alias) const;

signals:
    void busyChanged();
    void testFinished(bool ok, const QString &message);

private:
    bool m_busy = false;
};

// Host key check; a thin wrapper for QML.
class HostKeyCheckItem : public HostKeyCheck
{
    Q_OBJECT
    QML_NAMED_ELEMENT(HostKeyCheck)

public:
    explicit HostKeyCheckItem(QObject *parent = nullptr);
};

} // namespace konsolosssh::qml
