import QtQuick
import DFEE

// Floating spot removal toolbar, styled like FlCropToolbar (radius 12, translucent
// toolbar colour, inner hairline, soft shadow), in two rows: what the next spot or
// the selected one is (tool, Size, Feather, Opacity, Heal/Clone), then the session's
// actions (Undo, Redo, Find dust, Visualize, Clear, Cancel, Done). Size, Feather,
// Opacity and Heal/Clone edit the selected spot, or the next one when none is selected.
Item {
    id: bar
    objectName: "spotToolbar"
    property var spot: null                   // the selected spot's map, or null
    property real brush: 0.01
    property string newMode: "auto"
    property string tool: "spot"              // "spot" or "brush"
    property real newFeather: 0.5
    property real newOpacity: 1.0
    signal brushEdited(real radius)
    signal featherEdited(real feather)
    signal opacityEdited(real opacity)
    signal modeChosen(string mode)            // "auto" (Heal) or "clone"
    signal toolChosen(string tool)
    signal cancelRequested()
    signal doneRequested()
    readonly property real srcLong: Math.max(1, Number(engine.imageInfo.width || 1), Number(engine.imageInfo.height || 1))
    readonly property real size: spot ? Number(spot.radius) : brush
    readonly property bool cloning: (spot ? spot.mode : newMode) === "clone"
    width: Math.max(top.implicitWidth, actions.implicitWidth) + 24
    height: 88

    // Edits a field of the selected spot: live while dragging, one undo step on release.
    function editSpot(field, v, pressed) {
        const f = { commit: !pressed };
        f[field] = v;
        engine.updateSpot(bar.spot.id, f);
    }

    Rectangle {                                       // shadow
        anchors.fill: parent
        anchors.topMargin: 8
        anchors.bottomMargin: -10
        radius: 14
        color: "#59000000"
    }
    Rectangle {
        anchors.fill: parent
        radius: 12
        color: "#eb242426"
        border.width: 1
        border.color: "#14ffffff"
    }
    component Divider: Rectangle { width: 1; height: 22; color: "#1affffff"; anchors.verticalCenter: parent.verticalCenter }
    // A slider for one spot field (shown value / unit = stored value); commits once
    // when the drag ends. With no spot selected it sets the next spot's value.
    component SpotSlider: FlSliderRow {
        id: sr
        property string field: ""
        property real unit: 100
        signal defaultEdited(real v)
        anchors.verticalCenter: parent.verticalCenter
        onMoved: (v) => bar.spot ? bar.editSpot(field, v / unit, slider.pressed) : defaultEdited(v / unit)
        Connections {
            target: sr.slider
            function onPressedChanged() {
                if (!sr.slider.pressed && bar.spot) bar.editSpot(sr.field, sr.slider.value / sr.unit, false);
            }
        }
    }

    Row {
        id: top
        x: 12
        y: 6
        height: 36
        spacing: 10
        FlSegmented {
            objectName: "spotToolControl"
            anchors.verticalCenter: parent.verticalCenter
            model: ["Spot", "Brush"]
            currentIndex: bar.tool === "brush" ? 1 : 0
            onActivated: (i) => bar.toolChosen(i === 1 ? "brush" : "spot")
            FlTip {
                visible: toolHover.hovered
                text: "Spot removes a speck you click. Brush paints over hairs and floaters."
            }
            HoverHandler { id: toolHover }
        }
        Divider {}
        SpotSlider {
            objectName: "spotSizeSlider"
            width: 132
            label: "Size"
            suffix: " px"
            field: "radius"
            unit: bar.srcLong
            from: Math.max(1, Math.round(0.0005 * bar.srcLong)); to: Math.round(0.08 * bar.srcLong); stepSize: 1
            neutral: Math.round(0.01 * bar.srcLong)
            value: Math.round(bar.size * bar.srcLong)
            tip: bar.spot ? "Size of the selected spot. [ and ] change it."
                : bar.tool === "brush" ? "Width of the brush. [ and ] change it."
                : "How far around a click to look for the speck. [ and ] change it."
            onDefaultEdited: (v) => bar.brushEdited(v)
        }
        SpotSlider {
            objectName: "spotFeatherSlider"
            width: 124
            label: "Feather"
            field: "feather"
            from: 0; to: 100; stepSize: 1; neutral: 50
            value: Math.round((bar.spot ? Number(bar.spot.feather) : bar.newFeather) * 100)
            tip: "Softens the edge of the repair."
            onDefaultEdited: (v) => bar.featherEdited(v)
        }
        SpotSlider {
            objectName: "spotOpacitySlider"
            width: 124
            label: "Opacity"
            suffix: "%"
            field: "opacity"
            from: 0; to: 100; stepSize: 1; neutral: 100
            value: Math.round((bar.spot ? Number(bar.spot.opacity) : bar.newOpacity) * 100)
            tip: "How much of the repair shows. Lower lets some of the original through."
            onDefaultEdited: (v) => bar.opacityEdited(v)
        }
        Divider {}
        FlSegmented {
            objectName: "spotModeControl"
            anchors.verticalCenter: parent.verticalCenter
            model: ["Heal", "Clone"]
            currentIndex: bar.cloning ? 1 : 0
            onActivated: (i) => bar.modeChosen(i === 1 ? "clone" : "auto")
            FlTip {
                visible: modeHover.hovered
                text: "Heal blends the spot into its surroundings. Clone copies the source exactly."
            }
            HoverHandler { id: modeHover }
        }
    }

    Item {
        id: actions
        x: 12
        y: 46
        width: bar.width - 24
        height: 36
        implicitWidth: left.implicitWidth + right.implicitWidth + 24
        Row {
            id: left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            FlIconButton {
                objectName: "spotUndoButton"
                anchors.verticalCenter: parent.verticalCenter
                iconName: "arrow-u-up-left"
                tip: "Undo the last spot edit (Ctrl+Z)."
                enabled: engine.canUndoSpot
                opacity: enabled ? 1 : 0.35
                onClicked: engine.undoSpotEdit()
            }
            FlIconButton {
                objectName: "spotRedoButton"
                anchors.verticalCenter: parent.verticalCenter
                iconName: "arrow-u-up-right"
                tip: "Redo (Ctrl+Shift+Z)."
                enabled: engine.canRedoSpot
                opacity: enabled ? 1 : 0.35
                onClicked: engine.redoSpotEdit()
            }
            Divider {}
            FlButton {
                objectName: "spotFindDustButton"
                kind: "text"
                text: engine.findingDust ? "Finding dust…" : "Find dust"
                enabled: !engine.findingDust
                anchors.verticalCenter: parent.verticalCenter
                onClicked: engine.findDust(0.5)
                FlTip {
                    visible: findHover.hovered
                    text: "Finds dust in plain areas such as sky and adds a spot for each speck."
                }
                HoverHandler { id: findHover }
            }
            FlIconButton {
                objectName: "visualizeSpotsButton"
                anchors.verticalCenter: parent.verticalCenter
                iconName: "eye"
                tip: "Visualize spots. Shows dust and specks as high-contrast outlines."
                active: engine.visualizeSpots
                onClicked: engine.visualizeSpots = !engine.visualizeSpots
            }
            FlSliderRow {
                objectName: "visualizeThresholdSlider"
                anchors.verticalCenter: parent.verticalCenter
                width: 124
                visible: engine.visualizeSpots
                label: "Threshold"
                from: 0; to: 100; stepSize: 1; neutral: 50
                value: Math.round(engine.visualizeSpotsThreshold * 100)
                tip: "Higher shows fainter specks."
                onMoved: (v) => engine.visualizeSpotsThreshold = v / 100
            }
        }
        Row {
            id: right
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            FlButton {
                objectName: "spotClearButton"
                kind: "text"
                text: "Clear"
                enabled: engine.spots.length > 0
                anchors.verticalCenter: parent.verticalCenter
                onClicked: engine.clearSpots()
            }
            FlButton {
                objectName: "spotCancelButton"
                kind: "quiet"
                text: "Cancel"
                anchors.verticalCenter: parent.verticalCenter
                onClicked: bar.cancelRequested()
            }
            FlButton {
                objectName: "spotDoneButton"
                kind: "accent"
                text: "Done"
                anchors.verticalCenter: parent.verticalCenter
                onClicked: bar.doneRequested()
            }
        }
    }
}
