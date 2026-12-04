import QtQuick
import DFEE

// Color mixer (Develop): how the film renders each color. Color character is the macro
// (the whole palette toward golden or cool); below it, the seven color families, all
// visible, edited by Hue, Saturation or Depth and optionally limited to one tonal range.
// Backend: film_character (film stage, exposure-aware). All edits palette.<family>; a
// tonal range edits crossover.families.<family>.<zone>. Scales per slider unit: hue
// 0.15 deg, saturation 0.005 chroma gain, depth -0.005 (+ deeper).
Column {
    id: mixer
    objectName: "colorMixer"
    spacing: Theme.barGap
    property bool available: true
    property int modeIndex: 0            // 0 hue, 1 saturation, 2 depth
    property int zoneIndex: 0            // 0 all, 1 shadows, 2 midtones, 3 highlights
    property int pickedFamily: -1        // the color picker's family, marked in the list
    readonly property var familyNames: ["red", "orange", "yellow", "green", "cyan", "blue", "magenta"]
    readonly property var familyLabels: ["Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Magenta"]
    readonly property var zoneNames: ["", "shadow", "midtone", "highlight"]
    readonly property var modeKeys: ["hue", "chroma", "depth"]
    readonly property string modeKey: modeKeys[modeIndex]
    readonly property var characterEdit: engine.filmControls.film_character || ({})
    readonly property bool characterSupported: !characterEdit.version || characterEdit.version === 2

    function scaleFor(key) { return key === "hue" ? 0.15 : key === "depth" ? -0.005 : 0.005 }
    function familyValue(family, key) {
        const zone = zoneNames[zoneIndex]
        const values = zone === "" ? ((characterEdit.palette || {})[family] || {})
            : (((((characterEdit.crossover || {}).families || {})[family] || {})[zone]) || {})
        return Number(values[key] || 0) / scaleFor(key)
    }
    function setFamilyValue(family, key, sliderValue) {
        if (!characterSupported) return
        const edit = JSON.parse(JSON.stringify(characterEdit))
        edit.version = 2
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
        if (sliderValue === 0) delete values[key]
        else values[key] = sliderValue * scaleFor(key)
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

    Connections {
        target: engine
        function onColorFamilyPicked(index) { mixer.pickedFamily = index }
    }

    FlFilmSlider {
        controlKey: "scan_palette"; label: "Color character"
        from: -100; to: 100; bipolar: true; available: mixer.available
        fromLabel: "Golden"; toLabel: "Cool"
        tip: "Moves the film's colors toward golden skin and lush greens, or toward neutral skin and deeper blues."
    }
    Text {
        width: parent.width
        visible: !mixer.characterSupported
        text: "This photo has an older film color edit. It is preserved."
        color: Theme.textSecondary
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
    }
    FlSegmented {
        objectName: "mixerMode"
        width: parent.width
        stretch: true
        model: ["Hue", "Saturation", "Depth"]
        currentIndex: mixer.modeIndex
        onActivated: (i) => mixer.modeIndex = i
    }
    Item {
        width: parent.width
        height: Theme.segmentBarHeight
        FlSegmented {
            objectName: "mixerZone"
            anchors.left: parent.left
            anchors.right: pickButton.left
            anchors.rightMargin: Theme.barGap
            stretch: true
            model: ["All", "Shadows", "Mid", "Highlights"]
            currentIndex: mixer.zoneIndex
            onActivated: (i) => mixer.zoneIndex = i
        }
        FlButton {
            id: pickButton
            objectName: "pickFilmColor"
            kind: "well"
            anchors.right: parent.right
            width: 64
            height: parent.height
            focusPolicy: Qt.StrongFocus
            text: engine.colorPickerActive ? "Cancel" : "Pick"
            enabled: engine.hasImage && mixer.available && mixer.characterSupported
            onClicked: engine.setColorPickerActive(!engine.colorPickerActive)
        }
        HoverHandler { id: zoneHover }
        FlTip { visible: zoneHover.hovered; text: "Limits your changes to one tonal range. Pick finds a color in the photo." }
    }
    Repeater {
        model: mixer.familyNames.length
        delegate: Item {
            id: familyRow
            required property int index
            readonly property string family: mixer.familyNames[index]
            width: parent.width
            height: row.height
            FlSliderRow {
                id: row
                width: parent.width
                objectName: "mixer_" + familyRow.family
                slider.objectName: "mixer_slider_" + familyRow.family
                label: mixer.familyLabels[familyRow.index]
                from: -100; to: 100; bipolar: true
                available: mixer.available && mixer.characterSupported
                value: mixer.familyValue(familyRow.family, mixer.modeKey)
                wash: Theme.mixerWash(familyRow.family, mixer.modeKey)
                tip: mixer.modeIndex === 0 ? "Shifts the hue of this color."
                   : mixer.modeIndex === 1 ? "Sets the saturation of this color."
                   : "Makes this color deeper or lighter, as denser or thinner dye would."
                onMoved: (v) => mixer.setFamilyValue(familyRow.family, mixer.modeKey, v)
            }
            Rectangle {                                // the color picker's family
                visible: mixer.pickedFamily === familyRow.index
                x: -5; width: 2; radius: 1
                y: 6; height: parent.height - 12
                color: Theme.accent
            }
        }
    }
}
