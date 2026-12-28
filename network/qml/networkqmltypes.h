#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "bluetooth.h"
#include "hotspot.h"
#include "networkconfig.h"
#include "nettools.h"
#include "nmclient.h"
#include "tailscalestatus.h"

namespace konsolosnet::qml {

// Thin QML wrappers; konsolosnet_core stays independent of QtQml.
class NetworkState : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(NetworkState)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList accessPoints READ accessPoints NOTIFY accessPointsChanged)
    Q_PROPERTY(bool wirelessEnabled READ wirelessEnabled NOTIFY wirelessEnabledChanged)
    Q_PROPERTY(QString wifiDevice READ wifiDevice NOTIFY devicesChanged)
    Q_PROPERTY(QVariantMap activeInfo READ activeInfo NOTIFY activeInfoChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)

public:
    explicit NetworkState(QObject *parent = nullptr);

    bool active() const;
    void setActive(bool active);

    bool ready() const { return m_ready; }

    QVariantList devices() const;
    QVariantList accessPoints() const;
    bool wirelessEnabled() const;
    QString wifiDevice() const;
    QVariantMap activeInfo() const;
    bool scanning() const;
    bool busy() const { return m_busy; }
    QString lastMessage() const { return m_lastMessage; }

    Q_INVOKABLE void requestScan();
    Q_INVOKABLE void connectTo(const QString &ssid, const QString &password, bool autoConnect);
    Q_INVOKABLE void forget(const QString &ssid);
    Q_INVOKABLE void setWirelessEnabled(bool enabled);
    Q_INVOKABLE QVariantList addresses() const;

signals:
    void activeChanged();
    void readyChanged();
    void devicesChanged();
    void accessPointsChanged();
    void wirelessEnabledChanged();
    void activeInfoChanged();
    void scanningChanged();
    void busyChanged();
    void lastMessageChanged();
    void actionFinished(bool ok, const QString &message);

private:
    QString activeDevicePath() const;
    void refreshBitrate();

    NMClient *m_client = nullptr;
    QString m_lastMessage;
    double m_bitrate = 0.0;
    bool m_busy = false;
    bool m_bitratePending = false;
    bool m_ready = false;
};

class HotspotItem : public Hotspot
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Hotspot)
    Q_PROPERTY(QString ssid READ ssid NOTIFY changed)
    Q_PROPERTY(QString password READ password NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)

public:
    explicit HotspotItem(QObject *parent = nullptr);

    Q_INVOKABLE void load() { Hotspot::load(); }
    Q_INVOKABLE void start(const QString &device, const QString &ssid, const QString &password)
    {
        Hotspot::start(device, ssid, password);
    }
    Q_INVOKABLE void stop() { Hotspot::stop(); }
    Q_INVOKABLE QString newPassword() const { return hotspotPassword(); }

signals:
    void runningChanged();

private:
    bool m_was = false;
};

class PingToolItem : public PingTool
{
    Q_OBJECT
    QML_NAMED_ELEMENT(PingTool)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString host READ host NOTIFY hostChanged)
    Q_PROPERTY(QVariantList samples READ samples NOTIFY statsChanged)
    Q_PROPERTY(double minMs READ minMs NOTIFY statsChanged)
    Q_PROPERTY(double avgMs READ avgMs NOTIFY statsChanged)
    Q_PROPERTY(double maxMs READ maxMs NOTIFY statsChanged)
    Q_PROPERTY(double lossPercent READ lossPercent NOTIFY statsChanged)
    Q_PROPERTY(int sent READ sent NOTIFY statsChanged)
    Q_PROPERTY(int received READ received NOTIFY statsChanged)

public:
    explicit PingToolItem(QObject *parent = nullptr);

    QVariantList samples() const;

    Q_INVOKABLE void start(const QString &host);
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void runningChanged();
    void hostChanged();
};

class DnsToolItem : public DnsTool
{
    Q_OBJECT
    QML_NAMED_ELEMENT(DnsTool)
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(QString host READ host NOTIFY hostChanged)
    Q_PROPERTY(QStringList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(int elapsedMs READ elapsedMs NOTIFY resultsChanged)

public:
    explicit DnsToolItem(QObject *parent = nullptr);

    bool isRunning() const { return m_running; }

    Q_INVOKABLE void start(const QString &host);
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void runningChanged();
    void hostChanged();
    void resultsChanged();

private:
    bool m_running = false;
};

class TraceToolItem : public TraceTool
{
    Q_OBJECT
    QML_NAMED_ELEMENT(TraceTool)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QString host READ host NOTIFY hostChanged)
    Q_PROPERTY(QStringList lines READ lines NOTIFY linesChanged)

public:
    explicit TraceToolItem(QObject *parent = nullptr);

