import QtQuick
import QtCore
import DFEE

// Print tab: an optional print stock (the film or paper the negative is printed on).
// The picker lists None first; None prints nothing and rests the print controls.
// Strength, contrast, paper black, then the C/M/Y colour head.
Column {
    id: sec
    readonly property string printId: engine.filmControls.print_stock || "none"
    readonly property bool active: printId !== "none"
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
        enabled: engine.hasImage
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
    FlFilmSlider {
        controlKey: "print_strength"; label: "Strength"
        from: 0; to: 1; stepSize: 0.05; decimals: 2; neutral: 1.0; available: sec.active
        tip: "Sets how much of the print's look is applied."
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
        fromLabel: "Deep"; toLabel: "Lifted"
        tip: "Makes the print's blacks lighter or deeper."
    }
    FlGroupLabel { text: "Color head" }
    Repeater {
        model: [{ key: "print_c", label: "Cyan", tip: "Adds cyan or red, like a darkroom printer light." },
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
