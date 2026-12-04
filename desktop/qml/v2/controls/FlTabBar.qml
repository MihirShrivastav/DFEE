import QtQuick
import DFEE

// One row of tabs (DESIGN.md "Tab bar"): an icon over a small label, equal widths, no
// track, borders or underlines. The selected tab is a raised tile with a hairline top
// highlight. Controlled: a click only emits activated(index). model: [{id, label, icon}];
// tabs are "inspectorTab_<id>".
Item {
    id: bar
    property var model: []
    property int currentIndex: 0
    signal activated(int index)
    implicitHeight: Theme.tabPillHeight
    height: implicitHeight
    Row {
        id: pills
        anchors.fill: parent
        spacing: 2
        Repeater {
            model: bar.model
            delegate: Item {
                id: pill
                objectName: "inspectorTab_" + modelData.id
                readonly property bool on: index === bar.currentIndex
                width: (pills.width - pills.spacing * Math.max(0, bar.model.length - 1)) / Math.max(1, bar.model.length)
                height: Theme.tabPillHeight
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData.label
                Rectangle {
                    anchors.fill: parent
                    radius: Theme.tabPillRadius
                    color: pill.on ? Theme.tabSelected : (hover.hovered ? Theme.rowHover : "transparent")
                    Behavior on color { ColorAnimation { duration: Theme.motionFast } }
                    Rectangle {
                        visible: pill.on
                        x: parent.radius
                        width: parent.width - 2 * parent.radius
                        height: 1
                        color: Theme.topHighlight
                    }
                }
                Column {
                    anchors.centerIn: parent
                    spacing: 3
                    FlIcon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: modelData.icon
                        size: 15
                        color: pill.on ? Theme.text : Theme.textTertiary
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData.label
                        color: pill.on ? Theme.text : Theme.textTertiary
                        font.pixelSize: Theme.fontTiny
                        font.weight: pill.on ? Font.Medium : Font.Normal
                    }
                }
                HoverHandler { id: hover }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        // A slider keeps the arrows only until something else is clicked.
                        const w = bar.Window.window;
                        if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
                        bar.activated(index);
                    }
                }
            }
        }
    }
}
