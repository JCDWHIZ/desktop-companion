import QtQuick

Item {
    id: root

    property string companionState: "idle"
    property string animationClip: "idle"
    property bool paused: false
    property int idleFrame: 0
    property int sleepFrame: 0

    readonly property real idleOffset: -1.5 + 1.5 * Math.cos(
                                           2 * Math.PI * idleFrame / 36)
    readonly property real sleepChestOpacity: 0.235 - 0.115 * Math.cos(
                                                  2 * Math.PI * (sleepFrame % 13) / 13)
    readonly property real sleepTextOpacity: 0.6 - 0.4 * Math.cos(
                                                2 * Math.PI * (sleepFrame % 10) / 10)

    width: 210
    height: 275
    y: animationClip === "idle" ? idleOffset : 0
    transformOrigin: Item.Bottom

    onAnimationClipChanged: {
        idleFrame = 0
        sleepFrame = 0
    }

    Timer {
        interval: 67
        repeat: true
        running: root.animationClip === "idle" && !root.paused
        onTriggered: root.idleFrame = (root.idleFrame + 1) % 36
    }

    Timer {
        interval: 200
        repeat: true
        running: root.animationClip === "sleep" && !root.paused
        onTriggered: root.sleepFrame = (root.sleepFrame + 1) % 130
    }

    Rectangle {
        id: shadow
        width: 120
        height: 16
        radius: 8
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        color: "#9008121f"
        scale: root.animationClip === "sleep" ? 1.3 : 1.0
    }

    Item {
        id: robotBody
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: shadow.top
        width: 180
        height: 245
        rotation: root.animationClip === "sleep" ? 73
                  : root.animationClip === "drowsy" ? 8 : 0
        transformOrigin: Item.Bottom

        Behavior on rotation {
            NumberAnimation { duration: 650; easing.type: Easing.InOutCubic }
        }

        Rectangle {
            id: torso
            width: 80
            height: 88
            radius: 28
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 44
            color: "#152a43"
            border.color: "#294f70"
            border.width: 3

            Rectangle {
                width: 25
                height: 25
                radius: 13
                anchors.centerIn: parent
                color: "#42e7ff"
                opacity: root.animationClip === "sleep" ? root.sleepChestOpacity
                         : root.animationClip === "drowsy" ? 0.45 : 0.9
            }
        }

        Rectangle {
            id: head
            width: 132
            height: 98
            radius: 40
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: torso.top
            anchors.bottomMargin: -8
            color: "#132943"
            border.color: "#315a7c"
            border.width: 4

            Rectangle {
                width: 102
                height: 55
                radius: 24
                anchors.centerIn: parent
                color: "#071523"
                border.color: "#24445d"

                Row {
                    anchors.centerIn: parent
                    spacing: 27

                    Repeater {
                        model: 2
                        Rectangle {
                            width: 22
                            height: root.animationClip === "sleep" ? 3
                                    : root.animationClip === "drowsy" ? 6 : 13
                            radius: 7
                            color: "#5af2ff"

                            Behavior on height {
                                NumberAnimation { duration: 250 }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            width: 8
            height: 25
            radius: 4
            anchors.horizontalCenter: head.horizontalCenter
            anchors.bottom: head.top
            color: "#335c7a"

            Rectangle {
                width: 15
                height: 15
                radius: 8
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.top
                color: "#5af2ff"
            }
        }

        Rectangle {
            id: leftArm
            width: 27
            height: 83
            radius: 14
            anchors.right: torso.left
            anchors.rightMargin: -5
            anchors.top: torso.top
            anchors.topMargin: 10
            color: "#183450"
            border.color: "#315a7c"
            transformOrigin: Item.TopRight
            rotation: root.animationClip === "wave" ? -145 : 8

            SequentialAnimation on rotation {
                running: root.animationClip === "wave"
                paused: root.paused
                loops: Animation.Infinite
                NumberAnimation { to: -130; duration: 230; easing.type: Easing.InOutSine }
                NumberAnimation { to: -155; duration: 230; easing.type: Easing.InOutSine }
            }
        }

        Rectangle {
            width: 27
            height: 83
            radius: 14
            anchors.left: torso.right
            anchors.leftMargin: -5
            anchors.top: torso.top
            anchors.topMargin: 10
            color: "#183450"
            border.color: "#315a7c"
            rotation: -8
        }

        Row {
            anchors.horizontalCenter: torso.horizontalCenter
            anchors.top: torso.bottom
            anchors.topMargin: -4
            spacing: 18

            Repeater {
                model: 2
                Rectangle {
                    width: 27
                    height: 58
                    radius: 13
                    color: "#183450"
                    border.color: "#315a7c"
                }
            }
        }
    }

    Text {
        visible: root.animationClip === "sleep"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 55
        text: "Z z z"
        color: "#7defff"
        font.pixelSize: 22
        font.bold: true
        opacity: root.sleepTextOpacity
    }
}
