import QtQuick

Item {
    id: root

    property string animationClip: "neutral"
    property bool paused: false
    property int idleFrame: 0

    readonly property int frameColumn: animationClip === "idle" ? 1
                                    : animationClip === "wave" ? 2
                                    : animationClip === "sleep" ? 1
                                    : animationClip === "wake" ? 2 : 0
    readonly property int frameRow: animationClip === "drowsy" || animationClip === "sleep"
                                  || animationClip === "wake" ? 1 : 0
    readonly property real idleOffset: -1.5 + 1.5 * Math.cos(
                                           2 * Math.PI * idleFrame / 36)

    width: 210
    height: 275
    y: animationClip === "idle" ? idleOffset : 0
    transformOrigin: Item.Bottom

    onAnimationClipChanged: idleFrame = 0

    Timer {
        interval: 67
        repeat: true
        running: root.animationClip === "idle" && !root.paused
        onTriggered: root.idleFrame = (root.idleFrame + 1) % 36
    }

    Image {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        width: 252
        height: 252
        source: "qrc:/qt/qml/DesktopCompanion/assets/character/2d/robot-six-poses.png"
        sourceClipRect: Qt.rect(root.frameColumn * 512, root.frameRow * 512, 512, 512)
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }
}
