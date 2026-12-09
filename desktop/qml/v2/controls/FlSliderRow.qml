import QtQuick
import DFEE

// A bar slider row (DESIGN.md "Bar slider"): one 30px bar with the label inside at the
// left and the value at the right. The value is bright only once it differs from
// `neutral`; colour sliders read with a direction word ("Warm 32"). fromLabel/toLabel
// name what each direction does; they are kept for tooltips and callers but no longer
// drawn under the bar.
Item {
    id: row
    property string label: ""
    property real value: 0
    property real from: 0
    property real to: 100
    property real stepSize: 1
    property real neutral: 0
    property bool bipolar: false
    property int decimals: 0
    property string suffix: ""
    property bool available: true
    property string autoText: ""             // e.g. "Auto": shown instead of the number
    property string neutralText: ""          // e.g. "Normal": shown at the neutral value
    property var wash: null                  // {from, to}: Theme.washFor(key)
    property var words: null                 // [negative, positive]: Theme.directionWords(key)
    property string tip: ""
    property real marker: NaN                // a tick on the bar (FlSlider.marker)
    property string fromLabel: ""
    property string toLabel: ""
    property alias slider: s
    signal moved(real value)
    width: parent ? parent.width : 240
    implicitHeight: Theme.barHeight
    height: implicitHeight
    opacity: available ? 1.0 : 0.35
    readonly property bool edited: Math.abs(value - neutral) > 0.0001
    readonly property real delta: value - neutral
    readonly property string numberText: {
        if (row.words && row.delta !== 0)
            return Math.abs(row.delta).toFixed(row.decimals) + row.suffix;
        return (row.bipolar && row.value > 0 ? "+" : "") + row.value.toFixed(row.decimals) + row.suffix;
    }
    readonly property string wordText: row.words && row.edited && !row.autoText.length
        ? row.words[row.delta < 0 ? 0 : 1] : ""

    FlSlider {
        id: s
        anchors.fill: parent
        bar: true
        enabled: row.available
        from: row.from
        to: row.to
        stepSize: row.stepSize
        neutral: row.neutral
        bipolar: row.bipolar
        wash: row.wash
        marker: row.marker
        onValueMoved: (v) => row.moved(v)
    }
    Text {
        id: labelText
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: valueRow.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: row.label
        color: row.edited && !row.autoText.length ? Theme.labelEdited : Theme.textSecondary
        font.pixelSize: Theme.fontLabel
        elide: Text.ElideRight
        HoverHandler { id: labelHover }
    }
    Row {
        id: valueRow
        anchors.right: parent.right
        anchors.rightMargin: 13
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        Text {
            visible: row.wordText.length > 0
            anchors.baseline: valueText.baseline
            text: row.wordText
            color: Theme.textSecondary
            font.pixelSize: Theme.fontTiny
        }
        Text {
            id: valueText
            text: row.autoText.length ? row.autoText
                : (!row.edited && row.neutralText.length ? row.neutralText : row.numberText)
            color: row.edited && !row.autoText.length ? Theme.text : Theme.textTertiary
            font.pixelSize: Theme.fontLabel
            font.features: { "tnum": 1 }
        }
    }
    FlTip { visible: labelHover.hovered && row.tip.length > 0 && !s.pressed; text: row.tip }
    // A drag assigns the slider's value directly, which would break a plain
    // `value: row.value` binding; Binding re-applies on every outside change
    // (undo, reset, another stock), so the handle always follows the row.
    Binding {
        target: s
        property: "value"
        value: row.value
    }
}
