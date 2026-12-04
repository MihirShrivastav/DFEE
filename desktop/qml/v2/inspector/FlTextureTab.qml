import QtQuick
import DFEE

// Texture tab: a live grain loupe at the top, the grain (matched to film speed, or by
// hand), halation and bloom. Reach is the UI name for halation_threshold, Glow for bloom.
Column {
    id: sec
    readonly property bool autoGrain: engine.filmControls.grain_auto === true
    spacing: 14

    FlButton {
        objectName: "grainDetailButton"
        text: detail.visible ? "Hide detail" : "Show detail"
        focusPolicy: Qt.StrongFocus
        enabled: engine.hasImage
        onClicked: detail.visible = !detail.visible
    }
    Flickable {
        id: detail
        objectName: "grainDetailView"
        width: parent.width
        height: visible ? 160 : 0
        visible: true
        clip: true
        interactive: visible
        contentWidth: detailImage.width
        contentHeight: detailImage.height
        boundsBehavior: Flickable.StopAtBounds
        focus: visible
        activeFocusOnTab: visible
        Accessible.name: "Grain and light detail; use arrow keys to move"
        Keys.onPressed: (event) => {
            const amount = event.modifiers & Qt.ShiftModifier ? 40 : 10
            if (event.key === Qt.Key_Left) contentX = Math.max(0, contentX - amount)
            else if (event.key === Qt.Key_Right) contentX = Math.min(contentWidth - width, contentX + amount)
            else if (event.key === Qt.Key_Up) contentY = Math.max(0, contentY - amount)
            else if (event.key === Qt.Key_Down) contentY = Math.min(contentHeight - height, contentY + amount)
            else return
            event.accepted = true
        }
        Image {
            id: detailImage
            readonly property real imageAspect: sourceSize.height > 0 ? sourceSize.width / sourceSize.height : 1
            width: Math.max(detail.width * 3, detail.height * 3 * imageAspect)
            height: width / imageAspect
            source: engine.hasImage && detail.visible ? "image://preview/frame?rev=" + engine.previewRevision : ""
            cache: false
            onStatusChanged: {
                if (status === Image.Ready && detail.contentX === 0 && detail.contentY === 0) {
                    detail.contentX = (detail.contentWidth - detail.width) / 2
                    detail.contentY = (detail.contentHeight - detail.height) / 2
                }
            }
        }
    }

    FlGroupLabel { text: "Grain" }
    Item {
        width: parent.width
        height: Theme.segmentHeight + 4
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Model"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "grainModelSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            model: ["Stock", "Classic", "Correlated"]
            currentIndex: engine.filmControls.grain_model === "classic" ? 1 :
                engine.filmControls.grain_model === "correlated" ? 2 : 0
            onActivated: (i) => engine.setFilmControl("grain_model", ["stock", "classic", "correlated"][i])
        }
    }
    FlSwitch {
        objectName: "grainAutoSwitch"
        label: engine.grainResolving ? "Resolving stock grain…" : "Match film speed"
        checked: sec.autoGrain
        enabled: !engine.grainResolving
        onToggled: engine.setAutoGrain(!checked)
        tip: "Automatically matches grain to the film speed (ISO) and stock. Turn off to seed and edit Amount, Size and Character by hand."
    }
    FlFilmSlider {
        controlKey: "grain_strength"; label: "Amount"
        fromLabel: "Clean"; toLabel: "Gritty"
        from: 0; to: 2; stepSize: 0.05; decimals: 2
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "How visible the grain is — the apparent film speed."
    }
    FlFilmSlider {
        controlKey: "grain_size"; label: "Size"
        fromLabel: "Fine"; toLabel: "Coarse"
        from: 0.1; to: 2; stepSize: 0.05; decimals: 2; neutral: 0.6
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "Particle size — larger reads as a coarser, higher-ISO stock."
    }
    FlFilmSlider {
        controlKey: "grain_roughness"; label: "Character"
        fromLabel: "Smooth"; toLabel: "Rough"
        from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 0.5
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "Irregularity of the grain clumping — higher is grittier and more organic, lower is finer and more even."
    }
    FlGroupLabel { text: "Halation" }
    FlFilmSlider {
        controlKey: "halation_strength"; label: "Strength"
        from: 0; to: 200; neutral: 100
        tip: "Strength of the warm red-orange glow that bleeds around bright edges against dark backgrounds."
    }
    FlSliderRow {                    // Reach = 100 - halation_threshold: right reaches further
        objectName: "ctl_halation_threshold"
        slider.objectName: "slider_halation_threshold"
        label: "Reach"
        from: 0; to: 100; neutral: 50
        value: 100 - Number(engine.filmControls.halation_threshold)
        trackPalette: Theme.colorTrackPalette("halation_threshold")
        fromLabel: "Only the brightest"; toLabel: "More highlights"
        tip: "How far into the highlights the glow reaches: left keeps it to the brightest lights, right lets more of the bright tones halate."
        onMoved: (v) => engine.setFilmControl("halation_threshold", 100 - v)
    }
    FlFilmSlider {
        controlKey: "halation_saturation"; label: "Color intensity"
        from: 0; to: 200; neutral: 100
        tip: "Color intensity of the halation only. 100 preserves the film stock's color."
    }
    FlFilmSlider {
        controlKey: "halation_color"; label: "Color"
        from: -100; to: 100; neutral: 0
        fromLabel: "Red"; toLabel: "Amber"
        tip: "Shift the halo toward red on the left or amber on the right. Zero preserves the stock color."
    }
    FlGroupLabel { text: "Bloom" }
    FlFilmSlider {
        controlKey: "bloom"; label: "Glow"
        from: 0; to: 100
        tip: "Soft optical glow spreading from the highlights, like light diffusing in the lens."
    }
}
