import QtQuick
import QtQuick.Controls
import DFEE

// Text button. kind: "accent" (the one commit action per view), "quiet" (control
// fill), "text" (no fill), "well" (an inspector well, sized like a segmented control).
// Height 26, radius 6; "well" 28, radius 9.
Button {
    id: b
    property string kind: "quiet"
    implicitHeight: kind === "well" ? Theme.segmentBarHeight : Theme.controlHeight
    leftPadding: kind === "text" ? 6 : 12
    rightPadding: leftPadding
    focusPolicy: Qt.NoFocus
    font.pixelSize: Theme.fontLabel
    font.weight: kind === "accent" ? Font.DemiBold : (kind === "well" ? Font.Normal : Font.Medium)
    opacity: enabled ? 1.0 : 0.4
    contentItem: Text {
        text: b.text
        font: b.font
        color: b.kind === "accent" ? Theme.textOnAccent
             : ((b.kind === "text" || b.kind === "well") ? (b.hovered ? Theme.text : Theme.textSecondary) : Theme.text)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: b.kind === "well" ? Theme.barRadius : Theme.radiusControl
        color: b.kind === "accent" ? (b.hovered ? Theme.accentHover : Theme.accent)
             : b.kind === "quiet" ? (b.hovered ? Theme.controlHover : Theme.control)
             : b.kind === "well" ? (b.hovered ? Theme.wellHover : Theme.well)
             : "transparent"
        Rectangle {                                   // well: top hairline highlight
            visible: b.kind === "well"
            x: parent.radius
            width: parent.width - 2 * parent.radius
            height: 1
            color: Theme.topHighlight
        }
    }
}
