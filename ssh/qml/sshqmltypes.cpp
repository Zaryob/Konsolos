#include "sshqmltypes.h"

#include <QDir>

namespace konsolosssh::qml {

ServerListModelItem::ServerListModelItem(QObject *parent)
    : ServerListModel(parent)
{
}

SshToolsItem::SshToolsItem(QObject *parent)
    : SshTools(parent)
{
    setHomePath(QDir::homePath());
    connect(this, &SshTools::connectionTested, this,
            [this](const QString &, bool ok, const QString &message) {
                if (m_busy) {
                    m_busy = false;
                    emit busyChanged();
                }
                emit testFinished(ok, message);
            });
}

bool SshToolsItem::busy() const
{
    return m_busy;
}

void SshToolsItem::test(const QString &alias)
{
    if (m_busy || alias.isEmpty())
        return;
    m_busy = true;
    emit busyChanged();
    testConnection(alias);
}

QStringList SshToolsItem::keygenCommand(const QString &alias) const
{
    return SshTools::keygenCommand(alias);
}

HostKeyCheckItem::HostKeyCheckItem(QObject *parent)
    : HostKeyCheck(parent)
{
    setHomePath(QDir::homePath());
}

} // namespace konsolosssh::qml
