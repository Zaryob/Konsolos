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

} // namespace pt35sysmon::qml
