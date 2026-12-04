import QtQuick
import DFEE

// Group heading inside a tab ("Tone", "White balance"): sentence case, 10px semibold,
// tertiary, with room above it to separate it from the bars before.
Text {
    width: parent ? parent.width : 0
    leftPadding: 3
    topPadding: 12
    bottomPadding: 2
    color: Theme.textTertiary
    font.pixelSize: Theme.fontCaption
    font.weight: Font.DemiBold
}
