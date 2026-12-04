import QtQuick
import DFEE

// Earlier adjustments (Tune): controls retired from the main panel. Older edits keep
// them and they still render; this row appears only on a photo that uses one, so it
// can be seen and reset. New edits never need it.
FlDisclosureRow {
    id: row
    objectName: "tuneRow_legacy"
    title: "Earlier adjustments"
    subtitle: "From older edits"
    group: "legacy"
    visible: engine.hasLegacyEdits
    readonly property bool mono: engine.currentStockMonochrome

    Text {
        width: parent.width
        text: "These controls were replaced by Develop. They are kept so this photo looks as it did."
        wrapMode: Text.WordWrap
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    FlFilmSlider { controlKey: "film_contrast"; label: "Film contrast"; from: 0; to: 200; neutral: 100 }
    FlFilmSlider { controlKey: "highlight_rolloff"; label: "Highlight rolloff"; from: 0; to: 200; neutral: 100 }
    FlFilmSlider { controlKey: "shadow_lift"; label: "Shadow lift"; from: -100; to: 100; bipolar: true }
    FlFilmSlider { controlKey: "film_color_density"; label: "Color density"; from: 0; to: 200; neutral: 100; available: !row.mono }
    FlFilmSlider { controlKey: "emulsion_color_density"; label: "Color boost"; from: -100; to: 100; bipolar: true; available: !row.mono }
    FlFilmSlider { controlKey: "highlight_color_hold"; label: "Highlight saturation"; from: -100; to: 100; bipolar: true; available: !row.mono }
    FlFilmSlider { controlKey: "shadow_color_retention"; label: "Shadow saturation"; from: -100; to: 100; bipolar: true; available: !row.mono }
    FlButton {
        objectName: "legacyReset"
        kind: "quiet"
        text: "Reset earlier adjustments"
        onClicked: engine.resetControlGroup("legacy")
    }
}
