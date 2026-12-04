import QtQuick
import QtQuick.Controls
import QtCore
import DFEE

// Right-hand inspector (layout C, spec 2026-12-04): the pinned scope, the top block
// (film, exposure, white balance; never inside a tab), then one row of icon tabs -
// Develop, Texture, Print, Tune. The open tab, the Tune rows and the scope
// mode persist (QtCore Settings, category "inspector"; UI tests point `location` at a
// throwaway ini).
Rectangle {
    id: insp
    objectName: "inspector"
    color: Theme.panel

    Settings {
        id: prefs
        category: "inspector"
        location: uiSettingsLocation
        property int tab: 0
        property string scopeMode: "histogram"
    }

    Item {
        id: scopeBox
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: scope.height + 28
        FlScope {
            id: scope
            objectName: "scope"
            x: 16
            y: 14
            width: parent.width - 32
            mode: prefs.scopeMode
            onSwitchRequested: prefs.scopeMode = prefs.scopeMode === "histogram" ? "vectorscope" : "histogram"
        }
    }

    // One scrolling column: the top block, the tab row, the open tab. The tab row sticks
    // to the top once scrolled past, so switching tabs is always one click away; on a
    // tall window nothing scrolls until a tab's content runs long.
    Flickable {
        id: flick
        objectName: "inspectorFlick"
        anchors.top: scopeBox.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true
        contentWidth: width
        contentHeight: column.height + 28
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: FlScrollBar {}
        Column {
            id: column
            width: flick.width
            FlTopBlock {
                id: topBlock
                objectName: "topBlock"
                x: 16
                width: parent.width - 32
            }
            Item { id: tabSlot; width: parent.width; height: tabs.height + 30 }
            Item {
                id: pages
                x: 16
                width: parent.width - 32
                height: [developPage, texturePage, printPage, tunePage][tabs.currentIndex].height
                FlDevelopTab { id: developPage; objectName: "developTab"; width: parent.width; visible: tabs.currentIndex === 0 }
                FlTextureTab { id: texturePage; objectName: "textureTab"; width: parent.width; visible: tabs.currentIndex === 1 }
                FlPrintTab { id: printPage; objectName: "printTab"; width: parent.width; visible: tabs.currentIndex === 2 }
                FlTuneTab { id: tunePage; objectName: "tuneTab"; width: parent.width; visible: tabs.currentIndex === 3 }
            }
        }
    }

    Rectangle {                                          // sticky tab row
        x: 0
        y: flick.y + Math.max(0, tabSlot.y - flick.contentY)
        width: parent.width
        height: tabs.height + 24
        color: Theme.panel
        FlTabBar {
            id: tabs
            objectName: "inspectorTabs"
            x: 12
            y: 14
            width: parent.width - 24
            model: [{ id: "develop", label: "Develop", icon: "aperture" },
                    { id: "texture", label: "Texture", icon: "dots-nine" },
                    { id: "print", label: "Print", icon: "printer" },
                    { id: "tune", label: "Tune", icon: "sliders-horizontal" }]
            currentIndex: Math.max(0, Math.min(3, prefs.tab))
            onActivated: (i) => { prefs.tab = i; flick.contentY = Math.min(flick.contentY, tabSlot.y); }
        }
        FlHairline { anchors.bottom: parent.bottom; visible: flick.contentY > tabSlot.y }
    }

    Rectangle { anchors.left: parent.left; width: 1; height: parent.height; color: Theme.hairline }
}
