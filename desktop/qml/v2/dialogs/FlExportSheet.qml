import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import DFEE

// Export: a form on one grid. Labels right-aligned in a 96px column; the control column
// is four equal columns with 8px gutters, and every control spans whole columns, so all
// boxes share one left and one right edge. Everything is 28 tall, radius 6, outlined.
// Units live inside their fields. Five sections share one header (title, summary in the
// control column when folded, caret at the right). Lightroom mode never opens this sheet.
FlSheet {
    id: sheet
    objectName: "exportSheet"
    title: "Export"
    width: 520

    // ---- grid -------------------------------------------------------------------------
    readonly property int labelWidth: 96
    readonly property int controlX: labelWidth + 12
    readonly property int controlWidth: (width - leftPadding - rightPadding) - controlX
    readonly property int gutter: 8
    readonly property int col: (controlWidth - 3 * gutter) / 4
    readonly property int half: 2 * col + gutter
    function colX(i) { return i * (col + gutter); }
    readonly property int rowHeight: 28
    readonly property int rowGap: 10
    readonly property int valueFont: 12

    // ---- format -------------------------------------------------------------------------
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
    readonly property string formatSummary: kind === "jpeg"
        ? "JPEG · quality " + exportPrefs.jpegQuality + (exportPrefs.jpegLimitOn ? " · at most " + exportPrefs.jpegLimitKb + " KB" : "")
        : formatNote

    // ---- size ---------------------------------------------------------------------------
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
    readonly property string sizeSummary: sizePreview.width ? sizePreview.width + " × " + sizePreview.height + " px" : ""
    readonly property string sizeDetail: {
        const p = sizePreview;
        if (!p.width) return "";
        if (exportPrefs.sizeMode === "original") return "Full resolution, " + p.width + " × " + p.height + " px";
        let s = p.frameWidth + " × " + p.frameHeight + "  →  " + p.width + " × " + p.height + " px";
        const u = exportPrefs.sizeUnit;
        if (u !== "px" && unitApplies) {
            // Physical size asked for, and the ppi it really gets once Don't enlarge holds the pixels.
            const askedW = exportPrefs.sizeMode === "dimensions" ? shownWidth : null;
            const ppi = askedW ? Math.round(p.width / (u === "cm" ? askedW / 2.54 : askedW)) : exportPrefs.dpi;
            s += "  ·  " + (p.limited ? "prints at " + ppi + " ppi" : fmt(fromPx(p.width, u), u) + " × " + fmt(fromPx(p.height, u), u) + " " + u);
        }
        if (p.cropped) s += "  ·  edges cropped to fit";
        else if (p.limited) s += "  ·  held at the original size";
        return s;
    }

    // ---- sharpening, metadata summaries ---------------------------------------------------
    readonly property string sharpenSummary: {
        const media = { none: "Off", screen: "Screen", matte: "Matte paper", glossy: "Glossy paper" };
        const m = media[exportPrefs.sharpenMedium] || "Off";
        const amount = { low: "low", standard: "standard", high: "high" }[exportPrefs.sharpenAmount] || exportPrefs.sharpenAmount;
        return exportPrefs.sharpenMedium === "none" ? m : m + " · " + amount;
    }
    readonly property string metadataSummary: exportPrefs.stripMetadata ? "Removed"
        : (exportPrefs.copyMetadata ? "Camera details" : "No camera details")
          + (exportPrefs.includeLocation && exportPrefs.copyMetadata ? " · location" : "")
          + (exportPrefs.artist.length ? " · " + exportPrefs.artist : "")
    property bool destinationOpen: true
    property bool formatOpen: true
    property bool sizeOpen: false
    property bool sharpenOpen: false
    property bool metadataOpen: false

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

    // ---- presets ------------------------------------------------------------------------
    property int presetRevision: 0
    readonly property var presetList: { presetRevision; exportPrefs.preset; return exportPrefs.presets(); }
    readonly property var currentPresetEntry: {
        for (const p of presetList) if (p.name === exportPrefs.preset) return p;
        return null;
    }
    readonly property bool userPreset: currentPresetEntry !== null && !currentPresetEntry.builtIn
    // Presets first, then the actions under a hairline (rename and delete only for your own).
    readonly property var presetOptions: {
        const o = presetList.map((p, i) => ({ id: String(i), label: p.name, group: p.builtIn ? "" : "Your presets" }));
        o.push({ id: "sep", sep: true, group: "-" });
        o.push({ id: "save", label: "Save current settings…", group: "-" });
        if (userPreset) {
            o.push({ id: "rename", label: "Rename “" + exportPrefs.preset + "”…", group: "-" });
            o.push({ id: "delete", label: "Delete “" + exportPrefs.preset + "”", group: "-" });
        }
        return o;
    }
    function pickPreset(id) {
        if (id === "save") { presetNameField.text = ""; presetEditMode = "save"; presetNameField.forceActiveFocus(); }
        else if (id === "rename") { presetNameField.text = exportPrefs.preset; presetEditMode = "rename"; presetNameField.forceActiveFocus(); }
        else if (id === "delete") { exportPrefs.deletePreset(exportPrefs.preset); presetRevision++; }
        else exportPrefs.applyPreset(presetList[Number(id)].name);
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

    // ---- building blocks ----------------------------------------------------------------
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
    // A number field, one or two columns wide, its unit inside at the right. Reports
    // typed values live, so Export counts them without Enter.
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
        property var options: []          // [{id, label, group, sep}]
        property string current: ""
        property string shown: ""         // label override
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
                if (dd.shown.length) return dd.shown;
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
            width: Math.max(parent.width, 200)
            focusReturn: sheet.contentItem
            currentId: dd.current
            rows: dd.options.map(o => ({ id: o.id, name: o.label || "", group: o.group === "-" ? "" : (o.group || ""),
                                         sep: o.sep === true, detail: "", art: "" }))
            onPicked: (id) => dd.picked(id)
        }
    }
    // A caption under a control: the result of what was typed above it.
    component Caption: Text {
        width: sheet.controlWidth
        wrapMode: Text.Wrap
        color: Theme.textCaption
        font.pixelSize: Theme.fontLabel
        font.features: { "tnum": 1 }
    }
    // A section: hairline, title at the left edge, summary in the control column while
    // folded, caret at the right edge. Every group in the sheet uses it.
    component Section: Column {
        id: sec
        property string title: ""
        property string summary: ""
        property bool open: false
        signal toggled()
        default property alias content: secBody.data
        width: parent ? parent.width : 0
        FlHairline { width: parent.width }
        Item {
            width: parent.width
            height: 40
            HoverHandler { id: secHover }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: sec.title
                color: Theme.text
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
            }
            Text {
                x: sheet.controlX
                width: sheet.controlWidth - 24
                anchors.verticalCenter: parent.verticalCenter
                text: sec.summary
                visible: !sec.open
                elide: Text.ElideRight
                color: Theme.textCaption
                font.pixelSize: Theme.fontLabel
            }
            FlIcon {
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                name: "caret-down"
                size: 12
                color: secHover.hovered ? Theme.textSecondary : Theme.textCaption
                rotation: sec.open ? 0 : -90
                Behavior on rotation { NumberAnimation { duration: Theme.motionFast; easing.type: Easing.OutCubic } }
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
            bottomPadding: 16
        }
    }

    // ---- the form -------------------------------------------------------------------------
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

            FormRow {                        // Preset: the menu holds the preset actions too
                label: "Preset"
                Dropdown {
                    objectName: "exportPresetBox"
                    visible: sheet.presetEditMode === ""
                    popupName: "exportPresetPicker"
                    rowPrefix: "exportPreset_"
                    options: sheet.presetOptions
                    current: String(sheet.presetList.findIndex(p => p.name === exportPrefs.preset))
                    shown: exportPrefs.preset.length === 0 ? "Custom" : exportPrefs.preset + (exportPrefs.presetEdited ? " (edited)" : "")
                    onPicked: (id) => sheet.pickPreset(id)
                    Text { objectName: "exportPresetLabel"; visible: false; text: parent.shown }
                }
                Item {                       // naming a preset: the field, then Cancel / Save
                    visible: sheet.presetEditMode !== ""
                    width: sheet.controlWidth
                    height: sheet.rowHeight
                    Field {
                        id: presetNameField
                        objectName: "exportPresetNameField"
                        width: sheet.half + sheet.col + sheet.gutter
                        placeholderText: sheet.presetEditMode === "rename" ? "New name" : "Preset name"
                        onAccepted: sheet.commitPresetName(text)
                    }
                    Row {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2
                        FlButton { kind: "quiet"; text: "Cancel"; onClicked: sheet.presetEditMode = "" }
                        FlButton {
                            objectName: "exportPresetNameConfirm"
                            kind: "quiet"
                            text: sheet.presetEditMode === "rename" ? "Rename" : "Save"
                            onClicked: sheet.commitPresetName(presetNameField.text)
                        }
                    }
                }
            }
            Item { width: 1; height: 16 }

            Section {                        // Destination: folder, name, taken names
                objectName: "exportDestinationSection"
                title: "Destination"
                summary: sheet.folderLabel + "  /  " + (sheet.target.fileName || "")
                open: sheet.destinationOpen
                onToggled: sheet.destinationOpen = !sheet.destinationOpen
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
                        FlIconButton {               // the star lives inside the box, before the caret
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
                FormRow {                    // File name: the template, tokens from the + inside it
                    label: "File name"
                    Column {
                        spacing: 6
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
                        Caption {
                            objectName: "exportNameExample"
                            wrapMode: Text.NoWrap
                            elide: Text.ElideMiddle
                            text: sheet.target.fileName || ""
                        }
                        Caption {
                            objectName: "exportTargetNote"
                            visible: text.length > 0
                            text: !sheet.target.exists ? ""
                                : sheet.target.skip ? "A file with this name exists, so it will be skipped."
                                : sheet.target.replaces ? "Will replace the existing file."
                                : "A file with this name exists, so a number is added."
                            color: sheet.target.skip || sheet.target.replaces ? Theme.danger : Theme.textCaption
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
            }

            Section {                        // Format: kind and depth, then what applies to it
                objectName: "exportFormatSection"
                title: "Format"
                summary: sheet.formatSummary
                open: sheet.formatOpen
                onToggled: sheet.formatOpen = !sheet.formatOpen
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
            }

            Section {                        // Size
                objectName: "exportSizeSection"
                title: "Size"
                summary: sheet.sizeSummary
                open: sheet.sizeOpen
                onToggled: sheet.sizeOpen = !sheet.sizeOpen
                FormRow {                    // what to fit, and the unit the numbers are in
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
                Item {                       // Width over Height, joined by the ratio chain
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
                    Item {                   // the bracket: stubs off both fields, the chain on it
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
                    Rectangle {              // knocks the line out behind the chain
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
                Caption {
                    objectName: "exportSizeResult"
                    x: sheet.controlX
                    text: sheet.sizeDetail
                }
            }

            Section {                        // Output sharpening
                objectName: "exportSharpenSection"
                title: "Sharpening"
                summary: sheet.sharpenSummary
                open: sheet.sharpenOpen
                onToggled: sheet.sharpenOpen = !sheet.sharpenOpen
                FormRow {
                    label: "For"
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

            Section {                        // Metadata
                objectName: "exportMetadataSection"
                title: "Metadata"
                summary: sheet.metadataSummary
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

    FlHairline { width: parent.width }
    Item {                                   // footer: what the file will be, and the commit
        width: parent.width
        height: sheet.rowHeight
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
