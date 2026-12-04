import QtQuick
import DFEE

// One row of icon tabs: rounded pills in an inset track, the selected pill lighter with a
// soft shadow; no borders or underlines (DESIGN.md "Tab bar"). Controlled: a click only
// emits activated(index). model: [{id, label, icon}]; pills are "inspectorTab_<id>".
Rectangle {
    id: bar
    property var model: []
    property int currentIndex: 0
    signal activated(int index)
    implicitHeight: Theme.tabPillHeight + 6
    height: implicitHeight
    radius: Theme.tabTrackRadius
    color: Theme.inset
    Row {
        id: pills
        anchors.fill: parent
        anchors.margins: 3
        spacing: 4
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
                Rectangle {                                   // shadow, 1px down
                    visible: pill.on
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: -1
                    radius: Theme.tabPillRadius
                    color: Theme.tabShadow
                }
                Rectangle {
                    anchors.fill: parent
                    radius: Theme.tabPillRadius
                    color: pill.on ? Theme.tabSelected : (hover.hovered ? Theme.rowHover : "transparent")
                    Behavior on color { ColorAnimation { duration: Theme.motionFast } }
                }
                Row {
                    anchors.centerIn: parent
                    spacing: 5
                    FlIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: modelData.icon
                        size: 15
                        color: pill.on ? Theme.text : Theme.textSecondary
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        color: pill.on ? Theme.text : Theme.textSecondary
                        font.pixelSize: Theme.fontLabel
                        font.weight: pill.on ? Font.DemiBold : Font.Normal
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
