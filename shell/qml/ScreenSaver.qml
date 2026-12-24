import QtQuick
import Konsolos.Common
import Konsolos.Media

// What moves over the black screen while nobody uses the device. The movement is left to the
// render thread (Animators), so that it costs little.
Item {
    id: root

    property string kind: "clock"

    clip: true

    Loader {
        anchors.fill: parent
        sourceComponent: root.kind === "stars" ? stars : root.kind === "rain" ? rain : clock
    }

    Component {
        id: clock

        Item {
            id: face

            Column {
                id: block
                spacing: 6
                x: (face.width - width) / 2
                y: (face.height - height) / 2

                Text {
                    id: time
                    anchors.horizontalCenter: parent.horizontalCenter
                    color: Theme.accent
                    font { family: Theme.mono; pixelSize: 84; bold: true; letterSpacing: -2 }
                }
                Text {
                    id: date
                    anchors.horizontalCenter: parent.horizontalCenter
                    color: "#8a8a8a"
                    font { family: Theme.mono; pixelSize: 16 }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, 420)
                    visible: MediaStatus.hasSong && MediaStatus.musicPlaying
                    text: [MediaStatus.songTitle, MediaStatus.songArtist].filter((s) => s.length > 0).join(" · ")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: "#6a6a6a"
                    font { family: Theme.mono; pixelSize: 13 }
                }
            }

            function show() {
                const now = new Date()
                time.text = Qt.formatTime(now, "HH:mm")
                //: Qt date format (QDate::toString); the order of the fields may differ by language
                date.text = now.toLocaleDateString(Qt.locale(), qsTr("d MMMM dddd"))
            }
            Component.onCompleted: show()
            Timer { interval: 1000; running: true; repeat: true; onTriggered: face.show() }

            // Goes somewhere else now and then, while it cannot be seen.
            SequentialAnimation {
                running: true
                loops: Animation.Infinite
                PauseAnimation { duration: 20000 }
                OpacityAnimator { target: block; from: 1; to: 0; duration: 900 }
                ScriptAction {
                    script: {
                        block.x = 20 + Math.random() * Math.max(0, face.width - block.width - 40)
                        block.y = 20 + Math.random() * Math.max(0, face.height - block.height - 40)
                    }
                }
                OpacityAnimator { target: block; from: 0; to: 1; duration: 900 }
            }
        }
    }

    Component {
        id: stars

        Item {
            id: sky

            Repeater {
                model: 70
                Rectangle {
                    id: star
                    required property int index
                    readonly property real angle: Math.random() * 2 * Math.PI
                    readonly property real near: 12 + Math.random() * 40
                    readonly property real far: sky.width * 0.65
                    readonly property int time: 3500 + Math.random() * 6000
                    readonly property int late: Math.random() * 6000

                    width: 2 + Math.random() * 2
                    height: width
                    radius: width / 2
                    color: index % 9 === 0 ? Theme.accent : "white"
                    opacity: 0
                    x: sky.width / 2
                    y: sky.height / 2

                    SequentialAnimation {
                        running: true
                        PauseAnimation { duration: star.late }
                        ParallelAnimation {
                            loops: Animation.Infinite
                            XAnimator {
                                target: star; duration: star.time; easing.type: Easing.InQuad
                                from: sky.width / 2 + Math.cos(star.angle) * star.near
                                to: sky.width / 2 + Math.cos(star.angle) * star.far
                            }
                            YAnimator {
                                target: star; duration: star.time; easing.type: Easing.InQuad
                                from: sky.height / 2 + Math.sin(star.angle) * star.near
                                to: sky.height / 2 + Math.sin(star.angle) * star.far
                            }
                            OpacityAnimator { target: star; duration: star.time; from: 0; to: 1 }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: rain

        Item {
            id: field

            readonly property string letters: "0123456789ABCDEF<>{}[]()=+-*/#$%&;:~^|"

            function strip(count) {
                const out = []
                for (let i = 0; i < count; ++i)
                    out.push(field.letters[Math.floor(Math.random() * field.letters.length)])
                return out.join("\n")
            }

            Repeater {
                model: Math.floor(field.width / 16)
                Item {
                    id: column
                    required property int index
                    readonly property int time: 4500 + Math.random() * 7000
                    readonly property int late: Math.random() * 7000

                    x: index * 16
                    y: -height
                    width: 16
                    height: tail.height + head.height

                    Text {
                        id: tail
                        text: field.strip(6 + Math.floor(Math.random() * 12))
                        color: Theme.accent
                        opacity: 0.25 + Math.random() * 0.5
                        font { family: Theme.mono; pixelSize: 15 }
                    }
                    Text {
                        id: head
                        anchors.top: tail.bottom
                        text: field.strip(1)
                        color: "white"
                        font { family: Theme.mono; pixelSize: 15; bold: true }
                    }

                    SequentialAnimation {
                        running: true
                        PauseAnimation { duration: column.late }
                        YAnimator {
                            target: column; duration: column.time; loops: Animation.Infinite
                            from: -column.height; to: field.height
                        }
                    }
                }
            }
        }
    }
}
