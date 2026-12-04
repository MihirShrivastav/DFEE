import QtQuick
import DFEE

// The Fade base colour as four dots: film base, neutral, warm, cool ("fade_<value>").
// Controlled: a click only emits picked(value).
Row {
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
    spacing: 10
    opacity: available ? 1.0 : 0.4
    Repeater {
        model: dots.options
        delegate: Item {
            objectName: "fade_" + modelData.value
            width: 18
            height: 18
            Rectangle {
                visible: dots.value === modelData.value
                anchors.centerIn: parent
                width: 24; height: 24; radius: 12
                color: "transparent"
                border.width: 2
                border.color: Theme.accent
            }
            Rectangle {
                anchors.fill: parent
                radius: 9
                color: modelData.color
            }
            HoverHandler { id: hover; enabled: dots.available }
            FlTip { visible: hover.hovered; text: modelData.name }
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
