import QtQuick
import DFEE

// Color: the film's color character (dimmed on B&W stocks), split toning, then white
// balance and saturation.
FlInspectorSection {
    id: sec
    title: "Color"
    group: "color"
    readonly property bool mono: engine.currentStockMonochrome
    property int familyIndex: 0
    property int zoneIndex: 0
    property int neutralZoneIndex: 0
    readonly property var familyNames: ["red", "orange", "yellow", "green", "cyan", "blue", "magenta"]
    readonly property var zoneNames: ["", "shadow", "midtone", "highlight"]
    readonly property var characterEdit: engine.filmControls.film_character || ({})
    readonly property bool characterSupported: !characterEdit.version || characterEdit.version === 2
    function familyValue(key) {
        const edit = characterEdit
        const family = familyNames[familyIndex]
        const zone = zoneNames[zoneIndex]
        const values = zone === "" ? ((edit.palette || {})[family] || {})
            : (((((edit.crossover || {}).families || {})[family] || {})[zone]) || {})
        const scale = key === "hue" ? 0.15 : key === "depth" ? -0.005 : 0.005
        return Number(values[key] || 0) / scale
    }
    function setFamilyValue(key, sliderValue) {
        if (!characterSupported) return
        const edit = JSON.parse(JSON.stringify(characterEdit))
        edit.version = 2
        const family = familyNames[familyIndex]
        const zone = zoneNames[zoneIndex]
        let values
        if (zone === "") {
            edit.palette = edit.palette || {}
            edit.palette[family] = edit.palette[family] || {}
            values = edit.palette[family]
        } else {
            edit.crossover = edit.crossover || {}
            edit.crossover.families = edit.crossover.families || {}
            edit.crossover.families[family] = edit.crossover.families[family] || {}
            edit.crossover.families[family][zone] = edit.crossover.families[family][zone] || {}
            values = edit.crossover.families[family][zone]
        }
        const scale = key === "hue" ? 0.15 : key === "depth" ? -0.005 : 0.005
        if (sliderValue === 0) delete values[key]
        else values[key] = sliderValue * scale
        if (Object.keys(values).length === 0) {
            if (zone === "") {
                delete edit.palette[family]
                if (Object.keys(edit.palette).length === 0) delete edit.palette
            } else {
                delete edit.crossover.families[family][zone]
                if (Object.keys(edit.crossover.families[family]).length === 0) delete edit.crossover.families[family]
                if (Object.keys(edit.crossover.families).length === 0) delete edit.crossover.families
                if (Object.keys(edit.crossover).length === 0) delete edit.crossover
            }
        }
        if (Object.keys(edit).length === 1 && edit.version === 2) delete edit.version
        engine.setFilmCharacterEditScoped(edit, family + ":" + zone + ":" + key)
    }
    function neutralValue(key) {
        const zone = zoneNames[neutralZoneIndex + 1]
        const values = (((characterEdit.crossover || {}).neutral || {})[zone]) || {}
        return Number(values[key] || 0) / 0.00025
    }
    function setNeutralValue(key, sliderValue) {
        if (!characterSupported) return
        const edit = JSON.parse(JSON.stringify(characterEdit))
        edit.version = 2
        edit.crossover = edit.crossover || {}
        edit.crossover.neutral = edit.crossover.neutral || {}
        const zone = zoneNames[neutralZoneIndex + 1]
        edit.crossover.neutral[zone] = edit.crossover.neutral[zone] || {}
        const values = edit.crossover.neutral[zone]
        if (sliderValue === 0) delete values[key]
        else values[key] = sliderValue * 0.00025
        if (Object.keys(values).length === 0) {
            delete edit.crossover.neutral[zone]
            if (Object.keys(edit.crossover.neutral).length === 0) delete edit.crossover.neutral
            if (Object.keys(edit.crossover).length === 0) delete edit.crossover
        }
        if (Object.keys(edit).length === 1 && edit.version === 2) delete edit.version
        engine.setFilmCharacterEditScoped(edit, "neutral:" + zone + ":" + key)
    }
    summary: mono ? "B&W film" : ""

    FlGroupLabel { text: "Starting point" }
    FlSegmented {
        objectName: "colorStartingPoint"
        model: ["Balanced", "Rich", "Soft"]
        enabled: engine.hasImage && !sec.mono
        currentIndex: {
            const contrast = Number(engine.filmControls.contrast)
            const color = Number(engine.filmControls.emulsion_color_density)
            if (contrast === 0 && color === 0) return 0
            if (contrast === 20 && color === 20) return 1
            if (contrast === -20 && color === -15) return 2
            return -1
        }
        onActivated: (i) => engine.applyColorStartingPoint(["balanced", "rich", "soft"][i])
    }

    FlFilmSlider {
        controlKey: "film_color_density"; label: "Color density"
        from: 0; to: 200; neutral: 100; available: !sec.mono
        tip: "How dense and cohesive the film's colors are — forward for richer, deeper, more film-like color; back for a thinner, more digital look."
    }
    FlFilmSlider {
        controlKey: "emulsion_color_density"; label: "Color boost"
        from: -100; to: 100; bipolar: true; available: !sec.mono
        tip: "Changes the intensity of the film's color response. Brightness and color separation can also change."
    }
    FlFilmSlider {
        controlKey: "crossover"; label: "Crossover"
        from: 0; to: 200; neutral: 100; available: !sec.mono
        tip: "Strength of the film's natural color crossover — the way its dye layers render cool shadows and warm highlights (and shift greens/blues). 100 is the stock's authentic amount; higher exaggerates it, 0 removes it."
    }
    FlFilmSlider {
        controlKey: "highlight_color_hold"; label: "Highlight saturation"
        from: -100; to: 100; bipolar: true; available: !sec.mono
        tip: "How much color survives in the highlights — back bleaches bright areas toward clean white (rescues blown, over-warm highlights)."
    }
    FlFilmSlider {
        controlKey: "shadow_color_retention"; label: "Shadow saturation"
        from: -100; to: 100; bipolar: true; available: !sec.mono
        tip: "How much color survives in the shadows — forward keeps darks colorful, back mutes them toward neutral."
    }
    FlGroupLabel { text: "Film color detail" }
    FlButton {
        objectName: "pickFilmColor"
        focusPolicy: Qt.StrongFocus
        text: engine.colorPickerActive ? "Cancel color picker" : "Pick color"
        enabled: engine.hasImage && !sec.mono && sec.characterSupported
        onClicked: engine.setColorPickerActive(!engine.colorPickerActive)
    }
    Connections {
        target: engine
        function onColorFamilyPicked(index) { sec.familyIndex = index }
    }
    Text {
        width: parent.width
        visible: !sec.characterSupported
        text: "This photo has an older film color edit. It is preserved."
        color: Theme.textSecondary
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
    }
    FlSegmented {
        objectName: "characterFamilyWarm"
        model: ["Red", "Orange", "Yellow", "Green"]
        currentIndex: sec.familyIndex < 4 ? sec.familyIndex : -1
        onActivated: (i) => sec.familyIndex = i
    }
    FlSegmented {
        objectName: "characterFamilyCool"
        model: ["Cyan", "Blue", "Magenta"]
        currentIndex: sec.familyIndex >= 4 ? sec.familyIndex - 4 : -1
        onActivated: (i) => sec.familyIndex = i + 4
    }
    FlSegmented {
        objectName: "characterZone"
        model: ["All", "Shadow", "Mid", "High"]
        currentIndex: sec.zoneIndex
        onActivated: (i) => sec.zoneIndex = i
    }
    Repeater {
        model: [ { key: "hue", label: "Hue" }, { key: "chroma", label: "Intensity" }, { key: "depth", label: "Depth" } ]
        delegate: FlSliderRow {
            required property var modelData
            width: parent.width
            objectName: "character_" + modelData.key
            slider.objectName: "character_slider_" + modelData.key
            label: modelData.label
            from: -100; to: 100; bipolar: true
            available: !sec.mono && sec.characterSupported
            value: sec.familyValue(modelData.key)
            tip: "Adjusts the selected color family across a smooth range of neighboring hues."
            onMoved: (v) => sec.setFamilyValue(modelData.key, v)
        }
    }
    FlGroupLabel { text: "Neutral crossover" }
    FlSegmented {
        objectName: "characterNeutralZone"
        model: ["Shadows", "Midtones", "Highlights"]
        currentIndex: sec.neutralZoneIndex
        onActivated: (i) => sec.neutralZoneIndex = i
    }
    Repeater {
        model: [ { key: "b", label: "Cool / warm" }, { key: "a", label: "Green / magenta" } ]
        delegate: FlSliderRow {
            required property var modelData
            width: parent.width
            objectName: "character_neutral_" + modelData.key
            slider.objectName: "character_neutral_slider_" + modelData.key
            label: modelData.label
            from: -100; to: 100; bipolar: true
            available: !sec.mono && sec.characterSupported
            value: sec.neutralValue(modelData.key)
            tip: "Adjusts the selected tonal zone's neutral color response."
            onMoved: (v) => sec.setNeutralValue(modelData.key, v)
        }
    }
    FlFilmSlider {
        controlKey: "cg_crossbalance"; label: "Split toning"
        from: -100; to: 100; bipolar: true; available: !sec.mono
        tip: "Adds your own split-tone on top of the film — forward for teal shadows and warm highlights, back for the inverse."
    }
    Row {
        width: parent.width
        spacing: 12
        opacity: sec.mono ? 0.4 : 1.0
        enabled: !sec.mono
        FlToneSwatch { objectName: "swatch_shadow"; zone: "shadow"; label: "Shadow tint" }
        FlToneSwatch { objectName: "swatch_highlight"; zone: "highlight"; label: "Highlight tint" }
    }
    FlGroupLabel { text: "White balance" }
    FlFilmSlider {
        controlKey: "temp"; label: "Temperature"
        from: -100; to: 100; bipolar: true
        tip: "White balance warmth — forward warms (more amber), back cools (more blue)."
    }
    FlFilmSlider {
        controlKey: "tint"; label: "Tint"
        from: -100; to: 100; bipolar: true
        tip: "White balance green/magenta — forward toward magenta, back toward green."
    }
    FlFilmSlider {
        controlKey: "vibrance"; label: "Vibrance"
        from: -100; to: 100; bipolar: true
        tip: "Smart saturation that protects skin tones and already-saturated colors."
    }
    FlFilmSlider {
        controlKey: "saturation"; label: "Saturation"
        from: -100; to: 100; bipolar: true
        tip: "Overall color intensity, applied evenly to all hues."
    }
}
