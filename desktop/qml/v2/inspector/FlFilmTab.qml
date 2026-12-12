import QtQuick
import QtQuick.Controls
import DFEE

// Film tab (spec 2026-12-04-tablet-inspector): the film and its strength, then what
// the film sees - Exposure and the scene placement, Temperature, Tint and Light
// character. These act before the film stage, so they change how the stock responds.
Column {
    id: top
    readonly property var stockInfo: {
        const m = engine.stockModel;
        for (let i = 0; i < m.length; ++i) if (m[i].id === engine.stock) return m[i];
        return { id: "none", name: "None", typeLabel: "", iso: 0, blurb: "" };
    }
    readonly property bool hasFilm: stockInfo.id !== "none"
    readonly property bool asShot: engine.filmControls.exposure_placement === "as_shot"
    spacing: Theme.barGap

    Rectangle {
        id: card
        objectName: "filmCard"
        width: parent.width
        height: 50
        radius: Theme.barRadius + 2
        color: cardHover.hovered ? Theme.controlHover : Theme.raised
        HoverHandler { id: cardHover }
        FlTip { visible: cardHover.hovered && !picker.visible && (top.stockInfo.blurb || "").length > 0; text: top.stockInfo.blurb || "" }
        MouseArea { anchors.fill: parent; onClicked: picker.visible ? picker.close() : picker.open() }
        Rectangle {
            id: art
            x: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 34
            height: 34
            radius: 7
            color: Theme.inset
            clip: true
            Image {
                anchors.fill: parent
                visible: top.hasFilm
                source: top.hasFilm ? "qrc:/boxart/" + top.stockInfo.id + ".svg" : ""
                sourceSize: Qt.size(68, 68)
                fillMode: Image.PreserveAspectCrop
            }
            FlIcon {
                anchors.centerIn: parent
                visible: !top.hasFilm
                name: "film-strip"
                size: 18
                color: Theme.textTertiary
            }
        }
        Column {
            anchors.left: art.right
            anchors.leftMargin: 10
            anchors.right: chevron.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4
            Text {
                objectName: "filmCardName"
                width: parent.width
                text: top.hasFilm ? top.stockInfo.name + (top.stockInfo.upgraded ? "  V2" : "") : "No film"
                color: Theme.text
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                visible: !top.hasFilm
                text: "Choose a film stock"
                color: Theme.textCaption
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
            }
            Row {                                      // descriptor pills: film type, ISO
                objectName: "filmCardTags"
                visible: top.hasFilm
                spacing: 4
                Repeater {
                    model: top.hasFilm
                        ? [top.stockInfo.typeLabel].concat(top.stockInfo.iso > 0 ? ["ISO " + top.stockInfo.iso] : [])
                        : []
                    delegate: Rectangle {
                        required property string modelData
                        width: tagText.implicitWidth + 12
                        height: 18
                        radius: height / 2
                        color: Theme.control
                        Text {
                            id: tagText
                            anchors.centerIn: parent
                            text: modelData
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontCaption
                        }
                    }
                }
            }
        }
        FlIcon {
            id: chevron
            name: "caret-right"
            size: 12
            color: Theme.textTertiary
            anchors.right: parent.right
            anchors.rightMargin: 11
            anchors.verticalCenter: parent.verticalCenter
        }
        FlListPopup {
            id: picker
            objectName: "stockPicker"
            rowPrefix: "stock_"
            y: card.height + 4
            currentId: engine.stock
            rows: engine.stockModel.map(s => ({
                id: s.id,
                name: s.name + (s.upgraded ? "  V2" : ""),
                group: s.id === "none" ? "" : (s.groupLabel || ""),
                detail: "",                     // names only: the card shows type, ISO and look
                art: s.id === "none" ? "" : "qrc:/boxart/" + s.id + ".svg"
            }))
            onPicked: (id) => engine.stock = id
        }
    }
    FlFilmSlider {
        controlKey: "profile_strength"
        label: "Strength"
        from: 0; to: 200; neutral: 100
        suffix: "%"
        available: top.hasFilm
        tip: "Sets how strongly the film's look is applied. 100% is the film as designed."
    }
    FlFilmSlider {
        controlKey: "crossover"
        label: "Tonal cast"
        from: 0; to: 200; neutral: 100
        suffix: "%"
        available: top.hasFilm && !engine.currentStockMonochrome
        fromLabel: "None"; toLabel: "Strong"
        tip: "Sets how strongly this film tints its shadows and highlights differently. 100% is the film's own amount."
    }
    FlGroupLabel { text: "Exposure" }
    FlFilmSlider {
        controlKey: "film_exposure_ev"
        label: "Exposure"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true
        suffix: " EV"
        fromLabel: "Darker"; toLabel: "Brighter"
        tip: "Sets how much light reaches the film, in stops."
    }
    // A slide is the positive: over- or underexposure stays on it as a thin or dense slide,
    // unless Auto scan is printing this stock back (slides still on the negative stage).
    Text {
        objectName: "slideExposureNote"
        readonly property real ev: Number(engine.filmControls.film_exposure_ev) || 0
        readonly property bool printedBack: engine.filmControls.scan_auto === true
            && Math.abs(Number(engine.scanAutoBalance.printBackEv) || 0) >= 0.05
        visible: top.hasFilm && engine.currentStockIsSlide && Math.abs(ev) >= 0.05 && !printedBack
        x: 12
        width: parent.width - 24
        text: {
            const a = Math.abs(ev);
            const thirds = Math.round(a * 3);
            let n;
            if (Math.abs(a * 3 - thirds) < 0.02) {
                const whole = Math.floor(thirds / 3), part = ["", "⅓", "⅔"][thirds % 3];
                n = (whole > 0 ? String(whole) : "") + part;
            } else {
                n = a.toFixed(1);
            }
            return "Slide " + n + (a <= 1.0 + 1e-6 ? " stop " : " stops ") + (ev > 0 ? "thin" : "dense");
        }
        color: Theme.textCaption
        font.pixelSize: Theme.fontCaption
    }
    Item {
        width: parent.width
        height: Theme.segmentBarHeight
        FlSegmented {
            objectName: "placementSegmented"
            anchors.left: parent.left
            anchors.right: compareButton.left
            anchors.rightMargin: Theme.barGap
            anchors.verticalCenter: parent.verticalCenter
            stretch: true
            model: ["As shot", "Auto balanced"]
            currentIndex: top.asShot ? 0 : 1
            onActivated: (i) => engine.setFilmControl("exposure_placement", i === 0 ? "as_shot" : "auto_balanced")
            HoverHandler { id: sceneHover }
            FlTip {
                visible: sceneHover.hovered
                text: "Chooses the starting exposure. As shot uses the camera's exposure; Auto balanced picks one suited to this film and scene."
            }
        }
        FlButton {
            id: compareButton
            objectName: "exposureCompareButton"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            kind: "well"
            focusPolicy: Qt.StrongFocus
            text: engine.exposureComparisonPending ? "Rendering..." : "Compare"
            enabled: engine.hasImage && !engine.exposureComparisonPending
            onClicked: engine.requestExposureComparison()
        }
    }
    Row {
        objectName: "exposureComparison"
        width: parent.width
        spacing: 4
        visible: engine.exposureComparisonReady
        Repeater {
            model: 3
            delegate: Button {
                required property int index
                objectName: "exposureComparison" + index
                width: (parent.width - 8) / 3
                height: width * 0.78 + 24
                Accessible.name: "Film exposure " + Number(engine.exposureComparisonValues[index]).toFixed(2) + " EV"
                onClicked: engine.selectExposureComparison(index)
                background: Rectangle { color: Theme.control; radius: 4 }
                contentItem: Column {
                    spacing: 2
                    Image {
                        width: parent.width
                        height: width * 0.78
                        fillMode: Image.PreserveAspectFit
                        source: engine.exposureComparisonReady ? "image://preview/exposure" + index + "?rev=" + engine.exposureComparisonRevision : ""
                        cache: false
                    }
                    Text {
                        width: parent.width
                        text: engine.exposureComparisonReady ? Number(engine.exposureComparisonValues[index]).toFixed(2) + " EV" : ""
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontCaption
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }
    }
    FlGroupLabel { text: "White balance" }
    // Scene light: a shortcut that sets Temperature and Tint. Neutralize is 0 / 0 (the
    // camera's white balance); Keep makes the film see the recorded light against its design
    // light (tungsten on daylight film goes warm). Neither is lit once the sliders are moved.
    Item {
        id: sceneLight
        readonly property var light: engine.shootingLight
        readonly property real temp: Number(engine.filmControls.temp)
        readonly property real tint: Number(engine.filmControls.tint)
        // Always shown; dimmed when there is no recorded light to keep (a TIFF or JPEG)
        // or the film has no design light (No film, black and white).
        readonly property bool available: light.available === true
        readonly property string reason: !engine.hasImage ? ""
            : (engine.imageInfo.inputKind !== "developed_raw"
               ? "Scene light needs a RAW photo, which records the light it was taken in."
               : "Scene light needs a color film.")
        width: parent.width
        height: Theme.segmentBarHeight
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: "Scene light"
            color: sceneLight.available ? Theme.textSecondary : Theme.textTertiary
            font.pixelSize: Theme.fontLabel
        }
        FlSegmented {
            objectName: "sceneLightSegmented"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.6
            stretch: true
            enabled: sceneLight.available
            opacity: enabled ? 1.0 : 0.4
            model: ["Neutralize", "Keep"]
            currentIndex: !sceneLight.available ? -1
                : sceneLight.temp === 0 && sceneLight.tint === 0 ? 0
                : (sceneLight.light.available === true && sceneLight.temp === sceneLight.light.temp
                   && sceneLight.tint === sceneLight.light.tint ? 1 : -1)
            onActivated: (i) => engine.setSceneLight(i === 1 ? "keep" : "neutralize")
        }
        HoverHandler { id: sceneLightHover }
        FlTip {
            visible: sceneLightHover.hovered
            text: sceneLight.available || sceneLight.reason.length === 0
                ? "Keep the color of the light the photo was taken in, such as the warmth of indoor bulbs, or neutralize it so colors look as they would in daylight."
                : sceneLight.reason
        }
    }
    FlFilmSlider {
        controlKey: "temp"; label: "Temperature"
        from: -100; to: 100; bipolar: true
        fromLabel: "Cool"; toLabel: "Warm"
        tip: "Sets the color of the light reaching the film, from cooler to warmer."
    }
    FlFilmSlider {
        controlKey: "tint"; label: "Tint"
        from: -100; to: 100; bipolar: true
        fromLabel: "Green"; toLabel: "Magenta"
        tip: "Corrects a green or magenta cast in the light reaching the film."
    }
}
