#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "powercontrol.h"
#include "processmodel.h"
#include "servicemodel.h"
#include "systemstats.h"
#include "updatelist.h"

namespace konsolossysmon::qml {

// Thin QML wrappers; konsolossysmon_core stays independent of QtQml.
class SystemStatsItem : public SystemStats
{
    Q_OBJECT
    QML_NAMED_ELEMENT(SystemStats)

public:
    explicit SystemStatsItem(QObject *parent = nullptr);
};

class ProcessModelItem : public ProcessModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ProcessModel)

public:
    explicit ProcessModelItem(QObject *parent = nullptr);
};

class ServiceModelItem : public ServiceModel
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ServiceModel)

public:
    explicit ServiceModelItem(QObject *parent = nullptr);
};

class PowerControlItem : public PowerControl
{
    Q_OBJECT
    QML_NAMED_ELEMENT(PowerControl)

public:
    explicit PowerControlItem(QObject *parent = nullptr);
};

class UpdateListItem : public UpdateList
{
    Q_OBJECT
    QML_NAMED_ELEMENT(UpdateList)

public:
    explicit UpdateListItem(QObject *parent = nullptr);
};

} // namespace konsolossysmon::qml
