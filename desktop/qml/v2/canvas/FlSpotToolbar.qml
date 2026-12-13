import QtQuick
import DFEE

// Floating spot removal toolbar, styled like FlCropToolbar (44 tall, radius 12,
// translucent toolbar colour, inner hairline, soft shadow). Size, mode, feather and
// opacity edit the selected spot, or the next spot when none is selected.
Item {
    id: bar
    objectName: "spotToolbar"
    property bool compact: false
    property var spot: null                   // the selected spot's map, or null
    property real brush: 0.005
    property string newMode: "auto"
    signal brushEdited(real radius)
    signal modeChosen(string mode)
    signal doneRequested()
    readonly property var modes: ["auto", "repair", "heal", "clone"]
    readonly property real srcLong: Math.max(1, Number(engine.imageInfo.width || 1), Number(engine.imageInfo.height || 1))
    readonly property real size: spot ? Number(spot.radius) : brush
    readonly property var modeLabels: ["Auto", "Repair", "Heal", "Clone"]
    readonly property int modeIndex: Math.max(0, modes.indexOf(spot ? spot.mode : newMode))
    width: row.implicitWidth + 24
    height: 44

    function editSpot(fields, commit) {
        if (!spot) return;
        fields.commit = commit;
        engine.updateSpot(spot.id, fields);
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
    // While a bar is dragged, edits stay out of history; the release (or a typed
    // value) records one step.
    component SpotBar: FlSliderRow {
        anchors.verticalCenter: parent.verticalCenter
        typable: true
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: bar.compact ? 8 : 10
        SpotBar {
            id: sizeRow
            objectName: "spotSizeSlider"
            width: bar.compact ? 116 : 132
            label: "Size"
            suffix: " px"
            from: Math.max(1, Math.round(0.0005 * bar.srcLong)); to: Math.round(0.08 * bar.srcLong); stepSize: 1
            neutral: Math.round(0.005 * bar.srcLong)
            value: Math.round(bar.size * bar.srcLong)
            tip: "Brush size. [ and ] make it smaller or larger."
            onMoved: (v) => bar.spot ? bar.editSpot({ radius: v / bar.srcLong }, !slider.pressed) : bar.brushEdited(v / bar.srcLong)
            Connections {
                target: sizeRow.slider
                function onPressedChanged() { if (!sizeRow.slider.pressed && bar.spot) bar.editSpot({ radius: sizeRow.slider.value / bar.srcLong }, true); }
            }
        }
        Divider {}
        FlSegmented {
            objectName: "spotModeControl"
            visible: !bar.compact
            anchors.verticalCenter: parent.verticalCenter
            model: ["Auto", "Repair", "Heal", "Clone"]
            currentIndex: bar.modeIndex
            onActivated: (i) => bar.modeChosen(bar.modes[i])
            FlTip {
                visible: modeHover.hovered
                text: "Auto picks Repair for faint dust and Heal for the rest. Clone copies the source exactly."
            }
            HoverHandler { id: modeHover }
        }
        FlButton {
            objectName: "spotModeButton"
            visible: bar.compact
            kind: "quiet"
            text: bar.modeLabels[bar.modeIndex]
            anchors.verticalCenter: parent.verticalCenter
            onClicked: modePicker.visible ? modePicker.close() : modePicker.open()
            FlListPopup {
                id: modePicker
                objectName: "spotModePicker"
                rowPrefix: "spotMode_"
                width: 130
                y: -height - 6
                currentId: String(bar.modeIndex)
                rows: bar.modeLabels.map((m, i) => ({ id: String(i), name: m, group: "", detail: "", art: "" }))
                onPicked: (id) => bar.modeChosen(bar.modes[Number(id)])
            }
        }
        Divider {}
        SpotBar {
            id: featherRow
            objectName: "spotFeatherSlider"
            width: bar.compact ? 116 : 132
            available: bar.spot !== null
            label: "Feather"
            from: 0; to: 100; stepSize: 1; neutral: 50
            value: bar.spot ? Math.round(Number(bar.spot.feather) * 100) : 50
            tip: "Softens the edge of the selected spot."
            onMoved: (v) => bar.editSpot({ feather: v / 100 }, !slider.pressed)
            Connections {
                target: featherRow.slider
                function onPressedChanged() { if (!featherRow.slider.pressed) bar.editSpot({ feather: featherRow.slider.value / 100 }, true); }
            }
        }
        SpotBar {
            id: opacityRow
            objectName: "spotOpacitySlider"
            width: bar.compact ? 116 : 132
            available: bar.spot !== null
            label: "Opacity"
            from: 0; to: 100; stepSize: 1; neutral: 100
            value: bar.spot ? Math.round(Number(bar.spot.opacity) * 100) : 100
            tip: "How strongly the selected spot is applied."
            onMoved: (v) => bar.editSpot({ opacity: v / 100 }, !slider.pressed)
            Connections {
                target: opacityRow.slider
                function onPressedChanged() { if (!opacityRow.slider.pressed) bar.editSpot({ opacity: opacityRow.slider.value / 100 }, true); }
            }
        }
        Divider {}
        FlIconButton {
            objectName: "visualizeSpotsButton"
            anchors.verticalCenter: parent.verticalCenter
            iconName: "eye"
            tip: "Visualize spots. Shows dust and specks as high-contrast outlines."
            active: engine.visualizeSpots
            onClicked: engine.visualizeSpots = !engine.visualizeSpots
        }
        SpotBar {
            objectName: "visualizeThresholdSlider"
            width: bar.compact ? 116 : 132
            visible: engine.visualizeSpots
            label: "Threshold"
            from: 0; to: 100; stepSize: 1; neutral: 50
            value: Math.round(engine.visualizeSpotsThreshold * 100)
            tip: "Higher shows fainter specks."
            onMoved: (v) => engine.visualizeSpotsThreshold = v / 100
        }
        Divider {}
        FlButton {
            objectName: "spotClearButton"
            kind: "text"
            text: "Clear"
            enabled: engine.spots.length > 0
            anchors.verticalCenter: parent.verticalCenter
            onClicked: engine.clearSpots()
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
