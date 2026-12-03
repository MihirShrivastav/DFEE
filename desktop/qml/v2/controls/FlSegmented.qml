import QtQuick
import DFEE

// Segmented control: inset track, active segment raised. Only for switching views
// of the same thing; one per region. Controlled: clicking only emits activated(index).
Rectangle {
    id: seg
    property var model: []
    property int currentIndex: 0
    signal activated(int index)
    implicitWidth: row.implicitWidth + 4
    implicitHeight: Theme.segmentHeight + 4
    radius: Theme.radiusTrack
    color: Theme.inset
    border.width: 1
    border.color: Theme.hairline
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
                width: label.implicitWidth + 24
                height: Theme.segmentHeight
                radius: Theme.radiusSegment
                color: on ? Theme.selected : (hover.hovered ? Theme.rowHover : "transparent")
                border.width: activeFocus ? 1 : 0
                border.color: Theme.text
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
                    font.weight: Font.Medium
                    color: s.on ? Theme.text : Theme.textCaption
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
