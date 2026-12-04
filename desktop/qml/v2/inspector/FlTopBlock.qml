import QtQuick
import QtQuick.Controls
import DFEE

// The inspector's fixed top block (layout C): the film, then what the film sees -
// Exposure, Temperature, Tint and Light character. Always visible, never collapsed:
// these act before the film stage, so they change how the stock responds.
Column {
    id: top
    readonly property var stockInfo: {
        const m = engine.stockModel;
        for (let i = 0; i < m.length; ++i) if (m[i].id === engine.stock) return m[i];
        return { id: "none", name: "None", typeLabel: "", iso: 0, blurb: "" };
    }
    readonly property bool hasFilm: stockInfo.id !== "none"
    readonly property bool asShot: engine.filmControls.exposure_placement === "as_shot"
    spacing: 14

    Rectangle {
        id: card
        objectName: "filmCard"
        width: parent.width
        height: 60
        radius: Theme.radiusCard
        color: cardHover.hovered ? "#303033" : Theme.card
        border.width: 1
        border.color: "#0dffffff"
        HoverHandler { id: cardHover }
        FlTip { visible: cardHover.hovered && !picker.visible && (top.stockInfo.blurb || "").length > 0; text: top.stockInfo.blurb || "" }
        MouseArea { anchors.fill: parent; onClicked: picker.visible ? picker.close() : picker.open() }
        Rectangle {
            id: art
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            width: 40
            height: 40
            radius: 5
            color: Theme.inset
            clip: true
            Image {
                anchors.fill: parent
                visible: top.hasFilm
                source: top.hasFilm ? "qrc:/boxart/" + top.stockInfo.id + ".svg" : ""
                sourceSize: Qt.size(80, 80)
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
            anchors.leftMargin: 12
            anchors.right: chevron.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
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
                text: top.hasFilm
                    ? top.stockInfo.typeLabel + (top.stockInfo.iso > 0 ? " · ISO " + top.stockInfo.iso : "")
                    : "Choose a film stock"
                color: Theme.textCaption
                font.pixelSize: Theme.fontCaption
                elide: Text.ElideRight
            }
        }
        FlIcon {
            id: chevron
            name: "caret-right"
            size: 12
            color: Theme.textTertiary
            anchors.right: parent.right
            anchors.rightMargin: 12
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
        tip: "Master strength of this stock's authored tone curve. At 100, you get the stock's intended baseline; lower softens its toe, midtones, and shoulder together, while higher reinforces them within that stock's safe limits."
    }
    FlFilmSlider {
        controlKey: "film_exposure_ev"
        label: "Exposure"
        from: -3; to: 3; stepSize: 0.05; decimals: 2; bipolar: true
        suffix: " EV"
        fromLabel: "Darker"; toLabel: "Brighter"
        tip: "Film exposure (in stops) reaching the film before its tone and color response, like rating the stock faster or slower. Contrast, color and crossover move with it as on a real negative."
    }
    Item {
        width: parent.width
        height: Theme.segmentHeight + 4
        FlSegmented {
            objectName: "placementSegmented"
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            model: ["As shot", "Auto balanced"]
            currentIndex: top.asShot ? 0 : 1
            onActivated: (i) => engine.setFilmControl("exposure_placement", i === 0 ? "as_shot" : "auto_balanced")
            HoverHandler { id: sceneHover }
            FlTip {
                visible: sceneHover.hovered
                text: "Scene. Auto balanced sets a stock-aware starting exposure for the scene. As shot preserves the RAW's own exposure placement before the film response."
            }
        }
        FlButton {
            objectName: "exposureCompareButton"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            kind: "text"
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
    FlFilmSlider {
        controlKey: "temp"; label: "Temperature"
        from: -100; to: 100; bipolar: true
        fromLabel: "Cool"; toLabel: "Warm"
        tip: "The color of the light the film sees. The stock's color response, crossover and halation all react to it."
    }
    FlFilmSlider {
        controlKey: "tint"; label: "Tint"
        from: -100; to: 100; bipolar: true
        fromLabel: "Green"; toLabel: "Magenta"
    }
    FlFilmSlider {
        readonly property bool lightKnown: engine.imageInfo.sceneLightKelvin !== undefined
        controlKey: "light_character"
        label: "Light character"
        from: 0; to: 100; stepSize: 1; decimals: 0
        fromLabel: "Lab neutral"; toLabel: "As the film saw it"
        available: lightKnown
        tip: lightKnown
            ? "How much of the shooting light's color the film keeps (shot under about "
              + engine.imageInfo.sceneLightKelvin + " K), from the RAW's recorded white balance. 0 matches a lab-neutral scan."
            : "Needs the RAW's recorded white balance."
    }
}
