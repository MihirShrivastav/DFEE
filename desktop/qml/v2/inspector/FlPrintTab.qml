import QtQuick
import QtCore
import DFEE

// Print tab: an optional print stock (the paper the negative is printed on). Off prints
// nothing; on restores the last print stock. Strength, contrast, paper black, then the
// C/M/Y colour head.
Column {
    id: sec
    readonly property string printId: engine.filmControls.print_stock || "none"
    readonly property bool active: printId !== "none"
    readonly property var printRows: {
        const rows = [];
        const names = engine.printStockNames;
        for (let i = 0; i < names.length; ++i) {
            const id = engine.printStockIdAt(i);
            if (id !== "none") rows.push({ id: id, name: names[i], group: "", detail: "", art: "" });
        }
        return rows;
    }
    readonly property string printName: {
        for (const r of printRows) if (r.id === printId) return r.name;
        return "No print stock";
    }
    spacing: Theme.barGap

    Settings {
        id: prefs
        category: "inspector"
        location: uiSettingsLocation
        property string lastPrint: ""
    }
    onPrintIdChanged: if (active) prefs.lastPrint = printId

    FlSwitch {
        objectName: "printSwitch"
        label: "Print stock"
        enabled: engine.hasImage && sec.printRows.length > 0
        checked: sec.active
        tip: "Prints the developed negative onto a print film or paper, as a cinema or darkroom print would. Off shows the scan of the negative."
        onToggled: {
            if (checked) { engine.setFilmControl("print_stock", "none"); return; }
            const known = sec.printRows.some(r => r.id === prefs.lastPrint);
            engine.setFilmControl("print_stock", known ? prefs.lastPrint : sec.printRows[0].id);
        }
    }
    Rectangle {
        id: card
        objectName: "printCard"
        width: parent.width
        height: 40
        radius: Theme.barRadius + 2
        color: cardHover.hovered && sec.active ? Theme.controlHover : Theme.raised
        opacity: sec.active ? 1.0 : 0.4
        HoverHandler { id: cardHover }
        MouseArea {
            anchors.fill: parent
            enabled: sec.active
            onClicked: printPicker.visible ? printPicker.close() : printPicker.open()
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.right: caret.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: sec.active ? sec.printName : "Off"
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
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
    FlFilmSlider {
        controlKey: "print_strength"; label: "Strength"
        from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 1.0; available: sec.active
        tip: "How much of the print's look is applied. 1.00 is the full print; 0 shows the film without it."
    }
    FlFilmSlider {
        controlKey: "print_contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Soft"; toLabel: "Hard"
        tip: "Contrast of the print in the midtones. Right is harder, left softer. The print's blacks and whites keep their shape."
    }
    FlFilmSlider {
        controlKey: "print_black_point"; label: "Paper black"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Deep"; toLabel: "Lifted"
        tip: "Density of the print's blacks. Right makes them lighter and the shadows more open; left makes them deeper. It does not lift or clip the whole image."
    }
    FlGroupLabel { text: "Color head" }
    Repeater {
        model: [{ key: "print_c", label: "Cyan", tip: "Printer light correction, as in a darkroom. Right adds cyan, left adds red. Works on the midtones without clipping." },
                { key: "print_m", label: "Magenta", tip: "Printer light correction, as in a darkroom. Right adds magenta, left adds green. Works on the midtones without clipping." },
                { key: "print_y", label: "Yellow", tip: "Printer light correction, as in a darkroom. Right adds yellow, left adds blue. Works on the midtones without clipping." }]
        delegate: FlFilmSlider {
            width: parent.width
            controlKey: modelData.key; label: modelData.label
            from: -100; to: 100; bipolar: true; available: sec.active
            tip: modelData.tip
        }
    }
}
