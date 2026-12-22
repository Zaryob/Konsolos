#include "updatelist.h"

#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>

namespace konsolossysmon {

QList<PackageUpdate> parseUpgradable(const QString &output)
{
    // sudo/stable-security 1.9.16p2-3+deb13u8 arm64 [upgradable from: 1.9.16p2-3+deb13u5]
    static const QRegularExpression pattern(
        QStringLiteral("^([^/\\s]+)/\\S+\\s+(\\S+)\\s+\\S+\\s+\\[upgradable from: ([^\\]]+)\\]"),
        QRegularExpression::MultilineOption);
    QList<PackageUpdate> updates;
    auto matches = pattern.globalMatch(output);
    while (matches.hasNext()) {
        const auto match = matches.next();
        updates.append({match.captured(1), match.captured(3), match.captured(2)});
    }
    return updates;
}

UpdateList::UpdateList(QObject *parent)
    : QObject(parent)
{
}

UpdateList::~UpdateList()
{
    // The process is a child of this object; it must not call back into it.
    if (m_list)
        m_list->disconnect(this);
}

void UpdateList::refresh()
{
    if (m_list)
        return;
    m_list = new QProcess(this);
    // The list is parsed; it must not be translated.
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("LANGUAGE"));
    m_list->setProcessEnvironment(environment);
    const auto finish = [this] {
        if (!m_list)
            return;
        QProcess *process = m_list;
        m_list = nullptr;
        process->deleteLater();
        if (process->error() == QProcess::FailedToStart || process->exitCode() != 0)
            return;
        QVariantList packages;
        const auto updates = parseUpgradable(QString::fromUtf8(process->readAllStandardOutput()));
        for (const PackageUpdate &update : updates) {
            packages.append(QVariantMap{{QStringLiteral("name"), update.name},
                                        {QStringLiteral("oldVersion"), update.oldVersion},
                                        {QStringLiteral("newVersion"), update.newVersion}});
        }
        if (packages != m_packages) {
            m_packages = packages;
            emit packagesChanged();
        }
    };
    connect(m_list, &QProcess::finished, this, finish);
    connect(m_list, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish();
    });
    m_list->start(QStringLiteral("apt"), {QStringLiteral("list"), QStringLiteral("--upgradable")});
}

} // namespace konsolossysmon
