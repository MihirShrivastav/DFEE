import QtQuick
import DFEE

// A row that opens to show deeper tools (Tune tab): a 30px well with the title, a
// one-line hint, a small light dot when `group` is edited, and a caret. Controlled: a click only emits toggled(). Children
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
    Rectangle {
        id: header
        width: parent.width
        height: Theme.barHeight
        radius: Theme.barRadius
        color: headerHover.hovered ? Theme.wellHover : Theme.well
        HoverHandler { id: headerHover }
        Rectangle {                                   // top hairline highlight
            x: parent.radius
            width: parent.width - 2 * parent.radius
            height: 1
            color: Theme.topHighlight
        }
        Text {
            id: titleText
            anchors.left: parent.left
            anchors.leftMargin: 11
            anchors.verticalCenter: parent.verticalCenter
            text: dr.title
            color: Theme.textBody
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
            color: Theme.labelEdited
            visible: dr.edited
        }
        FlIcon {
            id: caret
            anchors.right: parent.right
            anchors.rightMargin: 11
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
        topPadding: Theme.barGap
        bottomPadding: 8
    }
}
