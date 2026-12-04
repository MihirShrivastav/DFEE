import QtQuick
import QtCore
import DFEE

// Print tab: an optional print stock (the film or paper the negative is printed on).
// The picker lists None first; None prints nothing and rests the print controls.
// Density-model stocks (Kodak 2383) are timed like a lab print: Auto timing, Density and
// C/M/Y printer lights in printer points, which reset to the stock's own default timing.
// Other print stocks keep Strength, Contrast, Paper black and the C/M/Y colour head.
// Print films print from colour negatives only, so the tab is disabled for slide, B&W
// and no film.
Column {
    id: sec
    readonly property string printId: engine.filmControls.print_stock || "none"
    readonly property bool allowed: engine.currentStockIsNegative
    readonly property bool active: printId !== "none" && allowed
    readonly property bool densityModel: engine.printPipeline === "print_density_v1"
    readonly property var timing: engine.printDefaultTiming
    readonly property var printRows: {
        const rows = [{ id: "none", name: "None", group: "", detail: "", art: "" }];
        const names = engine.printStockNames;
        for (let i = 0; i < names.length; ++i) {
            const id = engine.printStockIdAt(i);
            if (id !== "none") rows.push({ id: id, name: names[i], group: "", detail: "", art: "" });
        }
        return rows;
    }
    readonly property string printName: {
        for (const r of printRows) if (r.id === printId) return r.name;
        return "None";
    }
    spacing: Theme.barGap

    Rectangle {
        id: card
        objectName: "printCard"
        width: parent.width
        height: 40
        radius: Theme.barRadius + 2
        color: cardHover.hovered && enabled ? Theme.controlHover : Theme.raised
        enabled: engine.hasImage && sec.allowed
        opacity: enabled ? 1.0 : 0.35
        HoverHandler { id: cardHover }
        FlTip {
            visible: cardHover.hovered && !printPicker.visible
            text: "Prints the negative onto a print film. None shows the scanned negative."
        }
        MouseArea {
            anchors.fill: parent
            onClicked: printPicker.visible ? printPicker.close() : printPicker.open()
        }
        Text {
            objectName: "printCardName"
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.right: caret.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: sec.printName
            color: sec.active ? Theme.text : Theme.textSecondary
            font.pixelSize: Theme.fontTitle
            font.weight: sec.active ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }
        FlIcon {
            id: caret
            name: "caret-up-down"
            size: 12
            color: Theme.textCaption
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
        }
        FlListPopup {
            id: printPicker
            objectName: "printPicker"
            rowPrefix: "print_"
            width: card.width
            y: card.height + 4
            currentId: sec.printId
            rows: sec.printRows
            onPicked: (id) => engine.setFilmControl("print_stock", id)
        }
    }
    Text {
        objectName: "printNotAllowed"
        width: parent.width
        visible: !sec.allowed
        text: "Print films print from colour negatives."
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
        wrapMode: Text.WordWrap
    }
    FlFilmSlider {
        controlKey: "print_strength"; label: "Strength"
        from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 1.0; available: sec.active
        tip: "Sets how much of the print's look is applied."
    }
    FlSwitch {
        objectName: "printAutoTimingSwitch"
        visible: sec.densityModel
        label: "Auto timing"
        enabled: sec.active
        checked: engine.filmControls.print_auto_timing === true
        tip: "Re-times each frame to the lab's standard grey. Use it for negatives that are badly over- or underexposed."
        onToggled: engine.setFilmControl("print_auto_timing", !checked)
    }
    FlFilmSlider {
        visible: sec.densityModel
        controlKey: "print_density"; label: "Density"
        from: -24; to: 24; bipolar: true; available: sec.active
        neutral: Number(sec.timing.print_density || 0)
        suffix: " pt"
        fromLabel: "Lighter"; toLabel: "Darker"
        tip: "Sets the printer light, in printer points. Twelve points is one stop."
    }
    FlFilmSlider {
        controlKey: "print_contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Soft"; toLabel: "Hard"
        tip: "Sets the contrast of the print."
    }
    FlFilmSlider {
        controlKey: "print_black_point"; label: "Paper black"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Deep"; toLabel: sec.densityModel ? "Softer" : "Lifted"
        tip: "Makes the print's blacks lighter or deeper."
    }
    FlGroupLabel { text: "Color head" }
    Repeater {
        model: sec.densityModel
            ? [{ key: "print_light_c", label: "Cyan", tip: "Adds cyan or red to the print, in printer points." },
               { key: "print_light_m", label: "Magenta", tip: "Adds magenta or green to the print, in printer points." },
               { key: "print_light_y", label: "Yellow", tip: "Adds yellow or blue to the print, in printer points." }]
            : []
        delegate: FlFilmSlider {
            width: parent.width
            controlKey: modelData.key; label: modelData.label
            from: -12; to: 12; bipolar: true; available: sec.active
            neutral: Number(sec.timing[modelData.key] || 0)
            suffix: " pt"
            tip: modelData.tip
        }
    }
    Repeater {
        model: sec.densityModel ? [] : [{ key: "print_c", label: "Cyan", tip: "Adds cyan or red, like a darkroom printer light." },
                { key: "print_m", label: "Magenta", tip: "Adds magenta or green, like a darkroom printer light." },
                { key: "print_y", label: "Yellow", tip: "Adds yellow or blue, like a darkroom printer light." }]
        delegate: FlFilmSlider {
            width: parent.width
            controlKey: modelData.key; label: modelData.label
            from: -100; to: 100; bipolar: true; available: sec.active
            tip: modelData.tip
        }
    }
}
