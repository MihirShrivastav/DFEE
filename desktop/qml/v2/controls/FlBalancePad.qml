import QtQuick
import QtQuick.Shapes
import DFEE

// Scan color as one square 2D pad (DESIGN.md "Scan color pad"): cool<->warm across,
// green<->magenta up and down (-100..100 each). Each edge carries its colour, fading to
// nothing at the middle, with a dark pool at the centre so neutral reads as neutral. A
// fine grid spans the pad, its two zero axes thicker, like a camera's white-balance grid.
// The label and the caption sit inside. Drag moves the knob (moved), double-click centres it
// (reset). Controlled: the owner binds warmth and tint. `caption` reads e.g. "Warm 6",
// "Cool 12 · Magenta 4" or "Neutral".
Rectangle {
    id: pad
    property real warmth: 0
    property real tint: 0
    property bool available: true
    signal moved(real warmth, real tint)
    signal reset()
    readonly property string caption: {
        const w = Math.round(warmth), t = Math.round(tint);
        const parts = [];
        if (w !== 0) parts.push((w > 0 ? "Warm " : "Cool ") + Math.abs(w));
        if (t !== 0) parts.push((t > 0 ? "Magenta " : "Green ") + Math.abs(t));
        return parts.length ? parts.join(" · ") : "Neutral";
    }
    readonly property bool edited: Math.round(warmth) !== 0 || Math.round(tint) !== 0
    width: parent ? parent.width : 268
    height: width
    radius: Theme.barRadius
    color: Theme.well
    opacity: available ? 1.0 : 0.35
    Rectangle {                                      // cool (left) -> warm (right)
        anchors.fill: parent
        radius: pad.radius
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.alpha(Theme.balanceCool, Theme.balanceSideAlpha) }
            GradientStop { position: 0.4999; color: Qt.alpha(Theme.balanceCool, 0) }
            GradientStop { position: 0.5001; color: Qt.alpha(Theme.balanceWarm, 0) }
            GradientStop { position: 1; color: Qt.alpha(Theme.balanceWarm, Theme.balanceSideAlpha) }
        }
    }
    Rectangle {                                      // magenta (top) -> green (bottom)
        anchors.fill: parent
        radius: pad.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(Theme.balanceMagenta, Theme.balanceEdgeAlpha) }
            GradientStop { position: 0.4999; color: Qt.alpha(Theme.balanceMagenta, 0) }
            GradientStop { position: 0.5001; color: Qt.alpha(Theme.balanceGreen, 0) }
            GradientStop { position: 1; color: Qt.alpha(Theme.balanceGreen, Theme.balanceEdgeAlpha) }
        }
    }
    Shape {                                          // the neutral pool at the centre
        anchors.fill: parent
        ShapePath {
            strokeWidth: -1
            fillGradient: RadialGradient {
                centerX: pad.width / 2; centerY: pad.height / 2; centerRadius: pad.width * 0.32
                focalX: centerX; focalY: centerY
                GradientStop { position: 0; color: Theme.balancePool }
                GradientStop { position: 1; color: "transparent" }
            }
            PathRectangle { x: 0; y: 0; width: pad.width; height: pad.height; radius: pad.radius }
        }
    }
    Repeater {                                       // fine grid, edge to edge
        model: Theme.balanceGridDivisions - 1
        delegate: Item {
            required property int index
            readonly property real t: (index + 1) / Theme.balanceGridDivisions
            visible: Math.abs(t - 0.5) > 0.001          // the axes are drawn below
            Rectangle { x: Math.round(pad.width * parent.t); y: 0; width: 1; height: pad.height; color: Theme.balanceGridLine }
            Rectangle { y: Math.round(pad.height * parent.t); x: 0; height: 1; width: pad.width; color: Theme.balanceGridLine }
        }
    }
    Rectangle { x: Math.round(pad.width / 2) - 1; y: 0; width: 2; height: pad.height; color: Theme.balanceGridAxis }
    Rectangle { y: Math.round(pad.height / 2) - 1; x: 0; height: 2; width: pad.width; color: Theme.balanceGridAxis }
    Text {
        x: 11; y: 7
        text: "Scan color"
        color: pad.edited ? Theme.labelEdited : Theme.textBody
        font.pixelSize: Theme.fontLabel
    }
    Text {
        anchors.right: parent.right
        anchors.rightMargin: 11
        y: 7
        text: pad.caption
        color: pad.edited ? Theme.text : Theme.textBody
        font.pixelSize: Theme.fontLabel
        font.features: { "tnum": 1 }
    }
    Rectangle {                                      // knob: a small light dot
        width: 7; height: 7; radius: 3.5
        x: (pad.warmth + 100) / 200 * pad.width - width / 2
        y: (1 - (pad.tint + 100) / 200) * pad.height - height / 2
        color: Theme.balanceKnob
        Rectangle { z: -1; anchors.fill: parent; anchors.margins: -1; anchors.topMargin: 0; anchors.bottomMargin: -2; radius: 5; color: Theme.tabShadow }
    }
    HoverHandler { id: hover; enabled: pad.available }
    FlTip { visible: hover.hovered; text: "Shifts the color of the whole scan evenly. Double-click to reset." }
    MouseArea {
        anchors.fill: parent
        enabled: pad.available
        preventStealing: true
        cursorShape: Qt.PointingHandCursor
        function emitAt(mouse) {
            const w = Math.round(Math.max(-100, Math.min(100, (mouse.x / Math.max(1, width) - 0.5) * 200)));
            const t = Math.round(Math.max(-100, Math.min(100, (0.5 - mouse.y / Math.max(1, height)) * 200)));
            pad.moved(w, t);
        }
        onPressed: (mouse) => emitAt(mouse)
        onPositionChanged: (mouse) => { if (pressed) emitAt(mouse); }
        onDoubleClicked: pad.reset()
    }
}
