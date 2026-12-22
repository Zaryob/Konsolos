import QtQuick
import Konsolos.Common

// Terminal ana ekranı: başlık, sistem rozetleri ve 3x2 uygulama ızgarası.
FocusScope {
    id: root
    property SystemInfo info
    property var apps: []
    // Eight tiles per page (4 x 2); L/R pages when there are more.
    readonly property int perPage: 8
    property int page: 0
    readonly property int pageCount: Math.max(1, Math.ceil(apps.length / perPage))
    readonly property var pageApps: apps.slice(page * perPage, page * perPage + perPage)

    function setPage(p) {
        page = (p + pageCount) % pageCount
        grid.currentIndex = Math.min(grid.currentIndex, Math.max(0, pageApps.length - 1))
    }
    property var host: null           // AppHost: süreç içi uygulama durumları
    property var windowCounts: ({})   // apps.json kimliği -> açık pencere sayısı
    property var crashed: ({})        // apps.json kimliği -> true (çöktü)
    signal launchRequested(var app)

    // Kutu kimliğine karşılık gelen kabuk içi AppHost kaydı; dış uygulamada null.
    function inProcessEntry(id) {
        if (!root.host)
            return null
        // host.apps okunduğu için durum değişince kutu alt yazıları da yenilenir.
        const list = root.host.apps
        if (!list || list.length === 0)
            return null
        let entry = root.host.appByKey(id)
        if (!entry || !entry.id)
            entry = root.host.appById(id)
        if (!entry || !entry.qmlUrl || entry.qmlUrl.length === 0)
            return null
        return entry
    }

    function subtitleFor(app) {
        //: Uygulama kutusu alt yazısı: uygulama çöktü
        if (crashed && crashed[app.id]) return qsTr("çöktü")
        const entry = root.inProcessEntry(app.id)
        if (entry && entry.status !== undefined && entry.status !== null
                && entry.status.length > 0)
            return entry.status
        const n = windowCounts[app.id] || 0
        if (n > 0) return qsTr("%n pencere açık", "", n)
        if (!info) return app.subtitle ? qsTranslate("apps", app.subtitle) : ""
        switch (app.id) {
        case "files": return qsTr("~/ · %1 GB boş").arg(info.diskFreeGb.toFixed(0))
        case "network": return info.ipAddress
                              ? qsTr("%1 · %2").arg(info.networkName).arg(info.ipAddress)
                              : qsTr("bağlı değil")
        case "system": return qsTr("CPU %1°C · RAM %2").arg(info.cpuTemp.toFixed(0)).arg(qsTr("%%1").arg(info.ramPercent))
        default: return app.subtitle ? qsTranslate("apps", app.subtitle) : ""
        }
    }

    Item {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16; topMargin: 14 }
        height: 52

        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Row {
                spacing: 8
                Text {
                    text: root.info ? root.info.hostName : "konsolos"
                    color: Theme.text
                    font { family: Theme.mono; pixelSize: 22; bold: true; letterSpacing: -0.5 }
                }
                Text {
                    text: "~"
                    color: Theme.muted
                    font { family: Theme.mono; pixelSize: 22 }
                }
            }
            Text {
                //: %1 = cihaz modeli, %2 = çalışma süresi (ör. "3 sa 12 dk")
                text: root.info ? qsTr("%1 · çalışma süresi %2").arg(root.info.model).arg(root.info.uptimeText) : ""
                color: Theme.muted
                font { family: Theme.mono; pixelSize: 12 }
            }
        }

        Row {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 8
            Repeater {
                model: root.info ? [qsTr("CPU %1°C").arg(root.info.cpuTemp.toFixed(0)),
                                    //: %1 = yüzde değeri, ör. "%62"
                                    qsTr("RAM %1").arg(qsTr("%%1").arg(root.info.ramPercent)),
                                    qsTr("Disk %1").arg(qsTr("%%1").arg(root.info.diskPercent))] : []
                Rectangle {
                    required property string modelData
                    height: 28; width: chip.implicitWidth + 20; radius: 8
                    color: Theme.panel; border.color: Theme.border
                    Text {
                        id: chip
                        anchors.centerIn: parent
                        text: modelData
                        color: Theme.text
                        font { family: Theme.mono; pixelSize: 12 }
                    }
                }
            }
        }
    }

    // Page dots when there is more than one page (L/R turn them).
    Row {
        visible: root.pageCount > 1
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 3 }
        spacing: 6
        Repeater {
            model: root.pageCount
            delegate: Rectangle {
                required property int index
                width: index === root.page ? 16 : 6
                height: 6
                radius: 3
                color: index === root.page ? Theme.accent : Theme.border
            }
        }
    }

    GridView {
        id: grid
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
                  leftMargin: 16; rightMargin: 4; topMargin: 14; bottomMargin: root.pageCount > 1 ? 14 : 2 }
        cellWidth: Math.floor(width / 4)
        cellHeight: Math.floor(height / 2)
        // interactive yalnızca kaydırmayı kapatır; ok tuşları için gereken
        // keyNavigationEnabled varsayılan olarak interactive'e bağlıdır.
        interactive: false
        keyNavigationEnabled: true
        focus: true
        keyNavigationWraps: true
        model: root.pageApps
        delegate: Item {
            required property var modelData
            required property int index
            width: grid.cellWidth; height: grid.cellHeight
            AppTile {
                anchors { fill: parent; rightMargin: 12; bottomMargin: 12 }
                number: root.page * root.perPage + index + 1
                title: qsTranslate("apps", modelData.title || "")
                subtitle: root.subtitleFor(modelData)
                alert: !!(root.crashed && root.crashed[modelData.id])
                icon: modelData.icon
                iconColor: modelData.color
                current: grid.currentIndex === index
                onActivated: { grid.currentIndex = index; root.launchRequested(modelData) }
            }
        }
        // Ekli Keys, görünümün kendi keyPressEvent'inden önce çalışır:
        // rakamlar burada yakalanır, diğer tuşlar görünüme bırakılır.
        Keys.onPressed: (event) => {
            const n = event.key - Qt.Key_1
            if (n >= 0 && n < 8 && n < root.apps.length && event.modifiers === Qt.NoModifier) {
                root.launchRequested(root.apps[n])
                event.accepted = true
                return
            }
            if (root.pageCount > 1 && event.modifiers === Qt.NoModifier
                    && (event.key === Qt.Key_L || event.key === Qt.Key_R)) {
                root.setPage(root.page + (event.key === Qt.Key_R ? 1 : -1))
                event.accepted = true
                return
            }
            event.accepted = false
        }
        Keys.onReturnPressed: root.launchRequested(root.pageApps[currentIndex])
        Keys.onEnterPressed: root.launchRequested(root.pageApps[currentIndex])
        Keys.onSpacePressed: root.launchRequested(root.pageApps[currentIndex])
    }
}
