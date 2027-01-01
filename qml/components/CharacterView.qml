import QtQuick

Item {
    id: root

    property string animationClip: "neutral"
    property real fallDuration: 1
    property point attention
    property int heading: 1
    property bool paused: false
    property string renderer: rendererMode
    readonly property bool isRobot: renderer !== "placeholder" && renderer !== "twoDimensional"
    // The item whose contains() tells the robot from the space around him.
    readonly property Item hitArea: rendererLoader.item

    // The simple renderers know six poses; everything else looks like idling.
    readonly property string resolvedAnimationClip: {
        const simpleClips = ["neutral", "idle", "wave", "drowsy", "sleep", "wake"]
        return isRobot || simpleClips.indexOf(animationClip) !== -1 ? animationClip : "idle"
    }

    Loader {
        id: rendererLoader
        anchors.fill: parent
        source: root.renderer === "placeholder" ? "RobotPlaceholder.qml"
                : root.renderer === "twoDimensional" ? "Character2DPrototype.qml"
                : "CharacterRobot.qml"
    }

    // These come before the clip, which needs them when it starts.
    Binding {
        target: rendererLoader.item
        property: "attention"
        value: root.attention
        when: rendererLoader.item !== null && root.isRobot
    }

    Binding {
        target: rendererLoader.item
        property: "heading"
        value: root.heading
        when: rendererLoader.item !== null && root.isRobot
    }

    Binding {
        target: rendererLoader.item
        property: "fallDuration"
        value: root.fallDuration
        when: rendererLoader.item !== null && root.isRobot
    }

    Binding {
        target: rendererLoader.item
        property: "animationClip"
        value: root.resolvedAnimationClip
        when: rendererLoader.item !== null
    }

    Binding {
        target: rendererLoader.item
        property: "paused"
        value: root.paused
        when: rendererLoader.item !== null
    }
}
