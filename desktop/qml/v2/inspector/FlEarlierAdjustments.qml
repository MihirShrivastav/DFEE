import QtQuick
import DFEE

// Earlier adjustments (Tune): controls retired from the main panel. Older edits keep
// them and they still render; this row appears only on a photo that uses one, so it
// can be seen and reset. New edits never need it.
FlDisclosureRow {
    id: row
    objectName: "tuneRow_legacy"
    title: "Earlier adjustments"
    group: "legacy"
    visible: engine.hasLegacyEdits
    readonly property bool mono: engine.currentStockMonochrome
    readonly property var characterEdit: engine.filmControls.film_character || ({})
    readonly property bool neutralCast: !!((characterEdit.crossover || {}).neutral)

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
    FlFilmSlider {
        controlKey: "cg_crossbalance"; label: "Split toning"
        from: -100; to: 100; bipolar: true; available: !row.mono
        visible: edited
    }
    Repeater {                       // the retired HSL mixer: only the bands this photo uses
        model: {
            const out = [];
            const bands = ["red", "orange", "yellow", "green", "aqua", "blue", "purple", "magenta"];
            const parts = [["h", "hue"], ["s", "saturation"], ["l", "luminance"]];
            for (const b of bands)
                for (const p of parts)
                    out.push({ key: "hsl_" + b + "_" + p[0], label: b.charAt(0).toUpperCase() + b.slice(1) + " " + p[1] });
            return out;
        }
        delegate: FlFilmSlider {
            required property var modelData
            width: parent.width
            controlKey: modelData.key; label: modelData.label
            from: -100; to: 100; bipolar: true
            visible: edited
        }
    }
    Item {
        objectName: "legacyNeutralCast"
        width: parent.width
        height: Theme.barHeight
        visible: row.neutralCast
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "Earlier film color edits"
            color: Theme.textBody
            font.pixelSize: Theme.fontLabel
        }
        FlButton {
            objectName: "legacyNeutralCastReset"
            kind: "quiet"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: "Reset"
            onClicked: {
                const edit = JSON.parse(JSON.stringify(row.characterEdit));
                delete edit.crossover.neutral;
                if (Object.keys(edit.crossover).length === 0) delete edit.crossover;
                if (Object.keys(edit).length === 1 && edit.version === 2) delete edit.version;
                engine.setFilmCharacterEditScoped(edit, "neutral:reset");
            }
        }
    }
    FlButton {
        objectName: "legacyReset"
        kind: "quiet"
        text: "Reset earlier adjustments"
        onClicked: engine.resetControlGroup("legacy")
    }
}
