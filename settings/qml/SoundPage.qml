import QtQuick
import Konsolos.Common

// The volume of the device, and where the sound goes.
SettingList {
    id: page

    property bool shown: false

    onShownChanged: if (page.shown) volume.refresh()

    VolumeControl { id: volume }
    AudioOutputs { id: outputs; active: page.shown }

    rows: (volume.available ? [
        { "id": "volume", "title": qsTr("Ses"), "percent": volume.percent, "value": qsTr("%%1").arg(volume.percent) },
        { "id": "mute", "title": qsTr("Sustur"), "on": volume.muted }
    ] : []).concat(outputs.outputs.map((output) => ({
        "id": "output:" + output.id, "title": output.label,
        "hint": output.bluetooth ? qsTr("Bluetooth çıkışı") : qsTr("dahili çıkış"),
        "tag": output.current ? qsTr("seçili") : "", "action": qsTr("Buradan çal")
    })))

    onChanged: (id, direction) => { if (id === "volume") volume.step(direction * 5) }
    onActivated: (id) => {
        if (id === "mute") volume.toggleMute()
        else if (id.startsWith("output:")) outputs.select(parseInt(id.slice(7)))
    }

    Text {
        anchors.centerIn: parent
        visible: page.rows.length === 0
        text: qsTr("Ses aygıtı bulunamadı.")
        color: Theme.muted
        font { family: Theme.mono; pixelSize: 13 }
    }
}
