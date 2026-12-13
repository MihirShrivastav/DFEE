import QtQuick
import QtQuick.Shapes
import DFEE

// Spot removal overlay. Lives inside the zoom surface, so it scales with the photo;
// strokes divide by `zoom` to stay a constant width on screen. Spots are stored in
// normalised source coordinates and drawn through engine.sourceToView, so they stay
// on their pixels when the crop, straighten or rotation changes.
//
// Spot tool: click a speck and the engine finds it inside the brush circle and fits
// the spot to it; drag while placing to set the circle yourself. Brush tool: paint
// over a hair or floater; the stroke heals from one source. Drag a spot or stroke to
// move it, drag its dashed source to move that. Space+drag, or a right/middle drag, pans.
Item {
    id: overlay
    objectName: "spotOverlay"
    property Item image                       // the painted preview Image
    property Item frame                       // the unscaled item the zoom surface sits in
    property real zoom: 1
    property bool zoomed: false
    property real brush: 0.01                 // search radius, fraction of the source long edge
    property string newMode: "auto"
    property string tool: "spot"              // "spot" (click a speck) or "brush" (paint)
    property real newFeather: 0.5
    property real newOpacity: 1.0
    property string selectedId: ""
    signal selectRequested(string id)
    signal wheelZoom(point at, bool up)       // `at` in `frame` coordinates
    signal panStarted(point at)               // `frame` coordinates
    signal panMoved(point at)

    readonly property real pw: image ? image.paintedWidth : 0
    readonly property real ph: image ? image.paintedHeight : 0
    readonly property real ox: (width - pw) / 2
    readonly property real oy: (height - ph) / 2
    readonly property real srcW: Math.max(1, Number(engine.imageInfo.width || 1))
    readonly property real srcH: Math.max(1, Number(engine.imageInfo.height || 1))
    readonly property real srcLong: Math.max(srcW, srcH)
    // View pixels per unit of source long edge. Reads imageInfo and filmControls so it
    // re-evaluates when the photo or its geometry changes.
    readonly property real unitPx: { engine.filmControls; engine.imageInfo; return engine.sourceLongEdgeToViewWidth(1) * pw; }
    readonly property real stroke: 1.5 / Math.max(1, zoom)
    readonly property real minRing: 6 / Math.max(1, zoom)

    function toView(x, y) {
        engine.filmControls; engine.imageInfo;
        const p = engine.sourceToView(x, y);
        return Qt.point(ox + p.x * pw, oy + p.y * ph);
    }
    function toSource(vx, vy) {
        return engine.viewToSource((vx - ox) / Math.max(1, pw), (vy - oy) / Math.max(1, ph));
    }
    function sourceCentre(s) {
        return Qt.point(s.x + Number(s.source_dx) * srcLong / srcW, s.y + Number(s.source_dy) * srcLong / srcH);
    }
    // A stroke's points in view coordinates (its path holds long-edge offsets).
    function strokeView(s, dx, dy) {
        const out = [], path = s.path || [];
        for (let i = 0; i + 1 < path.length; i += 2)
            out.push(toView(s.x + (Number(path[i]) + dx) * srcLong / srcW, s.y + (Number(path[i + 1]) + dy) * srcLong / srcH));
        return out;
    }
    function isStroke(s) { return s.path !== undefined && s.path.length >= 4; }
    function distanceToPolyline(pts, vx, vy) {
        let best = Infinity;
        for (let i = 0; i < pts.length; ++i) {
            const a = pts[i], b = pts[Math.min(i + 1, pts.length - 1)];
            const ex = b.x - a.x, ey = b.y - a.y, l2 = ex * ex + ey * ey;
            const t = l2 > 0 ? Math.max(0, Math.min(1, ((vx - a.x) * ex + (vy - a.y) * ey) / l2)) : 0;
            best = Math.min(best, Math.hypot(vx - a.x - t * ex, vy - a.y - t * ey));
        }
        return best;
    }
    function hasSource(s, i) {
        const modes = engine.spotModes;
        if (i < modes.length && modes[i] === "repair") return false;   // repaired in place
        return Math.abs(Number(s.source_dx)) > 1e-6 || Math.abs(Number(s.source_dy)) > 1e-6;
    }

    // Live drag state.
    property string grab: ""                  // "", "new", "paint", "spot", "source", "pan"
    property var paintPoints: []              // view points of the stroke being painted
    property string grabId: ""
    property point pressAt: Qt.point(0, 0)
    property point dragAt: Qt.point(0, 0)
    property bool dragged: false
    property real grabStartX: 0
    property real grabStartY: 0
    property bool spaceHeld: false
    focus: true
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Space && !event.isAutoRepeat) { spaceHeld = true; event.accepted = true; }
    }
    Keys.onReleased: (event) => {
        if (event.key === Qt.Key_Space && !event.isAutoRepeat) { spaceHeld = false; event.accepted = true; }
    }

    Repeater {
        model: engine.spots
        delegate: Item {
            id: spotItem
            width: overlay.width
            height: overlay.height
            required property var modelData
            required property int index
            readonly property bool selected: modelData.id === overlay.selectedId
            readonly property point c: overlay.toView(modelData.x, modelData.y)
            readonly property point sc: { const p = overlay.sourceCentre(modelData); return overlay.toView(p.x, p.y); }
            readonly property real rr: Math.max(overlay.minRing, Number(modelData.radius) * overlay.unitPx)
            readonly property bool showSource: selected && overlay.hasSource(modelData, index)
            readonly property real dx: sc.x - c.x
            readonly property real dy: sc.y - c.y
            readonly property real len: Math.sqrt(dx * dx + dy * dy)
            readonly property bool stroke: overlay.isStroke(modelData)
            // Re-evaluated with the geometry (toView reads filmControls and imageInfo).
            readonly property var pts: stroke ? overlay.strokeView(modelData, 0, 0) : []
            readonly property var srcPts: stroke && showSource
                ? overlay.strokeView(modelData, Number(modelData.source_dx), Number(modelData.source_dy)) : []

            // A stroke: its painted area, tinted; its source, dashed, when selected.
            Shape {
                visible: spotItem.stroke && spotItem.showSource
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "#33ffffff"; strokeWidth: spotItem.rr * 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: spotItem.srcPts }
                }
                ShapePath {
                    strokeColor: Theme.accent; strokeWidth: overlay.stroke; fillColor: "transparent"
                    strokeStyle: ShapePath.DashLine; dashPattern: [3, 3]
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: spotItem.srcPts }
                }
            }
            Shape {
                visible: spotItem.stroke
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "#8c000000"; strokeWidth: spotItem.rr * 2 + overlay.stroke * 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: spotItem.pts }
                }
                ShapePath {
                    strokeColor: spotItem.selected ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.55) : "#66ffffff"
                    strokeWidth: spotItem.rr * 2; fillColor: "transparent"
                    capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                    PathPolyline { path: spotItem.pts }
                }
            }

            // Selected spot: a line to its source, then the dashed source ring.
            Rectangle {
                visible: spotItem.showSource && !spotItem.stroke && spotItem.len > 2 * spotItem.rr
                x: spotItem.c.x + spotItem.dx / Math.max(1e-6, spotItem.len) * spotItem.rr
                y: spotItem.c.y + spotItem.dy / Math.max(1e-6, spotItem.len) * spotItem.rr - height / 2
                width: Math.max(0, spotItem.len - 2 * spotItem.rr)
                height: overlay.stroke
                color: Theme.accent
                transformOrigin: Item.Left
                rotation: Math.atan2(spotItem.dy, spotItem.dx) * 180 / Math.PI
                antialiasing: true
            }
            Shape {
                visible: spotItem.showSource && !spotItem.stroke
                x: spotItem.sc.x - spotItem.rr; y: spotItem.sc.y - spotItem.rr
                width: spotItem.rr * 2; height: width
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: "#8c000000"; strokeWidth: overlay.stroke * 2.4; fillColor: "transparent"
                    PathAngleArc { centerX: spotItem.rr; centerY: spotItem.rr; radiusX: spotItem.rr; radiusY: spotItem.rr; startAngle: 0; sweepAngle: 360 }
                }
                ShapePath {
                    strokeColor: Theme.accent; strokeWidth: overlay.stroke; fillColor: "transparent"
                    strokeStyle: ShapePath.DashLine; dashPattern: [3, 3]
                    PathAngleArc { centerX: spotItem.rr; centerY: spotItem.rr; radiusX: spotItem.rr; radiusY: spotItem.rr; startAngle: 0; sweepAngle: 360 }
                }
            }
            // The spot: a ring with a dark outer stroke, legible on any tone.
            Rectangle {
                visible: !spotItem.stroke
                x: spotItem.c.x - spotItem.rr - overlay.stroke; y: spotItem.c.y - spotItem.rr - overlay.stroke
                width: (spotItem.rr + overlay.stroke) * 2; height: width; radius: width / 2
                color: "transparent"; border.width: overlay.stroke; border.color: "#8c000000"
            }
            Rectangle {
                visible: !spotItem.stroke
                x: spotItem.c.x - spotItem.rr; y: spotItem.c.y - spotItem.rr
                width: spotItem.rr * 2; height: width; radius: width / 2
                color: "transparent"; border.width: overlay.stroke
                border.color: spotItem.selected ? Theme.accent : "#ffffff"
            }
        }
    }

    // The stroke being painted.
    Shape {
        visible: overlay.grab === "paint" && overlay.paintPoints.length > 0
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: "#66ffffff"; strokeWidth: overlay.brush * overlay.unitPx * 2; fillColor: "transparent"
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathPolyline { path: overlay.paintPoints }
        }
    }

    // Brush: where a click will look for a speck. While placing by drag it shows the circle.
    Rectangle {
        readonly property bool placing: overlay.grab === "new" && overlay.dragged && overlay.tool === "spot"
        readonly property real rr: placing
            ? Math.hypot(overlay.dragAt.x - overlay.pressAt.x, overlay.dragAt.y - overlay.pressAt.y)
            : overlay.brush * overlay.unitPx
        readonly property point at: placing ? overlay.pressAt : Qt.point(mouse.mouseX, mouse.mouseY)
        visible: (mouse.containsMouse && overlay.grab === "" && !overlay.spaceHeld) || placing
        x: at.x - rr; y: at.y - rr
        width: rr * 2; height: width; radius: width / 2
        color: "transparent"
        border.width: overlay.stroke; border.color: "#b3ffffff"
    }

    function hit(vx, vy) {
        const list = engine.spots;
        for (let i = list.length - 1; i >= 0; --i) {
            const s = list[i];
            const r = Math.max(minRing, Number(s.radius) * unitPx);
            if (isStroke(s)) {
                if (s.id === selectedId && hasSource(s, i)
                    && distanceToPolyline(strokeView(s, Number(s.source_dx), Number(s.source_dy)), vx, vy) <= r)
                    return { id: s.id, part: "source", s: s };
                if (distanceToPolyline(strokeView(s, 0, 0), vx, vy) <= r) return { id: s.id, part: "spot", s: s };
                continue;
            }
            if (s.id === selectedId && hasSource(s, i)) {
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
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        cursorShape: overlay.grab === "pan" || overlay.spaceHeld ? Qt.ClosedHandCursor
            : (overlay.grab === "spot" || overlay.grab === "source" ? Qt.SizeAllCursor : Qt.CrossCursor)
        onPressed: (m) => {
            overlay.forceActiveFocus();
            overlay.pressAt = Qt.point(m.x, m.y);
            overlay.dragAt = overlay.pressAt;
            overlay.dragged = false;
            if (overlay.spaceHeld || m.button !== Qt.LeftButton) {
                overlay.grab = "pan";
                overlay.panStarted(mapToItem(overlay.frame, m.x, m.y));
                return;
            }
            const h = overlay.hit(m.x, m.y);
            if (h) {
                overlay.grab = h.part;
                overlay.grabId = h.id;
                overlay.selectRequested(h.id);
                const p = h.part === "source" ? overlay.sourceCentre(h.s) : Qt.point(h.s.x, h.s.y);
                overlay.grabStartX = p.x;
                overlay.grabStartY = p.y;
            } else {
                const inside = m.x >= overlay.ox && m.x <= overlay.ox + overlay.pw
                    && m.y >= overlay.oy && m.y <= overlay.oy + overlay.ph;
                overlay.grab = !inside ? "" : overlay.tool === "brush" ? "paint" : "new";
                if (overlay.grab === "paint") overlay.paintPoints = [Qt.point(m.x, m.y)];
                if (overlay.grab === "") overlay.selectRequested("");
            }
        }
        onPositionChanged: (m) => {
            if (overlay.grab === "") return;
            if (overlay.grab === "pan") { overlay.panMoved(mapToItem(overlay.frame, m.x, m.y)); return; }
            overlay.dragAt = Qt.point(m.x, m.y);
            if (overlay.grab === "paint") {
                const pts = overlay.paintPoints, last = pts[pts.length - 1];
                if (Math.hypot(m.x - last.x, m.y - last.y) >= 2) overlay.paintPoints = pts.concat([Qt.point(m.x, m.y)]);
                overlay.dragged = true;
                return;
            }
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
            if (g === "paint") {
                const pts = overlay.paintPoints.map(p => { const s = overlay.toSource(p.x, p.y); return { x: s.x, y: s.y }; });
                overlay.paintPoints = [];
                const id = engine.addStroke(pts, overlay.brush, overlay.newMode, overlay.newFeather, overlay.newOpacity);
                if (id.length) overlay.selectRequested(id);
            } else if (g === "new") {
                const c = overlay.toSource(overlay.pressAt.x, overlay.pressAt.y);
                const r = overlay.dragged
                    ? Math.hypot(m.x - overlay.pressAt.x, m.y - overlay.pressAt.y) / Math.max(1, overlay.unitPx)
                    : overlay.brush;
                const id = engine.addSpot(c.x, c.y, r, overlay.newMode, overlay.newFeather, overlay.newOpacity);
                if (id.length) overlay.selectRequested(id);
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
