pragma Singleton
import QtQuick

// Film Lab design language v2 (desktop/DESIGN.md). Every v2 color, size and radius
// comes from here; no hex literals in v2 components.
QtObject {
    // Surfaces
    readonly property color window: "#111113"
    readonly property color panel: "#131315"
    readonly property color toolbar: "#151517"
    readonly property color canvas: "#0c0c0e"
    readonly property color inset: "#1a1a1d"
    readonly property color control: "#2a2a2e"
    readonly property color controlHover: "#333338"
    readonly property color selected: "#2c2c31"
    readonly property color rowSelected: "#14ffffff"   // rgba(255,255,255,0.08)
    readonly property color rowHover: "#0bffffff"      // rgba(255,255,255,0.045)
    readonly property color hairline: "#12ffffff"      // rgba(255,255,255,0.07)
    readonly property color card: "#222226"
    readonly property color popover: "#232327"
    readonly property color scrollThumb: "#232326"        // a shade above `panel`
    readonly property color scrollThumbHover: "#303034"
    // Accent + text
    readonly property color accent: "#0a84ff"
    readonly property color accentHover: "#409cff"
    readonly property color text: "#ededf0"
    readonly property color textBody: "#c4c4c9"
    readonly property color textSecondary: "#9d9da3"
    readonly property color textCaption: "#7f7f86"
    readonly property color textTertiary: "#66666c"
    readonly property color textOnAccent: "#ffffff"
    readonly property color danger: "#e0655b"
    // Sliders
    readonly property color sliderTrack: "#2e2e32"
    readonly property color sliderFill: "#636368"
    readonly property color knob: "#cfcfd4"
    readonly property color sliderKnob: "#e6e6ea"            // 14px light knob over a 5px track (2026-12-04 inspector)
    readonly property color centreTick: "#1affffff"          // rgba(255,255,255,.10): zero on two-way sliders
    readonly property color stopNotch: "#40ffffff"           // rgba(255,255,255,.25): whole stops on stepped sliders
    readonly property color stopNotchMinor: "#1affffff"      // rgba(255,255,255,.10): the steps between them
    // Bar sliders (2026-12-04 tablet inspector): a 30px well with the label and value
    // inside, a soft fill from the neutral point to a 2px handle at the value.
    readonly property color well: "#1a1a1d"
    readonly property color wellHover: "#1e1e22"
    readonly property color raised: "#222226"
    readonly property color labelEdited: "#d6d6db"
    readonly property color fillMid: "#0bffffff"             // the fill: nothing at its origin,
    readonly property color fillPeak: "#17ffffff"            // white 4.5% at 70%, 9% at the handle
    readonly property color handle: "#5f5f66"
    readonly property color handleEdited: "#8a8a91"
    readonly property color focusRing: "#990a84ff"
    readonly property int barHeight: 30
    readonly property int barRadius: 9
    readonly property int barGap: 5                          // between stacked bars
    // Switch: grey, never accent
    readonly property color switchOff: "#2a2a2e"
    readonly property color switchOn: "#48484e"
    readonly property color switchKnob: "#d4d4d9"
    readonly property color lookRing: "#d9f0f0f4"
    // Inspector tabs (icon over label; DESIGN.md "Tab bar")
    readonly property color tabSelected: "#222226"
    readonly property color tabShadow: "#59000000"           // 0 1px 2px rgba(0,0,0,.35)
    readonly property int tabPillRadius: 9
    readonly property int tabPillHeight: 40
    // Develop tab: fade base dots and the Scan color pad
    readonly property color fadeStock: "#b7aaa2"
    readonly property color fadeNeutral: "#9a9a9f"
    readonly property color fadeWarm: "#d6a35c"
    readonly property color fadeCool: "#7d9ccc"
    readonly property color balanceCool: "#5284e6"            // drawn at balanceSideAlpha
    readonly property color balanceWarm: "#f2a83e"
    readonly property color balanceGreen: "#4cbe70"           // drawn at balanceEdgeAlpha
    readonly property color balanceMagenta: "#d460c8"
    readonly property real balanceSideAlpha: 0.55
    readonly property real balanceEdgeAlpha: 0.40
    readonly property color balancePool: "#8c1a1a1d"          // the neutral centre, well at 55%
    readonly property color balanceKnob: "#f4f4f6"
    readonly property color balanceAutoRing: "#99f4f4f6"      // Auto scan's point on the pad
    // Scan color pad: a square with a fine grid, like a camera's temperature/tint grid.
    readonly property int balanceGridDivisions: 10       // lines every 20 units
    readonly property color balanceGridLine: "#0fffffff"   // rgba(255,255,255,.06)
    readonly property color balanceGridAxis: "#40ffffff"   // rgba(255,255,255,.25): the 0 axes
    readonly property int radiusPad: 9
    readonly property int lookThumbHeight: 36
    readonly property int lookTileRadius: 7
    // Type
    readonly property string fontFamily: "Geist"
    readonly property int fontTitle: 12
    readonly property int fontBody: 13
    readonly property int fontLabel: 11
    readonly property int fontCaption: 10
    readonly property int fontTiny: 10                       // direction words, Look names, tab labels
    // Geometry
    readonly property int toolbarHeight: 52
    readonly property int sidebarWidth: 232
    readonly property int inspectorWidth: 300
    readonly property int trayHeight: 184
    readonly property int controlHeight: 26
    readonly property int segmentHeight: 24
    readonly property int segmentBarHeight: 28
    readonly property int sectionRow: 40
    readonly property int radiusControl: 6
    readonly property int radiusTrack: 7
    readonly property int radiusSegment: 5
    readonly property int radiusTile: 6
    readonly property int radiusCard: 8
    readonly property int radiusPopover: 10
    // Motion
    readonly property int motionFast: 120
    readonly property int motionNormal: 160

    // Bar-slider washes (spec 2026-12-04-tablet-inspector): only on sliders whose meaning
    // is a colour. {from, to}: the hue each side fades in from, drawn at washAlpha and
    // fading to nothing at the slider's neutral point (null: that side stays graphite).
    // Tone sliders (exposure, punch, grain...) return null and stay graphite.
    readonly property real washAlpha: 0.19
    function washFor(key) {
        if (key === "temp") return { from: "#5b86d8", to: "#e3a548" };
        if (key === "tint") return { from: "#55b071", to: "#c766bd" };
        if (key === "scan_color") return { from: null, to: "#d9452e" };
        if (key === "scan_palette") return { from: "#d9a441", to: "#5d8fd0" };
        if (key === "halation_saturation") return { from: null, to: "#f04432" };
        if (key === "halation_color") return { from: "#bd3434", to: "#cda14f" };
        if (key === "print_c") return { from: "#b45d4b", to: "#348fa7" };
        if (key === "print_m") return { from: "#459466", to: "#b35295" };
        if (key === "print_y") return { from: "#4b78a9", to: "#c7ad39" };
        const hsl = /^hsl_([a-z]+)_([hsl])$/.exec(key || "");
        if (hsl && hslBandHue[hsl[1]] !== undefined) {
            const t = hslTrack(hsl[1], hsl[2]);
            if (hsl[2] === "h") return { from: t.start, to: t.end };
            if (hsl[2] === "s") return { from: null, to: t.end };
            return { from: null, to: t.middle };
        }
        return null;
    }
    // Direction words a colour slider's value reads with ("Warm 32"), [negative, positive].
    function directionWords(key) {
        if (key === "temp") return ["Cool", "Warm"];
        if (key === "tint") return ["Green", "Magenta"];
        if (key === "scan_palette") return ["Golden", "Cool"];
        if (key === "develop_push") return ["Pull", "Push"];
        if (key === "halation_color") return ["Red", "Amber"];
        return null;
    }

    // Film color mixer (Develop): the film_character families on the hue wheel, in order.
    readonly property var mixerFamilies: ["red", "orange", "yellow", "green", "cyan", "blue", "magenta"]
    readonly property var mixerFamilyHue: ({ red: 0, orange: 30, yellow: 58, green: 125,
                                             cyan: 185, blue: 228, magenta: 305 })
    // A mixer slider's wash says what each end does: Hue fades toward the neighbouring
    // families; Saturation runs from graphite to the family's color; Depth runs from a
    // light tint (thinner dye) to a deep shade (denser dye).
    function mixerWash(family, mode) {
        const i = mixerFamilies.indexOf(family);
        if (i < 0) return null;
        const hue = mixerFamilyHue[family];
        const prev = mixerFamilyHue[mixerFamilies[(i + 6) % 7]];
        const next = mixerFamilyHue[mixerFamilies[(i + 1) % 7]];
        const c = (h, sat, val) => Qt.hsva((((h % 360) + 360) % 360) / 360, sat, val, 1);
        const back = ((hue - prev) + 360) % 360 * 0.6;
        const fwd = ((next - hue) + 360) % 360 * 0.6;
        if (mode === "hue") return { from: c(hue - back, 0.62, 0.82), to: c(hue + fwd, 0.62, 0.82) };
        if (mode === "chroma") return { from: null, to: c(hue, 0.85, 0.85) };
        return { from: c(hue, 0.25, 1.0), to: c(hue, 0.75, 0.42) };
    }

    // Color mixer bands on the ordinary hue wheel, as in Lightroom and Resolve (and the
    // engine: cpp_engine/src/session.cpp apply_hsl). Order matters: neighbours are adjacent.
    readonly property var hslBands: ["red", "orange", "yellow", "green", "aqua", "blue", "purple", "magenta"]
    readonly property var hslBandHue: ({ red: 0, orange: 30, yellow: 60, green: 120,
                                         aqua: 180, blue: 240, purple: 270, magenta: 300 })
    // A color mixer track whose ends show what that slider end does: Hue reaches
    // half-way to the neighbouring band on each side; Saturation runs grey → vivid;
    // Luminance runs dark → light.
    function hslTrack(band, channel) {
        const i = hslBands.indexOf(band);
        const hue = hslBandHue[band];
        const prev = hslBandHue[hslBands[(i + 7) % 8]];
        const next = hslBandHue[hslBands[(i + 1) % 8]];
        const back = ((hue - prev) + 360) % 360 * 0.5;
        const fwd = ((next - hue) + 360) % 360 * 0.5;
        const c = (h, sat, val) => Qt.hsva((((h % 360) + 360) % 360) / 360, sat, val, 1);
        const S = 0.62, V = 0.82;
        if (channel === "h")
            return { start: c(hue - back, S, V), q1: c(hue - back / 2, S, V), middle: c(hue, S, V),
                     q3: c(hue + fwd / 2, S, V), end: c(hue + fwd, S, V) };
        if (channel === "s")
            return { start: c(hue, 0, V), q1: c(hue, S * 0.5, V), middle: c(hue, S, V),
                     q3: c(hue, Math.min(1, S * 1.3), V), end: c(hue, Math.min(1, S * 1.55), V) };
        return { start: c(hue, S, 0.38), q1: c(hue, S, 0.6), middle: c(hue, S, V),
                 q3: c(hue, S * 0.7, 0.92), end: c(hue, S * 0.4, 1.0) };
    }
}
