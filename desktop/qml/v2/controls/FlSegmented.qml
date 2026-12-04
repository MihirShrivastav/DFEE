import QtQuick
import DFEE

// Segmented control (DESIGN.md "Segmented control"): a well, the active segment a
// lighter tile with a small shadow. Only for switching views of the same thing; one per
// region. `stretch` makes the segments share the control's width. Controlled: clicking
// only emits activated(index).
Rectangle {
    id: seg
    property var model: []
    property int currentIndex: 0
    property bool stretch: false
    signal activated(int index)
    implicitWidth: row.implicitWidth + 4
    implicitHeight: Theme.segmentBarHeight
    height: implicitHeight
    radius: Theme.barRadius
    color: Theme.well
    Rectangle {                                       // top hairline highlight
        x: Theme.barRadius
        width: parent.width - 2 * Theme.barRadius
        height: 1
        color: Theme.topHighlight
    }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            id: segments
            model: seg.model
            delegate: Rectangle {
                id: s
                objectName: seg.objectName.length ? seg.objectName + "_segment_" + index : ""
                readonly property bool on: index === seg.currentIndex
                readonly property bool keepsArrowKeys: true
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData
                Accessible.checkable: true
                Accessible.checked: on
                width: seg.stretch
                    ? (seg.width - 4 - row.spacing * Math.max(0, seg.model.length - 1)) / Math.max(1, seg.model.length)
                    : label.implicitWidth + 24
                height: seg.height - 4
                radius: Theme.barRadius - 2
                color: on ? Theme.selected : (hover.hovered ? Theme.rowHover : "transparent")
                border.width: activeFocus ? 1 : 0
                border.color: Theme.focusRing
                Rectangle {                           // shadow under the active segment
                    visible: s.on
                    z: -1
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: -1
                    radius: parent.radius
                    color: Theme.tabShadow
                }
                Rectangle {                           // its top highlight
                    visible: s.on
                    x: parent.radius
                    width: parent.width - 2 * parent.radius
                    height: 1
                    color: Theme.topHighlight
                }
                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        seg.activated(index)
                        event.accepted = true
                    } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
                        const next = Math.max(0, Math.min(seg.model.length - 1, index + (event.key === Qt.Key_Right ? 1 : -1)))
                        const item = segments.itemAt(next)
                        seg.activated(next)
                        if (item) item.forceActiveFocus()
                        event.accepted = true
                    }
                }
                Text {
                    id: label
                    anchors.centerIn: parent
                    text: modelData
                    font.pixelSize: Theme.fontLabel
                    color: s.on ? Theme.text : Theme.textSecondary
                }
                HoverHandler { id: hover }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        // A slider keeps the arrows only until something else is clicked.
                        const w = seg.Window.window;
                        if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
                        seg.activated(index)   // owner sets currentIndex; keeps its binding
                    }
                }
            }
        }
    }
}
