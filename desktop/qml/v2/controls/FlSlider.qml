import QtQuick
import QtQuick.Controls
import DFEE

// v2 slider. Ports v1 InspectorSlider behaviour: click/drag sets, modifier keys give
// precision drag, double-click resets to `neutral`, Left/Right nudge. Drawn as a bar
// (see `bar` below; DESIGN.md "Bar slider") or as a thin track with a knob.
Slider {
    id: control
    // MainV2.arrowKeysFree: a focused slider keeps Left/Right for nudging.
    readonly property bool keepsArrowKeys: true
    // The accent ring is for keyboard focus only (Tab), never after a mouse click.
    readonly property bool showsFocusRing: visualFocus
    property real neutral: 0
    property bool bipolar: false
    property var trackPalette: null          // {start, middle, end} for informational tracks
    // Bar form: a value marked by a short tick, such as where Auto scan put the slider.
    // NaN draws none.
    property real marker: NaN
    readonly property real markerPos: Math.max(0, Math.min(1, (marker - from) / Math.max(0.0001, to - from)))
    // Bar form: notches showing where a stepped slider stops. Every `notchStep` from
    // `neutral` gets a light notch, every `majorNotchStep` a heavier one; 0 draws none.
    property real notchStep: 0
    property real majorNotchStep: 0
    readonly property var notches: {
        const out = [];
        if (!(notchStep > 0)) return out;
        const first = Math.ceil((from - neutral) / notchStep - 1e-6);
        const last = Math.floor((to - neutral) / notchStep + 1e-6);
        for (let k = first; k <= last; ++k) {
            if (k === 0 && bipolar) continue;                 // the centre tick marks neutral
            const v = neutral + k * notchStep;
            const ratio = majorNotchStep > 0 ? Math.abs(k * notchStep / majorNotchStep) : 0.5;
            out.push({ pos: (v - from) / Math.max(0.0001, to - from),
                       major: majorNotchStep > 0 && Math.abs(ratio - Math.round(ratio)) < 1e-6 });
        }
        return out;
    }
    // Not `moved`: Slider already declares a parameterless moved() signal.
    signal valueMoved(real value)
    implicitHeight: bar ? Theme.barHeight : 18
    padding: 0

    function clampValue(v) { return Math.max(from, Math.min(to, v)); }
    function modifierScale(m) {
        if ((m & Qt.ControlModifier) && (m & Qt.ShiftModifier)) return 0.01;
        if (m & Qt.AltModifier) return 0.05;
        if (m & Qt.ShiftModifier) return 0.10;
        if (m & Qt.ControlModifier) return 0.25;
        return 1.0;
    }
    readonly property real step: stepSize > 0 ? stepSize : 1
    function commit(v, precision) {
        const quantum = step * (precision || 1);
        const next = clampValue(Math.round(v / quantum) * quantum);
        value = next;
        valueMoved(next);
    }
    readonly property real neutralPos: Math.max(0, Math.min(1, (neutral - from) / Math.max(0.0001, to - from)))

    // Two forms. `bar` (inspector, export; spec 2026-12-04-tablet-inspector): a 30px well
    // with an optional colour wash, a soft fill of light from the neutral point to a 2px
    // handle at the value; the owner draws the label and value on top. Otherwise the thin
    // 5px track with a 14px knob (crop toolbar).
    property bool bar: false
    property var wash: null                  // {from, to} hues, Theme.washFor(key)
    readonly property bool edited: Math.abs(value - neutral) > 0.0001
    // Fill span as fractions of the range: from the neutral point on two-way sliders,
    // from the start otherwise.
    readonly property real fillA: bipolar ? Math.min(visualPosition, neutralPos) : 0
    readonly property real fillB: bipolar ? Math.max(visualPosition, neutralPos) : visualPosition
    // The handle marks the value, kept 6px clear of the bar's ends.
    readonly property real handleX: Math.max(6, Math.min(width - 6, visualPosition * width))
    readonly property bool fillsLeft: bipolar && visualPosition < neutralPos
    // The fill runs from its origin (no edge: it fades in from nothing) to the handle, or
    // to the bar's end when the value is at an end of the range.
    readonly property real originX: (bipolar ? neutralPos : 0) * width
    readonly property real endX: fillsLeft ? (visualPosition <= 0.001 ? 0 : handleX)
                                           : (visualPosition >= 0.999 ? width : handleX)
    readonly property real fillX: Math.min(originX, endX)
    readonly property real fillW: Math.abs(endX - originX)

    background: Item {
        x: 0
        width: control.width
        height: control.height
        Rectangle {                                   // bar: the well
            visible: control.bar
            anchors.fill: parent
            radius: Theme.barRadius
            color: barHover.hovered && control.enabled ? Theme.wellHover : Theme.well
            border.width: control.showsFocusRing ? 1 : 0
            border.color: Theme.focusRing
            HoverHandler { id: barHover }
            Rectangle {                               // the wash: each side fades in its own hue
                id: washRect
                anchors.fill: parent
                radius: parent.radius
                visible: control.wash !== null && control.wash !== undefined
                readonly property color a: control.wash && control.wash.from ? control.wash.from : "#000000"
                readonly property color b: control.wash && control.wash.to ? control.wash.to : "#000000"
                readonly property real aAlpha: control.wash && control.wash.from ? Theme.washAlpha : 0
                readonly property real bAlpha: control.wash && control.wash.to ? Theme.washAlpha : 0
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(washRect.a, washRect.aAlpha) }
                    GradientStop { position: Math.max(0.0001, control.neutralPos - 0.0001); color: Qt.alpha(washRect.a, 0) }
                    GradientStop { position: Math.min(0.9999, control.neutralPos + 0.0001); color: Qt.alpha(washRect.b, 0) }
                    GradientStop { position: 1; color: Qt.alpha(washRect.b, washRect.bAlpha) }
                }
            }
            Rectangle {                               // centre tick (two-way)
                visible: control.bipolar
                x: Math.max(6, Math.min(control.width - 6, control.neutralPos * control.width))
                y: 11
                width: 1
                height: parent.height - 22
                color: Theme.centreTick
            }
            Repeater {                                // stop notches: a ruler on the bottom edge, below the text
                model: control.bar ? control.notches : []
                Rectangle {
                    required property var modelData
                    required property int index
                    objectName: control.objectName.length
                        ? control.objectName + (modelData.major ? "_notch_major_" : "_notch_minor_") + index : ""
                    x: Math.max(6, Math.min(control.width - 6, modelData.pos * control.width)) - width / 2
                    width: modelData.major ? 2 : 1
                    height: modelData.major ? 6 : 3
                    y: parent.height - 3 - height
                    radius: width / 2
                    color: modelData.major ? Theme.stopNotch : Theme.stopNotchMinor
                }
            }
            Rectangle {                               // marker tick, under the handle
                objectName: control.objectName.length ? control.objectName + "_marker" : ""
                visible: !isNaN(control.marker)
                z: 1                                  // above the fill
                x: Math.max(6, Math.min(control.width - 6, control.markerPos * control.width)) - 1
                y: 7
                width: 2
                height: parent.height - 14
                radius: 1
                color: Theme.accent
                opacity: 0.85
            }
            Rectangle {                               // the fill: light gathering toward the handle
                visible: control.fillW > 0.5
                x: control.fillX
                width: control.fillW
                height: parent.height
                // Round only the corners that meet the bar's own rounded ends.
                topLeftRadius: x < 0.5 ? Theme.barRadius : 0
                bottomLeftRadius: topLeftRadius
                topRightRadius: x + width > control.width - 0.5 ? Theme.barRadius : 0
                bottomRightRadius: topRightRadius
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: control.fillsLeft ? Theme.fillPeak : "transparent" }
                    GradientStop { position: control.fillsLeft ? 0.3 : 0.7; color: Theme.fillMid }
                    GradientStop { position: 1; color: control.fillsLeft ? "transparent" : Theme.fillPeak }
                }
            }
        }
        Rectangle {                                   // track (thin form)
            id: track
            visible: !control.bar
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 5
            radius: 2.5
            color: Theme.sliderTrack
            Rectangle {                               // informational color track
                id: infoTrack
                anchors.fill: parent
                radius: 2.5
                visible: control.trackPalette !== null
                opacity: 0.85
                // Quarter stops (q1, q3) are optional: a palette without them blends.
                readonly property var p: control.trackPalette
                function at(key, a, b) {
                    if (!p) return "transparent";
                    if (p[key] !== undefined) return p[key];
                    return Qt.tint(p[a], Qt.alpha(p[b], 0.5));
                }
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: control.trackPalette ? control.trackPalette.start : "transparent" }
                    GradientStop { position: 0.25; color: infoTrack.at("q1", "start", "middle") }
                    GradientStop { position: 0.5; color: control.trackPalette ? control.trackPalette.middle : "transparent" }
                    GradientStop { position: 0.75; color: infoTrack.at("q3", "middle", "end") }
                    GradientStop { position: 1; color: control.trackPalette ? control.trackPalette.end : "transparent" }
                }
            }
            Rectangle {                               // amount
                visible: control.trackPalette === null
                x: control.fillA * parent.width
                width: Math.max(0, (control.fillB - control.fillA) * parent.width)
                height: parent.height
                radius: 2.5
                color: Theme.sliderFill
            }
        }
        Rectangle {                                   // centre tick (thin form, two-way)
            visible: control.bipolar && !control.bar
            x: control.neutralPos * parent.width
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: 11
            color: Theme.centreTick
        }
    }

    handle: Rectangle {
        x: control.bar ? control.handleX - width / 2 : control.visualPosition * (control.width - width)
        anchors.verticalCenter: parent.verticalCenter
        width: control.bar ? 2 : 14
        height: control.bar ? 12 : 14
        radius: control.bar ? 1 : 7
        color: control.bar ? (control.edited ? Theme.handleEdited : Theme.handle) : Theme.sliderKnob
        border.width: !control.bar && control.showsFocusRing ? 3 : 0
        border.color: Theme.focusRing
        Rectangle { visible: !control.bar; z: -1; anchors.fill: parent; anchors.topMargin: 1; anchors.bottomMargin: -1; radius: 7; color: "#80000000" }
    }

    MouseArea {
        anchors.fill: parent
        anchors.topMargin: control.bar ? 0 : -6
        anchors.bottomMargin: control.bar ? 0 : -6
        preventStealing: true
        cursorShape: Qt.PointingHandCursor
        property real lastX: 0
        property real dragValue: 0
        onPressed: (mouse) => {
            control.forceActiveFocus();
            lastX = mouse.x;
            dragValue = control.value;
            if (mouse.modifiers === Qt.NoModifier) {
                dragValue = control.from + Math.max(0, Math.min(1, mouse.x / Math.max(1, width))) * (control.to - control.from);
                control.commit(dragValue, false);
                dragValue = control.value;
            }
        }
        onPositionChanged: (mouse) => {
            if (!pressed) return;
            dragValue = control.clampValue(dragValue + (mouse.x - lastX) / Math.max(1, width)
                                           * (control.to - control.from) * control.modifierScale(mouse.modifiers));
            lastX = mouse.x;
            control.commit(dragValue, control.modifierScale(mouse.modifiers));
        }
        onDoubleClicked: control.commit(control.neutral)
    }
    Keys.onLeftPressed: (e) => { control.commit(control.value - control.step * control.modifierScale(e.modifiers), control.modifierScale(e.modifiers)); e.accepted = true; }
    Keys.onRightPressed: (e) => { control.commit(control.value + control.step * control.modifierScale(e.modifiers), control.modifierScale(e.modifiers)); e.accepted = true; }
    // Esc gives the arrow keys back to photo navigation.
    Keys.onEscapePressed: (e) => {
        const w = control.Window.window;
        if (w && w.returnFocus) w.returnFocus();
        e.accepted = true;
    }
}
