import QtQuick
import DFEE

// Develop tab: how the film was developed and scanned. Looks (thumbnails of this photo)
// and Auto scan (its print-back line, Black point and White point), then Development
// (Push/Pull, a film-stage control), Tone (Contrast, Highlights, Shadows, Fade; its base
// colour row only while Fade is above 0) and Color
// (Color, Scan color), then the Color mixer (Color character and the seven families).
// The stage needs a film; on B&W stocks the colour controls rest.
Column {
    id: tab
    readonly property bool hasFilm: engine.stock !== "none"
    readonly property bool mono: engine.currentStockMonochrome
    readonly property bool colorOk: hasFilm && !mono
    spacing: Theme.barGap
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
    FlDevelopLookStrip {
        objectName: "developLooks"
        width: parent.width
        looks: engine.developLooks
        current: engine.developLook
        available: tab.hasFilm
        onPicked: (id) => engine.applyDevelopLook(id)
    }
    FlSwitch {
        objectName: "scanAutoSwitch"
        label: "Auto scan"
        enabled: tab.hasFilm
        checked: engine.filmControls.scan_auto === true
        tip: engine.currentStockIsSlide
             ? "Sets the black and white points from the slide. The slide's colour is kept."
             : "Sets the black point, white point and gray balance automatically."
        onToggled: engine.setFilmControl("scan_auto", !checked)
    }
    // How far Auto scan prints an over- or underexposed negative back toward normal
    // (the Film tab's Exposure, within the stock's latitude).
    Text {
        id: printBack
        objectName: "scanPrintBack"
        readonly property real ev: Number(engine.scanAutoBalance.printBackEv) || 0
        visible: tab.hasFilm && engine.filmControls.scan_auto === true
                 && engine.scanAutoBalance.measured === true && Math.abs(ev) >= 0.05
        x: 12
        width: parent.width - 24
        text: {
            const n = Math.abs(ev).toFixed(1);
            return "Prints back " + n + (n === "1.0" ? " stop" : " stops") + " of "
                + (ev > 0 ? "overexposure" : "underexposure");
        }
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
        font.features: { "tnum": 1 }
    }
    FlScanLevelSlider {
        controlKey: "scan_black"; autoKey: "black"; label: "Black point"
        available: tab.hasFilm
        tip: "Sets how much of the deepest shadow becomes solid black. The tick marks Auto scan's setting; double-click to return to it."
    }
    FlScanLevelSlider {
        controlKey: "scan_white"; autoKey: "white"; label: "White point"
        available: tab.hasFilm
        tip: "Sets how much of the brightest highlight becomes clean white. The tick marks Auto scan's setting; double-click to return to it."
    }

    FlGroupLabel { text: "Development" }
    FlFilmSlider {
        controlKey: "develop_push"; label: "Push / Pull"
        from: -2; to: 2; stepSize: 1 / 3; decimals: 1; bipolar: true; available: tab.hasFilm
        notchStep: 1 / 3; majorNotchStep: 1; typable: false
        // Stops as a darkroom says them: "Push ⅓", "Pull 1⅔".
        formatNumber: (stops) => {
            const thirds = Math.round(Math.abs(stops) * 3)
            const whole = Math.floor(thirds / 3)
            const part = ["", "⅓", "⅔"][thirds % 3]
            return whole > 0 ? String(whole) + part : (part.length ? part : "0")
        }
        neutralText: "Normal"
        fromLabel: "Pull"; toLabel: "Push"
        tip: "Develops the film longer or shorter. Push adds contrast, grain and saturation; Pull softens them, without changing midtone brightness."
    }

    FlGroupLabel { text: "Tone" }
    FlFilmSlider {
        controlKey: "scan_punch"; label: "Contrast"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Soft"; toLabel: "Hard"
        tip: "Sets the contrast of the scan, like a harder or softer paper grade. Blacks and whites stay fixed."
    }
    FlFilmSlider {
        controlKey: "scan_highlights"; label: "Highlights"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Held"; toLabel: "Open"
        tip: "Rolls the bright tones softly into white, or holds them dense. Their color fades toward white as they open, as on film."
    }
    FlFilmSlider {
        controlKey: "scan_shadows"; label: "Shadows"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Deep"; toLabel: "Open"
        tip: "Opens up or deepens the dark tones. Pure black stays black, and shadow colors stay subtle as they open."
    }
    FlFilmSlider {
        controlKey: "scan_fade"; label: "Fade"
        from: 0; to: 100; available: tab.hasFilm
        tip: "Lifts the blacks for a faded look. You can choose their color below."
    }
    FlFadeDots {
        objectName: "fadeColor"
        visible: Number(engine.filmControls.scan_fade) > 0
        value: engine.filmControls.scan_fade_color || "stock"
        available: tab.colorOk
        onPicked: (v) => engine.setFilmControl("scan_fade_color", v)
    }

    FlGroupLabel { text: "Color" }
    FlFilmSlider {
        controlKey: "scan_color"; label: "Color"
        from: -100; to: 100; bipolar: true; available: tab.colorOk
        fromLabel: "Thin"; toLabel: "Dense"
        tip: "Makes colors richer and denser, or thinner and lighter, as more or less dye would."
    }
    FlBalancePad {
        id: pad
        objectName: "balancePad"
        width: parent.width
        available: tab.colorOk
        warmth: Number(engine.filmControls.scan_balance_warmth) || 0
        tint: Number(engine.filmControls.scan_balance_tint) || 0
        autoMeasured: engine.filmControls.scan_auto === true && engine.scanAutoBalance.measured === true
        autoWarmth: Number(engine.scanAutoBalance.warmth) || 0
        autoTint: Number(engine.scanAutoBalance.tint) || 0
        onMoved: (w, t) => {
            if (w !== warmth) engine.setFilmControl("scan_balance_warmth", w);
            if (t !== tint) engine.setFilmControl("scan_balance_tint", t);
        }
        onReset: {
            engine.setFilmControl("scan_balance_warmth", 0);
            engine.setFilmControl("scan_balance_tint", 0);
        }
    }

    FlGroupLabel { text: "Color mixer" }
    FlColorMixer {
        width: parent.width
        available: tab.colorOk
    }
}
