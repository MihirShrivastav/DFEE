import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import DFEE

// Export: one fixed window, never resized by its content. Presets are a list on the
// left; the settings scroll on the right in sections under filled header bands, in
// Lightroom's order. No hairlines, no dot-joined captions: every result is a labelled
// value. The form keeps one grid: labels right-aligned, the control column four equal
// columns with 8px gutters, every box 28 tall, radius 6, outlined, units inside fields.
// Lightroom mode never opens this sheet; it saves straight back.
FlSheet {
    id: sheet
    objectName: "exportSheet"
    title: "Export"
    width: Math.min(940, (parent ? parent.width : 1280) - 120)
    height: Math.min(720, (parent ? parent.height : 800) - 100)

    // ---- frame ---------------------------------------------------------------------------
    readonly property int presetPaneWidth: 220
    readonly property int paneGap: 20
    readonly property int footerHeight: 28
    // title (about 16) + its spacing (16) + body spacing (14) + footer
    readonly property int bodyHeight: availableHeight - 16 - 16 - 14 - footerHeight

    // ---- grid (inside the settings pane) -------------------------------------------------
    readonly property int formWidth: availableWidth - presetPaneWidth - paneGap - 14
    readonly property int labelWidth: 110
    readonly property int controlX: labelWidth + 12
    readonly property int controlWidth: formWidth - controlX - 12   // ends 12px inside the band
    readonly property int gutter: 8
    readonly property int col: (controlWidth - 3 * gutter) / 4
    readonly property int half: 2 * col + gutter
    function colX(i) { return i * (col + gutter); }
    readonly property int rowHeight: 28
    readonly property int rowGap: 10
    readonly property int valueFont: 12

    // ---- format ---------------------------------------------------------------------------
    readonly property var kinds: ["jpeg", "png", "tiff"]
    readonly property string kind: exportPrefs.format.startsWith("png") ? "png"
        : exportPrefs.format.startsWith("tiff") ? "tiff" : "jpeg"
    readonly property bool sixteen: exportPrefs.format === "png16" || exportPrefs.format === "tiff"
    function setKind(k) {
        // Coming from JPEG, TIFF starts 16-bit and PNG 8-bit; between PNG and TIFF the depth stays.
        const deep = kind === "jpeg" ? k === "tiff" : sixteen;
        exportPrefs.format = k === "jpeg" ? "jpeg" : k === "png" ? (deep ? "png16" : "png8") : (deep ? "tiff" : "tiff8");
    }
    function setDepth(deep) {
        if (kind === "png") exportPrefs.format = deep ? "png16" : "png8";
        else if (kind === "tiff") exportPrefs.format = deep ? "tiff" : "tiff8";
    }

    // ---- size -----------------------------------------------------------------------------
    readonly property var sizeModes: [
        { id: "original", label: "Original size" }, { id: "dimensions", label: "Width & height" },
        { id: "long", label: "Long edge" }, { id: "short", label: "Short edge" },
        { id: "megapixels", label: "Megapixels" }, { id: "percent", label: "Percentage" }
    ]
    readonly property bool unitApplies: exportPrefs.sizeMode === "dimensions"
        || exportPrefs.sizeMode === "long" || exportPrefs.sizeMode === "short"
    readonly property var sizePreview: {
        if (!sheet.visible) return ({});
        exportPrefs.sizeMode; exportPrefs.sizeWidth; exportPrefs.sizeHeight; exportPrefs.edgeLength;
        exportPrefs.sizeUnit; exportPrefs.ratioLocked; exportPrefs.megapixels; exportPrefs.percent;
        exportPrefs.dontEnlarge; exportPrefs.dpi; engine.imageInfo; engine.currentFile; refresh;
        return engine.exportSizePreview();
    }
    readonly property real frameAspect: sizePreview.frameWidth > 0 ? sizePreview.frameHeight / sizePreview.frameWidth : 2 / 3
    function toPx(v, unit) { return unit === "in" ? v * exportPrefs.dpi : unit === "cm" ? v / 2.54 * exportPrefs.dpi : v; }
    function fromPx(px, unit) { return unit === "in" ? px / exportPrefs.dpi : unit === "cm" ? px * 2.54 / exportPrefs.dpi : px; }
    function fmt(v, unit) { return unit === "px" ? String(Math.round(v)) : String(Number(v.toFixed(unit === "cm" ? 1 : 2))); }
    // With the ratio locked, the side typed last drives and the other follows the photo.
    readonly property real shownWidth: exportPrefs.ratioLocked && exportPrefs.lockedSide === "height"
        ? exportPrefs.sizeHeight / frameAspect : exportPrefs.sizeWidth
    readonly property real shownHeight: exportPrefs.ratioLocked && exportPrefs.lockedSide === "width"
        ? exportPrefs.sizeWidth * frameAspect : exportPrefs.sizeHeight
    function setUnit(u) {
        // Keep the size; only the way it is written changes.
        const from = exportPrefs.sizeUnit;
        const w = fromPx(toPx(shownWidth, from), u), h = fromPx(toPx(shownHeight, from), u);
        const e = fromPx(toPx(exportPrefs.edgeLength, from), u);
        const widthDrives = exportPrefs.lockedSide === "width";
        exportPrefs.sizeUnit = u;
        exportPrefs.edgeLength = e;
        if (widthDrives) { exportPrefs.sizeHeight = h; exportPrefs.sizeWidth = w; }
        else { exportPrefs.sizeWidth = w; exportPrefs.sizeHeight = h; }
    }
    function toggleLock() {
        if (exportPrefs.ratioLocked) {
            // Unlocking keeps the numbers on screen; they become the exact box.
            const w = shownWidth, h = shownHeight, widthDrives = exportPrefs.lockedSide === "width";
            if (widthDrives) { exportPrefs.sizeHeight = h; exportPrefs.sizeWidth = w; }
            else { exportPrefs.sizeWidth = w; exportPrefs.sizeHeight = h; }
        }
        exportPrefs.ratioLocked = !exportPrefs.ratioLocked;
    }
    // The results, one fact each.
    readonly property string originalText: sizePreview.frameWidth ? sizePreview.frameWidth + " × " + sizePreview.frameHeight + " px" : ""
    readonly property string outputText: sizePreview.width ? sizePreview.width + " × " + sizePreview.height + " px" : ""
    readonly property string printText: {
        const p = sizePreview, u = exportPrefs.sizeUnit;
        if (!p.width || u === "px" || !unitApplies) return "";
        // Asked for a physical size but held at the original pixels: that size, at the ppi it really gets.
        if (p.limited && exportPrefs.sizeMode === "dimensions") {
            const ppi = Math.round(p.width / (u === "cm" ? shownWidth / 2.54 : shownWidth));
            return fmt(shownWidth, u) + " × " + fmt(shownHeight, u) + " " + u + " at " + ppi + " ppi";
        }
        return fmt(fromPx(p.width, u), u) + " × " + fmt(fromPx(p.height, u), u) + " " + u + " at " + exportPrefs.dpi + " ppi";
    }
    readonly property string sizeNote: sizePreview.cropped ? "Edges are cropped to fit."
        : sizePreview.limited ? "Kept at the original size." : ""

    property bool locationOpen: true
    property bool namingOpen: true
    property bool fileOpen: true
    property bool sizeOpen: true
    property bool sharpenOpen: true
    property bool metadataOpen: true

    // ---- destination ----------------------------------------------------------------------
    property int refresh: 0
    onOpened: refresh++
    // Re-read whenever anything that names the file changes, and on open. Closed, it checks
    // nothing: a remembered folder on a slow network share must not stall photo changes.
    readonly property var target: {
        if (!sheet.visible) return ({});
        refresh; exportPrefs.folderPath; exportPrefs.nextToOriginal; exportPrefs.nameTemplate;
        exportPrefs.collision; exportPrefs.format; exportPrefs.sequence;
        engine.currentFile; engine.stock; engine.imageInfo;
        return engine.exportTarget();
    }
    readonly property string targetNote: !target.exists ? ""
        : target.skip ? "A file with this name exists, so it will be skipped."
        : target.replaces ? "The existing file will be replaced."
        : "A file with this name exists, so a number is added."
    function folderName(p) { const parts = p.split("/"); return parts[parts.length - 1] || p; }
    function samePath(a, b) { return a.toLowerCase() === b.toLowerCase(); }
    readonly property string folderLabel: exportPrefs.nextToOriginal ? "Next to the original" : folderName(exportPrefs.folderPath)
    readonly property var favoriteFolders: exportPrefs.favorites.filter(p => !samePath(p, exportPrefs.defaultFolder))
    readonly property var recentFolders: {
        exportPrefs.favorites;
        return exportPrefs.recents.filter(p => !exportPrefs.isFavorite(p) && !samePath(p, exportPrefs.defaultFolder));
    }
    readonly property string currentFolderId: exportPrefs.nextToOriginal ? "next"
        : exportPrefs.folder.length === 0 ? "default" : "path:" + exportPrefs.folderPath
    function pickFolder(id) {
        if (id === "choose") folderDialog.open();
        else if (id === "next") exportPrefs.useNextToOriginal();
        else if (id === "default") exportPrefs.useDefaultFolder();
        else if (id.startsWith("path:")) exportPrefs.useFolder(id.slice(5));
    }
    readonly property var tokens: [
        { id: "name", label: "{name}", detail: "Original file name" },
        { id: "film", label: "{film}", detail: "Film stock" },
        { id: "date", label: "{date}", detail: "Capture date" },
        { id: "seq", label: "{seq}", detail: "Running number" },
        { id: "camera", label: "{camera}", detail: "Camera model" }
    ]

    // ---- presets --------------------------------------------------------------------------
    property int presetRevision: 0
    readonly property var presetList: { presetRevision; exportPrefs.preset; return exportPrefs.presets(); }
    readonly property var currentPresetEntry: {
        for (const p of presetList) if (p.name === exportPrefs.preset) return p;
        return null;
    }
    readonly property bool userPreset: currentPresetEntry !== null && !currentPresetEntry.builtIn
    property string presetEditMode: ""      // "", "save" or "rename"
    function startAdd() { presetEditMode = "save"; }
    function startRename() { if (userPreset) presetEditMode = "rename"; }
    function commitPresetName(name) {
        const n = name.trim();
        if (n.length === 0) { presetEditMode = ""; return; }
        const ok = presetEditMode === "rename" ? exportPrefs.renamePreset(exportPrefs.preset, n) : exportPrefs.savePreset(n);
        if (ok) { presetEditMode = ""; presetRevision++; }
    }

    FolderDialog {
        id: folderDialog
        title: "Export to folder"
        currentFolder: "file:///" + exportPrefs.folderPath
        onAccepted: exportPrefs.useFolderUrl(selectedFolder)
    }

    // ---- building blocks ------------------------------------------------------------------
    // A form row: the label right-aligned in the label column, level with the first line
    // of the controls; the slot is the control column, origin at its left edge.
    component FormRow: Item {
        id: fr
        property string label: ""
        default property alias content: slot.data
        width: parent ? parent.width : 0
        height: Math.max(sheet.rowHeight, slot.childrenRect.height)
        opacity: enabled ? 1 : 0.35
        Text {
            width: sheet.labelWidth
            height: sheet.rowHeight
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignRight
            text: fr.label
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        Item {
            id: slot
            x: sheet.controlX
            width: sheet.controlWidth
            height: childrenRect.height
        }
    }
    // A read-only value in the control column: a result, never a caption.
    component Value: Text {
        width: sheet.controlWidth
        height: sheet.rowHeight
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideMiddle
        color: Theme.textBody
        font.pixelSize: sheet.valueFont
        font.features: { "tnum": 1 }
    }
    // A checkbox: a light square with a dark check when on; never accent, never a well.
    component Check: Item {
        id: ck
        property string text: ""
        property bool checked: false
        property string tip: ""
        signal toggled()
        implicitWidth: 22 + label.implicitWidth
        implicitHeight: sheet.rowHeight
        width: implicitWidth
        height: implicitHeight
        opacity: enabled ? 1 : 0.35
        Rectangle {
            width: 14; height: 14; radius: 4
            anchors.verticalCenter: parent.verticalCenter
            color: ck.checked ? Theme.switchKnob : (ckHover.hovered ? "#14ffffff" : "transparent")
            border.width: ck.checked ? 0 : 1
            border.color: ckHover.hovered ? "#59ffffff" : "#3dffffff"
            FlIcon {
                anchors.centerIn: parent
                visible: ck.checked
                name: "check"
                size: 10
                color: Theme.popover
            }
        }
        Text {
            id: label
            x: 22
            anchors.verticalCenter: parent.verticalCenter
            text: ck.text
            color: Theme.textBody
            font.pixelSize: sheet.valueFont
        }
        HoverHandler { id: ckHover }
        FlTip { visible: ckHover.hovered && ck.tip.length > 0; text: ck.tip }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: ck.toggled()
        }
    }
    // A text field at the form's height and value size.
    component Field: FlTextField {
        implicitHeight: sheet.rowHeight
        font.pixelSize: sheet.valueFont
        tabStop: true
        escReturnsFocus: false
    }
    // A number field, its unit inside at the right. Reports typed values live, so Export
    // counts them without Enter.
    component NumberField: Field {
        id: nf
        property real value: 0
        property string unit: "px"        // how the value is written
        property string suffix: ""        // what the field shows at its right
        property real minimum: 0.01
        property real maximum: 100000
        signal edited(real v)
        width: sheet.col
        rightPadding: suffix.length ? suffixText.implicitWidth + 16 : 9
        horizontalAlignment: TextInput.AlignRight
        text: sheet.fmt(value, unit)
        validator: DoubleValidator { bottom: nf.minimum; top: nf.maximum; decimals: 2; notation: DoubleValidator.StandardNotation }
        onTextEdited: if (acceptableInput) nf.edited(Number(text))
        Text {
            id: suffixText
            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            text: nf.suffix
            color: Theme.textTertiary
            font.pixelSize: Theme.fontLabel
        }
    }
    // A segmented control dressed as a form box: radius 6, outlined, segments share its width.
    component Choice: FlSegmented {
        width: sheet.controlWidth
        stretch: true
        outlined: true
        cornerRadius: Theme.radiusControl
        opacity: enabled ? 1 : 0.35
    }
    // A dropdown box opening a picker list.
    component Dropdown: Rectangle {
        id: dd
        property var options: []          // [{id, label}]
        property string current: ""
        property string rowPrefix: "row_"
        property string popupName: ""
        signal picked(string id)
        width: sheet.controlWidth
        height: sheet.rowHeight
        radius: Theme.radiusControl
        color: ddHover.hovered ? Theme.wellHover : Theme.inset
        border.width: 1
        border.color: Theme.hairline
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 9
            anchors.right: ddCaret.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: {
                for (const o of dd.options) if (o.id === dd.current) return o.label;
                return "";
            }
            elide: Text.ElideRight
            color: Theme.text
            font.pixelSize: sheet.valueFont
        }
        FlIcon {
            id: ddCaret
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            name: "caret-up-down"
            size: 12
            color: Theme.textTertiary
        }
        HoverHandler { id: ddHover }
        MouseArea {
            anchors.fill: parent
            onClicked: ddPop.visible ? ddPop.close() : ddPop.open()
        }
        FlListPopup {
            id: ddPop
            objectName: dd.popupName
            rowPrefix: dd.rowPrefix
            y: parent.height + 4
            width: parent.width
            focusReturn: sheet.contentItem
            currentId: dd.current
            rows: dd.options.map(o => ({ id: o.id, name: o.label, group: "", detail: "", art: "" }))
            onPicked: (id) => dd.picked(id)
        }
    }
    // A section: a filled header band (caret, title) over its form. Folding it only
    // shortens the scrolling column; the window keeps its size.
    component Section: Column {
        id: sec
        property string title: ""
        property bool open: true
        signal toggled()
        default property alias content: secBody.data
        width: parent ? parent.width : 0
        Rectangle {
            width: parent.width
            height: 30
            radius: Theme.radiusControl
            color: secHover.hovered ? Theme.wellHover : Theme.inset
            HoverHandler { id: secHover }
            FlIcon {
                id: secCaret
                x: 10
                anchors.verticalCenter: parent.verticalCenter
                name: "caret-down"
                size: 11
                color: secHover.hovered ? Theme.textSecondary : Theme.textCaption
                rotation: sec.open ? 0 : -90
                Behavior on rotation { NumberAnimation { duration: Theme.motionFast; easing.type: Easing.OutCubic } }
            }
            Text {
                x: 28
                anchors.verticalCenter: parent.verticalCenter
                text: sec.title
                color: Theme.text
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: sec.toggled()
            }
        }
        Column {
            id: secBody
            visible: sec.open
            width: parent.width
            spacing: sheet.rowGap
            topPadding: 14
            bottomPadding: 18
        }
    }

    // ---- body: presets | settings -----------------------------------------------------------
    Row {
        width: parent.width
        height: sheet.bodyHeight
        spacing: sheet.paneGap

        Column {                             // the preset list, Add and Remove under it
            width: sheet.presetPaneWidth
            height: parent.height
            spacing: 8
            Rectangle {                      // the same band the sections use, level with the first
                width: parent.width
                height: 30
                radius: Theme.radiusControl
                color: Theme.inset
                Text {
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Presets"
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                }
                Text { objectName: "exportPresetLabel"; visible: false
                       text: exportPrefs.preset.length === 0 ? "Custom" : exportPrefs.preset + (exportPrefs.presetEdited ? " (edited)" : "") }
            }
            Rectangle {
                width: parent.width
                height: parent.height - 30 - sheet.rowHeight - 16
                radius: Theme.radiusCard
                color: Theme.inset
                border.width: 1
                border.color: Theme.hairline
                ListView {
                    id: presetView
                    objectName: "exportPresetList"
                    anchors.fill: parent
                    anchors.margins: 4
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: FlScrollBar {}
                    model: sheet.presetList
                    delegate: Column {
                        id: pRow
                        width: presetView.width
                        readonly property bool firstOfGroup: index === 0 || sheet.presetList[index - 1].builtIn !== modelData.builtIn
                        readonly property bool current: modelData.name === exportPrefs.preset
                        readonly property bool renaming: current && sheet.presetEditMode === "rename"
                        Text {
                            visible: pRow.firstOfGroup
                            height: visible ? 26 : 0
                            leftPadding: 8
                            bottomPadding: 5
                            verticalAlignment: Text.AlignBottom
                            text: modelData.builtIn ? "Film Lab" : "Your presets"
                            color: Theme.textCaption
                            font.pixelSize: Theme.fontCaption
                            font.weight: Font.DemiBold
                        }
                        Rectangle {
                            objectName: "exportPreset_" + index
                            visible: !pRow.renaming
                            width: parent.width
                            height: sheet.rowHeight
                            radius: Theme.radiusControl
                            color: pRow.current ? Theme.rowSelected : (pHover.hovered ? Theme.rowHover : "transparent")
                            HoverHandler { id: pHover }
                            Text {
                                x: 8
                                width: parent.width - 30
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                                elide: Text.ElideRight
                                color: pRow.current ? Theme.text : Theme.textBody
                                font.pixelSize: sheet.valueFont
                            }
                            Rectangle {              // changed since it was applied
                                visible: pRow.current && exportPrefs.presetEdited
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                width: 5; height: 5; radius: 3
                                color: Theme.textSecondary
                                HoverHandler { id: editedHover }
                                FlTip { visible: editedHover.hovered; text: "Changed since the preset was applied." }
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: { sheet.presetEditMode = ""; exportPrefs.applyPreset(modelData.name); }
                                onDoubleClicked: if (!modelData.builtIn) sheet.startRename()
                            }
                        }
                        Field {
                            visible: pRow.renaming
                            width: parent.width
                            text: modelData.name
                            onVisibleChanged: if (visible) { forceActiveFocus(); selectAll(); }
                            onAccepted: sheet.commitPresetName(text)
                        }
                    }
                    footer: Item {                   // naming a new preset, at the end of the list
                        width: presetView.width
                        height: sheet.presetEditMode === "save" ? sheet.rowHeight + 8 : 0
                        Field {
                            id: presetNameField
                            objectName: "exportPresetNameField"
                            y: 8
                            visible: sheet.presetEditMode === "save"
                            width: parent.width
                            placeholderText: "Preset name"
                            onVisibleChanged: if (visible) { text = ""; forceActiveFocus(); }
                            onAccepted: sheet.commitPresetName(text)
                        }
                    }
                }
            }
            Row {
                width: parent.width
                spacing: 8
                FlButton {
                    objectName: "exportPresetAdd"
                    kind: "quiet"
                    width: (parent.width - 8) / 2
                    text: "Add"
                    onClicked: sheet.startAdd()
                    FlTip { visible: parent.hovered; text: "Saves the current settings as a preset." }
                }
                FlButton {
                    objectName: "exportPresetRemove"
                    kind: "quiet"
                    width: (parent.width - 8) / 2
                    text: "Remove"
                    enabled: sheet.userPreset
                    onClicked: { exportPrefs.deletePreset(exportPrefs.preset); sheet.presetRevision++; }
                }
            }
        }

        Flickable {                          // the settings; only this scrolls
            id: scroller
            objectName: "exportScroller"
            width: parent.width - sheet.presetPaneWidth - sheet.paneGap
            height: parent.height
            contentHeight: form.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: FlScrollBar {}
            Column {
                id: form
                width: sheet.formWidth
                spacing: 6

                Section {                    // where it goes
                    objectName: "exportLocationSection"
                    title: "Export location"
                    open: sheet.locationOpen
                    onToggled: sheet.locationOpen = !sheet.locationOpen
                    FormRow {
                        label: "Save to"
                        Rectangle {
                            id: folderBox
                            objectName: "exportFolderBox"
                            width: sheet.controlWidth
                            height: sheet.rowHeight
                            radius: Theme.radiusControl
                            color: folderHover.hovered ? Theme.wellHover : Theme.inset
                            border.width: 1
                            border.color: Theme.hairline
                            FlIcon {
                                id: folderIcon
                                x: 9
                                anchors.verticalCenter: parent.verticalCenter
                                name: "folder-simple"
                                size: 14
                                color: Theme.textSecondary
                            }
                            Text {
                                objectName: "exportFolderLabel"
                                anchors.left: folderIcon.right
                                anchors.leftMargin: 7
                                anchors.right: favoriteButton.left
                                anchors.rightMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                text: sheet.folderLabel
                                elide: Text.ElideRight
                                color: Theme.text
                                font.pixelSize: sheet.valueFont
                            }
                            HoverHandler { id: folderHover }
                            FlTip {
                                visible: folderHover.hovered && !folderPicker.visible && !favoriteButton.hovered
                                text: exportPrefs.nextToOriginal ? "Each photo's own folder" : exportPrefs.folderPath
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: folderPicker.visible ? folderPicker.close() : folderPicker.open()
                            }
                            FlIconButton {           // the star lives inside the box, before the caret
                                id: favoriteButton
                                objectName: "exportFavoriteButton"
                                anchors.right: folderCaret.left
                                anchors.rightMargin: 2
                                anchors.verticalCenter: parent.verticalCenter
                                implicitWidth: 24
                                implicitHeight: 22
                                visible: !exportPrefs.nextToOriginal
                                readonly property bool favorite: { exportPrefs.favorites; return exportPrefs.isFavorite(exportPrefs.folderPath); }
                                iconName: favorite ? "star-fill" : "star"
                                tip: favorite ? "Remove from favourites" : "Add to favourites"
                                onClicked: exportPrefs.toggleFavorite(exportPrefs.folderPath)
                            }
                            FlIcon {
                                id: folderCaret
                                anchors.right: parent.right
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                name: "caret-up-down"
                                size: 12
                                color: Theme.textTertiary
                            }
                            FlFolderMenu {
                                id: folderPicker
                                objectName: "exportFolderPicker"
                                y: parent.height + 4
                                width: parent.width
                                favorites: sheet.favoriteFolders
                                recents: sheet.recentFolders
                                defaultFolder: exportPrefs.defaultFolder
                                currentId: sheet.currentFolderId
                                focusReturn: sheet.contentItem
                                onPicked: (id) => sheet.pickFolder(id)
                            }
                        }
                    }
                    FormRow {
                        label: "If it exists"
                        Choice {
                            objectName: "exportCollisionSegmented"
                            readonly property var rules: ["number", "replace", "skip"]
                            model: ["Add number", "Replace", "Skip"]
                            currentIndex: Math.max(0, rules.indexOf(exportPrefs.collision))
                            onActivated: (i) => exportPrefs.collision = rules[i]
                        }
                    }
                    FormRow {
                        label: "Note"
                        visible: sheet.targetNote.length > 0
                        Value {
                            objectName: "exportTargetNote"
                            text: sheet.targetNote
                            color: sheet.target.skip || sheet.target.replaces ? Theme.danger : Theme.textBody
                        }
                    }
                }

                Section {                    // what it is called
                    objectName: "exportNamingSection"
                    title: "File naming"
                    open: sheet.namingOpen
                    onToggled: sheet.namingOpen = !sheet.namingOpen
                    FormRow {
                        label: "Name"
                        Field {
                            id: nameField
                            objectName: "exportNameField"
                            width: sheet.controlWidth
                            rightPadding: 32
                            text: exportPrefs.nameTemplate
                            onTextEdited: exportPrefs.nameTemplate = text
                            FlIconButton {
                                objectName: "exportTokenButton"
                                anchors.right: parent.right
                                anchors.rightMargin: 3
                                anchors.verticalCenter: parent.verticalCenter
                                implicitWidth: 24
                                implicitHeight: 22
                                iconName: "plus"
                                tip: "Insert a token"
                                onClicked: tokenPicker.visible ? tokenPicker.close() : tokenPicker.open()
                            }
                            FlListPopup {
                                id: tokenPicker
                                objectName: "exportTokenPicker"
                                rowPrefix: "exportToken_"
                                x: parent.width - width
                                y: parent.height + 4
                                width: 220
                                focusReturn: sheet.contentItem
                                rows: sheet.tokens.map(t => ({ id: t.id, name: t.label, detail: t.detail, group: "", art: "" }))
                                onPicked: (id) => {
                                    nameField.insert(nameField.cursorPosition, "{" + id + "}");
                                    exportPrefs.nameTemplate = nameField.text;
                                }
                            }
                        }
                    }
                    FormRow {
                        label: "Example"
                        Value {
                            objectName: "exportNameExample"
                            text: sheet.target.fileName || ""
                        }
                    }
                }

                Section {                    // the file itself
                    objectName: "exportFileSection"
                    title: "File settings"
                    open: sheet.fileOpen
                    onToggled: sheet.fileOpen = !sheet.fileOpen
                    FormRow {
                        label: "Format"
                        Choice {
                            objectName: "exportFormatSegmented"
                            width: sheet.half
                            model: ["JPEG", "PNG", "TIFF"]
                            currentIndex: sheet.kinds.indexOf(sheet.kind)
                            onActivated: (i) => sheet.setKind(sheet.kinds[i])
                        }
                        Choice {
                            objectName: "exportDepthSegmented"
                            x: sheet.colX(2)
                            width: sheet.half
                            enabled: sheet.kind !== "jpeg"
                            model: ["8-bit", "16-bit"]
                            currentIndex: sheet.sixteen ? 1 : 0
                            onActivated: (i) => sheet.setDepth(i === 1)
                        }
                    }
                    FormRow {
                        objectName: "jpegQualityRow"
                        label: "Quality"
                        visible: sheet.kind === "jpeg"
                        FlSlider {
                            id: qualitySlider
                            objectName: "jpegQualitySlider"
                            width: sheet.colX(3) - 2 * sheet.gutter
                            y: (sheet.rowHeight - height) / 2
                            from: 1; to: 100; stepSize: 1
                            neutral: 90
                            onValueMoved: (v) => exportPrefs.jpegQuality = Math.round(v)
                            Binding { target: qualitySlider; property: "value"; value: exportPrefs.jpegQuality }
                        }
                        NumberField {
                            objectName: "jpegQualityField"
                            x: sheet.colX(3)
                            minimum: 1
                            maximum: 100
                            unit: "q"
                            value: exportPrefs.jpegQuality
                            onEdited: (v) => exportPrefs.jpegQuality = Math.round(v)
                        }
                    }
                    FormRow {
                        label: "File size"
                        visible: sheet.kind === "jpeg"
                        Check {
                            objectName: "exportJpegLimitCheck"
                            text: "Limit to"
                            tip: "Lowers the quality until the file fits."
                            checked: exportPrefs.jpegLimitOn
                            onToggled: exportPrefs.jpegLimitOn = !exportPrefs.jpegLimitOn
                        }
                        NumberField {
                            objectName: "exportJpegLimitField"
                            x: sheet.colX(1)
                            enabled: exportPrefs.jpegLimitOn
                            opacity: enabled ? 1 : 0.35
                            minimum: 20
                            unit: "kb"
                            suffix: "KB"
                            value: exportPrefs.jpegLimitKb
                            onEdited: (v) => exportPrefs.jpegLimitKb = Math.round(v)
                        }
                    }
                    FormRow {
                        label: "Compression"
                        visible: sheet.kind === "tiff"
                        Choice {
                            objectName: "exportCompressionSegmented"
                            readonly property var ids: ["none", "lzw", "zip"]
                            model: ["None", "LZW", "ZIP"]
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.tiffCompression))
                            onActivated: (i) => exportPrefs.tiffCompression = ids[i]
                        }
                    }
                    FormRow {
                        label: "Colour"
                        Value { objectName: "exportColourValue"; text: "sRGB" }
                    }
                }

                Section {                    // how big
                    objectName: "exportSizeSection"
                    title: "Image sizing"
                    open: sheet.sizeOpen
                    onToggled: sheet.sizeOpen = !sheet.sizeOpen
                    FormRow {                // what to fit, and the unit the numbers are in
                        label: "Resize to"
                        Dropdown {
                            objectName: "exportSizeModeBox"
                            width: sheet.half
                            popupName: "exportSizeModePicker"
                            rowPrefix: "exportSizeMode_"
                            options: sheet.sizeModes
                            current: exportPrefs.sizeMode
                            onPicked: (id) => exportPrefs.sizeMode = id
                        }
                        Choice {
                            objectName: "exportUnitSegmented"
                            x: sheet.colX(2)
                            width: sheet.half
                            enabled: sheet.unitApplies
                            readonly property var ids: ["px", "in", "cm"]
                            model: ids
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sizeUnit))
                            onActivated: (i) => sheet.setUnit(ids[i])
                        }
                    }
                    Item {                   // Width over Height, joined by the ratio chain
                        visible: exportPrefs.sizeMode === "dimensions"
                        width: parent.width
                        height: 2 * sheet.rowHeight + sheet.rowGap
                        Repeater {
                            model: ["Width", "Height"]
                            delegate: Text {
                                y: index * (sheet.rowHeight + sheet.rowGap)
                                width: sheet.labelWidth
                                height: sheet.rowHeight
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignRight
                                text: modelData
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontLabel
                            }
                        }
                        NumberField {
                            objectName: "exportSizeWidth"
                            x: sheet.controlX
                            width: sheet.half
                            unit: exportPrefs.sizeUnit
                            suffix: exportPrefs.sizeUnit
                            value: sheet.shownWidth
                            onEdited: (v) => exportPrefs.sizeWidth = v
                        }
                        NumberField {
                            objectName: "exportSizeHeight"
                            x: sheet.controlX
                            y: sheet.rowHeight + sheet.rowGap
                            width: sheet.half
                            unit: exportPrefs.sizeUnit
                            suffix: exportPrefs.sizeUnit
                            value: sheet.shownHeight
                            onEdited: (v) => exportPrefs.sizeHeight = v
                        }
                        Item {               // the bracket: stubs off both fields, the chain on it
                            id: bracket
                            x: sheet.controlX + sheet.half
                            width: sheet.gutter + 14
                            height: parent.height
                            readonly property real upper: sheet.rowHeight / 2
                            readonly property real lower: sheet.rowHeight * 1.5 + sheet.rowGap
                            readonly property color ink: exportPrefs.ratioLocked ? "#40ffffff" : "#1fffffff"
                            Rectangle { x: 4; y: bracket.upper; width: 10; height: 1; color: bracket.ink }
                            Rectangle { x: 4; y: bracket.lower; width: 10; height: 1; color: bracket.ink }
                            Rectangle { x: 13; y: bracket.upper; width: 1; height: bracket.lower - bracket.upper + 1; color: bracket.ink }
                        }
                        Rectangle {          // knocks the line out behind the chain
                            x: bracket.x + 13 - width / 2
                            y: (parent.height - height) / 2
                            width: 18; height: 20
                            color: Theme.popover
                        }
                        FlIconButton {
                            objectName: "exportRatioLock"
                            x: bracket.x + 13 - width / 2
                            y: (parent.height - height) / 2
                            implicitWidth: 24
                            implicitHeight: 24
                            iconName: exportPrefs.ratioLocked ? "link-simple" : "link-simple-break"
                            tip: exportPrefs.ratioLocked ? "Keeps the photo's ratio. Unlink to set both sides; the edges are cropped to fit."
                                                         : "Keep the photo's ratio"
                            onClicked: sheet.toggleLock()
                        }
                    }
                    FormRow {
                        label: exportPrefs.sizeMode === "short" ? "Short edge" : "Long edge"
                        visible: exportPrefs.sizeMode === "long" || exportPrefs.sizeMode === "short"
                        NumberField {
                            objectName: "exportEdgeField"
                            width: sheet.half
                            unit: exportPrefs.sizeUnit
                            suffix: exportPrefs.sizeUnit
                            value: exportPrefs.edgeLength
                            onEdited: (v) => exportPrefs.edgeLength = v
                        }
                    }
                    FormRow {
                        label: "Megapixels"
                        visible: exportPrefs.sizeMode === "megapixels"
                        NumberField {
                            objectName: "exportMegapixelsField"
                            width: sheet.half
                            unit: "mp"
                            suffix: "MP"
                            value: exportPrefs.megapixels
                            minimum: 0.1
                            maximum: 400
                            onEdited: (v) => exportPrefs.megapixels = v
                        }
                    }
                    FormRow {
                        label: "Scale"
                        visible: exportPrefs.sizeMode === "percent"
                        NumberField {
                            objectName: "exportPercentField"
                            width: sheet.half
                            unit: "pct"
                            suffix: "%"
                            value: exportPrefs.percent
                            minimum: 1
                            maximum: 400
                            onEdited: (v) => exportPrefs.percent = v
                        }
                    }
                    FormRow {
                        label: "Resolution"
                        NumberField {
                            objectName: "exportDpiField"
                            width: sheet.half
                            minimum: 72
                            maximum: 1200
                            unit: "ppi"
                            suffix: "ppi"
                            value: exportPrefs.dpi
                            onEdited: (v) => exportPrefs.dpi = Math.round(v)
                            onEditingFinished: if (acceptableInput) exportPrefs.dpi = Math.round(Number(text))
                        }
                        Check {
                            objectName: "exportDontEnlargeCheck"
                            x: sheet.colX(2)
                            enabled: exportPrefs.sizeMode !== "original"
                            text: "Don't enlarge"
                            tip: "Never makes the photo bigger than the original."
                            checked: exportPrefs.dontEnlarge
                            onToggled: exportPrefs.dontEnlarge = !exportPrefs.dontEnlarge
                        }
                    }
                    FormRow {
                        label: "Original"
                        visible: exportPrefs.sizeMode !== "original"
                        Value { text: sheet.originalText }
                    }
                    FormRow {
                        label: "Output"
                        Value { objectName: "exportSizeResult"; text: sheet.outputText }
                    }
                    FormRow {
                        label: "Print"
                        visible: sheet.printText.length > 0
                        Value { objectName: "exportPrintSize"; text: sheet.printText }
                    }
                    FormRow {
                        label: "Note"
                        visible: sheet.sizeNote.length > 0
                        Value { objectName: "exportSizeNote"; text: sheet.sizeNote }
                    }
                }

                Section {                    // output sharpening
                    objectName: "exportSharpenSection"
                    title: "Output sharpening"
                    open: sheet.sharpenOpen
                    onToggled: sheet.sharpenOpen = !sheet.sharpenOpen
                    FormRow {
                        label: "Sharpen for"
                        Choice {
                            objectName: "exportSharpenSegmented"
                            readonly property var ids: ["none", "screen", "matte", "glossy"]
                            model: ["Off", "Screen", "Matte paper", "Glossy paper"]
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sharpenMedium))
                            onActivated: (i) => exportPrefs.sharpenMedium = ids[i]
                            HoverHandler { id: sharpenHover }
                            FlTip { visible: sharpenHover.hovered; text: "Adds crispness lost when resizing or printing." }
                        }
                    }
                    FormRow {
                        label: "Amount"
                        enabled: exportPrefs.sharpenMedium !== "none"
                        Choice {
                            objectName: "exportSharpenAmountSegmented"
                            readonly property var ids: ["low", "standard", "high"]
                            model: ["Low", "Standard", "High"]
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sharpenAmount))
                            onActivated: (i) => exportPrefs.sharpenAmount = ids[i]
                        }
                    }
                }

                Section {                    // metadata
                    objectName: "exportMetadataSection"
                    title: "Metadata"
                    open: sheet.metadataOpen
                    onToggled: sheet.metadataOpen = !sheet.metadataOpen
                    FormRow {
                        label: "Include"
                        Column {
                            Check {
                                objectName: "exportCopyMetadataCheck"
                                enabled: !exportPrefs.stripMetadata
                                text: "Camera and capture details"
                                checked: exportPrefs.copyMetadata && !exportPrefs.stripMetadata
                                onToggled: exportPrefs.copyMetadata = !exportPrefs.copyMetadata
                            }
                            Check {
                                objectName: "exportLocationCheck"
                                enabled: !exportPrefs.stripMetadata && exportPrefs.copyMetadata
                                text: "Location"
                                tip: "Copies GPS coordinates from the original."
                                checked: exportPrefs.includeLocation && exportPrefs.copyMetadata && !exportPrefs.stripMetadata
                                onToggled: exportPrefs.includeLocation = !exportPrefs.includeLocation
                            }
                            Check {
                                objectName: "exportStripCheck"
                                text: "Remove all metadata"
                                tip: "Removes all metadata except the colour profile."
                                checked: exportPrefs.stripMetadata
                                onToggled: exportPrefs.stripMetadata = !exportPrefs.stripMetadata
                            }
                        }
                    }
                    Repeater {
                        model: [{ key: "artist", label: "Artist" }, { key: "copyright", label: "Copyright" }]
                        delegate: FormRow {
                            label: modelData.label
                            enabled: !exportPrefs.stripMetadata
                            Field {
                                objectName: "exportField_" + modelData.key
                                width: sheet.controlWidth
                                placeholderText: modelData.key === "copyright" ? "© 2026 Your Name" : "Your name"
                                text: exportPrefs[modelData.key]
                                onTextEdited: exportPrefs[modelData.key] = text
                            }
                        }
                    }
                }
            }   // form
        }   // scroller
    }   // body

    Item {                                   // footer: the commit, nothing else
        width: parent.width
        height: sheet.footerHeight
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            FlButton { kind: "quiet"; text: "Cancel"; onClicked: sheet.close() }
            FlButton {
                objectName: "exportConfirm"
                kind: "accent"
                text: "Export"
                enabled: engine.hasImage && !engine.exporting && !sheet.target.skip
                onClicked: { engine.exportImage(); sheet.close(); }
            }
        }
    }
}
