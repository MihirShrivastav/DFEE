import QtQuick
import QtCore
import DFEE

// Tune tab: the digital layer on top of the film. Brightness, Contrast, Saturation and
// Vibrance are always visible; the deeper tools open as sections (a dot when edited).
// Per-color edits live in Develop's Color mixer. Earlier adjustments shows only on photos
// that still use retired controls.
Column {
    id: tune
    spacing: Theme.barGap

    Settings {
        id: prefs
        category: "inspector"
        location: uiSettingsLocation
        property bool tuneToneOpen: false
        property bool tuneDetailOpen: false
        property bool tuneGradeOpen: false
        property bool tuneLegacyOpen: false
    }

    FlGroupLabel { text: "Finish" }
    FlFilmSlider {
        controlKey: "exposure"; label: "Brightness"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true; suffix: " EV"
        tip: "Adjusts the brightness of the final image."
    }
    FlFilmSlider {
        controlKey: "contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true
        tip: "Adjusts the contrast of the final image."
    }
    FlFilmSlider {
        controlKey: "saturation"; label: "Saturation"
        from: -100; to: 100; bipolar: true
        tip: "Changes the intensity of all colors equally."
    }
    FlFilmSlider { controlKey: "vibrance"; label: "Vibrance"; from: -100; to: 100; bipolar: true; tip: "Boosts muted colors more than strong ones." }

    Item { width: 1; height: 7 }
    Column {
        width: parent.width
        spacing: 0
        FlDisclosureRow {
            objectName: "tuneRow_tone"
            title: "Tone"; group: "tune_tone"
            open: prefs.tuneToneOpen
            onToggled: prefs.tuneToneOpen = !prefs.tuneToneOpen
            FlFilmSlider { controlKey: "highlights"; label: "Highlights"; from: -100; to: 100; bipolar: true; tip: "Brightens or darkens the bright tones." }
            FlFilmSlider { controlKey: "shadows"; label: "Shadow detail"; from: -100; to: 100; bipolar: true; tip: "Brightens or darkens the dark tones." }
            FlFilmSlider { controlKey: "whites"; label: "Whites"; from: -100; to: 100; bipolar: true; tip: "Moves the brightest tones." }
            FlFilmSlider { controlKey: "blacks"; label: "Shadow depth"; from: -100; to: 100; bipolar: true; tip: "Moves the darkest tones." }
            FlFilmSlider { controlKey: "midtones"; label: "Midtones"; from: -100; to: 100; bipolar: true; tip: "Adjusts the brightness of the midtones." }
            FlFilmSlider {
                controlKey: "rendered_input"; label: "Preserve rendered tone"
                from: 0; to: 100; neutral: 80
                tip: "Sets how much of the photo's own tone to keep. Higher values apply the film more gently."
            }
        }
        FlDisclosureRow {
            objectName: "tuneRow_detail"
            title: "Detail"; group: "tune_detail"
            open: prefs.tuneDetailOpen
            onToggled: prefs.tuneDetailOpen = !prefs.tuneDetailOpen
            FlFilmSlider { controlKey: "texture"; label: "Texture"; from: -100; to: 100; bipolar: true; tip: "Brings out or smooths medium detail, such as skin and foliage." }
            FlFilmSlider { controlKey: "clarity"; label: "Clarity"; from: -100; to: 100; bipolar: true; tip: "Adds or softens local contrast." }
            FlFilmSlider { controlKey: "dehaze"; label: "Dehaze"; from: -100; to: 100; bipolar: true; tip: "Removes or adds haze." }
            FlFilmSlider { controlKey: "sharpness"; label: "Sharpening"; from: 0; to: 2; stepSize: 0.05; decimals: 2; tip: "Sets how much edges are sharpened." }
            FlFilmSlider { controlKey: "sharpness_mask"; label: "Sharpening mask"; from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 0.5; tip: "Limits sharpening to edges, so smooth areas such as skies stay clean." }
        }
        FlDisclosureRow {
            objectName: "tuneRow_grade"
            title: "Color grading"; group: "grade"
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
        FlFilmSlider { controlKey: "cg_shadow_lum"; label: "Shadow luminance"; from: -100; to: 100; bipolar: true; tip: "Adjusts the brightness of the shadows in the grade." }
        FlFilmSlider { controlKey: "cg_midtone_lum"; label: "Midtone luminance"; from: -100; to: 100; bipolar: true; tip: "Adjusts the brightness of the midtones in the grade." }
        FlFilmSlider { controlKey: "cg_highlight_lum"; label: "Highlight luminance"; from: -100; to: 100; bipolar: true; tip: "Adjusts the brightness of the highlights in the grade." }
        FlFilmSlider { controlKey: "cg_global_lum"; label: "Global luminance"; from: -100; to: 100; bipolar: true; tip: "Adjusts the overall brightness of the grade." }
        FlFilmSlider { controlKey: "cg_balance"; label: "Balance"; from: -100; to: 100; bipolar: true; tip: "Moves the point where the grade's shadows end and its highlights begin." }
        FlFilmSlider { controlKey: "cg_blending"; label: "Blending"; from: 0; to: 100; tip: "Sets how smoothly the grade's shadow, midtone and highlight colors blend." }
        }
        FlEarlierAdjustments {
            open: prefs.tuneLegacyOpen
            onToggled: prefs.tuneLegacyOpen = !prefs.tuneLegacyOpen
        }
    }
}
