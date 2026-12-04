import QtQuick
import DFEE

// Develop Looks as thumbnails of the current photo ("look_<id>"); the current Look is
// ringed in soft white. Controlled: a click only emits picked(id). Thumbnails are the
// engine's "look:<id>" tiles (engine.developLookTilesWanted must be on).
Item {
    id: strip
    property var looks: []                 // [{id, name, shortName, intent}]
    property string current: ""
    property bool available: true
    signal picked(string id)
    readonly property int gap: 6
    readonly property real tileWidth: Math.min(64, (width - gap * Math.max(0, looks.length - 1)) / Math.max(1, looks.length))
    width: parent ? parent.width : 268
    height: Theme.lookThumbHeight + 18
    opacity: available ? 1.0 : 0.4
    Row {
        spacing: strip.gap
        Repeater {
            model: strip.looks
            delegate: Item {
                id: tile
                objectName: "look_" + modelData.id
                readonly property bool selected: strip.current === modelData.id
                readonly property int epoch: engine.lookTiles["look:" + modelData.id] || 0
                width: strip.tileWidth
                height: strip.height
                Rectangle {
                    id: thumb
                    width: parent.width
                    height: Theme.lookThumbHeight
                    radius: Theme.lookTileRadius
                    color: Theme.inset
                    Image {
                        anchors.fill: parent
                        source: tile.epoch > 0 ? "image://look/look:" + modelData.id + "?e=" + tile.epoch : ""
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                    }
                    // Rounds the photo's corners: a panel-coloured ring whose inner edge is
                    // the thumb's radius (no shader mask, so it also draws offscreen).
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -3
                        radius: Theme.lookTileRadius + 3
                        color: "transparent"
                        border.width: 3
                        border.color: Theme.panel
                    }
                }
                Rectangle {                                   // 1.5px gap + 1px soft white ring
                    visible: tile.selected
                    x: -2.5; y: -2.5
                    width: thumb.width + 5
                    height: thumb.height + 5
                    radius: Theme.lookTileRadius + 2.5
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.lookRing
                }
                Text {
                    anchors.top: thumb.bottom
                    anchors.topMargin: 5
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.shortName || modelData.name
                    elide: Text.ElideRight
                    color: tile.selected ? Theme.text : Theme.textCaption
                    font.pixelSize: Theme.fontTiny
                }
                HoverHandler { id: hover; enabled: strip.available }
                FlTip { visible: hover.hovered; text: modelData.intent || modelData.name }
                MouseArea {
                    anchors.fill: parent
                    enabled: strip.available
                    onClicked: {
                        // A slider keeps the arrows only until something else is clicked.
                        const w = strip.Window.window;
                        if (w && w.activeFocusItem && w.activeFocusItem.keepsArrowKeys === true && w.returnFocus) w.returnFocus();
                        strip.picked(modelData.id);
                    }
                }
            }
        }
    }
}
