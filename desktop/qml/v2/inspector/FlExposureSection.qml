import QtQuick
import QtQuick.Controls
import DFEE

// Exposure: where the scene sits before the film (As shot / Auto balanced) and the
// film's own exposure.
FlInspectorSection {
    id: sec
    title: "Exposure"
    group: "exposure"
    readonly property bool asShot: engine.filmControls.exposure_placement === "as_shot"
    summary: asShot ? "As shot" : "Auto balanced"

    Item {
        width: parent.width
        height: Theme.segmentHeight + 4
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Scene"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "placementSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            model: ["As shot", "Auto balanced"]
            currentIndex: sec.asShot ? 0 : 1
            onActivated: (i) => engine.setFilmControl("exposure_placement", i === 0 ? "as_shot" : "auto_balanced")
        }
        HoverHandler { id: sceneHover }
        FlTip {
            visible: sceneHover.hovered
            text: "Auto balanced sets a stock-aware starting exposure for the scene. As shot preserves the RAW's own exposure placement before the film response."
        }
    }
    FlFilmSlider {
        controlKey: "film_exposure_ev"
        label: "Film exposure"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true
        suffix: " EV"
        tip: "Virtual exposure (in stops) reaching the film before its tone and color response — like rating the stock faster or slower."
    }
    FlFilmSlider {
        readonly property bool lightKnown: engine.imageInfo.sceneLightKelvin !== undefined
        controlKey: "light_character"
        label: "Light character"
        from: 0; to: 100; stepSize: 1; decimals: 0
        available: lightKnown
        tip: lightKnown
            ? "How much of the shooting light's color the film keeps (shot under about "
              + engine.imageInfo.sceneLightKelvin + " K), from the RAW's recorded white balance. 0 matches a lab-neutral scan."
            : "Needs the RAW's recorded white balance."
    }
    FlFilmSlider {
        controlKey: "exposure"; label: "Brightness"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true; suffix: " EV"
        tip: "Adjusts the finished image brightness without changing film exposure."
    }
    FlButton {
        objectName: "exposureCompareButton"
        focusPolicy: Qt.StrongFocus
        text: engine.exposureComparisonPending ? "Rendering..." : "Compare exposures"
        enabled: engine.hasImage && !engine.exposureComparisonPending
        onClicked: engine.requestExposureComparison()
    }
    Row {
        objectName: "exposureComparison"
        width: parent.width
        spacing: 4
        visible: engine.exposureComparisonReady
        Repeater {
            model: 3
            delegate: Button {
                required property int index
                objectName: "exposureComparison" + index
                width: (parent.width - 8) / 3
                height: width * 0.78 + 24
                Accessible.name: "Film exposure " + Number(engine.exposureComparisonValues[index]).toFixed(2) + " EV"
                onClicked: engine.selectExposureComparison(index)
                background: Rectangle { color: Theme.control; radius: 4 }
                contentItem: Column {
                    spacing: 2
                    Image {
                        width: parent.width
                        height: width * 0.78
                        fillMode: Image.PreserveAspectFit
                        source: engine.exposureComparisonReady ? "image://preview/exposure" + index + "?rev=" + engine.exposureComparisonRevision : ""
                        cache: false
                    }
                    Text {
                        width: parent.width
                        text: engine.exposureComparisonReady ? Number(engine.exposureComparisonValues[index]).toFixed(2) + " EV" : ""
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontCaption
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }
    }
}
