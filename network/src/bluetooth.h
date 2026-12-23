#pragma once

#include <QDBusArgument>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class QTimer;

namespace konsolosnet {

// Pure helpers, unit tested without a bus.
QString btErrorText(const QString &name, const QString &message);
QString btIconName(const QString &icon);
QString btFormatPasskey(uint passkey);
bool btValidPasskey(const QString &text);
bool btValidPin(const QString &text);
bool btHasRealName(const QString &alias, const QString &address);
bool btSortLess(const QVariantMap &a, const QVariantMap &b);
// True for the services a headset or a speaker asks for while it is being paired.
bool btIsAudioService(const QString &uuid);
// The Bluetooth switch in rfkill: 0 free, 1 blocked in software, 2 blocked by a hardware switch.
int btRfkillState(const QString &dir);

class BluetoothAgent;

class BluetoothClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool powered READ powered NOTIFY changed)
    Q_PROPERTY(bool discovering READ discovering NOTIFY changed)
    Q_PROPERTY(QString adapterName READ adapterName NOTIFY changed)
    // The name other devices see.
    Q_PROPERTY(QString adapterAlias READ adapterAlias NOTIFY changed)
    Q_PROPERTY(bool discoverable READ discoverable NOTIFY changed)
    // Why Bluetooth cannot be used: "", "blocked", "blocked-hard", "service" or "adapter".
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // "", "pairing" or "connecting", for pairingPath.
    Q_PROPERTY(QString pairingStep READ pairingStep NOTIFY pairingChanged)
    Q_PROPERTY(QString pairingPath READ pairingPath NOTIFY pairingChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString busyPath READ busyPath NOTIFY busyChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)
    Q_PROPERTY(QVariantMap request READ request NOTIFY requestChanged)

public:
    explicit BluetoothClient(QObject *parent = nullptr);
    ~BluetoothClient() override;

    bool active() const { return m_active; }
    void setActive(bool active);

    bool available() const { return m_available; }
    bool powered() const { return m_powered; }
    bool discovering() const { return m_discovering; }
    QString adapterName() const { return m_adapterName; }
    QString adapterAlias() const { return m_adapterAlias; }
    bool discoverable() const { return m_discoverable; }
    QString problem() const { return m_problem; }
    QString pairingStep() const { return m_pairingStep; }
    QString pairingPath() const { return m_pairingPath; }
    QVariantList devices() const { return m_devices; }
    QString busyPath() const { return m_busyPath; }
    QString lastMessage() const { return m_lastMessage; }
    QVariantMap request() const { return m_request; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setPowered(bool powered);
    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void pair(const QString &path);
    // quiet: a retry in the background, which reports nothing.
    Q_INVOKABLE void connectDevice(const QString &path, bool quiet = false);
    Q_INVOKABLE void disconnectDevice(const QString &path);
    Q_INVOKABLE void forget(const QString &path);
    Q_INVOKABLE void cancelPairing(const QString &path);
    // Visible to other devices for two minutes.
    Q_INVOKABLE void setDiscoverable(bool discoverable);
    // Takes away the software block and turns the adapter on.
    Q_INVOKABLE void unblock();
    // Asks the bus to start bluetooth.service.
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
    // A connected device went away and nobody here asked for it.
    void connectionLost(const QString &path, const QString &name, bool audio);
    void message(const QString &text, bool error);

private slots:
    void onInterfacesAdded(const QDBusMessage &message);
    void onInterfacesRemoved(const QDBusObjectPath &path, const QStringList &interfaces);
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed,
                             const QStringList &invalidated, const QDBusMessage &message);
    void onNameOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);
    void onDiscoveryTimeout();
    void runDelayedRefresh();

private:
    friend class BluetoothAgent;

    // Agent entry points: hold the reply until the user answers, or refuse.
    void handleAgentRelease(const QDBusMessage &msg);
    void handleAgentPin(const QString &devicePath, const QDBusMessage &msg);
    void handleAgentDisplayPin(const QString &devicePath, const QString &pin,
                               const QDBusMessage &msg);
    void handleAgentPasskey(const QString &devicePath, const QDBusMessage &msg);
    void handleAgentDisplayPasskey(const QString &devicePath, uint passkey, uint entered,
                                   const QDBusMessage &msg);
    void handleAgentConfirm(const QString &devicePath, uint passkey, const QDBusMessage &msg);
    void handleAgentAuthorize(const QString &devicePath, const QDBusMessage &msg);
    void handleAgentAuthorizeService(const QString &devicePath, const QString &uuid,
                                     const QDBusMessage &msg);
    void handleAgentCancel(const QDBusMessage &msg);

    bool acceptAgentCall(const QDBusMessage &msg) const;
    bool hasPendingReply() const;
    bool deviceIsPairedTrusted(const QString &path) const;
    QString deviceName(const QString &path) const;
    void rejectAgent(const QDBusMessage &msg);
    void holdAgent(const QDBusMessage &msg, const QString &kind, const QString &devicePath,
                   const QString &code, uint entered);
    void replyAgentValue(const QVariant &value = QVariant());
    void replyAgentError(const QString &errName);

    void registerAgent(const std::function<void(bool)> &done = {});
    void unregisterAgent();

    void scheduleRefresh();
    void requestManagedObjects();
    void applyManagedObjects(const QString &adapterPath, const QVariantList &devices,
                             bool powered, bool discovering);
    void setStatus(bool available, bool powered, bool discovering, const QString &adapterName,
                   const QString &adapterPath);
    void updateProblem();
    void setPairing(const QString &path, const QString &step);
    void noteLost(const QVariantMap &device);
    void setBusy(const QString &path);
    void setMessage(const QString &text, bool error);
    void clearRequest();
    void clearPairing();
    void doPair(const QString &path);

    bool m_active = false;
    bool m_available = false;
    bool m_powered = false;
    bool m_discovering = false;
    QString m_adapterName;
    QString m_adapterPath;
    QString m_adapterAlias;
    bool m_discoverable = false;
    bool m_ownerKnown = false;
    QString m_problem;
    QString m_bluezOwner;
    QVariantList m_devices;
    QString m_busyPath;
    QString m_lastMessage;
    QVariantMap m_request;
    QString m_pairingPath;
    QString m_pairingStep;

    QTimer *m_discoveryTimer = nullptr;
    QTimer *m_refreshTimer = nullptr;

    QDBusMessage m_pendingReply;
    QString m_pendingDevice;

    BluetoothAgent *m_agent = nullptr;
    bool m_agentExported = false;
    bool m_agentRegistered = false;
    bool m_objectsPending = false;
    bool m_objectsSeen = false;
};

class BluetoothAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit BluetoothAgent(BluetoothClient *client, QObject *parent = nullptr);

public slots:
    void Release();
    QString RequestPinCode(const QDBusObjectPath &device);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &pincode);
    uint RequestPasskey(const QDBusObjectPath &device);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, quint16 entered);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey);
    void RequestAuthorization(const QDBusObjectPath &device);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid);
    void Cancel();

private:
    BluetoothClient *m_client = nullptr;
};

} // namespace konsolosnet
