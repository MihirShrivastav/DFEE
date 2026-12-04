import QtQuick
import DFEE

// A row that opens to show deeper tools (Tune tab): title, a one-line hint, the
// edited dot for `group`, a caret. Controlled: a click only emits toggled(). Children
// go in the body, shown when open.
Column {
    id: dr
    property string title: ""
    property string subtitle: ""
    property string group: ""
    property bool open: false
    signal toggled()
    default property alias content: body.data
    readonly property bool edited: group.length > 0 && engine.editedGroups[group] === true
    width: parent ? parent.width : 268
    Item {
        id: header
        width: parent.width
        height: 32
        Text {
            id: titleText
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: dr.title
            color: Theme.text
            font.pixelSize: Theme.fontLabel
        }
        Text {
            anchors.left: titleText.right
            anchors.leftMargin: 8
            anchors.right: dot.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: dr.subtitle
            color: Theme.textCaption
            font.pixelSize: Theme.fontCaption
            elide: Text.ElideRight
        }
        Rectangle {
            id: dot
            anchors.right: caret.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 5; height: 5; radius: 2.5
            color: Theme.accent
            visible: dr.edited
        }
        FlIcon {
            id: caret
            anchors.right: parent.right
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
        spacing: 14
        topPadding: 4
        bottomPadding: 12
    }
}
