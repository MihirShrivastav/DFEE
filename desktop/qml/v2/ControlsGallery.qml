import QtQuick
import QtQuick.Controls
import DFEE

// Dev-only gallery of v2 controls (FILMLAB_UI=gallery) for script checks and screenshots.
ApplicationWindow {
    id: root
    objectName: "v2Root"
    width: 760
    height: 620
    visible: true
    color: Theme.panel
    font.family: Theme.fontFamily
    function returnFocus() { keySink.forceActiveFocus(); }
    Item { id: keySink }
    property bool galleryHeaderOpen: true
    property bool gallerySwitchOn: false
    property int galleryTab: 0
    property string galleryLook: "neutral"
    property string galleryFadeValue: "stock"
    property real galleryWarmth: 0
    property real galleryTint: 0
    property bool galleryDisclosureOpen: false

    // Phase 3 inspector controls (tab bar, Looks, fade dots, Balance pad, disclosure row).
    Column {
        x: 420
        y: 24
        width: 300
        spacing: 16
        FlTabBar {
            objectName: "galleryTabs"
            width: parent.width
            model: [{ id: "develop", label: "Develop", icon: "aperture" },
                    { id: "texture", label: "Texture", icon: "dots-nine" },
                    { id: "print", label: "Print", icon: "printer" },
                    { id: "tune", label: "Tune", icon: "sliders-horizontal" }]
            currentIndex: root.galleryTab
            onActivated: (i) => root.galleryTab = i
        }
        FlDevelopLookStrip {
            objectName: "galleryLooks"
            width: parent.width
            looks: [{ id: "neutral", name: "Neutral scan", shortName: "Neutral" }, { id: "lab_rich", name: "Lab rich" },
                    { id: "airy", name: "Airy" }, { id: "faded", name: "Faded print", shortName: "Faded" }, { id: "moody", name: "Moody" }]
            current: root.galleryLook
            onPicked: (id) => root.galleryLook = id
        }
        FlFadeDots {
            objectName: "galleryFade"
            value: root.galleryFadeValue
            onPicked: (v) => root.galleryFadeValue = v
        }
        FlBalancePad {
            objectName: "balancePad"
            width: parent.width
            warmth: root.galleryWarmth
            tint: root.galleryTint
            onMoved: (w, t) => { root.galleryWarmth = w; root.galleryTint = t; }
            onReset: { root.galleryWarmth = 0; root.galleryTint = 0; }
        }
        FlDisclosureRow {
            objectName: "galleryDisclosure"
            width: parent.width
            title: "Tone"
            subtitle: "Highlights, shadows, whites, blacks"
            open: root.galleryDisclosureOpen
            onToggled: root.galleryDisclosureOpen = !root.galleryDisclosureOpen
            FlSliderRow { width: parent.width; label: "Punch"; from: -100; to: 100; bipolar: true; value: 25; fromLabel: "Soft"; toLabel: "Punchy"; trackPalette: Theme.colorTrackPalette("scan_punch") }
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18
        Row {
            spacing: 10
            FlButton { kind: "accent"; text: "Export…" }
            FlButton { kind: "quiet"; text: "Copy look" }
            // Changes the row from outside, as undo or a stock change would (review I2).
            FlButton { objectName: "galleryExternalReset"; kind: "text"; text: "Reset"; onClicked: contrastRow.value = 50 }
            FlButton { objectName: "galleryOpenHeader"; kind: "quiet"; text: "Open"; onClicked: root.galleryHeaderOpen = true }
            FlIconButton { iconName: "crop"; tip: "Crop (C)" }
        }
        Row {
            spacing: 12
            Repeater {
                model: ["crop", "sidebar-simple", "question", "folder-simple", "caret-down"]
                delegate: FlIcon { name: modelData; color: Theme.textSecondary }
            }
        }
        FlSegmented { objectName: "gallerySegmented"; model: ["Roll", "Films", "Looks"]; currentIndex: 1; onActivated: (i) => currentIndex = i }
        Column {
            width: 300
            spacing: 0
            FlSectionHeader { objectName: "galleryHeader"; title: "Tone"; edited: true; summary: "Off"; open: root.galleryHeaderOpen; onToggled: root.galleryHeaderOpen = !root.galleryHeaderOpen }
            Item { width: 1; height: 10 }
            Column {
                x: 16
                width: 268
                spacing: 14
                FlSliderRow {
                    id: contrastRow
                    width: parent.width
                    label: "Film contrast"
                    from: 0; to: 100; neutral: 50
                    value: 50
                    slider.objectName: "gallerySlider"
                    onMoved: (v) => value = v
                }
                FlSliderRow { width: parent.width; label: "Shadow lift"; from: -100; to: 100; neutral: 0; bipolar: true; value: 24 }
                FlSliderRow { width: parent.width; label: "Temperature"; from: -100; to: 100; neutral: 0; bipolar: true; value: -10; trackPalette: Theme.colorTrackPalette("temp") }
                FlSwitch { objectName: "gallerySwitch"; label: "Adaptive scene tone"; checked: root.gallerySwitchOn; onToggled: root.gallerySwitchOn = !root.gallerySwitchOn }
                FlFilmSlider { controlKey: "film_contrast"; label: "Film contrast (engine)"; from: 0; to: 200; neutral: 100; fromLabel: "Soft"; toLabel: "Hard"; tip: "Bound to engine.filmControls.film_contrast." }
            }
        }
    }
}
