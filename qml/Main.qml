import QtQuick
import QtQuick.Window
import "components"

Window {
    id: companionWindow

    width: companionController.windowWidth
    height: companionController.windowHeight
    visible: !companionController.systemSuspended
    color: "transparent"
    title: "Desktop Companion"
    // Clicks beside the robot fall through; see InputRegionController.
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool | Qt.WindowDoesNotAcceptFocus

    property bool initialPlacementComplete: false

    function initializePlacement() {
        x = companionController.savedX >= 0
                ? companionController.savedX
                : Screen.virtualX + Screen.desktopAvailableWidth - width - 20
        y = Screen.virtualY + Screen.desktopAvailableHeight - height
        initialPlacementComplete = true
        companionController.attachWindow(companionWindow, character.hitArea)
        companionController.ensureWindowVisible()
    }

    Component.onCompleted: Qt.callLater(initializePlacement)

    onXChanged: positionSaveTimer.restart()

    // A new size grows from where he stands.
    property int previousWidth: 0
    onWidthChanged: {
        if (initialPlacementComplete) {
            x += Math.round((previousWidth - width) / 2)
            Qt.callLater(companionController.ensureWindowVisible)
        }
        previousWidth = width
    }

    Timer {
        id: positionSaveTimer
        interval: 350
        repeat: false
        onTriggered: {
            if (companionWindow.initialPlacementComplete)
                companionController.saveWindowPosition(companionWindow.x)
        }
    }

    CharacterView {
        id: character
        anchors.fill: parent
        animationClip: companionController.animationClip
        fallDuration: companionController.fallDuration
        attention: companionController.attention
        heading: companionController.heading
        paused: companionController.effectivePaused

        TapHandler {
            onDoubleTapped: companionController.chatRequested()
        }

        DragHandler {
            target: null
            dragThreshold: 4
            cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            onActiveChanged: active ? companionController.pickUp() : companionController.release()
        }
    }
}
