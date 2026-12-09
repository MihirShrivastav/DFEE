import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import DFEE

// Export: where the file goes (remembered folder, favourites, recents, or next to the
// original), its name (a template with a live example), what happens when the name is
// taken, and the format. Lightroom mode never opens this sheet; it saves straight back.
FlSheet {
    id: sheet
    objectName: "exportSheet"
    title: "Export"
    width: 520
    readonly property int labelWidth: 112
    readonly property var formats: [
        { id: "jpeg", label: "JPEG" }, { id: "png8", label: "PNG 8" },
        { id: "png16", label: "PNG 16" }, { id: "tiff8", label: "TIFF 8" }, { id: "tiff", label: "TIFF 16" }
    ]
    readonly property bool isTiff: exportPrefs.format === "tiff" || exportPrefs.format === "tiff8"
    readonly property var sizeModes: [
        { id: "original", label: "Original size" }, { id: "long", label: "Long edge" },
        { id: "short", label: "Short edge" }, { id: "width", label: "Width" },
        { id: "height", label: "Height" }, { id: "fit", label: "Fit within" },
        { id: "megapixels", label: "Megapixels" }, { id: "percent", label: "Percentage" },
        { id: "print", label: "Print size" }
    ]
    function sizeModeLabel(id) {
        for (const m of sizeModes) if (m.id === id) return m.label;
        return id;
    }
    // Which ExportPrefs properties the current size mode edits.
    readonly property var sizeFields: {
        switch (exportPrefs.sizeMode) {
        case "long": case "short": case "width": case "height": return { a: "sizePixels", unit: "px" };
        case "fit": return { a: "fitWidth", b: "fitHeight", unit: "px" };
        case "megapixels": return { a: "megapixels", unit: "MP" };
        case "percent": return { a: "percent", unit: "%" };
        case "print": return { a: "printWidth", b: "printHeight", unit: exportPrefs.printUnit };
        default: return {};
        }
    }
    property bool sizeOpen: false
    property bool sharpenOpen: false
    property bool metadataOpen: false
    readonly property var sizePreview: {
        if (!sheet.visible) return ({});
        exportPrefs.sizeMode; exportPrefs.sizePixels; exportPrefs.fitWidth; exportPrefs.fitHeight;
        exportPrefs.megapixels; exportPrefs.percent; exportPrefs.printWidth; exportPrefs.printHeight;
        exportPrefs.printUnit; exportPrefs.dontEnlarge; exportPrefs.dpi; engine.imageInfo; engine.currentFile;
        return engine.exportSizePreview();
    }
    readonly property string sizeResult: {
        const p = sizePreview;
        if (!p.width) return "";
        const px = p.width + " × " + p.height + " px";
        if (exportPrefs.sizeMode !== "print") return px;
        const unit = exportPrefs.printUnit;
        const prints = "Prints " + exportPrefs.printWidth + " × " + exportPrefs.printHeight + " " + unit
            + " at " + Math.round(p.effectiveDpi) + " ppi";
        return px + " · " + prints + (p.limited ? " (below " + exportPrefs.dpi + ")" : "");
    }
    readonly property string sharpenSummary: {
        const media = { none: "Off", screen: "Screen", matte: "Matte paper", glossy: "Glossy paper" };
        const m = media[exportPrefs.sharpenMedium] || "Off";
        return exportPrefs.sharpenMedium === "none" ? m
            : m + ", " + exportPrefs.sharpenAmount.charAt(0).toUpperCase() + exportPrefs.sharpenAmount.slice(1);
    }
    readonly property string metadataSummary: exportPrefs.stripMetadata ? "Stripped"
        : !exportPrefs.copyMetadata ? "Not copied"
        : exportPrefs.includeLocation ? "Copied, with location" : "Copied"
    readonly property string formatNote: {
        const f = exportPrefs.format;
        if (f === "jpeg") return "8-bit JPEG, sRGB." + (exportPrefs.jpegLimitOn ? " At most " + exportPrefs.jpegLimitKb + " KB." : "");
        if (f === "png8" || f === "png16") return (f === "png8" ? "8" : "16") + "-bit PNG, sRGB.";
        const comp = { none: "uncompressed", lzw: "LZW compressed", zip: "ZIP compressed" }[exportPrefs.tiffCompression] || "uncompressed";
        return (f === "tiff8" ? "8" : "16") + "-bit TIFF, " + comp + ", sRGB.";
    }
    // Presets: built-ins first, then the user's own. Row ids are indices.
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
    // Re-read whenever anything that names the file changes, and on open (the
    // folder's contents may have changed since). Closed, it checks nothing: a
    // remembered folder on a slow network share must not stall photo or film changes.
    property int refresh: 0
    onOpened: refresh++
    readonly property var target: {
        if (!sheet.visible) return ({});
        refresh; exportPrefs.folderPath; exportPrefs.nextToOriginal; exportPrefs.nameTemplate;
        exportPrefs.collision; exportPrefs.format; exportPrefs.sequence;
        engine.currentFile; engine.stock; engine.imageInfo;
        return engine.exportTarget();
    }
    function formatIndex() {
        for (let i = 0; i < formats.length; ++i) if (formats[i].id === exportPrefs.format) return i;
        return 0;
    }
    function folderName(p) { const parts = p.split("/"); return parts[parts.length - 1] || p; }
    function samePath(a, b) { return a.toLowerCase() === b.toLowerCase(); }
    // Favourite and recent folders for the menu; the default folder always has its own
    // row, and a favourite isn't repeated under recent.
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
    FolderDialog {
        id: folderDialog
        title: "Export to folder"
        currentFolder: "file:///" + exportPrefs.folderPath
        onAccepted: exportPrefs.useFolderUrl(selectedFolder)
    }

    Flickable {                              // scrolls when the sheet is taller than the window
        id: scroller
        width: parent.width
        height: Math.min(form.height, Math.max(200, (sheet.parent ? sheet.parent.height : 800) - 180))
        contentHeight: form.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: FlScrollBar {}
    Column {
        id: form
        width: scroller.width
        spacing: 14

    Item {                                   // Preset picker + save / rename / delete
        width: parent.width
        height: Theme.controlHeight
        visible: sheet.presetEditMode === ""
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Preset"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        Rectangle {
            id: presetBox
            objectName: "exportPresetBox"
            x: sheet.labelWidth
            width: parent.width - sheet.labelWidth - presetActions.width - 6
            height: Theme.controlHeight
            radius: Theme.radiusControl
            color: Theme.inset
            Text {
                objectName: "exportPresetLabel"
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.right: presetCaret.left
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: exportPrefs.preset.length === 0 ? "Custom"
                    : exportPrefs.preset + (exportPrefs.presetEdited ? " (edited)" : "")
                elide: Text.ElideRight
                color: Theme.text
                font.pixelSize: Theme.fontLabel
            }
            FlIcon {
                id: presetCaret
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                name: "caret-down"
                size: 12
                color: Theme.textTertiary
            }
            MouseArea {
                anchors.fill: parent
                onClicked: presetPicker.visible ? presetPicker.close() : presetPicker.open()
            }
            FlListPopup {
                id: presetPicker
                objectName: "exportPresetPicker"
                rowPrefix: "exportPreset_"
                y: parent.height + 4
                width: parent.width
                focusReturn: sheet.contentItem
                currentId: String(sheet.presetList.findIndex(p => p.name === exportPrefs.preset))
                rows: sheet.presetList.map((p, i) => ({ id: String(i), name: p.name,
                    group: p.builtIn ? "" : "Your presets", detail: "", art: "" }))
                onPicked: (id) => exportPrefs.applyPreset(sheet.presetList[Number(id)].name)
            }
        }
        Row {
            id: presetActions
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            readonly property bool userPreset: sheet.currentPresetEntry !== null && !sheet.currentPresetEntry.builtIn
            FlIconButton {
                objectName: "exportPresetSave"
                iconName: "plus"
                tip: "Save these settings as a preset"
                onClicked: { presetNameField.text = ""; sheet.presetEditMode = "save"; presetNameField.forceActiveFocus(); }
            }
            FlIconButton {
                objectName: "exportPresetRename"
                visible: presetActions.userPreset
                iconName: "pencil-simple"
                tip: "Rename this preset"
                onClicked: { presetNameField.text = exportPrefs.preset; sheet.presetEditMode = "rename"; presetNameField.forceActiveFocus(); }
            }
            FlIconButton {
                objectName: "exportPresetDelete"
                visible: presetActions.userPreset
                iconName: "x"
                tip: "Delete this preset"
                onClicked: { exportPrefs.deletePreset(exportPrefs.preset); sheet.presetRevision++; }
            }
        }
    }
    Item {                                   // naming a new or renamed preset
        width: parent.width
        height: Theme.controlHeight
        visible: sheet.presetEditMode !== ""
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: sheet.presetEditMode === "rename" ? "Rename to" : "Preset name"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlTextField {
            id: presetNameField
            objectName: "exportPresetNameField"
            x: sheet.labelWidth
            width: parent.width - sheet.labelWidth - presetNameButtons.width - 6
            escReturnsFocus: false
            onAccepted: sheet.commitPresetName(text)
        }
        Row {
            id: presetNameButtons
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            FlButton { kind: "quiet"; text: "Cancel"; onClicked: sheet.presetEditMode = "" }
            FlButton {
                objectName: "exportPresetNameConfirm"
                kind: "accent"
                text: "Save"
                onClicked: sheet.commitPresetName(presetNameField.text)
            }
        }
    }
    FlHairline { width: parent.width }

    Item {                                   // Save to: folder dropdown + favourite star
        width: parent.width
        height: Theme.controlHeight
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Save to"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        Rectangle {
            id: folderBox
            objectName: "exportFolderBox"
            x: sheet.labelWidth
            width: parent.width - sheet.labelWidth - favButton.width - 6
            height: Theme.controlHeight
            radius: Theme.radiusControl
            color: Theme.inset
            FlIcon {
                id: folderIcon
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                name: "folder-simple"
                size: 14
                color: Theme.textSecondary
            }
            Text {
                objectName: "exportFolderLabel"
                anchors.left: folderIcon.right
                anchors.leftMargin: 6
                anchors.right: caret.left
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: exportPrefs.nextToOriginal ? "Next to the original" : sheet.folderName(exportPrefs.folderPath)
                elide: Text.ElideRight
                color: Theme.text
                font.pixelSize: Theme.fontLabel
            }
            FlIcon {
                id: caret
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                name: "caret-down"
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
                width: parent.width
                favorites: sheet.favoriteFolders
                recents: sheet.recentFolders
                defaultFolder: exportPrefs.defaultFolder
                currentId: sheet.currentFolderId
                focusReturn: sheet.contentItem
                onPicked: (id) => sheet.pickFolder(id)
            }
        }
        FlIconButton {
            id: favButton
            objectName: "exportFavoriteButton"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: !exportPrefs.nextToOriginal
            readonly property bool favorite: { exportPrefs.favorites; return exportPrefs.isFavorite(exportPrefs.folderPath); }
            iconName: favorite ? "star-fill" : "star"
            tip: favorite ? "Remove from favourites" : "Add to favourites"
            onClicked: exportPrefs.toggleFavorite(exportPrefs.folderPath)
        }
    }
    Item {                                   // File name: template field
        width: parent.width
        height: Theme.controlHeight
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "File name"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlTextField {
            id: nameField
            objectName: "exportNameField"
            x: sheet.labelWidth
            width: parent.width - sheet.labelWidth
            tabStop: true
            escReturnsFocus: false
            text: exportPrefs.nameTemplate
            onTextEdited: exportPrefs.nameTemplate = text
        }
    }
    Row {                                    // tokens insert at the cursor
        x: sheet.labelWidth
        spacing: 6
        Repeater {
            model: ["{name}", "{film}", "{date}", "{seq}", "{camera}"]
            delegate: Rectangle {
                objectName: "exportToken_" + modelData.slice(1, -1)
                width: tokenText.implicitWidth + 14
                height: 22
                radius: Theme.radiusControl
                color: tokenArea.containsMouse ? Theme.rowSelected : Theme.inset
                Text {
                    id: tokenText
                    anchors.centerIn: parent
                    text: modelData
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontCaption
                }
                MouseArea {
                    id: tokenArea
                    anchors.fill: parent
                    hoverEnabled: true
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
        x: sheet.labelWidth
        width: parent.width - sheet.labelWidth
        text: sheet.target.fileName || ""
        elide: Text.ElideMiddle
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    Text {
        objectName: "exportTargetNote"
        x: sheet.labelWidth
        width: parent.width - sheet.labelWidth
        visible: text.length > 0
        wrapMode: Text.Wrap
        text: !sheet.target.exists ? ""
            : sheet.target.skip ? "A file with this name exists, so it will be skipped."
            : sheet.target.replaces ? "Will replace the existing file."
            : "A file with this name exists, so a number is added."
        color: sheet.target.skip || sheet.target.replaces ? Theme.danger : Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    Item {                                   // If the name exists
        width: parent.width
        height: Theme.segmentHeight + 4
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "If the name exists"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "exportCollisionSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            readonly property var rules: ["number", "replace", "skip"]
            model: ["Add number", "Replace", "Skip"]
            currentIndex: Math.max(0, rules.indexOf(exportPrefs.collision))
            onActivated: (i) => exportPrefs.collision = rules[i]
        }
    }
    FlHairline { width: parent.width }

    Item {
        width: parent.width
        height: Theme.segmentHeight + 4
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Format"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "exportFormatSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            model: sheet.formats.map(f => f.label)
            currentIndex: sheet.formatIndex()
            onActivated: (i) => exportPrefs.format = sheet.formats[i].id
        }
    }
    FlSliderRow {
        objectName: "jpegQualityRow"
        visible: exportPrefs.format === "jpeg"
        label: "Quality"
        from: 1; to: 100; neutral: 100
        value: exportPrefs.jpegQuality
        onMoved: (v) => exportPrefs.jpegQuality = Math.round(v)
    }
    Item {                                   // JPEG: optional size limit
        width: parent.width
        height: Theme.controlHeight
        visible: exportPrefs.format === "jpeg"
        FlSwitch {
            objectName: "exportJpegLimitSwitch"
            width: parent.width - 120
            anchors.verticalCenter: parent.verticalCenter
            label: "Limit file size"
            tip: "Lowers the quality until the file fits."
            checked: exportPrefs.jpegLimitOn
            onToggled: exportPrefs.jpegLimitOn = !exportPrefs.jpegLimitOn
        }
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            enabled: exportPrefs.jpegLimitOn
            opacity: enabled ? 1 : 0.35
            FlTextField {
                objectName: "exportJpegLimitField"
                width: 72
                escReturnsFocus: false
                horizontalAlignment: TextInput.AlignRight
                text: String(exportPrefs.jpegLimitKb)
                validator: IntValidator { bottom: 20; top: 100000 }
                onTextEdited: if (acceptableInput) exportPrefs.jpegLimitKb = parseInt(text)
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: "KB"; color: Theme.textCaption; font.pixelSize: Theme.fontLabel }
        }
    }
    Item {                                   // TIFF: compression
        width: parent.width
        height: Theme.segmentHeight + 4
        visible: sheet.isTiff
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Compression"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "exportCompressionSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            readonly property var ids: ["none", "lzw", "zip"]
            model: ["None", "LZW", "ZIP"]
            currentIndex: Math.max(0, ids.indexOf(exportPrefs.tiffCompression))
            onActivated: (i) => exportPrefs.tiffCompression = ids[i]
        }
    }
    Item {                                   // print resolution
        width: parent.width
        height: Theme.controlHeight
        visible: sheet.isTiff || exportPrefs.sizeMode === "print"
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Resolution"
            color: Theme.textSecondary
            font.pixelSize: Theme.fontLabel
        }
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6
            FlTextField {
                objectName: "exportDpiField"
                width: 72
                escReturnsFocus: false
                horizontalAlignment: TextInput.AlignRight
                text: String(exportPrefs.dpi)
                validator: IntValidator { bottom: 72; top: 1200 }
                // Live, so Export counts a typed value without Enter.
                onTextEdited: if (acceptableInput) exportPrefs.dpi = parseInt(text)
                onEditingFinished: if (acceptableInput) exportPrefs.dpi = parseInt(text)
            }
            Text { anchors.verticalCenter: parent.verticalCenter; text: "dpi"; color: Theme.textCaption; font.pixelSize: Theme.fontLabel }
        }
    }
    FlHairline { width: parent.width }

    FlDisclosureRow {                        // Image size
        objectName: "exportSizeSection"
        title: "Image size" + (open ? "" : "   " + sheet.sizeResult)
        open: sheet.sizeOpen
        onToggled: sheet.sizeOpen = !sheet.sizeOpen
        Item {
            width: parent.width
            height: Theme.controlHeight
            Rectangle {
                id: sizeModeBox
                objectName: "exportSizeModeBox"
                width: 200
                height: Theme.controlHeight
                radius: Theme.radiusControl
                color: Theme.inset
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: sheet.sizeModeLabel(exportPrefs.sizeMode)
                    color: Theme.text
                    font.pixelSize: Theme.fontLabel
                }
                FlIcon {
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    name: "caret-down"
                    size: 12
                    color: Theme.textTertiary
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: sizeModePicker.visible ? sizeModePicker.close() : sizeModePicker.open()
                }
                FlListPopup {
                    id: sizeModePicker
                    objectName: "exportSizeModePicker"
                    rowPrefix: "exportSizeMode_"
                    y: parent.height + 4
                    width: parent.width
                    focusReturn: sheet.contentItem
                    currentId: exportPrefs.sizeMode
                    rows: sheet.sizeModes.map(m => ({ id: m.id, name: m.label, group: "", detail: "", art: "" }))
                    onPicked: (id) => exportPrefs.sizeMode = id
                }
            }
            Row {                            // the mode's own fields
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6
                FlTextField {
                    objectName: "exportSizeA"
                    visible: sheet.sizeFields.a !== undefined
                    width: 64
                    escReturnsFocus: false
                    horizontalAlignment: TextInput.AlignRight
                    text: visible ? String(exportPrefs[sheet.sizeFields.a]) : ""
                    validator: DoubleValidator { bottom: 0.01; top: 100000; decimals: 2; notation: DoubleValidator.StandardNotation }
                    onTextEdited: if (acceptableInput) exportPrefs[sheet.sizeFields.a] = Number(text)
                }
                Text {
                    visible: sheet.sizeFields.b !== undefined
                    anchors.verticalCenter: parent.verticalCenter
                    text: "×"
                    color: Theme.textCaption
                    font.pixelSize: Theme.fontLabel
                }
                FlTextField {
                    objectName: "exportSizeB"
                    visible: sheet.sizeFields.b !== undefined
                    width: 64
                    escReturnsFocus: false
                    horizontalAlignment: TextInput.AlignRight
                    text: visible ? String(exportPrefs[sheet.sizeFields.b]) : ""
                    validator: DoubleValidator { bottom: 0.01; top: 100000; decimals: 2; notation: DoubleValidator.StandardNotation }
                    onTextEdited: if (acceptableInput) exportPrefs[sheet.sizeFields.b] = Number(text)
                }
                Text {
                    visible: (sheet.sizeFields.unit || "").length > 0 && exportPrefs.sizeMode !== "print"
                    anchors.verticalCenter: parent.verticalCenter
                    text: sheet.sizeFields.unit || ""
                    color: Theme.textCaption
                    font.pixelSize: Theme.fontLabel
                }
                FlSegmented {
                    objectName: "exportPrintUnitSegmented"
                    visible: exportPrefs.sizeMode === "print"
                    anchors.verticalCenter: parent.verticalCenter
                    readonly property var ids: ["in", "cm"]
                    model: ["in", "cm"]
                    currentIndex: Math.max(0, ids.indexOf(exportPrefs.printUnit))
                    onActivated: (i) => exportPrefs.printUnit = ids[i]
                }
            }
        }
        FlSwitch {
            objectName: "exportDontEnlargeSwitch"
            visible: exportPrefs.sizeMode !== "original"
            label: "Don't enlarge"
            tip: "Never makes the photo bigger than the original."
            checked: exportPrefs.dontEnlarge
            onToggled: exportPrefs.dontEnlarge = !exportPrefs.dontEnlarge
        }
        Text {
            objectName: "exportSizeResult"
            width: parent.width
            wrapMode: Text.Wrap
            text: sheet.sizeResult
            color: sheet.sizePreview.limited && exportPrefs.sizeMode === "print" ? Theme.danger : Theme.textCaption
            font.pixelSize: Theme.fontCaption
        }
    }

    FlDisclosureRow {                        // Output sharpening
        objectName: "exportSharpenSection"
        title: "Sharpening" + (open ? "" : "   " + sheet.sharpenSummary)
        open: sheet.sharpenOpen
        onToggled: sheet.sharpenOpen = !sheet.sharpenOpen
        FlSegmented {
            objectName: "exportSharpenSegmented"
            readonly property var ids: ["none", "screen", "matte", "glossy"]
            model: ["Off", "Screen", "Matte paper", "Glossy paper"]
            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sharpenMedium))
            onActivated: (i) => exportPrefs.sharpenMedium = ids[i]
            HoverHandler { id: sharpenHover }
            FlTip { visible: sharpenHover.hovered; text: "Adds crispness lost when resizing or printing." }
        }
        FlSegmented {
            objectName: "exportSharpenAmountSegmented"
            visible: exportPrefs.sharpenMedium !== "none"
            readonly property var ids: ["low", "standard", "high"]
            model: ["Low", "Standard", "High"]
            currentIndex: Math.max(0, ids.indexOf(exportPrefs.sharpenAmount))
            onActivated: (i) => exportPrefs.sharpenAmount = ids[i]
        }
    }

    FlDisclosureRow {                        // Metadata
        objectName: "exportMetadataSection"
        title: "Metadata" + (open ? "" : "   " + sheet.metadataSummary)
        open: sheet.metadataOpen
        onToggled: sheet.metadataOpen = !sheet.metadataOpen
        FlSwitch {
            objectName: "exportStripSwitch"
            label: "Strip all"
            tip: "Removes all metadata except the colour profile."
            checked: exportPrefs.stripMetadata
            onToggled: exportPrefs.stripMetadata = !exportPrefs.stripMetadata
        }
        FlSwitch {
            objectName: "exportCopyMetadataSwitch"
            enabled: !exportPrefs.stripMetadata
            label: "Copy camera and capture details"
            checked: exportPrefs.copyMetadata
            onToggled: exportPrefs.copyMetadata = !exportPrefs.copyMetadata
        }
        FlSwitch {
            objectName: "exportLocationSwitch"
            enabled: !exportPrefs.stripMetadata && exportPrefs.copyMetadata
            label: "Include location"
            tip: "Copies GPS coordinates from the original."
            checked: exportPrefs.includeLocation
            onToggled: exportPrefs.includeLocation = !exportPrefs.includeLocation
        }
        Repeater {
            model: [{ key: "artist", label: "Artist" }, { key: "copyright", label: "Copyright" }]
            delegate: Item {
                width: parent.width
                height: Theme.controlHeight
                enabled: !exportPrefs.stripMetadata
                opacity: enabled ? 1 : 0.35
                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontLabel
                }
                FlTextField {
                    objectName: "exportField_" + modelData.key
                    x: sheet.labelWidth
                    width: parent.width - sheet.labelWidth
                    escReturnsFocus: false
                    text: exportPrefs[modelData.key]
                    onTextEdited: exportPrefs[modelData.key] = text
                }
            }
        }
    }
    }   // form
    }   // scroller

    Text {
        objectName: "exportFormatNote"
        width: parent.width
        text: sheet.formatNote
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    Row {
        anchors.right: parent.right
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
