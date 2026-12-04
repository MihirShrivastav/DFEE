import QtQuick
import DFEE

// Switch row (DESIGN.md "Switch"): a 30px well, label left, a 26×15 grey switch right.
// No accent colour: on is a lighter grey track with the knob to the right. Controlled:
// a click only emits toggled(); the owner binds `checked` to its model.
Rectangle {
    id: sw
    property string label: ""
    property bool checked: false
    property string tip: ""
    signal toggled()
    width: parent ? parent.width : 240
    height: Theme.barHeight
    radius: Theme.barRadius
    color: hover.hovered && enabled ? Theme.wellHover : Theme.well
    opacity: enabled ? 1.0 : 0.35
    Rectangle {                                       // top hairline highlight
        x: Theme.barRadius
        width: parent.width - 2 * Theme.barRadius
        height: 1
        color: Theme.topHighlight
    }
    Text {
        anchors.left: parent.left
        anchors.leftMargin: 11
        anchors.right: track.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: sw.label
        color: Theme.textSecondary
        font.pixelSize: Theme.fontLabel
        elide: Text.ElideRight
    }
    Rectangle {
        id: track
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 26
        height: 15
        radius: 7.5
        color: sw.checked ? Theme.switchOn : Theme.switchOff
        Behavior on color { ColorAnimation { duration: Theme.motionFast } }
        Rectangle {
            width: 11
            height: 11
            radius: 5.5
            y: 2
            x: sw.checked ? parent.width - width - 2 : 2
            color: Theme.switchKnob
            Behavior on x { NumberAnimation { duration: Theme.motionFast; easing.type: Easing.OutCubic } }
        }
    }
    HoverHandler { id: hover }
    MouseArea {
        anchors.fill: parent
        enabled: sw.enabled
        onClicked: {
            // A slider keeps the arrows only until something else is clicked.
            const w = sw.Window.window;
            if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
            sw.toggled();
        }
    }
    FlTip { visible: hover.hovered && sw.tip.length > 0; text: sw.tip }
}