    Q_INVOKABLE void start(const QString &host);
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void runningChanged();
    void availableChanged();
    void hostChanged();
    void linesChanged();
};

class SpeedToolItem : public SpeedTool
{
    Q_OBJECT
    QML_NAMED_ELEMENT(SpeedTool)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY resultChanged)
    Q_PROPERTY(double bitsPerSecond READ bitsPerSecond NOTIFY resultChanged)
    Q_PROPERTY(QString resultText READ resultText NOTIFY resultChanged)

public:
    explicit SpeedToolItem(QObject *parent = nullptr);

    Q_INVOKABLE void start(const QString &server);
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void runningChanged();
    void availableChanged();
    void resultChanged();
};

class PortsToolItem : public PortsTool
{
    Q_OBJECT
    QML_NAMED_ELEMENT(PortsTool)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantList rows READ rowsList NOTIFY rowsChanged)

public:
    explicit PortsToolItem(QObject *parent = nullptr);

    QVariantList rowsList() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void runningChanged();
    void availableChanged();
};

class TailscaleStatusItem : public TailscaleStatus
{
    Q_OBJECT
    QML_NAMED_ELEMENT(TailscaleStatus)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString backendState READ backendState NOTIFY changed)
    Q_PROPERTY(QString stateText READ stateText NOTIFY changed)
    Q_PROPERTY(QString selfIp READ selfIp NOTIFY changed)
    Q_PROPERTY(int peerCount READ peerCount NOTIFY changed)

public:
    explicit TailscaleStatusItem(QObject *parent = nullptr);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString commandLine() const;

signals:
    void availableChanged();
    void runningChanged();
};

class NetworkConfigItem : public NetworkConfig
{
    Q_OBJECT
    QML_NAMED_ELEMENT(NetworkConfig)
    Q_PROPERTY(QVariantMap details READ details NOTIFY changed)
    Q_PROPERTY(QVariantList vlans READ vlans NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit NetworkConfigItem(QObject *parent = nullptr) : NetworkConfig(parent) {}
};

// Thin wrapper for the Bluetooth adapter, the list of devices and pairing requests.
class BluetoothState : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(BluetoothState)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool powered READ powered NOTIFY changed)
    Q_PROPERTY(bool discovering READ discovering NOTIFY changed)
    Q_PROPERTY(QString adapterName READ adapterName NOTIFY changed)
    Q_PROPERTY(QString adapterAlias READ adapterAlias NOTIFY changed)
    Q_PROPERTY(bool discoverable READ discoverable NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QString pairingStep READ pairingStep NOTIFY pairingChanged)
    Q_PROPERTY(QString pairingPath READ pairingPath NOTIFY pairingChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString busyPath READ busyPath NOTIFY busyChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)
    Q_PROPERTY(QVariantMap request READ request NOTIFY requestChanged)

public:
    explicit BluetoothState(QObject *parent = nullptr);

    bool active() const;
    void setActive(bool active);

    bool available() const;
    bool powered() const;
    bool discovering() const;
    QString adapterName() const;
    QString adapterAlias() const;
    bool discoverable() const;
    QString problem() const;
    QString pairingStep() const;
    QString pairingPath() const;
    QVariantList devices() const;
    QString busyPath() const;
    QString lastMessage() const;
    QVariantMap request() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPowered(bool powered);
    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void pair(const QString &path);
    Q_INVOKABLE void connectDevice(const QString &path, bool quiet = false);
    Q_INVOKABLE void disconnectDevice(const QString &path);
    Q_INVOKABLE void forget(const QString &path);
    Q_INVOKABLE void cancelPairing(const QString &path);
    Q_INVOKABLE void setDiscoverable(bool discoverable);
    Q_INVOKABLE void unblock();
    Q_INVOKABLE void startService();
    Q_INVOKABLE void answer(bool accepted, const QString &text);

signals:
    void activeChanged();
    void changed();
    void devicesChanged();
    void busyChanged();
    void lastMessageChanged();
    void requestChanged();
    void pairingChanged();
    void connectionLost(const QString &path, const QString &name, bool audio);
    void message(const QString &text, bool error);

private:
    BluetoothClient *m_client = nullptr;
};

} // namespace konsolosnet::qml
