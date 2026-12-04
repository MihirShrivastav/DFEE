import QtQuick
import DFEE

// Film color detail (Tune): the stock's 7 color families by tonal zone, the neutral
// crossover, split toning and tone swatches. Unchanged backend (film_character).
Column {
    id: sec
    spacing: Theme.barGap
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
    FlButton {
        objectName: "pickFilmColor"
        kind: "well"
        width: parent.width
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
        width: parent.width
        stretch: true
        model: ["Red", "Orange", "Yellow", "Green"]
        currentIndex: sec.familyIndex < 4 ? sec.familyIndex : -1
        onActivated: (i) => sec.familyIndex = i
    }
    FlSegmented {
        objectName: "characterFamilyCool"
        width: parent.width
        stretch: true
        model: ["Cyan", "Blue", "Magenta"]
        currentIndex: sec.familyIndex >= 4 ? sec.familyIndex - 4 : -1
        onActivated: (i) => sec.familyIndex = i + 4
    }
    FlSegmented {
        objectName: "characterZone"
        width: parent.width
        stretch: true
        model: ["All", "Shadow", "Mid", "High"]
        currentIndex: sec.zoneIndex
        onActivated: (i) => sec.zoneIndex = i
    }
    Repeater {
        model: [ { key: "hue", label: "Hue", tip: "Shifts the selected color family toward its neighboring hues, in the film's color response." },
                 { key: "chroma", label: "Intensity", tip: "How saturated the selected color family is. Right is more saturated, left more muted." },
                 { key: "depth", label: "Depth", tip: "How dark the selected color family is. Right makes it deeper and denser, as on film; left lighter." } ]
        delegate: FlSliderRow {
            required property var modelData
            width: parent.width
            objectName: "character_" + modelData.key
            slider.objectName: "character_slider_" + modelData.key
            label: modelData.label
            from: -100; to: 100; bipolar: true
            available: !sec.mono && sec.characterSupported
            value: sec.familyValue(modelData.key)
            tip: modelData.tip
            onMoved: (v) => sec.setFamilyValue(modelData.key, v)
        }
    }
    FlGroupLabel { text: "Neutral crossover" }
    FlSegmented {
        objectName: "characterNeutralZone"
        width: parent.width
        stretch: true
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
            tip: "Tints the grays in the selected tonal zone. Left and right move them toward the two colors named."
            onMoved: (v) => sec.setNeutralValue(modelData.key, v)
        }
    }
    FlFilmSlider {
        controlKey: "cg_crossbalance"; label: "Split toning"
        from: -100; to: 100; bipolar: true; available: !sec.mono
        tip: "Adds your own split tone on top of the film. Right gives teal shadows and warm highlights; left the reverse."
    }
    Row {
        width: parent.width
        spacing: 12
        opacity: sec.mono ? 0.4 : 1.0
        enabled: !sec.mono
        FlToneSwatch { objectName: "swatch_shadow"; zone: "shadow"; label: "Shadow tint" }
        FlToneSwatch { objectName: "swatch_highlight"; zone: "highlight"; label: "Highlight tint" }
    }
}
