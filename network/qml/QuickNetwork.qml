import QtQuick
import Konsolos.Network

// Wi-Fi and Bluetooth for the quick settings of the shell: state and an on/off switch each.
QtObject {
    id: root

    property bool active: false
    readonly property bool wifiAvailable: root.net.ready && String(root.net.wifiDevice).length > 0
    readonly property bool wifiOn: root.net.wirelessEnabled
    readonly property string wifiName: root.net.activeInfo && root.net.activeInfo.ssid
                                       ? String(root.net.activeInfo.ssid)
                                       : root.net.activeInfo && root.net.activeInfo.hotspot ? qsTr("erişim noktası") : ""
    readonly property bool wifiConnecting: !!root.net.activeInfo && !!root.net.activeInfo.connecting
    readonly property bool bluetoothAvailable: root.bluetooth.available
    readonly property bool bluetoothOn: root.bluetooth.powered
    readonly property string bluetoothDevice: {
        const devices = root.bluetooth.devices || []
        for (let i = 0; i < devices.length; ++i) {
            if (devices[i].connected === true)
                return String(devices[i].name || devices[i].address || "")
        }
        return ""
    }

    property NetworkState net: NetworkState { active: root.active }
    property BluetoothState bluetooth: BluetoothState { active: root.active }

    function toggleWifi() { root.net.setWirelessEnabled(!root.wifiOn) }
    function toggleBluetooth() { root.bluetooth.setPowered(!root.bluetoothOn) }
}
