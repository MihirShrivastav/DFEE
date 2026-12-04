pragma Singleton
import QtQuick

// Film Lab design language v2 (desktop/DESIGN.md). Every v2 color, size and radius
// comes from here; no hex literals in v2 components.
QtObject {
    // Surfaces
    readonly property color window: "#1c1c1e"
    readonly property color panel: "#202022"
    readonly property color toolbar: "#242426"
    readonly property color canvas: "#131314"
    readonly property color inset: "#161618"
    readonly property color control: "#3a3a3c"
    readonly property color controlHover: "#444447"
    readonly property color selected: "#4a4a4e"
    readonly property color rowSelected: "#14ffffff"   // rgba(255,255,255,0.08)
    readonly property color rowHover: "#0bffffff"      // rgba(255,255,255,0.045)
    readonly property color hairline: "#12ffffff"      // rgba(255,255,255,0.07)
    readonly property color card: "#2a2a2d"
    readonly property color popover: "#2a2a2d"
    readonly property color scrollThumb: "#2c2c2f"        // a shade above `panel`
    readonly property color scrollThumbHover: "#3a3a3c"
    // Accent + text
    readonly property color accent: "#0a84ff"
    readonly property color accentHover: "#409cff"
    readonly property color text: "#d4d4d8"
    readonly property color textBody: "#b8b8bd"
    readonly property color textSecondary: "#949499"
    readonly property color textCaption: "#8e8e93"
    readonly property color textTertiary: "#6e6e73"
    readonly property color textOnAccent: "#ffffff"
    readonly property color danger: "#e0655b"
    // Sliders
    readonly property color sliderTrack: "#3a3a3c"
    readonly property color sliderFill: "#636368"
    readonly property color knob: "#cfcfd4"
    readonly property color sliderKnob: "#e6e6ea"            // 14px light knob over a 5px track (2026-12-04 inspector)
    readonly property color centreTick: "#2effffff"          // rgba(255,255,255,.18): zero on two-way sliders
    // Inspector tabs (one row of pills in an inset track; DESIGN.md "Tab bar")
    readonly property color tabSelected: "#48484c"
    readonly property color tabShadow: "#59000000"           // 0 1px 2px rgba(0,0,0,.35)
    readonly property int tabTrackRadius: 10
    readonly property int tabPillRadius: 7
    readonly property int tabPillHeight: 28
    // Develop tab: fade base dots and the Balance pad
    readonly property color fadeStock: "#b7aaa2"
    readonly property color fadeNeutral: "#9a9a9f"
    readonly property color fadeWarm: "#d6a35c"
    readonly property color fadeCool: "#7d9ccc"
    readonly property color balanceCool: "#5b86d8"
    readonly property color balanceWarm: "#e3a548"
    readonly property color balanceGreen: "#8055b071"        // 50% alpha overlays
    readonly property color balanceMagenta: "#80c766bd"
    readonly property int radiusPad: 9
    readonly property int lookThumbHeight: 36
    readonly property int lookTileRadius: 7
    // Type
    readonly property string fontFamily: "Geist"
    readonly property int fontTitle: 13
    readonly property int fontBody: 13
    readonly property int fontLabel: 12
    readonly property int fontCaption: 11
    readonly property int fontTiny: 10                       // slider end labels and Look names only
    // Geometry
    readonly property int toolbarHeight: 52
    readonly property int sidebarWidth: 232
    readonly property int inspectorWidth: 300
    readonly property int trayHeight: 184
    readonly property int controlHeight: 26
    readonly property int segmentHeight: 24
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

    // Informational color tracks (temperature, tint, print head, HSL), muted. Each end
    // shows what moving that way does: positive temperature warms (OKLab +b) and
    // positive tint adds magenta (OKLab +a), as in Lightroom.
    function colorTrackPalette(key) {
        if (key === "halation_saturation") return { start: "#696969", middle: "#a85144", end: "#f04432" };
        if (key === "halation_color") return { start: "#bd3434", middle: "#c2663b", end: "#cda14f" };
        if (key === "temp") return { start: "#5b86d8", middle: "#8d8d93", end: "#e3a548" };
        if (key === "tint") return { start: "#55b071", middle: "#8d8d93", end: "#c766bd" };
        // Develop & Scan and the top block: each track shows what its direction does.
        if (key === "film_exposure_ev") return { start: "#1a1a1c", middle: "#77777b", end: "#f2f2f4" };
        if (key === "light_character") return { start: "#6c6c71", middle: "#ae8959", end: "#f0a640" };
        if (key === "scan_punch") return { start: "#6d6d72", middle: "#8a8a8f", q3: "#2b2b2e", end: "#f4f4f6" };
        if (key === "scan_highlights") return { start: "#9a9a9f", middle: "#cdcdcf", end: "#ffffff" };
        if (key === "scan_shadows") return { start: "#060607", middle: "#38383b", end: "#6a6a6f" };
        if (key === "scan_fade") return { start: "#3a3a3c", middle: "#79726f", end: "#b7aaa2" };
        if (key === "scan_color") return { start: "#8f8f94", middle: "#b0907a", q3: "#d9452e", end: "#7a1a10" };
        if (key === "scan_palette") return { start: "#d9a441", middle: "#9a9aa0", end: "#5d8fd0" };
        if (key === "crossover") return { start: "#8d8d93", middle: "#3a8f97", end: "#e48b3c" };
        if (key === "print_c") return { start: "#b45d4b", middle: "#6e6e6e", end: "#348fa7" };
        if (key === "print_m") return { start: "#459466", middle: "#6e6e6e", end: "#b35295" };
        if (key === "print_y") return { start: "#4b78a9", middle: "#6e6e6e", end: "#c7ad39" };
        const hsl = /^hsl_([a-z]+)_([hsl])$/.exec(key || "");
        if (hsl && hslBandHue[hsl[1]] !== undefined) return hslTrack(hsl[1], hsl[2]);
        return null;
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
