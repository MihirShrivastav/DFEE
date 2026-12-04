import QtQuick
import QtCore
import DFEE

// Tune tab: the digital layer on top of the film. Brightness, Contrast and Saturation
// are always visible; the deeper tools open as rows (a dot when edited). Earlier
// adjustments shows only on photos that still use retired controls.
Column {
    id: tune
    property int hslIndex: 0                 // 0 hue, 1 saturation, 2 luminance
    readonly property string hslSuffix: ["h", "s", "l"][hslIndex]
    spacing: Theme.barGap

    Settings {
        id: prefs
        category: "inspector"
        location: uiSettingsLocation
        property bool tuneToneOpen: false
        property bool tuneDetailOpen: false
        property bool tuneMixerOpen: false
        property bool tuneGradeOpen: false
        property bool tuneFilmColorOpen: false
        property bool tuneLegacyOpen: false
    }

    FlGroupLabel { text: "Finish" }
    FlFilmSlider {
        controlKey: "exposure"; label: "Brightness"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true; suffix: " EV"
        tip: "Finished-image brightness. It does not change film exposure (that is Exposure, on the Film tab)."
    }
    FlFilmSlider {
        controlKey: "contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true
        tip: "Finished-image contrast around the midtones."
    }
    FlFilmSlider {
        controlKey: "saturation"; label: "Saturation"
        from: -100; to: 100; bipolar: true
        tip: "Overall color intensity, applied evenly to all hues after the film."
    }

    Item { width: 1; height: 7 }
    Column {
        width: parent.width
        spacing: Theme.barGap
        FlDisclosureRow {
            objectName: "tuneRow_tone"
            title: "Tone"; subtitle: "Highlights, shadows, whites, blacks"; group: "tune_tone"
            open: prefs.tuneToneOpen
            onToggled: prefs.tuneToneOpen = !prefs.tuneToneOpen
            FlFilmSlider { controlKey: "highlights"; label: "Highlights"; from: -100; to: 100; bipolar: true; tip: "Recovers or brightens the brighter tones without moving whites." }
            FlFilmSlider { controlKey: "shadows"; label: "Shadow detail"; from: -100; to: 100; bipolar: true; tip: "Opens or deepens darker tones while preserving the black point." }
            FlFilmSlider { controlKey: "whites"; label: "Whites"; from: -100; to: 100; bipolar: true; tip: "Adjusts the brightest tones in the finished image." }
            FlFilmSlider { controlKey: "blacks"; label: "Shadow depth"; from: -100; to: 100; bipolar: true; tip: "Adjusts the darkest tones in the finished image." }
            FlFilmSlider { controlKey: "midtones"; label: "Midtones"; from: -100; to: 100; bipolar: true; tip: "Brightness of the mid-tones, leaving the extremes anchored." }
            FlFilmSlider {
                controlKey: "rendered_input"; label: "Preserve rendered tone"
                from: 0; to: 100; neutral: 80
                tip: "Higher keeps the photo's developed exposure and tone and applies the film look gently, protecting skies and bright highlights from being pushed again. Lower lets the film's full tone curve through."
            }
        }
        FlDisclosureRow {
            objectName: "tuneRow_detail"
            title: "Detail"; subtitle: "Sharpening, clarity, dehaze"; group: "tune_detail"
            open: prefs.tuneDetailOpen
            onToggled: prefs.tuneDetailOpen = !prefs.tuneDetailOpen
            FlFilmSlider { controlKey: "texture"; label: "Texture"; from: -100; to: 100; bipolar: true; tip: "Medium-scale detail like skin and foliage: forward enhances, back smooths." }
            FlFilmSlider { controlKey: "clarity"; label: "Clarity"; from: -100; to: 100; bipolar: true; tip: "Midtone local contrast: forward adds punch and presence, back softens." }
            FlFilmSlider { controlKey: "dehaze"; label: "Dehaze"; from: -100; to: 100; bipolar: true; tip: "Cuts or adds atmospheric haze and low-contrast veiling." }
            FlFilmSlider { controlKey: "sharpness"; label: "Sharpening"; from: 0; to: 2; stepSize: 0.05; decimals: 2; tip: "Edge sharpening amount." }
            FlFilmSlider { controlKey: "sharpness_mask"; label: "Sharpening mask"; from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 0.5; tip: "Limits sharpening to edges, protecting smooth areas (like skies) from being sharpened into noise." }
        }
        FlDisclosureRow {
            objectName: "tuneRow_mixer"
            title: "Color mixer"; subtitle: "HSL"; group: "tune_mixer"
            open: prefs.tuneMixerOpen
            onToggled: prefs.tuneMixerOpen = !prefs.tuneMixerOpen
            FlFilmSlider { controlKey: "vibrance"; label: "Vibrance"; from: -100; to: 100; bipolar: true; tip: "Smart saturation that protects skin tones and already-saturated colors." }
        FlSegmented {
            objectName: "hslSegmented"
            width: parent.width
            stretch: true
            model: ["Hue", "Saturation", "Luminance"]
            currentIndex: tune.hslIndex
            onActivated: (i) => tune.hslIndex = i
        }
        Repeater {
            model: [
                { key: "red", label: "Red" }, { key: "orange", label: "Orange" },
                { key: "yellow", label: "Yellow" }, { key: "green", label: "Green" },
                { key: "aqua", label: "Aqua" }, { key: "blue", label: "Blue" },
                { key: "purple", label: "Purple" }, { key: "magenta", label: "Magenta" }
            ]
            delegate: FlFilmSlider {
                width: parent.width
                controlKey: "hsl_" + modelData.key + "_" + tune.hslSuffix
                label: modelData.label
                from: -100; to: 100; bipolar: true
            }
        }

        }
        FlDisclosureRow {
            objectName: "tuneRow_grade"
            title: "Color grading"; subtitle: "Wheels"; group: "grade"
            open: prefs.tuneGradeOpen
            onToggled: prefs.tuneGradeOpen = !prefs.tuneGradeOpen
        Grid {
            anchors.horizontalCenter: parent.horizontalCenter
            columns: 2
            columnSpacing: 28
            rowSpacing: 12
            FlColorWheel { objectName: "wheel_shadow"; zone: "shadow"; label: "Shadows"; diameter: 104 }
            FlColorWheel { objectName: "wheel_midtone"; zone: "midtone"; label: "Midtones"; diameter: 104 }
            FlColorWheel { objectName: "wheel_highlight"; zone: "highlight"; label: "Highlights"; diameter: 104 }
            FlColorWheel { objectName: "wheel_global"; zone: "global"; label: "Global"; diameter: 104 }
        }
        FlFilmSlider { controlKey: "cg_shadow_lum"; label: "Shadow luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the shadow zone only." }
        FlFilmSlider { controlKey: "cg_midtone_lum"; label: "Midtone luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the midtone zone only." }
        FlFilmSlider { controlKey: "cg_highlight_lum"; label: "Highlight luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the highlight zone only." }
        FlFilmSlider { controlKey: "cg_global_lum"; label: "Global luminance"; from: -100; to: 100; bipolar: true; tip: "Overall brightness applied by the grade." }
        FlFilmSlider { controlKey: "cg_balance"; label: "Balance"; from: -100; to: 100; bipolar: true; tip: "Shifts where shadows end and highlights begin, weighting the grade toward darks or lights." }
        FlFilmSlider { controlKey: "cg_blending"; label: "Blending"; from: 0; to: 100; tip: "How softly the shadow, midtone and highlight zones overlap." }
        }
        FlDisclosureRow {
            objectName: "tuneRow_film_color"
            title: "Film color detail"; subtitle: "7 families, crossover"; group: "film_color"
            open: prefs.tuneFilmColorOpen
            onToggled: prefs.tuneFilmColorOpen = !prefs.tuneFilmColorOpen
            FlFilmColorDetail { objectName: "filmColorDetail"; width: parent.width }
        }
        FlEarlierAdjustments {
            open: prefs.tuneLegacyOpen
            onToggled: prefs.tuneLegacyOpen = !prefs.tuneLegacyOpen
        }
    }
}
