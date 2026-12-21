#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "powercontrol.h"
#include "processmodel.h"
#include "servicemodel.h"
#include "systemstats.h"

namespace konsolossysmon::qml {

// İnce QML sarmalayıcıları; konsolossysmon_core QtQml'den bağımsız kalır.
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

} // namespace konsolossysmon::qml
