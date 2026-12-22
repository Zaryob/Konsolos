#include "sysmonqmltypes.h"

namespace konsolossysmon::qml {

SystemStatsItem::SystemStatsItem(QObject *parent)
    : SystemStats(parent)
{
}

ProcessModelItem::ProcessModelItem(QObject *parent)
    : ProcessModel(QStringLiteral("/"), parent)
{
}

ServiceModelItem::ServiceModelItem(QObject *parent)
    : ServiceModel(parent)
{
}

PowerControlItem::PowerControlItem(QObject *parent)
    : PowerControl(parent)
{
}

UpdaterItem::UpdaterItem(QObject *parent)
    : Updater(parent)
{
}

} // namespace konsolossysmon::qml
