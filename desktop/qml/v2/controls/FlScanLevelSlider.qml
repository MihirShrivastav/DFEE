import QtQuick
import DFEE

// Black point / White point (0..100). The engine stores the manual offset on Auto scan's
// level (scan_black / scan_white); the bar shows what is applied, Auto + offset, with a
// tick at Auto's level. Double-click returns to Auto's level (0 with Auto off). Without
// Auto scan the tick goes and the bar shows the offset alone.
FlSliderRow {
    id: lvl
    property string controlKey: ""             // scan_black | scan_white
    property string autoKey: ""                // black | white in engine.scanAutoBalance
    readonly property bool autoOn: engine.filmControls.scan_auto === true
                                   && engine.scanAutoBalance.measured === true
    readonly property real autoLevel: autoOn ? (Number(engine.scanAutoBalance[autoKey]) || 0) : 0
    readonly property real offset: Number(engine.filmControls[controlKey]) || 0
    objectName: "ctl_" + controlKey
    slider.objectName: "slider_" + controlKey
    from: 0
    to: 100
    neutral: Math.round(autoLevel)
    value: Math.max(0, Math.min(100, Math.round(autoLevel + offset)))
    marker: autoOn ? autoLevel : NaN
    onMoved: (v) => engine.setFilmControl(controlKey, Math.max(-100, Math.min(100, v - Math.round(autoLevel))))
}
