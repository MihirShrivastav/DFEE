import QtQuick
import QtQuick.Controls
import QtCore
import DFEE

// Right-hand inspector (spec 2026-12-04-tablet-inspector): the pinned scope, one row of
// tabs - Film, Develop, Texture, Print, Tune - and the open tab below; everything lives
// in a tab. The open tab, the Tune rows and the scope mode persist (QtCore Settings,
// category "inspector"; UI tests point `location` at a throwaway ini).
Rectangle {
    id: insp
    objectName: "inspector"
    color: Theme.panel

    Settings {
        id: prefs
        category: "inspector"
        location: uiSettingsLocation
        property int tab: -1                 // before 2026-12-04: 0..3 = develop..tune
        property string tabId: ""
        property string scopeMode: "histogram"
    }
    readonly property var tabIds: ["film", "develop", "texture", "print", "tune"]
    // The open tab: the stored id, else the old four-tab index carried forward, else Film.
    readonly property int tabIndex: {
        const i = tabIds.indexOf(prefs.tabId);
        if (i >= 0) return i;
        if (prefs.tab >= 0 && prefs.tab <= 3) return prefs.tab + 1;
        return 0;
    }

    Item {
        id: scopeBox
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: scope.height + 24
        FlScope {
            id: scope
            objectName: "scope"
            x: 12
            y: 12
            width: parent.width - 24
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
            Item { id: tabSlot; width: parent.width; height: tabs.height + 12 }
            Item {
                id: pages
                x: 12
                width: parent.width - 24
                height: [filmPage, developPage, texturePage, printPage, tunePage][tabs.currentIndex].height
                FlFilmTab { id: filmPage; objectName: "filmTab"; width: parent.width; visible: tabs.currentIndex === 0 }
                FlDevelopTab { id: developPage; objectName: "developTab"; width: parent.width; visible: tabs.currentIndex === 1 }
                FlTextureTab { id: texturePage; objectName: "textureTab"; width: parent.width; visible: tabs.currentIndex === 2 }
                FlPrintTab { id: printPage; objectName: "printTab"; width: parent.width; visible: tabs.currentIndex === 3 }
                FlTuneTab { id: tunePage; objectName: "tuneTab"; width: parent.width; visible: tabs.currentIndex === 4 }
            }
        }
    }

    Rectangle {                                          // sticky tab row
        x: 0
        y: flick.y + Math.max(0, tabSlot.y - flick.contentY)
        width: parent.width
        height: tabs.height + 8
        color: Theme.panel
        FlTabBar {
            id: tabs
            objectName: "inspectorTabs"
            x: 10
            y: 0
            width: parent.width - 20
            model: [{ id: "film", label: "Film", icon: "film-strip" },
                    { id: "develop", label: "Develop", icon: "aperture" },
                    { id: "texture", label: "Texture", icon: "dots-nine" },
                    { id: "print", label: "Print", icon: "printer" },
                    { id: "tune", label: "Tune", icon: "sliders-horizontal" }]
            currentIndex: insp.tabIndex
            onActivated: (i) => { prefs.tabId = insp.tabIds[i]; flick.contentY = Math.min(flick.contentY, tabSlot.y); }
        }
        FlHairline { anchors.bottom: parent.bottom; visible: flick.contentY > tabSlot.y }
    }

    Rectangle { anchors.left: parent.left; width: 1; height: parent.height; color: Theme.hairline }
}
