import QtQuick
import DFEE

// The Fade base colour (DESIGN.md "Fade colour"): a small segmented row under the Fade
// bar - film base, neutral, warm, cool - each a 6px dot and its name ("fade_<value>").
// The owner shows it only while Fade is above 0. Controlled: a click only emits
// picked(value).
Rectangle {
    id: dots
    property string value: "stock"
    property bool available: true
    signal picked(string value)
    readonly property var options: [
        { value: "stock", name: "Film base", color: Theme.fadeStock },
        { value: "neutral", name: "Neutral", color: Theme.fadeNeutral },
        { value: "warm", name: "Warm", color: Theme.fadeWarm },
        { value: "cool", name: "Cool", color: Theme.fadeCool }
    ]
    readonly property string currentName: {
        for (const o of options) if (o.value === value) return o.name;
        return "";
    }
    width: parent ? parent.width : 268
    height: 24
    radius: 8
    color: Theme.well
    opacity: available ? 1.0 : 0.35
    Row {
        id: row
        anchors.fill: parent
        anchors.margins: 2
        spacing: 2
        Repeater {
            model: dots.options
            delegate: Rectangle {
                id: opt
                objectName: "fade_" + modelData.value
                readonly property bool on: dots.value === modelData.value
                width: (row.width - row.spacing * 3) / 4
                height: row.height
                radius: 6
                color: on ? Theme.selected : (hover.hovered && dots.available ? Theme.rowHover : "transparent")
                Rectangle {                           // shadow under the active option
                    visible: opt.on
                    z: -1
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: -1
                    radius: parent.radius
                    color: Theme.tabShadow
                }
                Row {
                    anchors.centerIn: parent
                    spacing: 5
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 6; height: 6; radius: 3
                        color: modelData.color
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: opt.on ? Theme.text : Theme.textTertiary
                        font.pixelSize: Theme.fontTiny
                    }
                }
                HoverHandler { id: hover; enabled: dots.available }
                MouseArea {
                    anchors.fill: parent
                    enabled: dots.available
                    onClicked: {
                        // A slider keeps the arrows only until something else is clicked.
                        const w = dots.Window.window;
                        if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
                        dots.picked(modelData.value);
                    }
                }
            }
        }
    }
}
