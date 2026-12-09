import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import DFEE

// Export: a form. Labels sit right-aligned in one column beside their controls, number
// fields are as wide as their numbers, toggles are checkboxes. Preset, destination and
// name first; then format; then Size, Sharpening and Metadata as sections that fold to a
// one-line summary. Lightroom mode never opens this sheet; it saves straight back.
FlSheet {
    id: sheet
    objectName: "exportSheet"
    title: "Export"
    width: 540
    readonly property int labelWidth: 92
    readonly property int controlX: labelWidth + 12
    readonly property int rowHeight: 28
    readonly property int fieldWidth: 280    // the main boxes: preset, folder, quality

    // ---- format -------------------------------------------------------------------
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
    readonly property string formatNote: {
        const depth = sixteen ? "16-bit" : "8-bit";
        if (kind === "jpeg") return "8-bit JPEG · sRGB" + (exportPrefs.jpegLimitOn ? " · at most " + exportPrefs.jpegLimitKb + " KB" : "");
        if (kind === "png") return depth + " PNG · sRGB";
        const comp = { none: "uncompressed", lzw: "LZW", zip: "ZIP" }[exportPrefs.tiffCompression] || "uncompressed";
        return depth + " TIFF · " + comp + " · sRGB";
    }

    // ---- size ---------------------------------------------------------------------
    readonly property var sizeModes: [
        { id: "original", label: "Original size" }, { id: "dimensions", label: "Width & height" },
        { id: "long", label: "Long edge" }, { id: "short", label: "Short edge" },
        { id: "megapixels", label: "Megapixels" }, { id: "percent", label: "Percentage" }
    ]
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
    readonly property string sizeSummary: sizePreview.width ? sizePreview.width + " × " + sizePreview.height + " px" : ""
    readonly property string sizeDetail: {
        const p = sizePreview;
        if (!p.width) return "";
        if (exportPrefs.sizeMode === "original") return "Full resolution, " + p.width + " × " + p.height + " px";
        let s = p.frameWidth + " × " + p.frameHeight + "  →  " + p.width + " × " + p.height + " px";
        const u = exportPrefs.sizeUnit;
        if (u !== "px" && (exportPrefs.sizeMode === "dimensions" || exportPrefs.sizeMode === "long" || exportPrefs.sizeMode === "short")) {
            // Physical size asked for, and the ppi it really gets once Don't enlarge holds the pixels.
            const askedW = exportPrefs.sizeMode === "dimensions" ? shownWidth : null;
            const ppi = askedW ? Math.round(p.width / (u === "cm" ? askedW / 2.54 : askedW)) : exportPrefs.dpi;
            s += "  ·  " + (p.limited ? "prints at " + ppi + " ppi" : fmt(fromPx(p.width, u), u) + " × " + fmt(fromPx(p.height, u), u) + " " + u);
        }
        if (p.cropped) s += "  ·  edges cropped to fit";
        else if (p.limited) s += "  ·  held at the original size";
        return s;
    }

    // ---- sharpening, metadata summaries ------------------------------------------------
    readonly property string sharpenSummary: {
        const media = { none: "Off", screen: "Screen", matte: "Matte paper", glossy: "Glossy paper" };
        const m = media[exportPrefs.sharpenMedium] || "Off";
        return exportPrefs.sharpenMedium === "none" ? m : m + " · " + exportPrefs.sharpenAmount;
    }
    readonly property string metadataSummary: exportPrefs.stripMetadata ? "Removed"
        : (exportPrefs.copyMetadata ? "Camera details" : "No camera details")
          + (exportPrefs.includeLocation && exportPrefs.copyMetadata ? " · location" : "")
          + (exportPrefs.artist.length ? " · " + exportPrefs.artist : "")
    property bool sizeOpen: false
    property bool sharpenOpen: false
    property bool metadataOpen: false

    // ---- destination ----------------------------------------------------------------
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
    function folderName(p) { const parts = p.split("/"); return parts[parts.length - 1] || p; }
    function samePath(a, b) { return a.toLowerCase() === b.toLowerCase(); }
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

    // ---- presets ------------------------------------------------------------------
    property int presetRevision: 0
    readonly property var presetList: { presetRevision; exportPrefs.preset; return exportPrefs.presets(); }
    readonly property var currentPresetEntry: {
        for (const p of presetList) if (p.name === exportPrefs.preset) return p;
        return null;
    }
    property string presetEditMode: ""      // "", "save" or "rename"
    function commitPresetName(name) {
        const n = name.trim();
        if (n.length === 0) return;
        const ok = presetEditMode === "rename" ? exportPrefs.renamePreset(exportPrefs.preset, n) : exportPrefs.savePreset(n);
        if (ok) { presetEditMode = ""; presetRevision++; }
    }

    FolderDialog {
        id: folderDialog
        title: "Export to folder"
        currentFolder: "file:///" + exportPrefs.folderPath
        onAccepted: exportPrefs.useFolderUrl(selectedFolder)
    }

    // ---- building blocks -------------------------------------------------------------
    // A form row: the label right-aligned in the label column, level with the first line
    // of the controls.
    component FormRow: Item {
        id: fr
        property string label: ""
        property int minHeight: sheet.rowHeight
        default property alias content: slot.data
        width: parent ? parent.width : 0
        height: Math.max(minHeight, slot.childrenRect.height)
        opacity: enabled ? 1 : 0.35
        Text {
            width: sheet.labelWidth
            y: (sheet.rowHeight - height) / 2
            horizontalAlignment: Text.AlignRight
            text: fr.label
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        Item {
            id: slot
            x: sheet.controlX
            width: parent.width - sheet.controlX
            height: childrenRect.height
        }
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
            id: box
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
            font.pixelSize: 12
        }
        HoverHandler { id: ckHover }
        FlTip { visible: ckHover.hovered && ck.tip.length > 0; text: ck.tip }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: ck.toggled()
        }
    }
    // A number field sized to its number; reports typed values live, so Export counts
    // them without Enter.
    component NumberField: FlTextField {
        id: nf
        property real value: 0
        property string unit: "px"
        property real minimum: 0.01
        property real maximum: 100000
        property string prefix: ""        // a dim letter inside at the left: W, H
        signal edited(real v)
        width: 72
        leftPadding: prefix.length ? 24 : 8
        implicitHeight: sheet.rowHeight
        tabStop: true
        escReturnsFocus: false
        horizontalAlignment: TextInput.AlignRight
        text: sheet.fmt(value, unit)
        validator: DoubleValidator { bottom: nf.minimum; top: nf.maximum; decimals: 2; notation: DoubleValidator.StandardNotation }
        onTextEdited: if (acceptableInput) nf.edited(Number(text))
        Text {
            x: 9
            anchors.verticalCenter: parent.verticalCenter
            visible: nf.prefix.length > 0
            text: nf.prefix
            color: Theme.textTertiary
            font.pixelSize: Theme.fontLabel
        }
    }
    component Unit: Text {
        height: sheet.rowHeight
        verticalAlignment: Text.AlignVCenter
        color: Theme.textCaption
        font.pixelSize: Theme.fontLabel
    }
    // A dropdown box opening a picker list.
    component Dropdown: Rectangle {
        id: dd
        property var options: []          // [{id, label, group}]
        property string current: ""
        property string shown: ""         // label override
        property string rowPrefix: "row_"
        property string popupName: ""
        signal picked(string id)
        width: 200
        height: sheet.rowHeight
        radius: Theme.radiusControl
        color: ddHover.hovered ? Theme.wellHover : Theme.inset
        border.width: 1
        border.color: Theme.hairline
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: ddCaret.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: {
                if (dd.shown.length) return dd.shown;
                for (const o of dd.options) if (o.id === dd.current) return o.label;
                return "";
            }
            elide: Text.ElideRight
            color: Theme.text
            font.pixelSize: 12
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
            width: Math.max(parent.width, 180)
            focusReturn: sheet.contentItem
            currentId: dd.current
            rows: dd.options.map(o => ({ id: o.id, name: o.label, group: o.group || "", detail: "", art: "" }))
            onPicked: (id) => dd.picked(id)
        }
    }
    // A section that folds to its title and a one-line summary.
    component Section: Column {
        id: sec
        property string title: ""
        property string summary: ""
        property bool open: false
        property string headerName: ""
        signal toggled()
        default property alias content: secBody.data
        width: parent ? parent.width : 0
        spacing: 0
        Item {
            objectName: sec.headerName
            width: parent.width
            height: 32
            HoverHandler { id: secHover }
            // Title flush left with its caret; the summary sits in the control column.
            Text {
                id: secTitle
                anchors.verticalCenter: parent.verticalCenter
                text: sec.title
                color: sec.open || secHover.hovered ? Theme.text : Theme.textSecondary
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
            FlIcon {
                anchors.left: secTitle.right
                anchors.leftMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                name: sec.open ? "caret-down" : "caret-right"
                size: 11
                color: secHover.hovered ? Theme.textSecondary : Theme.textTertiary
            }
            Text {
                x: sheet.controlX
                width: parent.width - x
                anchors.verticalCenter: parent.verticalCenter
                text: sec.summary
                visible: !sec.open
                elide: Text.ElideRight
                color: Theme.textCaption
                font.pixelSize: Theme.fontLabel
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
            spacing: 8
            topPadding: 0
            bottomPadding: 6
        }
    }

    // ---- the form ---------------------------------------------------------------------
    Flickable {                              // scrolls when the sheet is taller than the window
        id: scroller
        width: parent.width
        height: Math.min(form.height, Math.max(200, (sheet.parent ? sheet.parent.height : 800) - 170))
        contentHeight: form.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: FlScrollBar {}
        Column {
            id: form
            width: scroller.width
            spacing: 10

            FormRow {                        // Preset: picker, or the name being saved
                label: "Preset"
                Row {
                    visible: sheet.presetEditMode === ""
                    spacing: 4
                    Dropdown {
                        objectName: "exportPresetBox"
                        width: sheet.fieldWidth
                        popupName: "exportPresetPicker"
                        rowPrefix: "exportPreset_"
                        options: sheet.presetList.map((p, i) => ({ id: String(i), label: p.name, group: p.builtIn ? "" : "Your presets" }))
                        current: String(sheet.presetList.findIndex(p => p.name === exportPrefs.preset))
                        shown: exportPrefs.preset.length === 0 ? "Custom" : exportPrefs.preset + (exportPrefs.presetEdited ? " (edited)" : "")
                        onPicked: (id) => exportPrefs.applyPreset(sheet.presetList[Number(id)].name)
                        Text { objectName: "exportPresetLabel"; visible: false; text: parent.shown }
                    }
                    FlIconButton {
                        objectName: "exportPresetSave"
                        iconName: "plus"
                        tip: "Save as a preset"
                        onClicked: { presetNameField.text = ""; sheet.presetEditMode = "save"; presetNameField.forceActiveFocus(); }
                    }
                    FlIconButton {
                        objectName: "exportPresetRename"
                        readonly property bool userPreset: sheet.currentPresetEntry !== null && !sheet.currentPresetEntry.builtIn
                        visible: userPreset
                        iconName: "pencil-simple"
                        tip: "Rename preset"
                        onClicked: { presetNameField.text = exportPrefs.preset; sheet.presetEditMode = "rename"; presetNameField.forceActiveFocus(); }
                    }
                    FlIconButton {
                        objectName: "exportPresetDelete"
                        visible: sheet.currentPresetEntry !== null && !sheet.currentPresetEntry.builtIn
                        iconName: "x"
                        tip: "Delete preset"
                        onClicked: { exportPrefs.deletePreset(exportPrefs.preset); sheet.presetRevision++; }
                    }
                }
                Row {
                    visible: sheet.presetEditMode !== ""
                    spacing: 6
                    FlTextField {
                        id: presetNameField
                        objectName: "exportPresetNameField"
                        width: sheet.fieldWidth
                        implicitHeight: sheet.rowHeight
                        escReturnsFocus: false
                        placeholderText: sheet.presetEditMode === "rename" ? "New name" : "Preset name"
                        onAccepted: sheet.commitPresetName(text)
                    }
                    FlButton { kind: "quiet"; text: "Cancel"; onClicked: sheet.presetEditMode = "" }
                    FlButton {
                        objectName: "exportPresetNameConfirm"
                        kind: "quiet"
                        text: sheet.presetEditMode === "rename" ? "Rename" : "Save"
                        onClicked: sheet.commitPresetName(presetNameField.text)
                    }
                }
            }
            FlHairline { width: parent.width }

            FormRow {                        // Save to: folder box + favourite star
                label: "Save to"
                Row {
                    spacing: 4
                    Rectangle {
                        id: folderBox
                        objectName: "exportFolderBox"
                        width: sheet.fieldWidth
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
                            anchors.right: folderCaret.left
                            anchors.rightMargin: 6
                            anchors.verticalCenter: parent.verticalCenter
                            text: exportPrefs.nextToOriginal ? "Next to the original" : sheet.folderName(exportPrefs.folderPath)
                            elide: Text.ElideRight
                            color: Theme.text
                            font.pixelSize: 12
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
                        HoverHandler { id: folderHover }
                        FlTip {
                            visible: folderHover.hovered && !folderPicker.visible
                            text: exportPrefs.nextToOriginal ? "Each photo's own folder" : exportPrefs.folderPath
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: folderPicker.visible ? folderPicker.close() : folderPicker.open()
                        }
                        FlFolderMenu {
                            id: folderPicker
                            objectName: "exportFolderPicker"
                            y: parent.height + 4
                            width: Math.max(parent.width, 260)
                            favorites: sheet.favoriteFolders
                            recents: sheet.recentFolders
                            defaultFolder: exportPrefs.defaultFolder
                            currentId: sheet.currentFolderId
                            focusReturn: sheet.contentItem
                            onPicked: (id) => sheet.pickFolder(id)
                        }
                    }
                    FlIconButton {
                        objectName: "exportFavoriteButton"
                        visible: !exportPrefs.nextToOriginal
                        readonly property bool favorite: { exportPrefs.favorites; return exportPrefs.isFavorite(exportPrefs.folderPath); }
                        iconName: favorite ? "star-fill" : "star"
                        tip: favorite ? "Remove from favourites" : "Add to favourites"
                        onClicked: exportPrefs.toggleFavorite(exportPrefs.folderPath)
                    }
                }
            }
            FormRow {                        // File name: template, tokens, the result
                label: "File name"
                Column {
                    width: parent.width
                    spacing: 6
                    FlTextField {
                        id: nameField
                        objectName: "exportNameField"
                        width: parent.width
                        implicitHeight: sheet.rowHeight
                        tabStop: true
                        escReturnsFocus: false
                        text: exportPrefs.nameTemplate
                        onTextEdited: exportPrefs.nameTemplate = text
                    }
                    Row {
                        spacing: 4
                        Repeater {
                            model: ["{name}", "{film}", "{date}", "{seq}", "{camera}"]
                            delegate: Rectangle {
                                objectName: "exportToken_" + modelData.slice(1, -1)
                                width: tokenText.implicitWidth + 12
                                height: 20
                                radius: 5
                                color: tokenArea.containsMouse ? Theme.rowSelected : "#0dffffff"
                                Text {
                                    id: tokenText
                                    anchors.centerIn: parent
                                    text: modelData.slice(1, -1)
                                    color: Theme.textSecondary
                                    font.pixelSize: Theme.fontCaption
                                }
                                MouseArea {
                                    id: tokenArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        nameField.insert(nameField.cursorPosition, modelData);
                                        exportPrefs.nameTemplate = nameField.text;
                                    }
                                }
                            }
                        }
                    }
                    Text {
                        objectName: "exportNameExample"
                        width: parent.width
                        text: sheet.target.fileName || ""
                        elide: Text.ElideMiddle
                        color: Theme.textCaption
                        font.pixelSize: Theme.fontLabel
                    }
                    Text {
                        objectName: "exportTargetNote"
                        width: parent.width
                        visible: text.length > 0
                        wrapMode: Text.Wrap
                        text: !sheet.target.exists ? ""
                            : sheet.target.skip ? "A file with this name exists, so it will be skipped."
                            : sheet.target.replaces ? "Will replace the existing file."
                            : "A file with this name exists, so a number is added."
                        color: sheet.target.skip || sheet.target.replaces ? Theme.danger : Theme.textCaption
                        font.pixelSize: Theme.fontLabel
                    }
                }
            }
            FormRow {
                label: "If it exists"
                FlSegmented {
                    objectName: "exportCollisionSegmented"
                    readonly property var rules: ["number", "replace", "skip"]
                    model: ["Add number", "Replace", "Skip"]
                    currentIndex: Math.max(0, rules.indexOf(exportPrefs.collision))
                    onActivated: (i) => exportPrefs.collision = rules[i]
                }
            }
            FlHairline { width: parent.width }

            FormRow {                        // Format: kind and bit depth
                label: "Format"
                Row {
                    spacing: 8
                    FlSegmented {
                        objectName: "exportFormatSegmented"
                        model: ["JPEG", "PNG", "TIFF"]
                        currentIndex: sheet.kinds.indexOf(sheet.kind)
                        onActivated: (i) => sheet.setKind(sheet.kinds[i])
                    }
                    FlSegmented {
                        objectName: "exportDepthSegmented"
                        enabled: sheet.kind !== "jpeg"
                        opacity: enabled ? 1 : 0.35
                        model: ["8-bit", "16-bit"]
                        currentIndex: sheet.sixteen ? 1 : 0
                        onActivated: (i) => sheet.setDepth(i === 1)
                    }
                }
            }
            FormRow {
                objectName: "jpegQualityRow"
                label: "Quality"
                visible: sheet.kind === "jpeg"
                Row {
                    spacing: 12
                    FlSlider {
                        id: qualitySlider
                        objectName: "jpegQualitySlider"
                        width: sheet.fieldWidth - 64
                        anchors.verticalCenter: parent.verticalCenter
                        from: 1; to: 100; stepSize: 1
                        neutral: 90
                        onValueMoved: (v) => exportPrefs.jpegQuality = Math.round(v)
                        Binding { target: qualitySlider; property: "value"; value: exportPrefs.jpegQuality }
                    }
                    NumberField {
                        objectName: "jpegQualityField"
                        width: 52
                        minimum: 1
                        maximum: 100
                        value: exportPrefs.jpegQuality
                        onEdited: (v) => exportPrefs.jpegQuality = Math.round(v)
                    }
                }
            }
            FormRow {
                visible: sheet.kind === "jpeg"
                Row {
                    spacing: 8
                    Check {
                        objectName: "exportJpegLimitCheck"
                        text: "Limit file size to"
                        tip: "Lowers the quality until the file fits."
                        checked: exportPrefs.jpegLimitOn
                        onToggled: exportPrefs.jpegLimitOn = !exportPrefs.jpegLimitOn
                    }
                    NumberField {
                        objectName: "exportJpegLimitField"
                        width: 64
                        enabled: exportPrefs.jpegLimitOn
                        opacity: enabled ? 1 : 0.35
                        minimum: 20
                        value: exportPrefs.jpegLimitKb
                        onEdited: (v) => exportPrefs.jpegLimitKb = Math.round(v)
                    }
                    Unit { text: "KB" }
                }
            }
            FormRow {
                label: "Compression"
                visible: sheet.kind === "tiff"
                FlSegmented {
                    objectName: "exportCompressionSegmented"
                    readonly property var ids: ["none", "lzw", "zip"]
                    model: ["None", "LZW", "ZIP"]
                    currentIndex: Math.max(0, ids.indexOf(exportPrefs.tiffCompression))
                    onActivated: (i) => exportPrefs.tiffCompression = ids[i]
                }
            }
            FlHairline { width: parent.width }

            Section {                        // Size
                objectName: "exportSizeSection"
                title: "Size"
                summary: sheet.sizeSummary
                open: sheet.sizeOpen
                onToggled: sheet.sizeOpen = !sheet.sizeOpen
                FormRow {
                    label: "Resize to"
                    Dropdown {
                        objectName: "exportSizeModeBox"
                        popupName: "exportSizeModePicker"
                        rowPrefix: "exportSizeMode_"
                        width: 160
                        options: sheet.sizeModes
                        current: exportPrefs.sizeMode
                        onPicked: (id) => exportPrefs.sizeMode = id
                    }
                }
                FormRow {                    // W [ ] link H [ ]  unit
                    visible: exportPrefs.sizeMode === "dimensions"
                    Row {
                        spacing: 6
                        NumberField {
                            objectName: "exportSizeWidth"
                            width: 92
                            prefix: "W"
                            unit: exportPrefs.sizeUnit
                            value: sheet.shownWidth
                            onEdited: (v) => exportPrefs.sizeWidth = v
                        }
                        FlIconButton {
                            objectName: "exportRatioLock"
                            anchors.verticalCenter: parent.verticalCenter
                            iconName: exportPrefs.ratioLocked ? "link-simple" : "link-simple-break"
                            tip: exportPrefs.ratioLocked ? "Ratio locked to the photo. Click to set both sides; the edges are cropped to fit."
                                                         : "Lock to the photo's ratio"
                            onClicked: sheet.toggleLock()
                        }
                        NumberField {
                            objectName: "exportSizeHeight"
                            width: 92
                            prefix: "H"
                            unit: exportPrefs.sizeUnit
                            value: sheet.shownHeight
                            onEdited: (v) => exportPrefs.sizeHeight = v
                        }
                        Item { width: 4; height: 1 }
                        FlSegmented {
                            objectName: "exportUnitSegmented"
                            anchors.verticalCenter: parent.verticalCenter
                            readonly property var ids: ["px", "in", "cm"]
                            model: ids
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sizeUnit))
                            onActivated: (i) => sheet.setUnit(ids[i])
                        }
                    }
                }
                FormRow {                    // long / short edge
                    visible: exportPrefs.sizeMode === "long" || exportPrefs.sizeMode === "short"
                    Row {
                        spacing: 6
                        NumberField {
                            objectName: "exportEdgeField"
                            unit: exportPrefs.sizeUnit
                            value: exportPrefs.edgeLength
                            onEdited: (v) => exportPrefs.edgeLength = v
                        }
                        FlSegmented {
                            anchors.verticalCenter: parent.verticalCenter
                            readonly property var ids: ["px", "in", "cm"]
                            model: ids
                            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sizeUnit))
                            onActivated: (i) => sheet.setUnit(ids[i])
                        }
                    }
                }
                FormRow {
                    visible: exportPrefs.sizeMode === "megapixels"
                    Row {
                        spacing: 6
                        NumberField {
                            objectName: "exportMegapixelsField"
                            unit: "mp"
                            value: exportPrefs.megapixels
                            minimum: 0.1
                            maximum: 400
                            onEdited: (v) => exportPrefs.megapixels = v
                        }
                        Unit { text: "MP" }
                    }
                }
                FormRow {
                    visible: exportPrefs.sizeMode === "percent"
                    Row {
                        spacing: 6
                        NumberField {
                            objectName: "exportPercentField"
                            unit: "pct"
                            value: exportPrefs.percent
                            minimum: 1
                            maximum: 400
                            onEdited: (v) => exportPrefs.percent = v
                        }
                        Unit { text: "%" }
                    }
                }
                FormRow {
                    label: "Resolution"
                    Row {
                        spacing: 6
                        NumberField {
                            objectName: "exportDpiField"
                            width: 64
                            minimum: 72
                            maximum: 1200
                            value: exportPrefs.dpi
                            onEdited: (v) => exportPrefs.dpi = Math.round(v)
                            onEditingFinished: if (acceptableInput) exportPrefs.dpi = Math.round(Number(text))
                        }
                        Unit { text: "ppi" }
                        Item { width: 18; height: 1 }
                        Check {
                            objectName: "exportDontEnlargeCheck"
                            enabled: exportPrefs.sizeMode !== "original"
                            text: "Don't enlarge"
                            tip: "Never makes the photo bigger than the original."
                            checked: exportPrefs.dontEnlarge
                            onToggled: exportPrefs.dontEnlarge = !exportPrefs.dontEnlarge
                        }
                    }
                }
                FormRow {
                    minHeight: 14
                    Text {
                        objectName: "exportSizeResult"
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: sheet.sizeDetail
                        color: Theme.textCaption
                        font.pixelSize: Theme.fontLabel
                        font.features: { "tnum": 1 }
                    }
                }
            }

            Section {                        // Output sharpening
                objectName: "exportSharpenSection"
                title: "Sharpen"
                summary: sheet.sharpenSummary
                open: sheet.sharpenOpen
                onToggled: sheet.sharpenOpen = !sheet.sharpenOpen
                FormRow {
                    label: "For"
                    FlSegmented {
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
                    FlSegmented {
                        objectName: "exportSharpenAmountSegmented"
                        readonly property var ids: ["low", "standard", "high"]
                        model: ["Low", "Standard", "High"]
                        currentIndex: Math.max(0, ids.indexOf(exportPrefs.sharpenAmount))
                        onActivated: (i) => exportPrefs.sharpenAmount = ids[i]
                    }
                }
            }

            Section {                        // Metadata
                objectName: "exportMetadataSection"
                title: "Metadata"
                summary: sheet.metadataSummary
                open: sheet.metadataOpen
                onToggled: sheet.metadataOpen = !sheet.metadataOpen
                FormRow {
                    label: "Include"
                    Column {
                        spacing: 0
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
                        FlTextField {
                            objectName: "exportField_" + modelData.key
                            width: parent.width
                            implicitHeight: sheet.rowHeight
                            tabStop: true
                            escReturnsFocus: false
                            placeholderText: modelData.key === "copyright" ? "© 2026 Your Name" : "Your name"
                            text: exportPrefs[modelData.key]
                            onTextEdited: exportPrefs[modelData.key] = text
                        }
                    }
                }
            }
        }   // form
    }   // scroller

    FlHairline { width: parent.width }
    Item {                                   // footer: what the file will be, and the commit
        width: parent.width
        height: sheet.rowHeight + 2
        Text {
            objectName: "exportFormatNote"
            anchors.left: parent.left
            anchors.right: footerButtons.left
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
            text: sheet.formatNote
            color: Theme.textCaption
            font.pixelSize: Theme.fontLabel
        }
        Row {
            id: footerButtons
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
