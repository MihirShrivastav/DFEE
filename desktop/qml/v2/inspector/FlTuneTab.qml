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
        tip: "Brightness of the finished image, applied after the film. To change how much light the film receives, use Exposure on the Film tab."
    }
    FlFilmSlider {
        controlKey: "contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true
        tip: "Contrast of the finished image around the midtones, applied after the film."
    }
    FlFilmSlider {
        controlKey: "saturation"; label: "Saturation"
        from: -100; to: 100; bipolar: true
        tip: "Intensity of all colors equally, applied after the film."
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
            FlFilmSlider { controlKey: "highlights"; label: "Highlights"; from: -100; to: 100; bipolar: true; tip: "Right brightens the bright tones, left darkens them to recover detail. Pure white does not move." }
            FlFilmSlider { controlKey: "shadows"; label: "Shadow detail"; from: -100; to: 100; bipolar: true; tip: "Right brightens the dark tones to show more detail, left darkens them. Pure black does not move." }
            FlFilmSlider { controlKey: "whites"; label: "Whites"; from: -100; to: 100; bipolar: true; tip: "Moves the brightest tones of the finished image. Right is brighter, left darker." }
            FlFilmSlider { controlKey: "blacks"; label: "Shadow depth"; from: -100; to: 100; bipolar: true; tip: "Moves the darkest tones of the finished image. Right is lighter, left deeper." }
            FlFilmSlider { controlKey: "midtones"; label: "Midtones"; from: -100; to: 100; bipolar: true; tip: "Brightness of the midtones. The darkest and brightest tones stay in place." }
            FlFilmSlider {
                controlKey: "rendered_input"; label: "Preserve rendered tone"
                from: 0; to: 100; neutral: 80
                tip: "How much of the photo's existing exposure and tone to keep. Higher applies the film more gently, so skies and highlights are not pushed twice. Lower applies the film's full tone curve."
            }
        }
        FlDisclosureRow {
            objectName: "tuneRow_detail"
            title: "Detail"; subtitle: "Sharpening, clarity, dehaze"; group: "tune_detail"
            open: prefs.tuneDetailOpen
            onToggled: prefs.tuneDetailOpen = !prefs.tuneDetailOpen
            FlFilmSlider { controlKey: "texture"; label: "Texture"; from: -100; to: 100; bipolar: true; tip: "Medium-sized detail such as skin and foliage. Right makes it more defined, left smoother." }
            FlFilmSlider { controlKey: "clarity"; label: "Clarity"; from: -100; to: 100; bipolar: true; tip: "Local contrast in the midtones. Right adds depth and definition, left softens." }
            FlFilmSlider { controlKey: "dehaze"; label: "Dehaze"; from: -100; to: 100; bipolar: true; tip: "Right removes haze and low-contrast veiling; left adds it." }
            FlFilmSlider { controlKey: "sharpness"; label: "Sharpening"; from: 0; to: 2; stepSize: 0.05; decimals: 2; tip: "How much edges are sharpened. 0 is off." }
            FlFilmSlider { controlKey: "sharpness_mask"; label: "Sharpening mask"; from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 0.5; tip: "Limits sharpening to edges. Higher protects smooth areas such as skies from becoming noisy." }
        }
        FlDisclosureRow {
            objectName: "tuneRow_mixer"
            title: "Color mixer"; subtitle: "HSL"; group: "tune_mixer"
            open: prefs.tuneMixerOpen
            onToggled: prefs.tuneMixerOpen = !prefs.tuneMixerOpen
            FlFilmSlider { controlKey: "vibrance"; label: "Vibrance"; from: -100; to: 100; bipolar: true; tip: "Raises or lowers the intensity of muted colors more than strong ones, and protects skin tones." }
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
                tip: tune.hslIndex === 0 ? "Shifts " + modelData.label.toLowerCase() + " tones toward the neighboring hues."
                   : tune.hslIndex === 1 ? "Intensity of " + modelData.label.toLowerCase() + " tones. Right is more saturated, left more muted."
                   : "Brightness of " + modelData.label.toLowerCase() + " tones. Right is lighter, left darker."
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
        FlFilmSlider { controlKey: "cg_shadow_lum"; label: "Shadow luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the shadows in the grade." }
        FlFilmSlider { controlKey: "cg_midtone_lum"; label: "Midtone luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the midtones in the grade." }
        FlFilmSlider { controlKey: "cg_highlight_lum"; label: "Highlight luminance"; from: -100; to: 100; bipolar: true; tip: "Brightness of the highlights in the grade." }
        FlFilmSlider { controlKey: "cg_global_lum"; label: "Global luminance"; from: -100; to: 100; bipolar: true; tip: "Overall brightness of the grade." }
        FlFilmSlider { controlKey: "cg_balance"; label: "Balance"; from: -100; to: 100; bipolar: true; tip: "Moves the point where the grade's shadows end and its highlights begin, giving more of the image to one or the other." }
        FlFilmSlider { controlKey: "cg_blending"; label: "Blending"; from: 0; to: 100; tip: "How smoothly the shadow, midtone and highlight colors blend into each other. Higher is smoother." }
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
