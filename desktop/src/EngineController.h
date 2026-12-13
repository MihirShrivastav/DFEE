#pragma once

#include <QObject>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QImage>
#include <QHash>
#include <QPointF>

#include <optional>
#include <QSet>
#include <QVariant>
#include <QVariantMap>

#include "PrintControls.h"
#include <QVariantList>
#include <QVector>
#include <memory>
#include <array>
#include <atomic>

#include "dfee/bridge_types.hpp"
#include "dfee/session.hpp"
#include <memory>
#include "PreviewScheduling.h"
#include <QElapsedTimer>
#include "EditStore.h"
#include "ExportNaming.h"

namespace dfee { class EngineSession; }
class ExportPrefs;
class PreviewImageProvider;
class LookPreviewProvider;
class RenderWorker;

class EngineController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList stockNames READ stockNames NOTIFY stocksChanged)
    // Category-grouped stock list for the picker: rows of {id, name, type, typeLabel},
    // ordered None -> color negative -> color reversal -> monochrome.
    Q_PROPERTY(QVariantList stockModel READ stockModel NOTIFY stocksChanged)
    Q_PROPERTY(QStringList printStockNames READ printStockNames NOTIFY stocksChanged)
    Q_PROPERTY(QString stock READ stock WRITE setStock NOTIFY stockChanged)
    Q_PROPERTY(double filmExposure READ filmExposure WRITE setFilmExposure NOTIFY paramsChanged)
    Q_PROPERTY(double shadowLift READ shadowLift WRITE setShadowLift NOTIFY paramsChanged)
    Q_PROPERTY(QVariantMap filmControls READ filmControls NOTIFY filmControlsChanged)
    // Spot removal: the open photo's spots (normalised source coordinates), the mode
    // each one used in the last preview, and the Visualize Spots view (never saved).
    Q_PROPERTY(QVariantList spots READ spots NOTIFY filmControlsChanged)
    Q_PROPERTY(QStringList spotModes READ spotModes NOTIFY spotModesChanged)
    Q_PROPERTY(bool visualizeSpots READ visualizeSpots WRITE setVisualizeSpots NOTIFY visualizeSpotsChanged)
    Q_PROPERTY(double visualizeSpotsThreshold READ visualizeSpotsThreshold WRITE setVisualizeSpotsThreshold NOTIFY visualizeSpotsChanged)
    // Undo/Redo inside the spot tool's session, and Find dust running on the engine.
    Q_PROPERTY(bool canUndoSpot READ canUndoSpot NOTIFY spotSessionChanged)
    Q_PROPERTY(bool canRedoSpot READ canRedoSpot NOTIFY spotSessionChanged)
    Q_PROPERTY(bool findingDust READ findingDust NOTIFY spotSessionChanged)
    Q_PROPERTY(bool grainResolving READ grainResolving NOTIFY grainResolvingChanged)
    Q_PROPERTY(bool currentStockMonochrome READ currentStockMonochrome NOTIFY stockChanged)
    // Print films print from colour negatives only (catalog group "negative"; "none" is not).
    Q_PROPERTY(bool currentStockIsNegative READ currentStockIsNegative NOTIFY stockChanged)
    // Slides (colour reversal): the film is the positive, so Exposure shows on it.
    Q_PROPERTY(bool currentStockIsSlide READ currentStockIsSlide NOTIFY stockChanged)
    // The chosen print stock's pipeline ("print_density_v1", "print_v2" or "") and its
    // default timing {print_density, print_light_c/m/y}, which the timing sliders reset to.
    Q_PROPERTY(QString printPipeline READ printPipeline NOTIFY filmControlsChanged)
    Q_PROPERTY(QVariantMap printDefaultTiming READ printDefaultTiming NOTIFY filmControlsChanged)
    Q_PROPERTY(QString lastExportPath READ lastExportPath NOTIFY lastExportPathChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportingChanged)
    Q_PROPERTY(bool lightroomRoundTrip READ lightroomRoundTrip NOTIFY lightroomRoundTripChanged)
    Q_PROPERTY(bool hasImage READ hasImage NOTIFY hasImageChanged)
    // The photo the user asked for most recently (an open still queued behind a busy
    // worker counts), as a local path with forward slashes. Drives filmstrip
    // highlighting and previous/next navigation.
    Q_PROPERTY(QString currentFile READ currentFile NOTIFY currentFileChanged)
    // Camera / capture details of the open photo (camera, lens, iso, shutter, aperture,
    // focal, width, height, inputKind, developerProfile); empty until decoded.
    Q_PROPERTY(QVariantMap imageInfo READ imageInfo NOTIFY imageInfoChanged)
    // Scene light "Keep": {available, temp, tint, kelvin} for this photo and film.
    Q_PROPERTY(QVariantMap shootingLight READ shootingLight NOTIFY shootingLightChanged)
    // Auto scan's grey balance for the last preview, in Scan color units:
    // {measured, warmth, tint, black, white, printBackEv}. The Scan color pad marks the
    // balance; the Black point / White point sliders mark the levels.
    Q_PROPERTY(QVariantMap scanAutoBalance READ scanAutoBalance NOTIFY scanAutoBalanceChanged)
    Q_PROPERTY(bool hasBefore READ hasBefore NOTIFY beforeChanged)
    Q_PROPERTY(int beforeRevision READ beforeRevision NOTIFY beforeChanged)
    Q_PROPERTY(int previewRevision READ previewRevision NOTIFY previewChanged)
    Q_PROPERTY(bool exposureComparisonReady READ exposureComparisonReady NOTIFY exposureComparisonChanged)
    Q_PROPERTY(bool exposureComparisonPending READ exposureComparisonPending NOTIFY exposureComparisonChanged)
    Q_PROPERTY(int exposureComparisonRevision READ exposureComparisonRevision NOTIFY exposureComparisonChanged)
    Q_PROPERTY(QVariantList exposureComparisonValues READ exposureComparisonValues NOTIFY exposureComparisonChanged)
    Q_PROPERTY(bool colorPickerActive READ colorPickerActive NOTIFY colorPickerChanged)
    Q_PROPERTY(int previewDetailMaxEdge READ previewDetailMaxEdge NOTIFY previewDetailChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    // 256-bin per-channel histogram of the current preview (raw counts).
    Q_PROPERTY(QVariantList histogramR READ histogramR NOTIFY histogramChanged)
    Q_PROPERTY(QVariantList histogramG READ histogramG NOTIFY histogramChanged)
    Q_PROPERTY(QVariantList histogramB READ histogramB NOTIFY histogramChanged)
    Q_PROPERTY(QVariantList vectorscope READ vectorscope NOTIFY histogramChanged)
    // Edit history (newest-first list of {label}), the current step's row in that
    // list, and undo/redo availability. In-memory, reseeded per opened image.
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
    Q_PROPERTY(int historyIndex READ historyIndex NOTIFY historyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    // Saved presets on disk (Documents/Film Lab/Presets) as {id, name, group}.
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
    // User group names (first-level subdirectories), sorted.
    Q_PROPERTY(QStringList presetGroups READ presetGroups NOTIFY presetsChanged)
    // Per-group "has edits" flags for the v2 inspector's section dots:
    // {film, exposure, tone, color, grain_light, print, fine_tune, + v1 group names} -> bool.
    Q_PROPERTY(QVariantMap editedGroups READ editedGroups NOTIFY filmControlsChanged)
    Q_PROPERTY(bool hasCopiedLook READ hasCopiedLook NOTIFY copiedLookChanged)
    Q_PROPERTY(QString copiedLookLabel READ copiedLookLabel NOTIFY copiedLookChanged)
    // Films tiles: stock id -> epoch of its ready tile image (image://look/<id>?e=<epoch>);
    // lookEpoch changes with every adjustment; pending = queued + in flight.
    Q_PROPERTY(QVariantMap lookTiles READ lookTiles NOTIFY lookTilesChanged)
    Q_PROPERTY(int lookEpoch READ lookEpoch NOTIFY lookTilesChanged)
    Q_PROPERTY(int lookTilesPending READ lookTilesPending NOTIFY lookTilesChanged)
    // A film shown on the canvas while hovering its tile: changes only the preview
    // request — no history, no catalog write — until it is applied with setStock.
    Q_PROPERTY(QString peekStock READ peekStock NOTIFY peekChanged)
    // Develop Looks: [{id, name, shortName}] in menu order; the current one, or "custom".
    Q_PROPERTY(QVariantList developLooks READ developLooksModel CONSTANT)
    Q_PROPERTY(QString developLook READ developLook NOTIFY filmControlsChanged)
    // True when the photo uses a control retired from the main panel (Earlier adjustments).
    Q_PROPERTY(bool hasLegacyEdits READ hasLegacyEdits NOTIFY filmControlsChanged)
    // While true (the Develop tab is showing), Look thumbnails render as tiles
    // "look:<id>" next to the Films tiles.
    Q_PROPERTY(bool developLookTilesWanted READ developLookTilesWanted WRITE setDevelopLookTilesWanted NOTIFY lookTilesChanged)

public:
    // provider must be non-null; it must outlive EngineController (the
    // QQmlApplicationEngine that takes ownership is destroyed after main()
    // returns, which is after the controller's dtor).
    explicit EngineController(PreviewImageProvider* provider,
                              EditStore* store,
                              QObject* parent = nullptr);
    ~EngineController() override;

    QStringList stockNames() const { return stockNames_; }
    QVariantList stockModel() const { return stockModel_; }
    QStringList printStockNames() const { return printStockNames_; }
    QString stock() const { return stockId_; }
    void setStock(const QString& id);

    double filmExposure() const { return filmExposure_; }
    void setFilmExposure(double v);
    double shadowLift() const { return shadowLift_; }
    void setShadowLift(double v);
    QVariantMap filmControls() const { return filmControls_; }
    bool grainResolving() const { return grainResolving_; }
    bool currentStockMonochrome() const;
    bool currentStockIsNegative() const;
    bool currentStockIsSlide() const { return reversalStocks_.value(stockId_, false); }
    QString printPipeline() const;
    QVariantMap printDefaultTiming() const;
    QVariantMap shootingLight() const;
    QVariantMap scanAutoBalance() const { return scanAutoBalance_; }
    void setExportPrefs(ExportPrefs* prefs) { exportPrefs_ = prefs; }
    QString lastExportPath() const { return lastExportPath_; }
    bool exporting() const { return exporting_; }
    bool lightroomRoundTrip() const { return lightroomRoundTrip_; }

    Q_INVOKABLE QString stockIdAt(int i) const {
        return (i >= 0 && i < stockIds_.size()) ? stockIds_.at(i) : QString("none");
    }
    Q_INVOKABLE QString printStockIdAt(int i) const {
        return (i >= 0 && i < printStockIds_.size()) ? printStockIds_.at(i) : QString("none");
    }

    Q_INVOKABLE void openFile(const QUrl& url);
    // The photo the user is likely to open next (QML: the neighbour in the browsing
    // direction). Decoded ahead of time once the worker is idle (fix 6b).
    Q_INVOKABLE void setPrefetchHint(const QUrl& url);
    Q_INVOKABLE void setPreviewDetail(int maxEdge);
    Q_INVOKABLE void requestExposureComparison();
    Q_INVOKABLE void selectExposureComparison(int index);
    Q_INVOKABLE void setColorPickerActive(bool active);
    Q_INVOKABLE void pickColorFamily(double x, double y);
    Q_INVOKABLE void exportImage();
    // Where the next export of the open photo goes:
    // {path, fileName, folder, exists, skip, replaces}. Empty map without a photo.
    Q_INVOKABLE QVariantMap exportTarget() const;
    // Opens Explorer with the last exported file selected.
    Q_INVOKABLE void showLastExport() const;

    // Copy look / Paste look (Lightroom's Copy/Paste Settings without crop): the film
    // and every look control; crop, straighten, rotation and flips stay with each
    // photo. The copied look is remembered between launches. The *Of/*To/*From forms
    // act on any photo: the open one as usual, any other straight in the catalog as
    // one history step (no render).
    bool hasCopiedLook() const { return !copiedLook_.isEmpty(); }
    QString copiedLookLabel() const;
    Q_INVOKABLE void copyLook();
    Q_INVOKABLE void copyLookFrom(const QString& photoPath);
    Q_INVOKABLE void pasteLook();
    Q_INVOKABLE void pasteLookTo(const QString& photoPath);
    Q_INVOKABLE void resetEditsOf(const QString& photoPath);
    Q_INVOKABLE void showInExplorer(const QString& photoPath) const;
    Q_INVOKABLE void setFilmControl(const QString& key, const QVariant& value);
    Q_INVOKABLE bool setFilmCharacterEdit(const QVariantMap& edit);
    Q_INVOKABLE bool setFilmCharacterEditScoped(const QVariantMap& edit, const QString& scope);
    // One history step; keeps the user's own Film exposure trim (see DevelopLooks.h).
    Q_INVOKABLE void applyDevelopLook(const QString& id);
    // Sets Temperature / Tint so the film sees neutral light (0, 0) or the shooting light.
    Q_INVOKABLE void setSceneLight(const QString& choice);   // "neutralize" | "keep"
    QVariantList developLooksModel() const;
    QString developLook() const;
    bool hasLegacyEdits() const;
    bool developLookTilesWanted() const { return developTilesWanted_; }
    void setDevelopLookTilesWanted(bool wanted);
    Q_INVOKABLE void setAutoGrain(bool enabled);
    // Reset every edit — film stock, exposure placement and all develop
    // controls — back to the just-opened baseline for the current image.
    Q_INVOKABLE void resetAllEdits();
    // Restore a named editing group from the same defaults used by Reset All.
    Q_INVOKABLE void resetControlGroup(const QString& group);
    QVariantMap editedGroups() const;
    // Set one color-grading zone's hue (degrees) and saturation (0..100) as a single
    // history step; zone is shadow, midtone, highlight or global.
    Q_INVOKABLE void setGradeColor(const QString& zone, double hue, double sat);
    // Geometry (Phase 1). setCrop takes a normalized rect on the
    // flipped/rotated/straightened image; rotateQuadrant advances the 90-degree
    // orientation; resetGeometry clears crop/straighten/rotate/flip only.
    Q_INVOKABLE void setCrop(double x, double y, double w, double h);
    Q_INVOKABLE void rotateQuadrant(int steps);
    Q_INVOKABLE void resetGeometry();

    // Spot removal. Coordinates are normalised to the source photo (before crop and
    // rotation); radius is a fraction of its long edge.
    QVariantList spots() const { return filmControls_.value(QStringLiteral("spots")).toList(); }
    QStringList spotModes() const { return spotModes_; }
    bool visualizeSpots() const { return visualizeSpots_; }
    void setVisualizeSpots(bool on);
    double visualizeSpotsThreshold() const { return visualizeSpotsThreshold_; }
    void setVisualizeSpotsThreshold(double threshold);
    // Spot removal works in a session: edits show at once but stay out of History;
    // Done records one "Spot removal" step, Cancel puts the spots back as they were.
    // undoSpotEdit steps back one edit inside the session.
    Q_INVOKABLE void beginSpotSession();
    Q_INVOKABLE void commitSpotSession();
    Q_INVOKABLE void cancelSpotSession();
    Q_INVOKABLE bool undoSpotEdit();
    Q_INVOKABLE bool redoSpotEdit();
    bool canUndoSpot() const { return spotSession_.active && !spotSession_.undo.isEmpty(); }
    bool canRedoSpot() const { return spotSession_.active && !spotSession_.redo.isEmpty(); }
    bool findingDust() const { return findingDust_; }
    // Adds a spot where the user clicked; `radius` is how far to look. The engine
    // snaps it to the speck it finds there and picks a source patch.
    Q_INVOKABLE QString addSpot(double x, double y, double radius, const QString& mode = QStringLiteral("auto"),
                                double feather = 0.5, double opacity = 1.0);
    // Adds a brushed stroke through `points` ({x, y}, normalised source); healed from
    // one source the engine chooses. Returns its id.
    Q_INVOKABLE QString addStroke(const QVariantList& points, double radius, const QString& mode = QStringLiteral("auto"),
                                  double feather = 0.5, double opacity = 1.0);
    // Finds dust across the photo and adds it as spots, as one undo step.
    // `sensitivity` 0..1: higher finds fainter dust.
    Q_INVOKABLE void findDust(double sensitivity = 0.5);
    // Asks the engine for the next-best source for this spot ("/").
    Q_INVOKABLE void nextSpotSource(const QString& id);
    // fields: x, y, radius, mode, source_dx, source_dy, feather, opacity; "commit": false
    // renders without recording (during a drag), true or absent records one step.
    Q_INVOKABLE void updateSpot(const QString& id, const QVariantMap& fields);
    Q_INVOKABLE void removeSpot(const QString& id);
    Q_INVOKABLE void clearSpots();
    // Replaces the spots of the given photos with this photo's; returns photos updated.
    Q_INVOKABLE int syncSpotsTo(const QStringList& photoPaths);
    Q_INVOKABLE QPointF sourceToView(double x, double y) const;
    Q_INVOKABLE QPointF viewToSource(double x, double y) const;
    Q_INVOKABLE double sourceLongEdgeToViewWidth(double radius) const;
    void beginLightroomRoundTrip(const QString& tiffPath);

    bool hasImage() const { return hasImage_; }
    QString currentFile() const { return dirtyIsOpen_ ? pendingFile_ : currentFile_; }
    QVariantMap imageInfo() const { return imageInfo_; }
    // The export size for the current photo, as cropped and rotated, under the export
    // preferences: {width, height, effectiveDpi, limited}. Empty before a photo decodes.
    Q_INVOKABLE QVariantMap exportSizePreview() const;
    // Persist the current photo's edits now (photo switch, export, quit).
    Q_INVOKABLE void flushEdits();
    Q_INVOKABLE void onImageInfo(const QVariantMap& info);
    bool hasBefore() const { return hasBefore_; }
    int beforeRevision() const { return beforeRevision_; }
    int previewRevision() const { return previewRevision_; }
    bool exposureComparisonReady() const { return exposureComparisonReady_; }
    bool exposureComparisonPending() const { return exposureComparisonPending_; }
    int exposureComparisonRevision() const { return exposureComparisonRevision_; }
    QVariantList exposureComparisonValues() const { return exposureComparisonValues_; }
    bool colorPickerActive() const { return colorPickerActive_; }
    void onExposureComparisonReady(const std::array<QImage, 3>& images, const QVariantList& values,
                                   const QString& file, const QString& stock, const QVariantMap& controls,
                                   quint64 epoch);
    int previewDetailMaxEdge() const { return previewDetailMaxEdge_; }
    QString status() const { return status_; }
    QVariantList histogramR() const { return histogramR_; }
    QVariantList histogramG() const { return histogramG_; }
    QVariantList histogramB() const { return histogramB_; }
    QVariantList vectorscope() const { return vectorscope_; }

    QVariantList history() const;
    int historyIndex() const { return history_.isEmpty() ? -1 : (int(history_.size()) - 1 - historyIndex_); }
    bool canUndo() const { return historyIndex_ > 0; }
    bool canRedo() const { return historyIndex_ >= 0 && historyIndex_ < int(history_.size()) - 1; }
    QVariantList presets() const { return presets_; }
    QVariantMap lookTiles() const;
    int lookEpoch() const { return static_cast<int>(lookEpoch_); }
    int lookTilesPending() const { return int(tileQueue_.size()) + (tileInFlight_.isEmpty() ? 0 : 1); }
    void setLookProvider(LookPreviewProvider* provider) { lookProvider_ = provider; }
    QString peekStock() const { return peekStock_; }
    Q_INVOKABLE void beginPeek(const QString& stockId);
    Q_INVOKABLE void endPeek();
    // The tiles the tray shows right now (visible group, in order). Empty stops tiles.
    Q_INVOKABLE void requestLookTiles(const QStringList& stockIds);
    Q_INVOKABLE void onLookProxyReady(const QString& stockId, qulonglong epoch, const QImage& image);
    QStringList presetGroups() const { return presetGroups_; }

    // Edit history navigation. jumpToHistory takes a display row (0 = newest).
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void jumpToHistory(int displayRow);

    // Presets. A recipe is stock + look controls (geometry excluded). savePreset
    // writes the current recipe into an optional group (subdirectory); a preset id
    // is its path relative to the presets root without extension ("group/name" or
    // just "name"). applyPreset / deletePreset act on that id. Returns false on
    // I/O failure. createGroup makes an (empty) group; presetExists tests a target.
    Q_INVOKABLE bool savePreset(const QString& name, const QString& group = QString());
    Q_INVOKABLE void applyPreset(const QString& id);
    Q_INVOKABLE bool deletePreset(const QString& id);
    Q_INVOKABLE bool createGroup(const QString& name);
    Q_INVOKABLE bool presetExists(const QString& name, const QString& group) const;
    Q_INVOKABLE void refreshPresets();
    // Management. editPreset renames and/or moves a preset (newGroup "" = ungrouped),
    // rewriting the file's name/group and tidying an emptied source group.
    // renameGroup / deleteGroup act on a group directory (deleteGroup removes its
    // presets too). All return false on failure (e.g. a name collision).
    Q_INVOKABLE bool editPreset(const QString& id, const QString& newName, const QString& newGroup);
    Q_INVOKABLE bool renameGroup(const QString& oldName, const QString& newName);
    Q_INVOKABLE bool deleteGroup(const QString& name);

    // Called by RenderWorker (via QueuedConnection) to update GUI-thread state.
    bool isCurrentPreviewRevision(quint64 revision) const {
        return revision == requestedPreviewRevision_.load(std::memory_order_relaxed);
    }
    // A finished preview may be shown if it belongs to the current photo and is newer
    // than the frame on screen (DFEE_RESEARCH_PUBLISH_INTERMEDIATE=0: only the latest).
    bool shouldPublishPreview(quint64 revision) const {
        if (!publishIntermediate_) return isCurrentPreviewRevision(revision);
        return preview_scheduling::shouldPublish(
            revision, photoFirstRevision_.load(std::memory_order_relaxed), shownPreviewRevision_);
    }
    bool isCurrentOpenRevision(quint64 revision) const {
        return revision == requestedOpenRevision_.load(std::memory_order_relaxed);
    }
    Q_INVOKABLE void onPreviewReady(quint64 revision);
    Q_INVOKABLE void onScanAutoBalance(const QVariantMap& balance);
    Q_INVOKABLE void onSpotModes(const QStringList& modes);
    Q_INVOKABLE void onSpotSourceSuggested(const QString& file, const QString& id, const QVariantMap& result);
    Q_INVOKABLE void onDustFound(const QString& file, const QVariantList& spots, const QString& error);
    Q_INVOKABLE void onBeforeReady(bool ok);
    Q_INVOKABLE void onHistogram(
        const QVariantList& r, const QVariantList& g, const QVariantList& b, const QVariantList& scope);
    Q_INVOKABLE void onRenderFailed(const QString& msg);
    // The file could not be opened at all: drop it (and the previous image) so edits
    // cannot re-trigger it, and show the reason.
    Q_INVOKABLE void onOpenFailed(const QString& msg);
    Q_INVOKABLE void onWorkerBusyChanged(bool busy);
    Q_INVOKABLE void onExportDone(const QString& msg);
    Q_INVOKABLE void onAutoGrainResolved(bool ok, double strength, double size,
                                         double roughness, const QString& error);

signals:
    void stocksChanged();
    void stockChanged();
    void shootingLightChanged();
    void scanAutoBalanceChanged();
    void spotModesChanged();
    void visualizeSpotsChanged();
    void spotSessionChanged();
    void paramsChanged();
    void filmControlsChanged();
    void grainResolvingChanged();
    void lastExportPathChanged();
    void exportingChanged();
    void lightroomRoundTripChanged();
    void hasImageChanged();
    void currentFileChanged();
    void imageInfoChanged();
    void previewChanged();
    void exposureComparisonChanged();
    void colorPickerChanged();
    void colorFamilyPicked(int index);
    void previewDetailChanged();
    void beforeChanged();
    void statusChanged();
    void histogramChanged();
    void historyChanged();
    void copiedLookChanged();
    void presetsChanged();
    void lookTilesChanged();
    void peekChanged();

private:
    // Factory for the default film-control values — the single source of truth
    // shared by the constructor and resetAllEdits().
    static QVariantMap defaultFilmControls();
    void loadStocks();
    void scheduleRender(bool fastGeometry = false);
    void dispatchScheduledRender();
    [[nodiscard]] dfee::NativePreviewRenderRequest buildPreviewRequest() const;
    // The same request for another set of controls (a Look thumbnail).
    [[nodiscard]] dfee::NativePreviewRenderRequest buildPreviewRequestFrom(const QVariantMap& controls) const;
    [[nodiscard]] dfee::NativeExportRequest buildExportRequest() const;
    bool updateNumericFilmControl(const QString& key, double value);

    // ── Edit history ────────────────────────────────────────────────────
    struct HistoryEntry {
        QString label;         // human-readable ("Contrast +8")
        QString coalesceKey;   // consecutive edits with the same non-empty key merge
        QString stock;         // full snapshot: stock + all controls
        QVariantMap controls;
    };
    // Record the current {stock, controls} as a new step (or merge into the last
    // step when coalesceKey matches). No-op before an image is open.
    void recordHistory(const QString& label, const QString& coalesceKey = QString());
    // Replace history with a single baseline step for a freshly opened image.
    void seedHistory(const QString& label);
    // Restore the snapshot at an internal index (0 = baseline) without recording.
    void restoreHistory(int internalIndex);
    // Per-photo memory. loadEditsFor replaces the whole edit state (stock, controls,
    // history) with the photo's stored record, or with defaults if it has none.
    void loadEditsFor(const QString& file);
    void saveEditsFor(const QString& file);
    void markEditsDirty();
    bool isEdited() const;
    static QVariantMap sparseControls(const QVariantMap& controls);
    static QVariantMap mergeOnDefaults(const QVariantMap& sparse);
    static bool sameControls(const QVariantMap& a, const QVariantMap& b);
    static QString friendlyLabel(const QString& key);   // control key -> display name
    // Crop, rotation and spots belong to one photo: looks, presets and Paste skip them.
    static bool isPerPhotoKey(const QString& key);
    void setSpots(const QVariantList& spots, bool record, const QString& coalesceKey = QString());

    // ── Presets ─────────────────────────────────────────────────────────
    QString presetsDir() const;                          // ensures the dir exists
    QVariantMap captureRecipe() const;                   // {stock, controls (look-only)}
    void applyRecipe(const QVariantMap& recipe, const QString& label);
    void tidyGroupDir(const QString& group);             // remove a now-empty group folder

    QVector<HistoryEntry> history_;
    int historyIndex_ = -1;      // current step within history_ (internal, 0 = oldest)
    bool pendingSeed_ = false;   // seed a baseline step on the next preview-ready
    QVariantList presets_;
    QStringList presetGroups_;

    std::unique_ptr<dfee::EngineSession> session_;
    QStringList stockNames_;
    QStringList stockIds_;
    QVariantList stockModel_;
    QStringList printStockNames_;
    QStringList printStockIds_;
    QHash<QString, PrintStockInfo> printStocks_;
    QHash<QString, bool> monochromeStocks_;
    QHash<QString, bool> reversalStocks_;          // slide films: Looks use their exposure offsets
    QHash<QString, double> designIlluminants_;   // stock id -> design light, kelvin
    QHash<QString, double> greenLightRejection_; // stock id -> fourth-layer green rejection, 0..1
    QVariantMap scanAutoBalance_{{QStringLiteral("measured"), false}};
    QStringList spotModes_;
    struct SpotSession {
        bool active = false;
        QVariantList start;                    // spots when the session began
        QList<QVariantList> undo;              // spots before each edit
        QList<QVariantList> redo;              // spots before each undo, newest last
        std::optional<QVariantList> gesture;   // spots before an uncommitted drag
        QHash<QString, QList<QPointF>> tried;  // sources shown per spot, for "/"
    } spotSession_;
    void requestSpotSource(const QVariantMap& spot, bool snap);
    bool visualizeSpots_ = false;
    bool findingDust_ = false;
    double visualizeSpotsThreshold_ = 0.5;
    QString stockId_ = "none";

    PreviewImageProvider* provider_ = nullptr;
    RenderWorker* worker_ = nullptr;
    QThread workerThread_;

    QString currentFile_;
    bool hasImage_ = false;
    bool hasBefore_ = false;
    int beforeRevision_ = 0;
    int previewRevision_ = 0;
    std::atomic<quint64> requestedPreviewRevision_{0};
    std::atomic<quint64> requestedOpenRevision_{0};
    std::atomic<quint64> photoFirstRevision_{0};   // first preview revision of the current photo
    quint64 shownPreviewRevision_ = 0;             // revision of the frame on screen (GUI thread)
    bool publishIntermediate_ = true;
    bool throttlePreviews_ = true;
    bool holdTilesWhileEditing_ = true;
    bool cancelOpens_ = true;  // cancel an open the user has already left (DFEE_RESEARCH_CANCEL_OPEN)
    // Fix 6b: decode the likely next photo while the user looks at this one
    // (DFEE_RESEARCH_PREFETCH_NEXT). Lowest priority: after renders and film tiles,
    // after a quiet period, and cancelled by any request that needs the worker.
    void maybeSchedulePrefetch();
    void startPrefetch();
    void cancelPrefetchUnless(const QString& keep);
    void onPrefetchBuilt(const QString& file, const std::shared_ptr<dfee::EngineSession::PrefetchBuild>& build,
                         qint64 ms);
    void postOpenToWorker();
    void stopPrefetchThread();
    bool prefetchNext_ = true;
    bool prefetchRunning_ = false;  // a build is on the prefetch thread (GUI-thread state)
    bool deferredOpen_ = false;     // the open of currentFile_ waits for its running build
    int prefetchThreads_ = 1;       // core budget of a build (DFEE_PREFETCH_THREADS)
    QString prefetchHint_;
    QString prefetchInFlight_;
    QString prefetchAttempted_;   // "<current>\n<hint>" already prefetched (or failed) once
    QTimer prefetchTimer_;
    QThread prefetchThread_;      // low priority; builds only, never touches session state
    QObject prefetchContext_;     // lives on prefetchThread_; target of queued builds
    QElapsedTimer lastEditClock_;                  // since the last edit; holds the film tiles
    QTimer tileHoldTimer_;
    bool exposureComparisonReady_ = false;
    bool exposureComparisonPending_ = false;
    int exposureComparisonRevision_ = 0;
    QVariantList exposureComparisonValues_;
    quint64 exposureComparisonEpoch_ = 0;
    bool colorPickerActive_ = false;
    int previewDetailMaxEdge_ = 1024;
    QString status_;
    QVariantList histogramR_;
    QVariantList histogramG_;
    QVariantList histogramB_;
    QVariantList vectorscope_;

    // Film parameters — declared now, wired in Task 4.
    double filmExposure_ = 0.0;
    double shadowLift_ = 0.0;
    QVariantMap filmControls_;
    QVariantMap copiedLook_;      // {stock, controls (every look key)}; empty = nothing copied
    void setCopiedLook(const QVariantMap& look);
    bool isOpenPhoto(const QString& photoPath) const;
    // A photo other than the open one: append one history step leading to
    // (stock, controls) and save it, seeding the record's history if it has none.
    void writeStepToStore(const QString& photoPath, const QString& stock,
                          const QVariantMap& controls, const QString& label);
    bool grainResolving_ = false;
    ExportNaming::Tokens exportTokens() const;
    ExportPrefs* exportPrefs_ = nullptr;
    QString lastExportPath_;
    QString pendingExportPath_;   // where the export in flight writes (standalone)
    bool exporting_ = false;
    bool lightroomRoundTrip_ = false;
    EditStore* store_ = nullptr;          // not owned; null disables memory
    QTimer saveTimer_;                    // debounced store write after an edit
    QString grainRequestFile_;            // photo an Auto-grain request was made for
    QVariantMap imageInfo_;

    // Coalescing state (read/written only on GUI thread).
    // dirty_ = a deferred op is pending while the worker is busy.
    // dirtyIsOpen_ = the pending op is an openAndRender (not just a re-render).
    // pendingFile_ = the file for the pending open (latches the latest openFile call).
    bool workerBusy_ = false;
    bool dirty_ = false;
    bool dirtyIsOpen_ = false;
    bool dirtyFastGeometry_ = false;
    QString pendingFile_;
    // Slider controls can emit many intermediate values per second. Retain only
    // the latest immutable request after a short quiet period so the native
    // worker spends its time rendering useful previews rather than stale ones.
    QTimer previewDebounceTimer_;
    void bumpLookEpoch();            // adjustments changed: tiles stale, re-queue
    void resetLookTiles();           // a new photo: drop every tile
    void rebuildTileQueue();
    void pumpLookTiles();            // dispatch one tile when the worker is idle
    LookPreviewProvider* lookProvider_ = nullptr;
    quint64 lookEpoch_ = 1;
    QHash<QString, quint64> tileEpochs_;   // stock -> epoch of its ready image
    QSet<QString> failedTiles_;            // failed this epoch: don't retry
    QStringList wantedTiles_;
    QStringList tileQueue_;
    QString tileInFlight_;
    bool developTilesWanted_ = false;
    QString peekStock_;
};
