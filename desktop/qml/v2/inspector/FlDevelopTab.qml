import QtQuick
import DFEE

// Develop tab: how the film was developed and scanned. Looks (thumbnails of this photo)
// and Auto scan, then Tone (Punch, Highlights, Shadows, Fade + base colour) and Color
// (Color, Palette, Crossover, Balance). The stage needs a film; on B&W stocks the
// colour controls rest.
Column {
    id: tab
    readonly property bool hasFilm: engine.stock !== "none"
    readonly property bool mono: engine.currentStockMonochrome
    readonly property bool colorOk: hasFilm && !mono
    spacing: 14
    onVisibleChanged: engine.developLookTilesWanted = visible && hasFilm
    onHasFilmChanged: engine.developLookTilesWanted = visible && hasFilm
    Component.onCompleted: engine.developLookTilesWanted = visible && hasFilm

    Text {
        visible: !tab.hasFilm
        width: parent.width
        text: "Choose a film to develop."
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    Item {
        width: parent.width
        height: 24
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: engine.developLook === "custom" ? "Look · Custom" : "Look"
            color: Theme.textCaption
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
        FlSwitch {
            objectName: "scanAutoSwitch"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 110
            label: "Auto scan"
            enabled: tab.hasFilm
            checked: engine.filmControls.scan_auto === true
            tip: "Sets the scan's black, white and grey balance for this frame, like a lab operator. Your sliders start from there."
            onToggled: engine.setFilmControl("scan_auto", !checked)
        }
    }
    FlDevelopLookStrip {
        objectName: "developLooks"
        width: parent.width
        looks: engine.developLooks
        current: engine.developLook
        available: tab.hasFilm
        onPicked: (id) => engine.applyDevelopLook(id)
    }

    FlGroupLabel { text: "Tone" }
    FlFilmSlider {
        controlKey: "scan_punch"; label: "Punch"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Soft"; toLabel: "Punchy"
        tip: "Scan contrast about mid-grey. Black and white stay put."
    }
    FlFilmSlider {
        controlKey: "scan_highlights"; label: "Highlights"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Held"; toLabel: "Open"
        tip: "Open gives a soft shoulder into white (airy); held keeps highlights dense."
    }
    FlFilmSlider {
        controlKey: "scan_shadows"; label: "Shadows"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Deep"; toLabel: "Open"
        tip: "Shapes the shadow gradation. True black stays black."
    }
    Column {
        width: parent.width
        spacing: 8
        FlFilmSlider {
            controlKey: "scan_fade"; label: "Fade"
            from: 0; to: 100; available: tab.hasFilm
            tip: "Lifts the black toward the film base, like a faded print. The only control that lifts black."
        }
        Row {
            spacing: 10
            FlFadeDots {
                id: fadeDots
                value: engine.filmControls.scan_fade_color || "stock"
                available: tab.colorOk
                onPicked: (v) => engine.setFilmControl("scan_fade_color", v)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: fadeDots.currentName
                color: Theme.textCaption
                font.pixelSize: Theme.fontCaption
            }
        }
    }

    FlGroupLabel { text: "Color" }
    FlFilmSlider {
        controlKey: "scan_color"; label: "Color"
        from: -100; to: 100; bipolar: true; available: tab.colorOk
        fromLabel: "Muted"; toLabel: "Dense"
        tip: "Color density. Dense colors also darken a little, as on film; neutrals stay neutral."
    }
    FlFilmSlider {
        controlKey: "scan_palette"; label: "Palette"
        from: -100; to: 100; bipolar: true; available: tab.colorOk
        fromLabel: "Golden"; toLabel: "Cool"
        tip: "Golden warms skin and greens; cool gives neutral-pink skin, truer greens and deeper blues. Neutrals never move."
    }
    FlFilmSlider {
        controlKey: "crossover"; label: "Crossover"
        from: 0; to: 200; neutral: 100; suffix: "%"; available: tab.colorOk
        fromLabel: "None"; toLabel: "Strong"
        tip: "Strength of the film's color crossover: cool shadows and warm highlights. 100 is the stock's own amount."
    }
    Column {
        width: parent.width
        spacing: 7
        Item {
            width: parent.width
            height: 15
            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: "Balance"
                color: Theme.textSecondary
                font.pixelSize: Theme.fontLabel
            }
            Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: pad.caption
                color: (pad.warmth !== 0 || pad.tint !== 0) ? Theme.text : Theme.textCaption
                font.pixelSize: Theme.fontLabel
                font.features: { "tnum": 1 }
            }
        }
        FlBalancePad {
            id: pad
            objectName: "balancePad"
            width: parent.width
            available: tab.colorOk
            warmth: Number(engine.filmControls.scan_balance_warmth) || 0
            tint: Number(engine.filmControls.scan_balance_tint) || 0
            onMoved: (w, t) => {
                if (w !== warmth) engine.setFilmControl("scan_balance_warmth", w);
                if (t !== tint) engine.setFilmControl("scan_balance_tint", t);
            }
            onReset: {
                engine.setFilmControl("scan_balance_warmth", 0);
                engine.setFilmControl("scan_balance_tint", 0);
            }
        }
        Item {
            width: parent.width
            height: 10
            Text { anchors.left: parent.left; text: "Cool"; color: Theme.textTertiary; font.pixelSize: Theme.fontTiny }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: "Green ↓  Magenta ↑"; color: Theme.textTertiary; font.pixelSize: Theme.fontTiny }
            Text { anchors.right: parent.right; text: "Warm"; color: Theme.textTertiary; font.pixelSize: Theme.fontTiny }
        }
    }
}
