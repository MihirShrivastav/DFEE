import QtQuick
import QtQuick.Window
import DFEE

// Photo canvas: Edited / Split / Side by side, zoom + pan, crop overlay, empty state,
// status line. Logic ported unchanged from v1 Main.qml (previewCanvas).
Rectangle {
    id: canvas
    objectName: "photoCanvas"
    color: Theme.canvas
    property int compareMode: 0          // bound from MainV2; never assigned here
    property bool peekBefore: false
    property alias zoom: imageArea.zoom
    readonly property int previewPixelEdge: Math.max(afterImg.sourceSize.width, afterImg.sourceSize.height)
    signal compareModeRequested(int mode)
    signal backgroundPressed()

    // ── Crop state ───────────────────────────────────────────────────
    property bool cropMode: false
    property real cropAspect: 0
    property real cropX: 0
    property real cropY: 0
    property real cropW: 1
    property real cropH: 1
    // The crop the photo had when crop mode started (Esc restores it).
    property real cropStartX: 0
    property real cropStartY: 0
    property real cropStartW: 1
    property real cropStartH: 1
    property real straightenStart: 0
    property int quadrantStart: 0
    property bool flipHStart: false
    property bool flipVStart: false

    // ── Spot removal state ───────────────────────────────────────────
    property bool spotMode: false
    property real spotBrush: 0.01            // radius, fraction of the source long edge
    property string spotNewMode: "auto"
    property string spotTool: "spot"          // "spot" (click a speck) or "brush" (paint)
    property real spotFeather: 0.5            // for the next spot
    property real spotOpacity: 1.0
    property string spotSelectedId: ""
    readonly property var selectedSpot: {
        const list = engine.spots;
        for (let i = 0; i < list.length; ++i) if (list[i].id === spotSelectedId) return list[i];
        return null;
    }

    // Crop mode belongs to one photo; never carry it (or its rectangle) to the next.
    // Spot mode stays on (dust sits in the same place on the next frame); the
    // selection does not.
    Connections {
        target: engine
        function onCurrentFileChanged() { canvas.cropMode = false; canvas.spotSelectedId = ""; }
    }

    function enterSpotMode() {
        if (cropMode) applyCropMode();
        compareModeRequested(0);
        spotMode = true;
        engine.beginSpotSession();
        spotOverlay.forceActiveFocus();
    }
    // Leaving the tool: Done keeps the session's spots as one History step,
    // Cancel puts back the spots the photo had when the tool opened.
    function exitSpotMode(commit) {
        if (!spotMode) return;
        if (commit === false) engine.cancelSpotSession();
        else engine.commitSpotSession();
        spotMode = false;
        spotSelectedId = "";
        engine.visualizeSpots = false;
    }
    function toggleSpotMode() { spotMode ? exitSpotMode(true) : enterSpotMode(); }
    function scaleSpotBrush(f) {
        const s = selectedSpot;
        if (s) engine.updateSpot(s.id, { radius: Math.max(0.0005, Math.min(0.15, Number(s.radius) * f)) });
        else spotBrush = Math.max(0.0005, Math.min(0.15, spotBrush * f));
    }
    function chooseSpotMode(m) {
        if (selectedSpot) engine.updateSpot(selectedSpot.id, { mode: m });
        else spotNewMode = m;
    }
    function deleteSelectedSpot() {
        if (spotSelectedId.length) engine.removeSpot(spotSelectedId);
        spotSelectedId = "";
    }

    function resetZoom() { imageArea.resetZoom(); }
    function setZoom(z, fx, fy) { imageArea.setZoom(z, fx, fy); }
    // Zoom about the photo's centre (imageArea coordinates, not the canvas's).
    function zoomCentered(z) { imageArea.setZoom(z, imageArea.width / 2, imageArea.height / 2); }
    function imageAspect() {
        return (afterImg.paintedHeight > 0) ? (afterImg.paintedWidth / afterImg.paintedHeight) : 1.0;
    }
    function enterCropMode() {
        if (spotMode) exitSpotMode();
        imageArea.resetZoom();
        cropX = engine.filmControls.crop_x;
        cropY = engine.filmControls.crop_y;
        cropW = engine.filmControls.crop_w;
        cropH = engine.filmControls.crop_h;
        cropStartX = cropX; cropStartY = cropY; cropStartW = cropW; cropStartH = cropH;
        straightenStart = Number(engine.filmControls.straighten_deg);
        quadrantStart = Number(engine.filmControls.rotate_quadrant);
        flipHStart = engine.filmControls.flip_h === true;
        flipVStart = engine.filmControls.flip_v === true;
        cropAspect = 0;                     // each session starts free, like the toolbar
        compareModeRequested(0);
        cropMode = true;
        engine.setCrop(0, 0, 1, 1);
    }
    function applyCropMode() {
        cropMode = false;
        engine.setCrop(cropX, cropY, cropW, cropH);
    }
    // Esc: put back everything crop mode can change — rectangle, straighten,
    // rotation and flips — as they were when the session started.
    function cancelCropMode() {
        cropMode = false;
        engine.setFilmControl("straighten_deg", straightenStart);
        engine.setFilmControl("rotate_quadrant", quadrantStart);
        engine.setFilmControl("flip_h", flipHStart);
        engine.setFilmControl("flip_v", flipVStart);
        engine.setCrop(cropStartX, cropStartY, cropStartW, cropStartH);
    }
    function resetCropMode() {
        engine.resetGeometry();
        cropAspect = 0;
        cropX = 0; cropY = 0; cropW = 1; cropH = 1;
    }
    function selectAspect(r) {
        if (r < 0) {
            cropAspect = 0;
            cropX = 0; cropY = 0; cropW = 1; cropH = 1;
            if (!cropMode) engine.setCrop(0, 0, 1, 1);
            return;
        }
        if (!cropMode) enterCropMode();
        if (r === 0) { cropAspect = 0; return; }
        const A = imageAspect();
        // Presets follow the photo's orientation: 3:2 on a portrait photo crops 2:3.
        if ((A < 1) !== (r < 1) && Math.abs(r - 1) > 0.0001) r = 1 / r;
        cropAspect = r;
        const R = r / A;
        let wN, hN;
        if (R >= 1) { wN = 1; hN = 1 / R; } else { hN = 1; wN = R; }
        cropW = wN; cropH = hN;
        cropX = (1 - wN) / 2; cropY = (1 - hN) / 2;
    }
    function updateCrop(grab, nx, ny) {
        const minS = 0.05;
        nx = Math.max(0, Math.min(1, nx));
        ny = Math.max(0, Math.min(1, ny));
        let l = cropX, t = cropY, r = cropX + cropW, b = cropY + cropH;
        if (grab.indexOf("l") >= 0) l = Math.min(nx, r - minS);
        if (grab.indexOf("r") >= 0) r = Math.max(nx, l + minS);
        if (grab.indexOf("t") >= 0) t = Math.min(ny, b - minS);
        if (grab.indexOf("b") >= 0) b = Math.max(ny, t + minS);
        if (cropAspect > 0 && grab.length === 2) {
            const ratioN = cropAspect / imageAspect();
            const ax = (grab.indexOf("l") >= 0) ? r : l;
            const ay = (grab.indexOf("t") >= 0) ? b : t;
            const wN = Math.abs(((grab.indexOf("l") >= 0) ? l : r) - ax);
            const hN = Math.abs(((grab.indexOf("t") >= 0) ? t : b) - ay);
            let w2 = Math.max(wN, hN * ratioN);
            if ((grab.indexOf("l") >= 0) && ax - w2 < 0) w2 = ax;
            if ((grab.indexOf("r") >= 0) && ax + w2 > 1) w2 = 1 - ax;
            let h2 = w2 / ratioN;
            if ((grab.indexOf("t") >= 0) && ay - h2 < 0) { h2 = ay; w2 = h2 * ratioN; }
            if ((grab.indexOf("b") >= 0) && ay + h2 > 1) { h2 = 1 - ay; w2 = h2 * ratioN; }
            l = (grab.indexOf("l") >= 0) ? ax - w2 : ax;
            r = (grab.indexOf("l") >= 0) ? ax : ax + w2;
            t = (grab.indexOf("t") >= 0) ? ay - h2 : ay;
            b = (grab.indexOf("t") >= 0) ? ay : ay + h2;
        }
        cropX = l; cropY = t; cropW = r - l; cropH = b - t;
    }

    // The camera's embedded JPEG, shown while a photo opens (the RAW decode takes
    // seconds); the first film frame replaces it. Unedited and uncropped by design.
    Image {
        id: provisionalPreview
        objectName: "provisionalPreview"
        anchors.fill: parent
        anchors.margins: 28
        anchors.bottomMargin: 28 + statusBar.height
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        cache: false
        sourceSize: Qt.size(1600, 1600)
        source: !engine.hasImage && engine.currentFile.length > 0
            ? "image://embedded/" + encodeURIComponent(engine.currentFile) : ""
        // > 2 px: a file without an embedded preview gets the provider's 2x2 placeholder.
        visible: source != "" && status === Image.Ready && implicitWidth > 2
    }

    Item {
        id: imageArea
        objectName: "imageArea"
        anchors.fill: parent
        anchors.margins: 28
        anchors.bottomMargin: 28 + statusBar.height
        visible: engine.hasImage
        clip: true

        readonly property string afterSrc: engine.hasImage ? ("image://preview/frame?rev=" + engine.previewRevision) : ""
        readonly property string beforeSrc: engine.hasBefore ? ("image://preview/before?rev=" + engine.beforeRevision) : ""
        readonly property bool split: canvas.compareMode === 1 && engine.hasBefore
        readonly property bool sideBySide: canvas.compareMode === 2 && engine.hasBefore
        readonly property bool peeking: canvas.peekBefore && engine.hasBefore && canvas.compareMode === 0
        property real zoom: 1.0
        onZoomChanged: detailTimer.restart()
        onWidthChanged: detailTimer.restart()
        onHeightChanged: detailTimer.restart()
        Timer {
            id: detailTimer
            interval: 250
            onTriggered: {
                const displayedEdge = Math.max(afterImg.paintedWidth, afterImg.paintedHeight)
                    * imageArea.zoom * canvas.Screen.devicePixelRatio;
                engine.setPreviewDetail(imageArea.zoomed || displayedEdge > 1120 ? 2048 : 1024);
            }
        }
        property real panX: 0.0
        property real panY: 0.0
        readonly property bool zoomed: zoom > 1.001

        function clampPan() {
            const maxX = Math.max(0, width * (zoom - 1) / 2);
            const maxY = Math.max(0, height * (zoom - 1) / 2);
            panX = Math.max(-maxX, Math.min(maxX, panX));
            panY = Math.max(-maxY, Math.min(maxY, panY));
        }
        function resetZoom() { zoom = 1.0; panX = 0.0; panY = 0.0; }
        function setZoom(nextZoom, focusX, focusY) {
            const oldZoom = zoom;
            const bounded = Math.max(1.0, Math.min(4.0, nextZoom));
            if (Math.abs(bounded - oldZoom) < 0.0001) return;
            const dx = focusX - width / 2;
            const dy = focusY - height / 2;
            panX = dx - (dx - panX) * bounded / oldZoom;
            panY = dy - (dy - panY) * bounded / oldZoom;
            zoom = bounded;
            clampPan();
        }

        Item {
            id: zoomSurface
            anchors.fill: parent
            transformOrigin: Item.Center
            scale: imageArea.zoom
            transform: Translate { x: imageArea.panX; y: imageArea.panY }
            Image {
                id: afterImg
                anchors.fill: parent
                fillMode: Image.PreserveAspectFit
                cache: false
                source: imageArea.peeking ? imageArea.beforeSrc : imageArea.afterSrc
                onStatusChanged: if (status === Image.Ready) detailTimer.restart()
                visible: !imageArea.sideBySide
            }
            Rectangle {
                visible: imageArea.peeking && !imageArea.sideBySide
                anchors { left: parent.left; top: parent.top; margins: 6 }
                width: peekLabel.implicitWidth + 16; height: 22; radius: 5
                color: "#8c000000"
                Text { id: peekLabel; anchors.centerIn: parent; text: "Before"; color: Theme.text; font.pixelSize: Theme.fontCaption; font.weight: Font.Medium }
            }
            Item {
                anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
                width: divider.x
                clip: true
                visible: imageArea.split
                Image { width: imageArea.width; height: imageArea.height; fillMode: Image.PreserveAspectFit; cache: false; source: imageArea.beforeSrc }
            }
            Rectangle {
                visible: imageArea.split
                anchors { left: parent.left; top: parent.top; margins: 6 }
                width: splitLabel.implicitWidth + 16; height: 22; radius: 5
                color: "#8c000000"
                Text { id: splitLabel; anchors.centerIn: parent; text: "Before"; color: Theme.text; font.pixelSize: Theme.fontCaption; font.weight: Font.Medium }
            }
            Item {
                id: divider
                visible: imageArea.split
                y: 0
                x: imageArea.width / 2
                width: 2
                height: imageArea.height
                Rectangle { anchors.fill: parent; color: Theme.knob }
                Rectangle {
                    anchors.centerIn: parent
                    width: 28; height: 28; radius: 14
                    color: Theme.knob
                    FlIcon { anchors.centerIn: parent; name: "arrows-left-right"; size: 16; color: Theme.inset }
                }
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -14
                    cursorShape: Qt.SizeHorCursor
                    drag.target: divider
                    drag.axis: Drag.XAxis
                    drag.minimumX: 0
                    drag.maximumX: imageArea.width
                }
            }
            Row {
                anchors.fill: parent
                visible: imageArea.sideBySide
                spacing: 2
                Item {
                    width: (parent.width - 2) / 2
                    height: parent.height
                    Image { anchors.fill: parent; fillMode: Image.PreserveAspectFit; cache: false; source: imageArea.beforeSrc }
                    Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 2 } text: "Before"; color: Theme.textSecondary; font.pixelSize: Theme.fontCaption }
                }
                Item {
                    width: (parent.width - 2) / 2
                    height: parent.height
                    Image { anchors.fill: parent; fillMode: Image.PreserveAspectFit; cache: false; source: imageArea.afterSrc }
                    Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 2 } text: "After"; color: Theme.textSecondary; font.pixelSize: Theme.fontCaption }
                }
            }
            FlSpotOverlay {
                id: spotOverlay
                anchors.fill: parent
                visible: canvas.spotMode && !imageArea.split && !imageArea.sideBySide && !imageArea.peeking && engine.hasImage
                image: afterImg
                frame: imageArea
                zoom: imageArea.zoom
                brush: canvas.spotBrush
                newMode: canvas.spotNewMode
                tool: canvas.spotTool
                newFeather: canvas.spotFeather
                newOpacity: canvas.spotOpacity
                selectedId: canvas.spotSelectedId
                onSelectRequested: (id) => canvas.spotSelectedId = id
                zoomed: imageArea.zoomed
                onWheelZoom: (p, up) => imageArea.setZoom(imageArea.zoom * (up ? 1.16 : 1 / 1.16), p.x, p.y)
                property point panFrom
                property real panX0: 0
                property real panY0: 0
                onPanStarted: (p) => { panFrom = p; panX0 = imageArea.panX; panY0 = imageArea.panY; }
                onPanMoved: (p) => {
                    imageArea.panX = panX0 + (p.x - panFrom.x);
                    imageArea.panY = panY0 + (p.y - panFrom.y);
                    imageArea.clampPan();
                }
            }
        }

        // Crop overlay (logic unchanged from v1).
        Item {
            id: cropOverlay
            anchors.fill: parent
            visible: canvas.cropMode && !imageArea.split && !imageArea.sideBySide && engine.hasImage
            readonly property real pw: afterImg.paintedWidth
            readonly property real ph: afterImg.paintedHeight
            readonly property real ox: (width - pw) / 2
            readonly property real oy: (height - ph) / 2
            readonly property real rx: ox + canvas.cropX * pw
            readonly property real ry: oy + canvas.cropY * ph
            readonly property real rw: canvas.cropW * pw
            readonly property real rh: canvas.cropH * ph
            readonly property bool free: canvas.cropAspect <= 0
            Rectangle { color: "#9e000000"; x: cropOverlay.ox; y: cropOverlay.oy; width: cropOverlay.pw; height: Math.max(0, cropOverlay.ry - cropOverlay.oy) }
            Rectangle { color: "#9e000000"; x: cropOverlay.ox; y: cropOverlay.ry + cropOverlay.rh; width: cropOverlay.pw; height: Math.max(0, (cropOverlay.oy + cropOverlay.ph) - (cropOverlay.ry + cropOverlay.rh)) }
            Rectangle { color: "#9e000000"; x: cropOverlay.ox; y: cropOverlay.ry; width: Math.max(0, cropOverlay.rx - cropOverlay.ox); height: cropOverlay.rh }
            Rectangle { color: "#9e000000"; x: cropOverlay.rx + cropOverlay.rw; y: cropOverlay.ry; width: Math.max(0, (cropOverlay.ox + cropOverlay.pw) - (cropOverlay.rx + cropOverlay.rw)); height: cropOverlay.rh }
            Rectangle {
                x: cropOverlay.rx; y: cropOverlay.ry; width: cropOverlay.rw; height: cropOverlay.rh
                color: "transparent"; border.width: 1; border.color: "#e6ffffff"
                Rectangle { color: "#47ffffff"; width: 1; height: parent.height; x: Math.round(parent.width / 3) }
                Rectangle { color: "#47ffffff"; width: 1; height: parent.height; x: Math.round(2 * parent.width / 3) }
                Rectangle { color: "#47ffffff"; height: 1; width: parent.width; y: Math.round(parent.height / 3) }
                Rectangle { color: "#47ffffff"; height: 1; width: parent.width; y: Math.round(2 * parent.height / 3) }
            }
            Repeater {
                model: [
                    { k: "lt", hx: cropOverlay.rx,                    hy: cropOverlay.ry,                    corner: true },
                    { k: "rt", hx: cropOverlay.rx + cropOverlay.rw,   hy: cropOverlay.ry,                    corner: true },
                    { k: "lb", hx: cropOverlay.rx,                    hy: cropOverlay.ry + cropOverlay.rh,   corner: true },
                    { k: "rb", hx: cropOverlay.rx + cropOverlay.rw,   hy: cropOverlay.ry + cropOverlay.rh,   corner: true },
                    { k: "t",  hx: cropOverlay.rx + cropOverlay.rw/2, hy: cropOverlay.ry,                    corner: false },
                    { k: "b",  hx: cropOverlay.rx + cropOverlay.rw/2, hy: cropOverlay.ry + cropOverlay.rh,   corner: false },
                    { k: "l",  hx: cropOverlay.rx,                    hy: cropOverlay.ry + cropOverlay.rh/2, corner: false },
                    { k: "r",  hx: cropOverlay.rx + cropOverlay.rw,   hy: cropOverlay.ry + cropOverlay.rh/2, corner: false }
                ]
                delegate: Rectangle {
                    visible: modelData.corner || cropOverlay.free
                    width: modelData.corner ? 12 : 10
                    height: width
                    radius: modelData.corner ? 2 : 5
                    color: "#f2ffffff"
                    border.width: 1; border.color: "#60000000"
                    x: modelData.hx - width / 2
                    y: modelData.hy - height / 2
                }
            }
            MouseArea {
                anchors.fill: parent
                enabled: canvas.cropMode
                cursorShape: grab === "" ? Qt.ArrowCursor : (grab === "move" ? Qt.SizeAllCursor : Qt.CrossCursor)
                property string grab: ""
                property real startNx: 0
                property real startNy: 0
                property real startCropX: 0
                property real startCropY: 0
                onPressed: (m) => {
                    const hs = 16;
                    const l = cropOverlay.rx, t = cropOverlay.ry;
                    const r = cropOverlay.rx + cropOverlay.rw, b = cropOverlay.ry + cropOverlay.rh;
                    const cx = (l + r) / 2, cy = (t + b) / 2;
                    const near = (px, py) => Math.abs(m.x - px) <= hs && Math.abs(m.y - py) <= hs;
                    const free = cropOverlay.free;
                    grab = "";
                    if (near(l, t)) grab = "lt";
                    else if (near(r, t)) grab = "rt";
                    else if (near(l, b)) grab = "lb";
                    else if (near(r, b)) grab = "rb";
                    else if (free && near(cx, t)) grab = "t";
                    else if (free && near(cx, b)) grab = "b";
                    else if (free && near(l, cy)) grab = "l";
                    else if (free && near(r, cy)) grab = "r";
                    else if (m.x > l && m.x < r && m.y > t && m.y < b) {
                        grab = "move";
                        startNx = (m.x - cropOverlay.ox) / cropOverlay.pw;
                        startNy = (m.y - cropOverlay.oy) / cropOverlay.ph;
                        startCropX = canvas.cropX;
                        startCropY = canvas.cropY;
                    }
                }
                onPositionChanged: (m) => {
                    if (grab === "" || cropOverlay.pw <= 0 || cropOverlay.ph <= 0) return;
                    const nx = (m.x - cropOverlay.ox) / cropOverlay.pw;
                    const ny = (m.y - cropOverlay.oy) / cropOverlay.ph;
                    if (grab === "move") {
                        canvas.cropX = Math.max(0, Math.min(1 - canvas.cropW, startCropX + nx - startNx));
                        canvas.cropY = Math.max(0, Math.min(1 - canvas.cropH, startCropY + ny - startNy));
                    } else {
                        canvas.updateCrop(grab, nx, ny);
                    }
                }
                onReleased: grab = ""
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: !canvas.cropMode && !spotOverlay.visible
            hoverEnabled: true
            cursorShape: pressed && imageArea.zoomed ? Qt.SizeAllCursor : Qt.ArrowCursor
            property real startX: 0
            property real startY: 0
            property real startPanX: 0
            property real startPanY: 0
            onPressed: (mouse) => {
                canvas.backgroundPressed();
                if (!imageArea.zoomed) { mouse.accepted = false; return; }
                startX = mouse.x; startY = mouse.y;
                startPanX = imageArea.panX; startPanY = imageArea.panY;
            }
            onPositionChanged: (mouse) => {
                if (!pressed || !imageArea.zoomed) return;
                imageArea.panX = startPanX + mouse.x - startX;
                imageArea.panY = startPanY + mouse.y - startY;
                imageArea.clampPan();
            }
            onWheel: (wheel) => {
                imageArea.setZoom(imageArea.zoom * (wheel.angleDelta.y > 0 ? 1.16 : 1 / 1.16), wheel.x, wheel.y);
                wheel.accepted = true;
            }
            onDoubleClicked: (mouse) => {
                if (imageArea.zoomed) imageArea.resetZoom();
                else imageArea.setZoom(2.0, mouse.x, mouse.y);
            }
        }
        MouseArea {
            objectName: "filmColorPickerArea"
            anchors.fill: parent
            visible: engine.colorPickerActive && !canvas.cropMode && !canvas.spotMode && !imageArea.split && !imageArea.sideBySide && !imageArea.peeking
            focus: visible
            readonly property bool keepsArrowKeys: true
            property real targetX: width / 2
            property real targetY: height / 2
            cursorShape: Qt.CrossCursor
            function sampleAt(x, y) {
                const p = mapToItem(afterImg, x, y)
                const ox = (afterImg.width - afterImg.paintedWidth) / 2
                const oy = (afterImg.height - afterImg.paintedHeight) / 2
                if (afterImg.paintedWidth <= 0 || afterImg.paintedHeight <= 0) {
                    engine.setColorPickerActive(false)
                    return
                }
                engine.pickColorFamily((p.x - ox) / afterImg.paintedWidth,
                                       (p.y - oy) / afterImg.paintedHeight)
            }
            onClicked: (mouse) => sampleAt(mouse.x, mouse.y)
            Keys.onPressed: (event) => {
                const step = event.modifiers & Qt.ShiftModifier ? 1 : 10
                if (event.key === Qt.Key_Escape) engine.setColorPickerActive(false)
                else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) sampleAt(targetX, targetY)
                else if (event.key === Qt.Key_Left) targetX = Math.max(0, targetX - step)
                else if (event.key === Qt.Key_Right) targetX = Math.min(width, targetX + step)
                else if (event.key === Qt.Key_Up) targetY = Math.max(0, targetY - step)
                else if (event.key === Qt.Key_Down) targetY = Math.min(height, targetY + step)
                else return
                event.accepted = true
            }
            Rectangle {
                x: parent.targetX - width / 2; y: parent.targetY - height / 2
                width: 14; height: 14; radius: 7
                color: "transparent"; border.width: 2; border.color: "white"
            }
        }
    }

    // While a film tile is hovered: say what the canvas shows and how to keep it.
    Rectangle {
        objectName: "peekChip"
        visible: engine.peekStock.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 12
        width: peekText.implicitWidth + 24
        height: 26
        radius: 13
        color: "#e6242426"
        border.width: 1
        border.color: Theme.hairline
        readonly property string filmName: {
            const m = engine.stockModel;
            for (let i = 0; i < m.length; ++i) if (m[i].id === engine.peekStock) return m[i].name;
            return engine.peekStock;
        }
        Text {
            id: peekText
            anchors.centerIn: parent
            text: "Previewing " + parent.filmName + " · click to apply · Esc to cancel"
            color: Theme.text
            font.pixelSize: Theme.fontCaption
        }
    }

    FlCropToolbar {
        visible: canvas.cropMode
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 18 + statusBar.height
        compact: canvas.width < 560
        onAspectChosen: (r) => canvas.selectAspect(r)
        onResetRequested: canvas.resetCropMode()
        onDoneRequested: canvas.applyCropMode()
    }

    FlSpotToolbar {
        visible: canvas.spotMode && engine.hasImage
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 18 + statusBar.height
        spot: canvas.selectedSpot
        brush: canvas.spotBrush
        newMode: canvas.spotNewMode
        tool: canvas.spotTool
        newFeather: canvas.spotFeather
        newOpacity: canvas.spotOpacity
        onBrushEdited: (r) => canvas.spotBrush = r
        onFeatherEdited: (f) => canvas.spotFeather = f
        onOpacityEdited: (o) => canvas.spotOpacity = o
        onToolChosen: (t) => { canvas.spotTool = t; canvas.spotSelectedId = ""; }
        onModeChosen: (m) => canvas.chooseSpotMode(m)
        onCancelRequested: canvas.exitSpotMode(false)
        onDoneRequested: canvas.exitSpotMode(true)
    }

    Column {
        anchors.centerIn: parent
        visible: !engine.hasImage && !provisionalPreview.visible
        spacing: 8
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Film Lab"; color: Theme.text; font.pixelSize: 28; font.weight: Font.DemiBold }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: engine.lightroomRoundTrip ? "Preparing your photo…" : "Open a photo or pick one from your library"
            color: Theme.textCaption
            font.pixelSize: Theme.fontBody
        }
    }

    Rectangle {
        id: statusBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: engine.status.length > 0 ? Math.max(36, statusText.implicitHeight + 18) : 0
        visible: height > 0
        color: "#e6161618"
        FlHairline { anchors.top: parent.top }
        Text {
            id: statusText
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 16
            anchors.rightMargin: showInFolderButton.visible ? showInFolderButton.width + 28 : 16
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            text: engine.status
            color: engine.status.startsWith("Open failed:") || engine.status.startsWith("Render failed:") || engine.status.startsWith("Export failed:") ? Theme.danger : Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlButton {
            id: showInFolderButton
            objectName: "showInFolderButton"
            kind: "text"
            text: "Show in folder"
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: engine.status.startsWith("Exported:") && engine.lastExportPath.length > 0
            onClicked: engine.showLastExport()
        }
    }
}
