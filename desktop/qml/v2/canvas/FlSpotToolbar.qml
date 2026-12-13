import QtQuick
import DFEE

// Floating spot removal toolbar, styled like FlCropToolbar (44 tall, radius 12,
// translucent toolbar colour, inner hairline, soft shadow). Size and Heal/Clone edit
// the selected spot, or the next one when none is selected.
Item {
    id: bar
    objectName: "spotToolbar"
    property var spot: null                   // the selected spot's map, or null
    property real brush: 0.01
    property string newMode: "auto"
    signal brushEdited(real radius)
    signal modeChosen(string mode)            // "auto" (Heal) or "clone"
    signal cancelRequested()
    signal doneRequested()
    readonly property real srcLong: Math.max(1, Number(engine.imageInfo.width || 1), Number(engine.imageInfo.height || 1))
    readonly property real size: spot ? Number(spot.radius) : brush
    readonly property bool cloning: (spot ? spot.mode : newMode) === "clone"
    width: row.implicitWidth + 24
    height: 44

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

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 10
        FlSliderRow {
            id: sizeRow
            objectName: "spotSizeSlider"
            anchors.verticalCenter: parent.verticalCenter
            width: 140
            label: "Size"
            suffix: " px"
            from: Math.max(1, Math.round(0.0005 * bar.srcLong)); to: Math.round(0.08 * bar.srcLong); stepSize: 1
            neutral: Math.round(0.01 * bar.srcLong)
            value: Math.round(bar.size * bar.srcLong)
            tip: bar.spot ? "Size of the selected spot. [ and ] change it." : "How far around a click to look for the speck. [ and ] change it."
            onMoved: (v) => bar.spot
                ? engine.updateSpot(bar.spot.id, { radius: v / bar.srcLong, commit: !slider.pressed })
                : bar.brushEdited(v / bar.srcLong)
            Connections {
                target: sizeRow.slider
                function onPressedChanged() {
                    if (!sizeRow.slider.pressed && bar.spot)
                        engine.updateSpot(bar.spot.id, { radius: sizeRow.slider.value / bar.srcLong, commit: true });
                }
            }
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
        Divider {}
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
            width: 132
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
