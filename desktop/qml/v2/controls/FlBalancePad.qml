import QtQuick
import DFEE

// Balance as one 2D pad: warm<->cool across, green<->magenta up and down (-100..100
// each). Drag moves the dot (moved), double-click centres it (reset). Controlled: the
// owner binds warmth and tint. `caption` reads e.g. "Warm 6 · Tint 0".
Rectangle {
    id: pad
    property real warmth: 0
    property real tint: 0
    property bool available: true
    signal moved(real warmth, real tint)
    signal reset()
    readonly property string caption: {
        const w = Math.round(warmth), t = Math.round(tint);
        const across = w > 0 ? "Warm " + w : w < 0 ? "Cool " + (-w) : "Neutral";
        const up = t > 0 ? "Magenta " + t : t < 0 ? "Green " + (-t) : "Tint 0";
        return across + " · " + up;
    }
    width: parent ? parent.width : 268
    height: 96
    radius: Theme.radiusPad
    opacity: available ? 1.0 : 0.4
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0; color: Theme.balanceCool }
        GradientStop { position: 0.5; color: Theme.control }
        GradientStop { position: 1; color: Theme.balanceWarm }
    }
    Rectangle {                                      // magenta (top) -> green (bottom)
        anchors.fill: parent
        radius: pad.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.balanceMagenta }
            GradientStop { position: 0.5; color: "transparent" }
            GradientStop { position: 1; color: Theme.balanceGreen }
        }
    }
    Rectangle { x: parent.width / 2; width: 1; height: parent.height; color: Theme.centreTick }
    Rectangle { y: parent.height / 2; width: parent.width; height: 1; color: Theme.centreTick }
    Rectangle {                                      // knob: a light ring
        width: 14; height: 14; radius: 7
        x: (pad.warmth + 100) / 200 * pad.width - width / 2
        y: (1 - (pad.tint + 100) / 200) * pad.height - height / 2
        color: "transparent"
        border.width: 2
        border.color: Theme.sliderKnob
        Rectangle { z: -1; anchors.fill: parent; anchors.margins: -1; radius: 8; color: "transparent"; border.width: 1; border.color: "#80000000" }
    }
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
