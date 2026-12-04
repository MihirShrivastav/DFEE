import QtQuick
import DFEE

// Develop tab: how the film was developed and scanned. Looks (thumbnails of this photo)
// and Auto scan, then Tone (Punch, Highlights, Shadows, Fade; its base colour row only
// while Fade is above 0) and Color (Color, Color character, Crossover, Scan color). The stage needs
// a film; on B&W stocks the colour controls rest.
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
        tip: "Sets the black point, white point and gray balance for this photo automatically, as a lab scanner operator would. The Develop sliders adjust from that starting point."
        onToggled: engine.setFilmControl("scan_auto", !checked)
    }

    FlGroupLabel { text: "Tone" }
    FlFilmSlider {
        controlKey: "scan_punch"; label: "Punch"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Soft"; toLabel: "Punchy"
        tip: "Contrast of the scan, centered on mid-gray. Right adds contrast, left softens it. Pure black and pure white do not move."
    }
    FlFilmSlider {
        controlKey: "scan_highlights"; label: "Highlights"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Held"; toLabel: "Open"
        tip: "How the brightest tones roll off into white. Right gives a softer, brighter roll-off for an airy look; left keeps highlights denser and darker."
    }
    FlFilmSlider {
        controlKey: "scan_shadows"; label: "Shadows"
        from: -100; to: 100; bipolar: true; available: tab.hasFilm
        fromLabel: "Deep"; toLabel: "Open"
        tip: "How the dark tones step down to black. Right opens the shadows to show more detail; left deepens them. Pure black stays black."
    }
    FlFilmSlider {
        controlKey: "scan_fade"; label: "Fade"
        from: 0; to: 100; available: tab.hasFilm
        tip: "Lifts the black point toward the color of the film base, like an old or faded print. This is the only control that makes black lighter. Pick the color of the lifted black in the row that appears below."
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
        fromLabel: "Muted"; toLabel: "Dense"
        tip: "How dense and saturated colors are. Right gives richer colors, which also darken slightly, as on film; left mutes them. Grays are not affected."
    }
    FlFilmSlider {
        controlKey: "scan_palette"; label: "Color character"
        from: -100; to: 100; bipolar: true; available: tab.colorOk
        fromLabel: "Golden"; toLabel: "Cool"
        tip: "Shifts which way the film renders colors. Left (golden): golden skin, lusher yellow-greens, lighter and softer blues. Right (cool): pinker, more neutral skin, truer greens, deeper and richer blues. Grays are not affected."
    }
    FlFilmSlider {
        controlKey: "crossover"; label: "Crossover"
        from: 0; to: 200; neutral: 100; suffix: "%"; available: tab.colorOk
        fromLabel: "None"; toLabel: "Strong"
        tip: "How far this film's shadows and highlights drift apart in color, because its three dye layers do not respond in step. The direction belongs to the stock: on most color negative films the shadows go cool and the highlights warm; slide films have very little. 100% is this stock's own amount, 0% removes it, 200% doubles it."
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
}
