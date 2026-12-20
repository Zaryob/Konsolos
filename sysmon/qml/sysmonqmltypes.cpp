#include "sysmonqmltypes.h"

namespace pt35sysmon::qml {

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

} // namespace pt35sysmon::qml
