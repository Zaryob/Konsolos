#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>

#include "nmclient.h"

namespace konsolosnet {

// Empty if the name and the password can be used, otherwise what is wrong with them.
QString hotspotProblem(const QString &ssid, const QString &password);
// Easy to read out and to type: no letters or digits that look alike.
QString hotspotPassword();

// The device as an access point. NetworkManager does the work: the profile is a normal one of
// its, with addresses from "shared", so that a wired connection reaches the others too.
class Hotspot : public QObject
{
    Q_OBJECT

public:
    explicit Hotspot(QObject *parent = nullptr);

    QString ssid() const { return m_ssid; }
    QString password() const { return m_password; }
    bool running() const { return m_running; }
    bool busy() const { return m_busy; }

    // Reads what was used last time and whether it is on.
    void load();
    // `device`: name of the Wi-Fi interface
    void start(const QString &device, const QString &ssid, const QString &password);
    void stop();

signals:
    void changed();
    void finished(bool ok, const QString &message);

private:
    using Reply = std::function<void(const QDBusMessage &)>;
    void call(const QString &path, const QString &interface, const QString &method,
              const QVariantList &arguments, const Reply &reply);
    void property(const QString &path, const QString &interface, const QString &name,
                  const std::function<void(const QVariant &)> &reply);

    void readProfile(const QString &path);
    void findActive();
    void store();
    void activate();
    void watch();
    void done(bool ok, const QString &message);

    QString m_ssid;
    QString m_password;
    bool m_running = false;
    bool m_busy = false;

    QString m_deviceName;
    QString m_devicePath;
    QString m_profile;          // object paths
    QString m_active;
    QString m_before;           // the network the device was in, to go back to
    QTimer m_watch;
    int m_waited = 0;
};

} // namespace konsolosnet
