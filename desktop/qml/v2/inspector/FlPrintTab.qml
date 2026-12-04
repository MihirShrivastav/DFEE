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
        tip: "Prints the developed film onto a print stock, as in a cinema or darkroom print."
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
        Rectangle {                                   // top hairline highlight
            x: parent.radius
            width: parent.width - 2 * parent.radius
            height: 1
            color: Theme.topHighlight
        }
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
        tip: "Blend between the film and the selected print material. One is the calibrated print response."
    }
    FlFilmSlider {
        controlKey: "print_contrast"; label: "Contrast"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Soft"; toLabel: "Hard"
        tip: "Adjust the middle slope of the selected print material while retaining its toe and shoulder."
    }
    FlFilmSlider {
        controlKey: "print_black_point"; label: "Paper black"
        from: -100; to: 100; bipolar: true; available: sec.active
        fromLabel: "Deep"; toLabel: "Lifted"
        tip: "Positive opens the paper base and lower shadows; negative produces a denser, tighter print toe. It never globally lifts or clips the image."
    }
    FlGroupLabel { text: "Color head" }
    Repeater {
        model: [{ key: "print_c", label: "Cyan", tip: "A bounded cyan printer-timing correction. It cools the printable mid-scale without clipping red." },
                { key: "print_m", label: "Magenta", tip: "A bounded magenta printer-timing correction. It shifts the printable mid-scale without clipping green." },
                { key: "print_y", label: "Yellow", tip: "A bounded yellow printer-timing correction. It warms the printable mid-scale without clipping blue." }]
        delegate: FlFilmSlider {
            width: parent.width
            controlKey: modelData.key; label: modelData.label
            from: -100; to: 100; bipolar: true; available: sec.active
            tip: modelData.tip
        }
    }
}
