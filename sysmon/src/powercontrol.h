#pragma once

#include <QObject>
#include <QString>

class QDBusError;

namespace konsolossysmon {

class PowerControl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canPowerOff READ canPowerOff NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool canReboot READ canReboot NOTIFY capabilitiesChanged)

public:
    explicit PowerControl(QObject *parent = nullptr);

    bool canPowerOff() const { return m_canPowerOff; }
    bool canReboot() const { return m_canReboot; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void powerOff();
    Q_INVOKABLE void reboot();

signals:
    void capabilitiesChanged();
    void message(const QString &text, bool error);

private:
    void queryCapability(const QString &method, bool PowerControl::*member);
    void callAction(const QString &method);
    void handleError(const QDBusError &error);

    bool m_canPowerOff = false;
    bool m_canReboot = false;
};

} // namespace konsolossysmon
