import QtQuick
import QtQuick.Controls
import DFEE

// Shared behaviour of the tray strips (Roll, Films, Looks): a horizontal list that the
// mouse wheel scrolls sideways, that a drag pans and leaves where it was released, and
// that shows a dark rounded scroll bar under the tiles.
ListView {
    id: strip
    orientation: ListView.Horizontal
    leftMargin: 16
    rightMargin: 16
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    // No fling after a drag: the strip stays where it is let go. Qt's mouse fling on
    // Windows can snap a list back to where the drag began (QTBUG-104947).
    maximumFlickVelocity: 0

    readonly property real minContentX: originX - leftMargin
    readonly property real maxContentX: Math.max(minContentX, originX + contentWidth + rightMargin - width)
    function clampX(x) { return Math.max(minContentX, Math.min(maxContentX, x)); }

    NumberAnimation {
        id: wheelGlide
        target: strip
        property: "contentX"
        duration: 140
        easing.type: Easing.OutCubic
    }
    onDraggingChanged: if (dragging) wheelGlide.stop()

    // Either wheel axis scrolls sideways. A mouse notch glides about one tile; a
    // touchpad's pixel deltas move the strip directly.
    WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: (event) => {
            const px = event.pixelDelta;
            const pixel = px.x !== 0 || px.y !== 0;
            const d = pixel ? px : event.angleDelta;
            const delta = Math.abs(d.x) > Math.abs(d.y) ? d.x : d.y;
            if (pixel) {
                wheelGlide.stop();
                strip.contentX = strip.clampX(strip.contentX - delta);
            } else {
                const from = wheelGlide.running ? wheelGlide.to : strip.contentX;
                wheelGlide.stop();
                wheelGlide.to = strip.clampX(from - delta / 120 * 140);
                wheelGlide.start();
            }
        }
    }

    ScrollBar.horizontal: ScrollBar {
        id: bar
        objectName: strip.objectName + "ScrollBar"
        policy: strip.contentWidth + strip.leftMargin + strip.rightMargin > strip.width
                ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        leftPadding: 16
        rightPadding: 16
        topPadding: 0
        bottomPadding: 4
        readonly property bool engaged: bar.hovered || bar.pressed
        contentItem: Rectangle {
            implicitHeight: 6
            radius: 3
            color: bar.engaged ? "#4a4a50" : "#34343a"
            Behavior on color { ColorAnimation { duration: Theme.motionFast } }
        }
        background: Item {
            implicitHeight: 10
            Rectangle {                                 // the track, under the thumb
                x: bar.leftPadding
                y: bar.topPadding
                width: bar.availableWidth
                height: 6
                radius: 3
                color: Theme.inset
            }
        }
    }
}
