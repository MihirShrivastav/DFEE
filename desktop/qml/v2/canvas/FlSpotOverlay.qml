import QtQuick
import QtQuick.Shapes
import DFEE

// Spot removal overlay. Lives inside the zoom surface, so it scales with the photo;
// strokes divide by `zoom` to stay a constant width on screen. Spots are stored in
// normalised source coordinates and drawn through engine.sourceToView, so they stay
// on their pixels when the crop, straighten or rotation changes.
//
// Click places a spot at the brush size; press-and-drag sets its radius. Drag a
// circle to move the spot, drag the dashed circle to move its source.
Item {
    id: overlay
    objectName: "spotOverlay"
    property Item image                       // the painted preview Image
    property real zoom: 1
    property real brush: 0.005                // radius, fraction of the source long edge
    property string newMode: "auto"
    property string selectedId: ""
    signal spotPlaced(string id)
    signal selectRequested(string id)
    signal wheelZoom(point at, bool up)   // `at` in `frame` coordinates
    property Item frame                       // the unscaled item the zoom surface sits in

    readonly property real pw: image ? image.paintedWidth : 0
    readonly property real ph: image ? image.paintedHeight : 0
    readonly property real ox: (width - pw) / 2
    readonly property real oy: (height - ph) / 2
    readonly property real srcW: Math.max(1, Number(engine.imageInfo.width || 1))
    readonly property real srcH: Math.max(1, Number(engine.imageInfo.height || 1))
    readonly property real srcLong: Math.max(srcW, srcH)
    // View pixels per unit of source long edge; re-read when the geometry changes.
    readonly property real unitPx: { engine.filmControls; return engine.sourceLongEdgeToViewWidth(1) * pw; }
    readonly property real stroke: 1.5 / Math.max(1, zoom)

    function toView(x, y) {
        engine.filmControls;
        const p = engine.sourceToView(x, y);
        return Qt.point(ox + p.x * pw, oy + p.y * ph);
    }
    function toSource(vx, vy) {
        return engine.viewToSource((vx - ox) / Math.max(1, pw), (vy - oy) / Math.max(1, ph));
    }
    function sourceCentre(s) {
        return Qt.point(s.x + Number(s.source_dx) * srcLong / srcW, s.y + Number(s.source_dy) * srcLong / srcH);
    }
    function hasSource(s, i) {
        const m = resolvedMode(s, i);
        return m !== "repair" && (Math.abs(Number(s.source_dx)) > 1e-6 || Math.abs(Number(s.source_dy)) > 1e-6);
    }
    function resolvedMode(s, i) {
        const modes = engine.spotModes;
        if (i < modes.length && modes[i].length) return modes[i];
        return s.mode === "auto" ? "" : s.mode;
    }

    // Live drag state.
    property string grab: ""                  // "", "new", "spot", "source"
    property string grabId: ""
    property point pressAt: Qt.point(0, 0)
    property point dragAt: Qt.point(0, 0)
    property bool dragged: false
    property real grabStartX: 0
    property real grabStartY: 0

    // Connecting lines first, so circles sit above them.
    Repeater {
        model: engine.spots
        delegate: Item {
            required property var modelData
            required property int index
            readonly property point c: overlay.toView(modelData.x, modelData.y)
            readonly property point sc: { const p = overlay.sourceCentre(modelData); return overlay.toView(p.x, p.y); }
            readonly property real rr: Math.max(6 / Math.max(1, overlay.zoom), Number(modelData.radius) * overlay.unitPx)
            readonly property real dx: sc.x - c.x
            readonly property real dy: sc.y - c.y
            readonly property real len: Math.sqrt(dx * dx + dy * dy)
            visible: overlay.hasSource(modelData, index) && len > 2 * rr
            Rectangle {
                x: parent.c.x + parent.dx / parent.len * parent.rr
                y: parent.c.y + parent.dy / parent.len * parent.rr - height / 2
                width: Math.max(0, parent.len - 2 * parent.rr)
                height: overlay.stroke
                color: modelData.id === overlay.selectedId ? Theme.accent : "#d9ffffff"
                transformOrigin: Item.Left
                rotation: Math.atan2(parent.dy, parent.dx) * 180 / Math.PI
                antialiasing: true
            }
        }
    }

    Repeater {
        model: engine.spots
        delegate: Item {
            id: spotItem
            required property var modelData
            required property int index
            readonly property bool selected: modelData.id === overlay.selectedId
            readonly property point c: overlay.toView(modelData.x, modelData.y)
            readonly property point sc: { const p = overlay.sourceCentre(modelData); return overlay.toView(p.x, p.y); }
            // At least 6 px on screen, so a dust-sized spot stays visible and grabbable.
            readonly property real rr: Math.max(6 / Math.max(1, overlay.zoom), Number(modelData.radius) * overlay.unitPx)
            readonly property color ink: selected ? Theme.accent : "#ffffff"
            readonly property string mode: overlay.resolvedMode(modelData, index)

            // Source: dashed circle.
            Shape {
                visible: overlay.hasSource(spotItem.modelData, spotItem.index)
                x: spotItem.sc.x - spotItem.rr; y: spotItem.sc.y - spotItem.rr
                width: spotItem.rr * 2; height: width
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "#8c000000"; strokeWidth: overlay.stroke * 2.4; fillColor: "transparent"
                    PathAngleArc { centerX: spotItem.rr; centerY: spotItem.rr; radiusX: spotItem.rr; radiusY: spotItem.rr; startAngle: 0; sweepAngle: 360 }
                }
                ShapePath {
                    strokeColor: spotItem.ink; strokeWidth: overlay.stroke; fillColor: "transparent"
                    strokeStyle: ShapePath.DashLine; dashPattern: [3, 3]
                    PathAngleArc { centerX: spotItem.rr; centerY: spotItem.rr; radiusX: spotItem.rr; radiusY: spotItem.rr; startAngle: 0; sweepAngle: 360 }
                }
            }
            // Target: solid circle with a dark outer stroke, legible on any tone.
            Rectangle {
                x: spotItem.c.x - spotItem.rr - overlay.stroke; y: spotItem.c.y - spotItem.rr - overlay.stroke
                width: (spotItem.rr + overlay.stroke) * 2; height: width; radius: width / 2
                color: "transparent"; border.width: overlay.stroke; border.color: "#8c000000"
            }
            Rectangle {
                x: spotItem.c.x - spotItem.rr; y: spotItem.c.y - spotItem.rr
                width: spotItem.rr * 2; height: width; radius: width / 2
                color: "transparent"; border.width: overlay.stroke; border.color: spotItem.ink
            }
            // Mode badge: what Auto resolved to, or the chosen mode.
            Rectangle {
                visible: spotItem.mode.length > 0
                // Just outside the ring's lower right, so it never covers the spot.
                readonly property real s: 14 / Math.max(1, overlay.zoom)
                readonly property real d: (spotItem.rr + overlay.stroke * 2) * 0.707 + s * 0.5
                x: spotItem.c.x + d - s / 2
                y: spotItem.c.y + d - s / 2
                width: s; height: s; radius: s / 2
                color: spotItem.selected ? Theme.accent : "#e6242426"
                border.width: overlay.stroke * 0.67; border.color: "#59ffffff"
                Text {
                    anchors.centerIn: parent
                    text: spotItem.mode.charAt(0).toUpperCase()
                    color: "#ffffff"
                    font.pixelSize: 9 / Math.max(1, overlay.zoom)
                    font.weight: Font.DemiBold
                }
            }
        }
    }

    // Brush preview: follows the pointer; while placing by drag it shows the radius.
    Rectangle {
        readonly property bool placing: overlay.grab === "new" && overlay.dragged
        readonly property real rr: placing
            ? Math.hypot(overlay.dragAt.x - overlay.pressAt.x, overlay.dragAt.y - overlay.pressAt.y)
            : overlay.brush * overlay.unitPx
        readonly property point at: placing ? overlay.pressAt : Qt.point(mouse.mouseX, mouse.mouseY)
        visible: (mouse.containsMouse && overlay.grab === "") || placing
        x: at.x - rr; y: at.y - rr
        width: rr * 2; height: width; radius: width / 2
        color: "transparent"
        border.width: overlay.stroke; border.color: "#b3ffffff"
    }

    function hit(vx, vy) {
        const list = engine.spots;
        for (let i = list.length - 1; i >= 0; --i) {
            const s = list[i];
            const r = Math.max(6 / Math.max(1, zoom), Number(s.radius) * unitPx);
            if (hasSource(s, i)) {
                const p = sourceCentre(s), q = toView(p.x, p.y);
                if (Math.hypot(vx - q.x, vy - q.y) <= r) return { id: s.id, part: "source", s: s };
            }
            const c = toView(s.x, s.y);
            if (Math.hypot(vx - c.x, vy - c.y) <= r) return { id: s.id, part: "spot", s: s };
        }
        return null;
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: overlay.grab === "spot" || overlay.grab === "source" ? Qt.SizeAllCursor : Qt.CrossCursor
        onPressed: (m) => {
            overlay.forceActiveFocus();
            overlay.pressAt = Qt.point(m.x, m.y);
            overlay.dragAt = overlay.pressAt;
            overlay.dragged = false;
            const h = overlay.hit(m.x, m.y);
            if (h) {
                overlay.grab = h.part;
                overlay.grabId = h.id;
                overlay.selectRequested(h.id);
                const p = h.part === "source" ? overlay.sourceCentre(h.s) : Qt.point(h.s.x, h.s.y);
                overlay.grabStartX = p.x;
                overlay.grabStartY = p.y;
            } else {
                overlay.grab = m.x >= overlay.ox && m.x <= overlay.ox + overlay.pw
                    && m.y >= overlay.oy && m.y <= overlay.oy + overlay.ph ? "new" : "";
                if (overlay.grab === "") overlay.selectRequested("");
            }
        }
        onPositionChanged: (m) => {
            if (overlay.grab === "") return;
            overlay.dragAt = Qt.point(m.x, m.y);
            if (!overlay.dragged && Math.hypot(m.x - overlay.pressAt.x, m.y - overlay.pressAt.y) < 4) return;
            overlay.dragged = true;
            if (overlay.grab === "spot" || overlay.grab === "source") overlay.moveGrabbed(m.x, m.y, false);
        }
        onWheel: (w) => {
            overlay.wheelZoom(mapToItem(overlay.frame, w.x, w.y), w.angleDelta.y > 0);
            w.accepted = true;
        }
        onReleased: (m) => {
            const g = overlay.grab;
            overlay.grab = "";
            if (g === "new") {
                const c = overlay.toSource(overlay.pressAt.x, overlay.pressAt.y);
                const r = overlay.dragged
                    ? Math.hypot(m.x - overlay.pressAt.x, m.y - overlay.pressAt.y) / Math.max(1, overlay.unitPx)
                    : overlay.brush;
                const id = engine.addSpot(c.x, c.y, r);
                if (id.length) {
                    if (overlay.newMode !== "auto") engine.updateSpot(id, { mode: overlay.newMode });
                    overlay.selectRequested(id);
                    overlay.spotPlaced(id);
                }
            } else if ((g === "spot" || g === "source") && overlay.dragged) {
                overlay.moveGrabbed(m.x, m.y, true);
            }
            overlay.dragged = false;
        }
    }

    // Moves the grabbed spot or source by the pointer's travel since the press.
    function moveGrabbed(vx, vy, commit) {
        const a = toSource(pressAt.x, pressAt.y), b = toSource(vx, vy);
        const nx = grabStartX + (b.x - a.x), ny = grabStartY + (b.y - a.y);
        const s = engine.spots.find(t => t.id === grabId);
        if (!s) return;
        if (grab === "spot") {
            // The source moves with the spot: its offset is relative.
            engine.updateSpot(grabId, { x: nx, y: ny, commit: commit });
        } else {
            engine.updateSpot(grabId, {
                source_dx: (nx - s.x) * srcW / srcLong,
                source_dy: (ny - s.y) * srcH / srcLong,
                commit: commit
            });
        }
    }
}
