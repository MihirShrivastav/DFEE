import QtQuick
import DFEE

// Texture tab: a live grain loupe at the top, the grain (matched to film speed, or by
// hand), halation, bloom and the paper finish. Reach is the UI name for halation_threshold,
// Glow for bloom.
Column {
    id: sec
    readonly property bool autoGrain: engine.filmControls.grain_auto === true
    spacing: Theme.barGap

    FlButton {
        objectName: "grainDetailButton"
        kind: "well"
        width: parent.width
        text: detail.visible ? "Hide detail" : "Show detail"
        focusPolicy: Qt.StrongFocus
        enabled: engine.hasImage
        onClicked: detail.visible = !detail.visible
    }
    Flickable {
        id: detail
        objectName: "grainDetailView"
        width: parent.width
        height: visible ? 150 : 0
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
    FlSegmented {
        objectName: "grainModelSegmented"
        width: parent.width
        stretch: true
        model: ["Stock", "Classic", "Correlated"]
        currentIndex: engine.filmControls.grain_model === "classic" ? 1 :
            engine.filmControls.grain_model === "correlated" ? 2 : 0
        onActivated: (i) => engine.setFilmControl("grain_model", ["stock", "classic", "correlated"][i])
    }
    FlSwitch {
        objectName: "grainAutoSwitch"
        label: engine.grainResolving ? "Resolving stock grain…" : "Match film speed"
        checked: sec.autoGrain
        enabled: !engine.grainResolving
        onToggled: engine.setAutoGrain(!checked)
        tip: "Sets the grain automatically from the film and the photo's ISO. Turn it off to set the grain yourself."
    }
    FlFilmSlider {
        controlKey: "grain_strength"; label: "Amount"
        fromLabel: "Clean"; toLabel: "Gritty"
        from: 0; to: 2; stepSize: 0.05; decimals: 2
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "Sets how visible the grain is."
    }
    FlFilmSlider {
        controlKey: "grain_size"; label: "Size"
        fromLabel: "Fine"; toLabel: "Coarse"
        from: 0.1; to: 2; stepSize: 0.05; decimals: 2; neutral: 0.6
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "Sets the size of the grain. Larger grain looks coarser."
    }
    FlFilmSlider {
        controlKey: "grain_roughness"; label: "Character"
        fromLabel: "Smooth"; toLabel: "Rough"
        from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 0.5
        available: !sec.autoGrain; autoValue: sec.autoGrain
        tip: "Makes the grain rougher or finer."
    }
    FlGroupLabel { text: "Halation" }
    FlFilmSlider {
        controlKey: "halation_strength"; label: "Strength"
        from: 0; to: 200; neutral: 100
        tip: "Sets the strength of the red glow around bright lights. 100 is this film's own amount."
    }
    FlSliderRow {                    // Reach = 100 - halation_threshold: right reaches further
        objectName: "ctl_halation_threshold"
        slider.objectName: "slider_halation_threshold"
        label: "Reach"
        from: 0; to: 100; neutral: 50
        value: 100 - Number(engine.filmControls.halation_threshold)
        fromLabel: "Only the brightest"; toLabel: "More highlights"
        tip: "Sets which highlights glow. Higher values let more of the bright tones glow."
        onMoved: (v) => engine.setFilmControl("halation_threshold", 100 - v)
    }
    FlFilmSlider {
        controlKey: "halation_saturation"; label: "Color intensity"
        from: 0; to: 200; neutral: 100
        tip: "Sets how saturated the glow is. 100 is this film's own color."
    }
    FlFilmSlider {
        controlKey: "halation_color"; label: "Color"
        from: -100; to: 100; neutral: 0
        fromLabel: "Red"; toLabel: "Amber"
        tip: "Makes the glow redder or more amber."
    }
    FlGroupLabel { text: "Bloom" }
    FlFilmSlider {
        controlKey: "bloom"; label: "Glow"
        from: 0; to: 100
        tip: "Adds a soft glow around the highlights."
    }
    FlGroupLabel { text: "Paper finish" }
    FlSegmented {
        objectName: "paperFinishSegmented"
        width: parent.width
        stretch: true
        model: ["None", "Matte"]
        currentIndex: engine.filmControls.paper_finish === "matte" ? 1 : 0
        onActivated: (i) => engine.setFilmControl("paper_finish", ["none", "matte"][i])
        HoverHandler { id: paperHover }
        FlTip { visible: paperHover.hovered; text: "Sets the paper surface. Matte gives softer blacks and gentler colour." }
    }
}
