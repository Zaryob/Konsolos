#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

namespace konsolosnet {

// "FIELD:value" lines of nmcli -t -e no; FIELD[1], FIELD[2]… are collected under FIELD.
QHash<QString, QStringList> parseNmcli(const QString &output);
// "192.168.1.50/24"; without a prefix /24 is added. Empty when it is not an IPv4 address.
QString normalAddress(const QString &text);
bool isIpv4(const QString &text);
// Several, separated by commas or spaces: "1.1.1.1, 8.8.8.8" -> "1.1.1.1,8.8.8.8".
// Sets ok to false if one of them is not an address.
QString normalServers(const QString &text, bool *ok);

// The settings of one interface: its addresses, a fixed IPv4 address, VLANs. Works through
// nmcli: it keeps the parts of a profile it was not asked about, passwords included.
class NetworkConfig : public QObject
{
    Q_OBJECT

public:
    explicit NetworkConfig(QObject *parent = nullptr);

    QVariantMap details() const { return m_details; }
    QVariantList vlans() const { return m_vlans; }
    bool busy() const { return m_running > 0; }

public slots:
    void load(const QString &interface);
    void setAutomatic();
    void setManual(const QString &address, const QString &gateway, const QString &dns);
    // An empty address: the network gives one (DHCP).
    void addVlan(int id, const QString &address);
    void removeVlan(const QString &uuid);

signals:
    void changed();
    void busyChanged();
    void finished(bool ok, const QString &message);

private:
    using Reply = std::function<void(bool ok, const QString &output)>;
    void run(const QStringList &arguments, const Reply &reply);
    void modify(const QStringList &settings, const QString &done);
    void loadProfile();
    void loadVlans();

    QString m_interface;
    QString m_uuid;
    QVariantMap m_details;
    QVariantList m_vlans;
    int m_running = 0;
};

} // namespace konsolosnet
