import QtQuick
import DFEE

// A section that opens to show deeper tools (Tune tab). The header sits directly on the
// panel like a group caption, not in a well: the title, a small light dot when `group`
// is edited, and a caret. Open sections show their tools below with no frame, so a
// header never reads as a container. Controlled: a click only emits toggled(). Children
// go in the body, shown when open.
Column {
    id: dr
    property string title: ""
    property string group: ""
    property bool open: false
    signal toggled()
    default property alias content: body.data
    readonly property bool edited: group.length > 0 && engine.editedGroups[group] === true
    width: parent ? parent.width : 268
    Item {
        id: header
        width: parent.width
        height: Theme.barHeight
        HoverHandler { id: headerHover }
        Text {
            id: titleText
            anchors.left: parent.left
            anchors.leftMargin: 3
            anchors.verticalCenter: parent.verticalCenter
            text: dr.title
            color: dr.open || headerHover.hovered ? Theme.text : Theme.textSecondary
            font.pixelSize: Theme.fontLabel
            font.weight: Font.DemiBold
        }
        Rectangle {
            id: dot
            anchors.right: caret.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 5; height: 5; radius: 2.5
            color: Theme.labelEdited
            visible: dr.edited
        }
        FlIcon {
            id: caret
            anchors.right: parent.right
            anchors.rightMargin: 3
            anchors.verticalCenter: parent.verticalCenter
            name: dr.open ? "caret-down" : "caret-right"
            size: 12
            color: Theme.textCaption
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                // A slider keeps the arrows only until something else is clicked.
                const w = dr.Window.window;
                if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
                dr.toggled();
            }
        }
    }
    Column {
        id: body
        visible: dr.open
        width: parent.width
        spacing: Theme.barGap
        topPadding: 0
        bottomPadding: 12
    }
}
