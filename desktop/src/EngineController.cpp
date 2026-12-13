#include "EngineController.h"
#include "SpotModel.h"
#include "dfee/parallel.hpp"
#include <QElapsedTimer>

#include <utility>
#include "ScanControls.h"
#include "GrainControls.h"
#include "PrintControls.h"
#include "DevelopLooks.h"
#include "LegacyControls.h"
#include "RenderWorker.h"
#include "PreviewImageProvider.h"
#include "LookPreviewProvider.h"
#include "StockCatalog.h"
#include "ExportPrefs.h"
#include "FilmCharacterEdit.h"
#include "FilmColorPicker.h"

#include "dfee/session.hpp"
#include "dfee/bridge_types.hpp"
#include "dfee/light_character.hpp"
#include "dfee/renderer.hpp"

#include <QFileInfo>
#include <QMetaObject>
#include <QDebug>
#include <QTimer>
#include <QCoreApplication>
#include <QDir>
#include <QUuid>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QElapsedTimer>
#include <QProcess>
#include <QSettings>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <system_error>

#ifndef DFEE_REPO_ROOT
#  define DFEE_REPO_ROOT "."
#endif

namespace {
void logPreviewRevision(const char* event, quint64 revision)
{
    if (!qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) return;
    QElapsedTimer clock;
    clock.start();
    qInfo().noquote() << "DFEE preview revision" << event
                      << "revision=" + QString::number(revision)
                      << "monotonic_ms=" + QString::number(clock.msecsSinceReference());
}

// Locate the data root that holds profiles/stocks. In an installed/deployed build the
// profiles are bundled next to the executable; fall back to the source-tree repo root
// (DFEE_REPO_ROOT) for developer builds run from the build tree.
std::filesystem::path resolveProjectRoot() {
    std::error_code ec;
    const std::filesystem::path exeDir(
        QCoreApplication::applicationDirPath().toStdWString());
    if (std::filesystem::exists(exeDir / "profiles" / "stocks", ec)) {
        return exeDir;
    }
    return std::filesystem::path(DFEE_REPO_ROOT);
}

// Compact value for history labels: integers without a decimal, else 2 places.
QString fmtControlValue(double v) {
    const double r = std::round(v);
    if (std::abs(v - r) < 1e-6) return QString::number(static_cast<long long>(r));
    return QString::number(v, 'f', 2);
}

// Push/Pull for history labels, as the slider reads: "Push 1 2/3" (with the fraction glyph), "Normal".
QString fmtPushStops(double v) {
    const int thirds = static_cast<int>(std::lround(std::abs(v) * 3.0));
    if (thirds == 0) return QStringLiteral("Normal");
    static const QString parts[] = {QString(), QString(QChar(0x2153)), QString(QChar(0x2154))};
    const int whole = thirds / 3;
    return (v > 0 ? QStringLiteral("Push ") : QStringLiteral("Pull "))
        + (whole > 0 ? QString::number(whole) : QString()) + parts[thirds % 3];
}

// A single filesystem-safe path component (preset or group name). The display
// name is preserved inside the JSON; only the file/dir name is sanitized.
QString sanitizeComponent(const QString& s) {
    QString safe = s.trimmed();
    safe.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    return safe;
}
}  // namespace

namespace {
// The app's settings, or the DFEE_UI_SETTINGS ini in UI tests (as ExportPrefs).
std::unique_ptr<QSettings> uiSettings()
{
    const QString ini = qEnvironmentVariable("DFEE_UI_SETTINGS");
    return ini.isEmpty() ? std::make_unique<QSettings>()
                         : std::make_unique<QSettings>(ini, QSettings::IniFormat);
}
const QString kCopiedLookKey = QStringLiteral("clipboard/look");

bool unsupportedCharacter(const QVariant& value)
{
    if (value.metaType().id() != QMetaType::QVariantMap) return true;
    const QVariantMap data = value.toMap();
    return !data.isEmpty() && !FilmCharacterEdit::validate(QJsonObject::fromVariantMap(data));
}
}  // namespace

EngineController::EngineController(PreviewImageProvider* provider,
                                   EditStore* store,
                                   QObject* parent)
    : QObject(parent)
    , session_(std::make_unique<dfee::EngineSession>(resolveProjectRoot()))
    , provider_(provider)
    , store_(store)
{
    filmControls_ = defaultFilmControls();
    connect(this, &EngineController::imageInfoChanged, this, &EngineController::shootingLightChanged);
    connect(this, &EngineController::stockChanged, this, &EngineController::shootingLightChanged);
    previewDebounceTimer_.setSingleShot(true);
    previewDebounceTimer_.setInterval(90);
    // Interactive scheduling (interactive-benchmark-20261211.md); each has a kill switch.
    publishIntermediate_ = qgetenv("DFEE_RESEARCH_PUBLISH_INTERMEDIATE") != "0";
    throttlePreviews_ = qgetenv("DFEE_RESEARCH_PREVIEW_THROTTLE") != "0";
    holdTilesWhileEditing_ = qgetenv("DFEE_RESEARCH_TILE_HOLD") != "0";
    cancelOpens_ = qgetenv("DFEE_RESEARCH_CANCEL_OPEN") != "0";
    prefetchNext_ = qgetenv("DFEE_RESEARCH_PREFETCH_NEXT") != "0";
    // A third of the cores, 1..4 (4 on a 12-core laptop: edits beside a build measured
    // within ~15 ms of no prefetch; 2 builds slower and overlapped edits for longer).
    prefetchThreads_ = std::clamp(qEnvironmentVariableIntValue("DFEE_PREFETCH_THREADS"), 0, 32);
    if (prefetchThreads_ == 0) prefetchThreads_ = std::clamp(QThread::idealThreadCount() / 3, 1, 4);
    prefetchTimer_.setSingleShot(true);
    connect(&prefetchTimer_, &QTimer::timeout, this, &EngineController::startPrefetch);
    tileHoldTimer_.setSingleShot(true);
    connect(&tileHoldTimer_, &QTimer::timeout, this, &EngineController::pumpLookTiles);
    connect(&previewDebounceTimer_, &QTimer::timeout,
            this, &EngineController::dispatchScheduledRender);
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(400);
    connect(&saveTimer_, &QTimer::timeout, this, [this]() { saveEditsFor(currentFile_); });
    // On quit: save the open photo, then stop the worker while everything it touches
    // still exists. main() destroys the QML engine -- which owns the preview image
    // provider the worker writes into -- before this controller, so waiting for an
    // in-flight open/render only in the destructor let it write into freed memory.
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() {
        flushEdits();
        stopPrefetchThread();
        workerThread_.quit();
        workerThread_.wait();
    });
    // list_profiles() is called on the GUI thread BEFORE the worker thread starts,
    // so there is no concurrent access.
    loadStocks();

    // provider_ is already set (constructor arg); worker receives it before the
    // thread starts, so provider_ is never written after workerThread_.start().
    worker_ = new RenderWorker(session_.get(), this, provider_);
    worker_->moveToThread(&workerThread_);
    workerThread_.start();
    prefetchContext_.moveToThread(&prefetchThread_);
    prefetchThread_.start(QThread::LowPriority);

    refreshPresets();
    // The copied look survives a restart (copy today, paste tomorrow).
    const QVariantMap copied = QJsonDocument::fromJson(
        uiSettings()->value(kCopiedLookKey).toString().toUtf8()).object().toVariantMap();
    if (copied.contains(QStringLiteral("controls"))) copiedLook_ = copied;
    // Every adjustment changes what a tile shows (tiles are "what a click gives").
    connect(this, &EngineController::filmControlsChanged, this, &EngineController::bumpLookEpoch);
}

QVariantMap EngineController::defaultFilmControls()
{
    QVariantMap controls{
        // Every input reaches the film path already developed (a Lightroom TIFF, or a
        // RAW developed natively to Lightroom's default render), so it is exposed already.
        {"exposure_placement", "as_shot"},
        {"film_exposure_ev", 0.0},
        {"adaptive", true},
        {"rendered_input", 80.0},
        {"highlight_rolloff", 100.0},
        {"film_contrast", 100.0},
        {"crossover", 100.0},
        {"develop_push", 0.0},
        {"profile_strength", 100.0},
        {"film_character", QVariantMap{}},
        {"spots", QVariantList{}},
        {"shadow_lift", 0.0},
        {"film_color_density", 100.0},
        {"emulsion_color_density", 0.0},
        {"highlight_color_hold", 0.0},
        {"shadow_color_retention", 0.0},
        {"grain_auto", true},
        {"grain_strength", -1.0},
        {"grain_size", -1.0},
        {"grain_roughness", -1.0},
        {"grain_correlated", false},
        {"grain_model", "stock"},
        {"grain_amount_rel", -1.0},   // relative grain (100 = the film); -1 follows the film
        {"grain_size_rel", -1.0},
        {"grain_character", -1.0},
        {"halation_strength", 100.0},
        {"halation_threshold", 50.0},
        {"halation_saturation", 100.0},
        {"halation_color", 0.0},
        {"bloom", 0.0},
        {"paper_finish", "none"},
        // Basic tone/colour (generic grade on top of the film response)
        {"exposure", 0.0},
        {"contrast", 0.0},
        {"highlights", 0.0},
        {"shadows", 0.0},
        {"whites", 0.0},
        {"blacks", 0.0},
        {"midtones", 0.0},
        {"temp", 0.0},
        {"tint", 0.0},
        {"saturation", 0.0},
        {"vibrance", 0.0},
        // Detail & optics
        {"texture", 0.0},
        {"clarity", 0.0},
        {"dehaze", 0.0},
        {"sharpness", 0.0},
        {"sharpness_mask", 0.5},
        // Print finish
        {"print_stock", "none"},
        {"print_strength", 1.0},
        {"print_c", 0.0},
        {"print_m", 0.0},
        {"print_y", 0.0},
        {"print_contrast", 0.0},
        {"print_black_point", 0.0},
        // Density print model timing (printer points); a density stock writes its own on choice.
        {"print_auto_timing", false},
        {"print_density", 0.0},
        {"print_light_c", 0.0},
        {"print_light_m", 0.0},
        {"print_light_y", 0.0},
        // Geometry (Phase 1) — normalized crop rect, fine straighten, 90-degree
        // quadrant, mirror. Identity defaults = whole frame, no transform.
        {"crop_x", 0.0}, {"crop_y", 0.0}, {"crop_w", 1.0}, {"crop_h", 1.0},
        {"straighten_deg", 0.0},
        {"rotate_quadrant", 0},
        {"flip_h", false},
        {"flip_v", false},
        // Colour grading — 3-way + global (hue 0..360, sat 0..100, lum -100..100)
        {"cg_shadow_hue", 0.0}, {"cg_shadow_sat", 0.0}, {"cg_shadow_lum", 0.0},
        {"cg_midtone_hue", 0.0}, {"cg_midtone_sat", 0.0}, {"cg_midtone_lum", 0.0},
        {"cg_highlight_hue", 0.0}, {"cg_highlight_sat", 0.0}, {"cg_highlight_lum", 0.0},
        {"cg_global_hue", 0.0}, {"cg_global_sat", 0.0}, {"cg_global_lum", 0.0},
        {"cg_balance", 0.0}, {"cg_blending", 0.0}, {"cg_crossbalance", 0.0},
        // HSL — 8 bands x hue/sat/lum (-100..100)
        {"hsl_red_h", 0.0}, {"hsl_red_s", 0.0}, {"hsl_red_l", 0.0},
        {"hsl_orange_h", 0.0}, {"hsl_orange_s", 0.0}, {"hsl_orange_l", 0.0},
        {"hsl_yellow_h", 0.0}, {"hsl_yellow_s", 0.0}, {"hsl_yellow_l", 0.0},
        {"hsl_green_h", 0.0}, {"hsl_green_s", 0.0}, {"hsl_green_l", 0.0},
        {"hsl_aqua_h", 0.0}, {"hsl_aqua_s", 0.0}, {"hsl_aqua_l", 0.0},
        {"hsl_blue_h", 0.0}, {"hsl_blue_s", 0.0}, {"hsl_blue_l", 0.0},
        {"hsl_purple_h", 0.0}, {"hsl_purple_s", 0.0}, {"hsl_purple_l", 0.0},
        {"hsl_magenta_h", 0.0}, {"hsl_magenta_s", 0.0}, {"hsl_magenta_l", 0.0},
    };
    controls.insert(scanControlDefaults());   // Develop & Scan
    return controls;
}

EngineController::~EngineController()
{
    stopPrefetchThread();
    workerThread_.quit();
    workerThread_.wait();
    // worker_ is now safe to delete; it's a child-less QObject, so plain delete.
    delete worker_;
}

void EngineController::loadStocks()
{
    stockNames_.clear();
    stockIds_.clear();
    stockNames_ << "None";
    stockIds_ << "none";
    printStockNames_.clear();
    printStockIds_.clear();
    printStockNames_ << "None";
    printStockIds_ << "none";
    const dfee::NativeProfilesResponse profiles = session_->list_profiles();
    for (const auto& s : profiles.stocks) {
        stockNames_ << QString::fromStdString(s.stock_name);
        stockIds_ << QString::fromStdString(s.stock_id);
        monochromeStocks_.insert(QString::fromStdString(s.stock_id),
                                 s.stock_type == "monochrome");
        reversalStocks_.insert(QString::fromStdString(s.stock_id), s.stock_type == "color_reversal");
        designIlluminants_.insert(QString::fromStdString(s.stock_id), s.design_illuminant_k);
        greenLightRejection_.insert(QString::fromStdString(s.stock_id), s.green_light_rejection);
    }
    for (const auto& p : profiles.print_stocks) {
        printStockNames_ << QString::fromStdString(p.print_stock_name);
        printStockIds_ << QString::fromStdString(p.print_stock_id);
        printStocks_.insert(QString::fromStdString(p.print_stock_id),
                            PrintStockInfo{QString::fromStdString(p.pipeline), p.default_timing[0],
                                           p.default_timing[1], p.default_timing[2], p.default_timing[3]});
    }

    // Category-grouped model for the stock picker (None first, then by type).
    stockModel_.clear();
    {
        QVariantMap none;
        none["id"] = "none";
        none["name"] = "None";
        none["type"] = "";
        none["typeLabel"] = "";
        stockModel_.append(none);
    }
    const auto typeLabel = [](const std::string& t) -> QString {
        if (t == "color_negative") return QStringLiteral("Color negative");
        if (t == "color_reversal") return QStringLiteral("Color reversal");
        if (t == "monochrome") return QStringLiteral("Monochrome");
        return QStringLiteral("Other");
    };
    const QHash<QString, StockInfo> catalog = loadStockCatalog(QStringLiteral(":/stocks/catalog.json"));
    const auto fallbackGroup = [](const std::string& t) -> QString {
        if (t == "color_reversal") return QStringLiteral("slide");
        if (t == "monochrome") return QStringLiteral("bw");
        return QStringLiteral("negative");
    };
    for (const char* cat : {"color_negative", "color_reversal", "monochrome"}) {
        for (const auto& s : profiles.stocks) {
            if (s.stock_type != cat) continue;
            QVariantMap m;
            m["id"] = QString::fromStdString(s.stock_id);
            m["name"] = QString::fromStdString(s.stock_name);
            m["type"] = QString::fromStdString(s.stock_type);
            m["typeLabel"] = typeLabel(s.stock_type);
            const StockInfo info = catalog.value(m["id"].toString());
            const QString group = info.group.isEmpty() ? fallbackGroup(s.stock_type) : info.group;
            m["group"] = group;
            m["groupLabel"] = stockGroupLabel(group);
            m["iso"] = info.iso;
            m["blurb"] = info.blurb;
            m["upgraded"] = info.upgraded;
            stockModel_.append(m);
        }
    }
    emit stocksChanged();
}

void EngineController::setStock(const QString& id)
{
    if (!peekStock_.isEmpty()) {          // applying a film ends its peek
        peekStock_.clear();
        emit peekChanged();
        if (stockId_ == id) { scheduleRender(); return; }
    }
    if (stockId_ == id) return;
    setColorPickerActive(false);
    stockId_ = id;
    emit stockChanged();
    const int i = stockIds_.indexOf(id);
    const QString name = (i >= 0) ? stockNames_.at(i) : id;
    recordHistory(id == "none" ? QStringLiteral("Film stock: None")
                               : QStringLiteral("Film stock: ") + name, "stock");
    scheduleRender();
}

void EngineController::setFilmExposure(double v)
{
    if (!updateNumericFilmControl("film_exposure_ev", v)) return;
    filmExposure_ = filmControls_.value("film_exposure_ev").toDouble();
    emit paramsChanged();
}

void EngineController::setShadowLift(double v)
{
    if (!updateNumericFilmControl("shadow_lift", v)) return;
    shadowLift_ = filmControls_.value("shadow_lift").toDouble();
    emit paramsChanged();
}

bool EngineController::currentStockMonochrome() const
{
    return monochromeStocks_.value(stockId_, false);
}

bool EngineController::currentStockIsNegative() const
{
    for (const QVariant& v : stockModel_) {
        const QVariantMap m = v.toMap();
        if (m.value("id").toString() == stockId_) return printAllowedFor(stockId_, m.value("group").toString());
    }
    return false;
}

QString EngineController::printPipeline() const
{
    return printStocks_.value(filmControls_.value("print_stock").toString()).pipeline;
}

QVariantMap EngineController::printDefaultTiming() const
{
    return printTimingNeutral(filmControls_.value("print_stock").toString(), printStocks_);
}

QVariantMap EngineController::shootingLight() const
{
    QVariantMap out{{"available", false}};
    if (!designIlluminants_.contains(stockId_) || currentStockMonochrome()) return out;
    const QVariant kelvin = imageInfo_.value(QStringLiteral("sceneLightKelvin"));
    if (!kelvin.isValid()) return out;
    const auto wb = dfee::shooting_light_white_balance(
        kelvin.toFloat(), imageInfo_.value(QStringLiteral("sceneLightTint")).toFloat(),
        static_cast<float>(designIlluminants_.value(stockId_)),
        static_cast<float>(greenLightRejection_.value(stockId_, 0.0)));
    if (!wb) return out;
    // Whole slider units, so the choice reads back exactly from the sliders.
    out.insert("available", true);
    out.insert("temp", std::round(wb->temp));
    out.insert("tint", std::round(wb->tint));
    out.insert("kelvin", kelvin.toInt());
    return out;
}

void EngineController::setSceneLight(const QString& choice)
{
    if (choice != QLatin1String("neutralize") && choice != QLatin1String("keep")) return;
    const bool shootingLight = choice == QLatin1String("keep");
    double temp = 0.0, tint = 0.0;
    if (shootingLight) {
        const QVariantMap known = this->shootingLight();
        if (!known.value("available").toBool()) return;
        temp = known.value("temp").toDouble();
        tint = known.value("tint").toDouble();
    }
    if (filmControls_.value("temp").toDouble() == temp && filmControls_.value("tint").toDouble() == tint) return;
    filmControls_.insert("temp", temp);
    filmControls_.insert("tint", tint);
    emit filmControlsChanged();
    recordHistory(shootingLight ? QStringLiteral("Scene light: keep")
                                : QStringLiteral("Scene light: neutralize"), QStringLiteral("scene_light"));
    scheduleRender();
}

ExportNaming::Tokens EngineController::exportTokens() const
{
    ExportNaming::Tokens t;
    const QFileInfo source(currentFile_);
    t.name = source.completeBaseName();
    if (stockId_ != QLatin1String("none")) {
        const int i = stockIds_.indexOf(stockId_);
        t.film = i >= 0 ? stockNames_.at(i) : stockId_;
    }
    t.date = imageInfo_.value(QStringLiteral("date")).toString();
    if (t.date.isEmpty()) t.date = source.lastModified().toString(QStringLiteral("yyyy-MM-dd"));
    t.camera = imageInfo_.value(QStringLiteral("camera")).toString();
    t.sequence = exportPrefs_ ? exportPrefs_->sequence() : 1;
    return t;
}

QVariantMap EngineController::exportTarget() const
{
    if (currentFile_.isEmpty() || !exportPrefs_) return {};
    const QString folder = exportPrefs_->targetFolder(currentFile_);
    const QString stem = ExportNaming::expand(exportPrefs_->effectiveNameTemplate(), exportTokens());
    const auto rule = ExportNaming::collisionFromString(exportPrefs_->collision());
    const auto target = ExportNaming::resolveTarget(
        folder, stem, ExportNaming::extensionFor(exportPrefs_->format()), rule);
    return {
        {QStringLiteral("path"), target.path},
        {QStringLiteral("fileName"), target.fileName},
        {QStringLiteral("folder"), folder},
        {QStringLiteral("exists"), target.exists},
        {QStringLiteral("skip"), target.skip},
        {QStringLiteral("replaces"), target.exists && rule == ExportNaming::Collision::Replace},
    };
}

void EngineController::showLastExport() const
{
    if (lastExportPath_.isEmpty()) return;
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,"), QDir::toNativeSeparators(lastExportPath_)});
}

void EngineController::beginLightroomRoundTrip(const QString& tiffPath)
{
    const QFileInfo source(tiffPath);
    const QString suffix = source.suffix().toLower();
    if (!source.isAbsolute() || !source.isFile() || (suffix != "tif" && suffix != "tiff")) {
        status_ = "Lightroom edit requires an existing TIFF working file.";
        emit statusChanged();
        qWarning() << "DFEE Lightroom round-trip rejected" << tiffPath;
        return;
    }

    lightroomRoundTrip_ = true;   // buildExportRequest forces 16-bit TIFF back to this file
    currentFile_ = source.absoluteFilePath();
    emit lightroomRoundTripChanged();
    qInfo() << "DFEE Lightroom round-trip opened" << currentFile_;
    openFile(QUrl::fromLocalFile(currentFile_));
}

bool EngineController::updateNumericFilmControl(const QString& key, double value)
{
    struct Range { double minimum; double maximum; };
    static const QHash<QString, Range> ranges = {
        {"film_exposure_ev", {-3.0, 3.0}},
        {"highlight_rolloff", {0.0, 200.0}},
        {"film_contrast", {0.0, 200.0}},
        {"crossover", {0.0, 200.0}},
        {"develop_push", {-2.0, 2.0}},
        {"profile_strength", {0.0, 200.0}},
        {"shadow_lift", {-100.0, 100.0}},
        {"film_color_density", {0.0, 200.0}},
        {"emulsion_color_density", {-100.0, 100.0}},
        {"highlight_color_hold", {-100.0, 100.0}},
        {"shadow_color_retention", {-100.0, 100.0}},
        {"grain_strength", {0.0, 2.0}},
        {"grain_size", {0.1, 2.0}},
        {"grain_roughness", {0.0, 1.0}},
        {"halation_strength", {0.0, 200.0}},
        {"halation_threshold", {0.0, 100.0}},
        {"halation_saturation", {0.0, 200.0}},
        {"halation_color", {-100.0, 100.0}},
        {"bloom", {0.0, 100.0}},
        // Rendered-input handling (TIFF/already-developed files only)
        {"rendered_input", {0.0, 100.0}},
        // Basic tone/colour
        {"exposure", {-3.0, 3.0}},
        {"contrast", {-100.0, 100.0}},
        {"highlights", {-100.0, 100.0}},
        {"shadows", {-100.0, 100.0}},
        {"whites", {-100.0, 100.0}},
        {"blacks", {-100.0, 100.0}},
        {"midtones", {-100.0, 100.0}},
        {"temp", {-100.0, 100.0}},
        {"tint", {-100.0, 100.0}},
        {"saturation", {-100.0, 100.0}},
        {"vibrance", {-100.0, 100.0}},
        // Detail & optics
        {"texture", {-100.0, 100.0}},
        {"clarity", {-100.0, 100.0}},
        {"dehaze", {-100.0, 100.0}},
        {"sharpness", {0.0, 2.0}},
        {"sharpness_mask", {0.0, 1.0}},
        // Print finish
        {"print_strength", {0.0, 1.0}},
        {"print_c", {-100.0, 100.0}},
        {"print_m", {-100.0, 100.0}},
        {"print_y", {-100.0, 100.0}},
        {"print_contrast", {-100.0, 100.0}},
        {"print_black_point", {-100.0, 100.0}},
        {"print_density", {-24.0, 24.0}},
        {"print_light_c", {-12.0, 12.0}},
        {"print_light_m", {-12.0, 12.0}},
        {"print_light_y", {-12.0, 12.0}},
        // Geometry
        {"straighten_deg", {-45.0, 45.0}},
        // Colour grading
        {"cg_shadow_hue", {0.0, 360.0}}, {"cg_shadow_sat", {0.0, 100.0}}, {"cg_shadow_lum", {-100.0, 100.0}},
        {"cg_midtone_hue", {0.0, 360.0}}, {"cg_midtone_sat", {0.0, 100.0}}, {"cg_midtone_lum", {-100.0, 100.0}},
        {"cg_highlight_hue", {0.0, 360.0}}, {"cg_highlight_sat", {0.0, 100.0}}, {"cg_highlight_lum", {-100.0, 100.0}},
        {"cg_global_hue", {0.0, 360.0}}, {"cg_global_sat", {0.0, 100.0}}, {"cg_global_lum", {-100.0, 100.0}},
        {"cg_balance", {-100.0, 100.0}}, {"cg_blending", {0.0, 100.0}}, {"cg_crossbalance", {-100.0, 100.0}},
        // HSL — 8 bands
        {"hsl_red_h", {-100.0, 100.0}}, {"hsl_red_s", {-100.0, 100.0}}, {"hsl_red_l", {-100.0, 100.0}},
        {"hsl_orange_h", {-100.0, 100.0}}, {"hsl_orange_s", {-100.0, 100.0}}, {"hsl_orange_l", {-100.0, 100.0}},
        {"hsl_yellow_h", {-100.0, 100.0}}, {"hsl_yellow_s", {-100.0, 100.0}}, {"hsl_yellow_l", {-100.0, 100.0}},
        {"hsl_green_h", {-100.0, 100.0}}, {"hsl_green_s", {-100.0, 100.0}}, {"hsl_green_l", {-100.0, 100.0}},
        {"hsl_aqua_h", {-100.0, 100.0}}, {"hsl_aqua_s", {-100.0, 100.0}}, {"hsl_aqua_l", {-100.0, 100.0}},
        {"hsl_blue_h", {-100.0, 100.0}}, {"hsl_blue_s", {-100.0, 100.0}}, {"hsl_blue_l", {-100.0, 100.0}},
        {"hsl_purple_h", {-100.0, 100.0}}, {"hsl_purple_s", {-100.0, 100.0}}, {"hsl_purple_l", {-100.0, 100.0}},
        {"hsl_magenta_h", {-100.0, 100.0}}, {"hsl_magenta_s", {-100.0, 100.0}}, {"hsl_magenta_l", {-100.0, 100.0}},
    };
    Range range{};
    if (const auto it = ranges.constFind(key); it != ranges.cend()) {
        range = it.value();
    } else if (const auto scan = scanControlRanges().constFind(key); scan != scanControlRanges().cend()) {
        range = {scan->first, scan->second};
    } else {
        qWarning() << "DFEE: unsupported film control" << key;
        return false;
    }
    const double bounded = std::clamp(value, range.minimum, range.maximum);
    if (qFuzzyCompare(filmControls_.value(key).toDouble() + 1.0, bounded + 1.0)) {
        return false;
    }
    filmControls_.insert(key, bounded);
    emit filmControlsChanged();
    // Grouped controls (color grading / HSL / crop) read cleaner without a raw
    // per-sub-band number; scalar controls carry their value.
    const bool grouped = (key.startsWith(QStringLiteral("cg_")) && key != QStringLiteral("cg_crossbalance"))
                      || key.startsWith(QStringLiteral("hsl_"))
                      || key.startsWith(QStringLiteral("crop_"));
    // Black point / White point store an offset on Auto scan's level: "Black point: Auto +12".
    const bool onAuto = (key == QLatin1String("scan_black") || key == QLatin1String("scan_white"))
                        && filmControls_.value(QStringLiteral("scan_auto")).toBool();
    const QString valueText = key == QLatin1String("develop_push")
        ? QStringLiteral(": ") + fmtPushStops(bounded)
        : onAuto
        ? QStringLiteral(": Auto") + (bounded == 0.0 ? QString()
                                      : (bounded > 0.0 ? QStringLiteral(" +") : QStringLiteral(" ")) + fmtControlValue(bounded))
        : QStringLiteral(" ") + fmtControlValue(bounded);
    recordHistory(grouped ? friendlyLabel(key) : friendlyLabel(key) + valueText, key);
    scheduleRender(key == QLatin1String("straighten_deg"));
    return true;
}

void EngineController::setFilmControl(const QString& key, const QVariant& value)
{
    if (key == "print_stock") {
        const QString id = value.toString();
        if (filmControls_.value(key).toString() == id) return;
        applyPrintStock(filmControls_, id, printStocks_);   // a density stock brings its default timing
        emit filmControlsChanged();
        recordHistory(friendlyLabel(key), key);
        scheduleRender();
        return;
    }
    if (key == "paper_finish") {
        const QString finish = value.toString();
        if (finish != "none" && finish != "matte") return;
        if (filmControls_.value(key).toString() == finish) return;
        filmControls_.insert(key, finish);
        emit filmControlsChanged();
        recordHistory(friendlyLabel(key), key);
        scheduleRender();
        return;
    }
    if (grainControlRanges().contains(key)) {
        // Relative grain sliders; moving one retires an old edit's absolute grain values.
        if (!setGrainRelative(filmControls_, key, value.toDouble())) return;
        emit filmControlsChanged();
        recordHistory(friendlyLabel(key) + QStringLiteral(" ") + fmtControlValue(filmControls_.value(key).toDouble()), key);
        scheduleRender();
        return;
    }
    if (key == "grain_model") {
        const QString model = value.toString();
        if (model != "stock" && model != "classic" && model != "correlated") return;
        if (filmControls_.value(key).toString() == model) return;
        filmControls_.insert(key, model);
        filmControls_.insert("grain_correlated", model == "correlated");
        emit filmControlsChanged();
        recordHistory(QStringLiteral("Grain model"), key);
        scheduleRender();
        return;
    }
    if (key == "adaptive" || key == "grain_auto" || key == "grain_correlated" || key == "flip_h" || key == "flip_v" ||
        key == "scan_auto" || key == "print_auto_timing") {
        const bool enabled = value.toBool();
        if (filmControls_.value(key).toBool() == enabled &&
            (key != "grain_correlated" || filmControls_.value("grain_model").toString() ==
                (enabled ? "correlated" : "classic"))) return;
        filmControls_.insert(key, enabled);
        if (key == "grain_correlated") filmControls_.insert("grain_model", enabled ? "correlated" : "classic");
        emit filmControlsChanged();
        recordHistory(friendlyLabel(key) + (enabled ? QStringLiteral(" on") : QStringLiteral(" off")), key);
        scheduleRender();
        return;
    }
    if (key == "rotate_quadrant") {
        const int q = ((value.toInt() % 4) + 4) % 4;
        if (filmControls_.value(key).toInt() == q) return;
        filmControls_.insert(key, q);
        emit filmControlsChanged();
        recordHistory(QStringLiteral("Rotate"), key);
        scheduleRender();
        return;
    }
    if (key == "exposure_placement") {
        const QString placement = value.toString() == "as_shot" ? "as_shot" : "auto_balanced";
        if (filmControls_.value(key).toString() == placement) return;
        filmControls_.insert(key, placement);
        emit filmControlsChanged();
        recordHistory(placement == "as_shot" ? QStringLiteral("Exposure: as shot")
                                             : QStringLiteral("Exposure: auto balanced"), key);
        scheduleRender();
        return;
    }
    if (key == "scan_fade_color") {
        const QString color = value.toString();
        if (!isScanFadeColor(color) || filmControls_.value(key).toString() == color) return;
        filmControls_.insert(key, color);
        emit filmControlsChanged();
        recordHistory(friendlyLabel(key) + QStringLiteral(" ") + color, key);
        scheduleRender();
        return;
    }
    updateNumericFilmControl(key, value.toDouble());
}

bool EngineController::setFilmCharacterEdit(const QVariantMap& edit)
{
    return setFilmCharacterEditScoped(edit, QStringLiteral("film_character"));
}

bool EngineController::setFilmCharacterEditScoped(const QVariantMap& edit, const QString& scope)
{
    QString error;
    if (!edit.isEmpty() && !FilmCharacterEdit::validate(QJsonObject::fromVariantMap(edit), &error)) {
        status_ = QStringLiteral("Film character edit not applied: ") + error;
        emit statusChanged();
        return false;
    }
    const QVariant currentValue = filmControls_.value(QStringLiteral("film_character"));
    if (currentValue.metaType().id() != QMetaType::QVariantMap) {
        status_ = QStringLiteral("Unsupported film character edit preserved; it cannot be modified here.");
        emit statusChanged();
        return false;
    }
    const QVariantMap current = currentValue.toMap();
    if (!current.isEmpty() && !FilmCharacterEdit::validate(QJsonObject::fromVariantMap(current), &error)) {
        status_ = QStringLiteral("Unsupported film character edit preserved; it cannot be modified here.");
        emit statusChanged();
        return false;
    }
    if (current == edit) return true;
    filmControls_.insert(QStringLiteral("film_character"), edit);
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Film character"), QStringLiteral("film_character:") + scope);
    scheduleRender();
    return true;
}

void EngineController::applyDevelopLook(const QString& id)
{
    if (!hasImage_) return;
    QString name;
    for (const DevelopLook& look : developLooks())
        if (look.id == id) name = look.name;
    if (name.isEmpty()) return;
    const QVariantMap next = ::applyDevelopLook(filmControls_, id, reversalStocks_.value(stockId_, false));
    if (next == filmControls_) return;
    filmControls_ = next;
    filmExposure_ = filmControls_.value(QStringLiteral("film_exposure_ev")).toDouble();
    emit filmControlsChanged();
    emit paramsChanged();
    recordHistory(QStringLiteral("Look: ") + name);
    scheduleRender();
}

QVariantList EngineController::developLooksModel() const
{
    QVariantList rows;
    for (const DevelopLook& look : developLooks())
        rows.append(QVariantMap{{QStringLiteral("id"), look.id}, {QStringLiteral("name"), look.name},
                               {QStringLiteral("shortName"), look.shortName},
                               {QStringLiteral("intent"), look.intent}});
    return rows;
}

QString EngineController::developLook() const { return matchDevelopLook(filmControls_); }

bool EngineController::hasLegacyEdits() const { return ::hasLegacyEdits(filmControls_, defaultFilmControls()); }

void EngineController::setDevelopLookTilesWanted(bool wanted)
{
    if (developTilesWanted_ == wanted) return;
    developTilesWanted_ = wanted;
    rebuildTileQueue();
    pumpLookTiles();
}

void EngineController::resetAllEdits()
{
    // A no-op guard so a stray click before any image is loaded does nothing
    // visible, and a fresh reset never fires a pointless render.
    filmControls_ = defaultFilmControls();
    filmExposure_ = filmControls_.value("film_exposure_ev").toDouble();
    shadowLift_ = filmControls_.value("shadow_lift").toDouble();

    if (stockId_ != "none") {
        stockId_ = "none";
        emit stockChanged();
    }
    emit filmControlsChanged();
    emit paramsChanged();
    recordHistory(QStringLiteral("Reset all"));
    scheduleRender();
}

namespace {

// Control groups for section Reset and the edited dots. The v2 inspector's sections
// come first; the v1 names stay until the v1 window is retired.
const QHash<QString, QStringList>& controlGroups()
{
    static const QStringList light = {"exposure", "contrast", "highlights", "shadows",
        "whites", "blacks", "midtones", "texture", "clarity", "dehaze", "sharpness",
        "sharpness_mask"};
    static const QStringList grade = {"cg_shadow_hue", "cg_shadow_sat", "cg_shadow_lum",
        "cg_midtone_hue", "cg_midtone_sat", "cg_midtone_lum", "cg_highlight_hue",
        "cg_highlight_sat", "cg_highlight_lum", "cg_global_hue", "cg_global_sat",
        "cg_global_lum", "cg_balance", "cg_blending"};
    static const QStringList hsl = [] {
        QStringList keys;
        for (const char* band : {"red", "orange", "yellow", "green", "aqua", "blue", "purple", "magenta"})
            for (const char* part : {"h", "s", "l"})
                keys << QStringLiteral("hsl_%1_%2").arg(QLatin1String(band), QLatin1String(part));
        return keys;
    }();
    static const QStringList grainLight = {"grain_auto", "grain_correlated", "grain_model", "grain_strength", "grain_size",
        "grain_roughness", "grain_amount_rel", "grain_size_rel", "grain_character", "halation_strength", "halation_threshold", "halation_saturation", "halation_color", "bloom", "paper_finish"};
    static const QStringList print = {"print_stock", "print_strength", "print_c", "print_m",
        "print_y", "print_contrast", "print_black_point", "print_auto_timing", "print_density",
        "print_light_c", "print_light_m", "print_light_y"};
    static const QHash<QString, QStringList> groups = {
        // v2 inspector sections
        {"film", {"profile_strength", "crossover"}},
        {"exposure", {"exposure_placement", "film_exposure_ev", "exposure"}},
        {"tone", {"rendered_input", "adaptive", "highlight_rolloff", "film_contrast", "shadow_lift",
                  "contrast", "shadows", "blacks", "whites"}},
        {"color", {"film_color_density", "emulsion_color_density", "highlight_color_hold",
                   "shadow_color_retention", "crossover", "cg_crossbalance", "temp", "tint",
                   "vibrance", "saturation", "film_character"}},
        {"grain_light", grainLight},
        {"develop", {"scan_auto", "develop_push", "scan_punch", "scan_highlights", "scan_shadows", "scan_fade",
                     "scan_fade_color", "scan_color", "scan_palette", "scan_balance_warmth", "scan_balance_tint", "scan_black", "scan_white"}},
        // v2 tabs (Texture, Tune rows, Earlier adjustments)
        {"texture", grainLight},
        {"tune_finish", {"exposure", "contrast", "saturation", "vibrance"}},
        {"tune_tone", {"highlights", "shadows", "whites", "blacks", "midtones", "rendered_input", "adaptive"}},
        {"tune_detail", {"texture", "clarity", "dehaze", "sharpness", "sharpness_mask"}},
        {"tune_mixer", QStringList({"vibrance"}) + hsl},
        {"film_color", {"film_character", "cg_crossbalance"}},
        {"legacy", legacyControlKeys()},
        {"print", print},
        {"finish", print + QStringList({"exposure", "contrast", "saturation", "cg_global_hue", "cg_global_sat", "cg_global_lum"})},
        {"fine_tune", QStringList({"highlights", "midtones", "texture", "clarity", "dehaze", "sharpness", "sharpness_mask"}) + grade + hsl},
        // v1 groups
        {"film_tone", {"rendered_input", "adaptive", "profile_strength", "highlight_rolloff",
                       "film_contrast", "shadow_lift"}},
        {"color_character", {"film_color_density", "emulsion_color_density",
                             "highlight_color_hold", "shadow_color_retention", "crossover",
                             "cg_crossbalance"}},
        {"material", grainLight},
        {"light", light},
        {"color_balance", {"temp", "tint", "vibrance", "saturation"}},
        {"grade", grade},
    };
    return groups;
}

QString groupLabel(const QString& group)
{
    static const QHash<QString, QString> labels = {
        {"film", "Film"}, {"exposure", "Exposure"}, {"tone", "Tone"}, {"color", "Color"},
        {"grain_light", "Grain & light"}, {"develop", "Develop"}, {"texture", "Texture"}, {"tune_finish", "Finish"},
        {"tune_tone", "Tone"}, {"tune_detail", "Detail"}, {"tune_mixer", "Color mixer"},
        {"film_color", "Film color detail"}, {"legacy", "Earlier adjustments"}, {"print", "Print"}, {"finish", "Finish"}, {"fine_tune", "Fine-tune"},
        {"film_tone", "Film tone"}, {"color_character", "Color character"},
        {"material", "Material finish"}, {"light", "Light"}, {"color_balance", "Color balance"},
        {"grade", "Color grading"},
    };
    return labels.value(group, group);
}

// Controls hold doubles, ints, bools and strings; numbers compare by value.
bool sameControlValue(const QVariant& a, const QVariant& b)
{
    const auto numeric = [](const QVariant& v) {
        const int id = v.metaType().id();
        return id == QMetaType::Double || id == QMetaType::Int || id == QMetaType::LongLong
            || id == QMetaType::UInt || id == QMetaType::Float;
    };
    if (numeric(a) && numeric(b)) return qAbs(a.toDouble() - b.toDouble()) < 1e-6;
    return a == b;
}

} // namespace

void EngineController::resetControlGroup(const QString& group)
{
    const auto& groups = controlGroups();
    const auto it = groups.constFind(group);
    if (it == groups.cend()) return;

    const QVariantMap defaults = defaultFilmControls();
    bool changed = false;
    for (const QString& key : *it) {
        const QVariant value = defaults.value(key);
        if (filmControls_.value(key) != value) {
            filmControls_.insert(key, value);
            changed = true;
        }
    }
    if (!changed) return;
    if (group == QStringLiteral("material") || group == QStringLiteral("grain_light")) {
        grainResolving_ = false;
        emit grainResolvingChanged();
    }
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Reset %1").arg(groupLabel(group)));
    scheduleRender();
}

QVariantMap EngineController::editedGroups() const
{
    const QVariantMap defaults = defaultFilmControls();
    // While Auto grain is on, the amount keys are the engine's, not the user's.
    const bool autoGrain = filmControls_.value("grain_auto").toBool();
    QVariantMap result;
    const auto& groups = controlGroups();
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        bool edited = false;
        for (const QString& key : it.value()) {
            if (autoGrain && (key == QLatin1String("grain_strength") || key == QLatin1String("grain_size") ||
                              key == QLatin1String("grain_roughness") || grainControlRanges().contains(key)))
                continue;
            if (!sameControlValue(filmControls_.value(key), defaults.value(key))) {
                edited = true;
                break;
            }
        }
        result.insert(it.key(), edited);
    }
    return result;
}

void EngineController::setGradeColor(const QString& zone, double hue, double sat)
{
    static const QHash<QString, QString> labels = {
        {"shadow", "Shadow tint"}, {"midtone", "Midtone tint"},
        {"highlight", "Highlight tint"}, {"global", "Global tint"}};
    if (!labels.contains(zone)) return;
    const QString hueKey = QStringLiteral("cg_%1_hue").arg(zone);
    const QString satKey = QStringLiteral("cg_%1_sat").arg(zone);
    const double h = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
    const double s = std::clamp(sat, 0.0, 100.0);
    if (sameControlValue(filmControls_.value(hueKey), h) && sameControlValue(filmControls_.value(satKey), s))
        return;
    filmControls_.insert(hueKey, h);
    filmControls_.insert(satKey, s);
    emit filmControlsChanged();
    recordHistory(labels.value(zone), QStringLiteral("grade_") + zone);
    scheduleRender();
}

void EngineController::setCrop(double x, double y, double w, double h)
{
    const double cx = std::clamp(x, 0.0, 1.0);
    const double cy = std::clamp(y, 0.0, 1.0);
    const double cw = std::clamp(w, 0.0, 1.0 - cx);
    const double ch = std::clamp(h, 0.0, 1.0 - cy);
    const bool unchanged =
        qFuzzyCompare(filmControls_.value("crop_x").toDouble() + 1.0, cx + 1.0) &&
        qFuzzyCompare(filmControls_.value("crop_y").toDouble() + 1.0, cy + 1.0) &&
        qFuzzyCompare(filmControls_.value("crop_w").toDouble() + 1.0, cw + 1.0) &&
        qFuzzyCompare(filmControls_.value("crop_h").toDouble() + 1.0, ch + 1.0);
    if (unchanged) return;
    filmControls_.insert("crop_x", cx);
    filmControls_.insert("crop_y", cy);
    filmControls_.insert("crop_w", cw);
    filmControls_.insert("crop_h", ch);
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Crop"), "crop");
    scheduleRender();
}

void EngineController::rotateQuadrant(int steps)
{
    const int q = ((filmControls_.value("rotate_quadrant").toInt() + steps) % 4 + 4) % 4;
    filmControls_.insert("rotate_quadrant", q);
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Rotate"), "rotate_quadrant");
    scheduleRender();
}

void EngineController::setSpots(const QVariantList& list, bool record, const QString& coalesceKey)
{
    const QVariantList before = spots();
    filmControls_.insert(QStringLiteral("spots"), list);
    emit filmControlsChanged();
    if (spotSession_.active) {
        // In a session an edit is one undo step inside the tool, not a History entry.
        if (!record) {
            if (!spotSession_.gesture) spotSession_.gesture = before;
        } else {
            spotSession_.undo.append(spotSession_.gesture.value_or(before));
            spotSession_.gesture.reset();
            spotSession_.redo.clear();
            emit spotSessionChanged();
        }
        markEditsDirty();
    } else if (record) {
        recordHistory(QStringLiteral("Spot"), coalesceKey);
    }
    scheduleRender();
}

void EngineController::beginSpotSession()
{
    spotSession_ = SpotSession{};
    spotSession_.active = true;
    spotSession_.start = spots();
    emit spotSessionChanged();
}

void EngineController::commitSpotSession()
{
    if (!spotSession_.active) return;
    const bool changed = spots() != spotSession_.start;
    spotSession_ = SpotSession{};
    emit spotSessionChanged();
    if (changed) recordHistory(QStringLiteral("Spot removal"));
}

void EngineController::cancelSpotSession()
{
    if (!spotSession_.active) return;
    const QVariantList start = spotSession_.start;
    const bool changed = spots() != start;
    spotSession_ = SpotSession{};
    emit spotSessionChanged();
    if (!changed) return;
    filmControls_.insert(QStringLiteral("spots"), start);
    emit filmControlsChanged();
    markEditsDirty();
    scheduleRender();
}

bool EngineController::undoSpotEdit()
{
    if (!spotSession_.active || spotSession_.undo.isEmpty()) return false;
    const QVariantList previous = spotSession_.undo.takeLast();
    spotSession_.gesture.reset();
    spotSession_.redo.append(spots());
    filmControls_.insert(QStringLiteral("spots"), previous);
    emit filmControlsChanged();
    emit spotSessionChanged();
    markEditsDirty();
    scheduleRender();
    return true;
}

bool EngineController::redoSpotEdit()
{
    if (!spotSession_.active || spotSession_.redo.isEmpty()) return false;
    const QVariantList next = spotSession_.redo.takeLast();
    spotSession_.gesture.reset();
    spotSession_.undo.append(spots());
    filmControls_.insert(QStringLiteral("spots"), next);
    emit filmControlsChanged();
    emit spotSessionChanged();
    markEditsDirty();
    scheduleRender();
    return true;
}

void EngineController::requestSpotSource(const QVariantMap& spot, bool snap)
{
    dfee::NativeSpotSourceRequest request;
    request.filename = currentFile_.toStdString();
    request.spot = engineSpots({spot}).front();
    request.snap = snap;
    const QString id = spot.value("id").toString();
    for (const QPointF& t : spotSession_.tried.value(id))
        request.tried.push_back({static_cast<float>(t.x()), static_cast<float>(t.y())});
    const QString file = currentFile_;
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, file, id]() {
        worker->suggestSpotSource(request, file, id);
    }, Qt::QueuedConnection);
}

void EngineController::nextSpotSource(const QString& id)
{
    for (const QVariant& entry : spots()) {
        const QVariantMap spot = entry.toMap();
        if (spot.value("id").toString() != id) continue;
        QList<QPointF>& tried = spotSession_.tried[id];
        const QPointF current(spot.value("source_dx").toDouble(), spot.value("source_dy").toDouble());
        if (!current.isNull() && !tried.contains(current)) tried.append(current);
        requestSpotSource(spot, false);
        return;
    }
}

void EngineController::setVisualizeSpots(bool on)
{
    if (visualizeSpots_ == on) return;
    visualizeSpots_ = on;
    emit visualizeSpotsChanged();
    if (hasImage_) scheduleRender();
}

void EngineController::setVisualizeSpotsThreshold(double threshold)
{
    threshold = std::clamp(threshold, 0.0, 1.0);
    if (qFuzzyCompare(threshold + 1.0, visualizeSpotsThreshold_ + 1.0)) return;
    visualizeSpotsThreshold_ = threshold;
    emit visualizeSpotsChanged();
    if (hasImage_ && visualizeSpots_) scheduleRender();
}

QString EngineController::addSpot(double x, double y, double radius, const QString& mode, double feather, double opacity)
{
    if (currentFile_.isEmpty()) return {};
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    QVariantList list = spots();
    QVariantMap spot = withSpotUpdated({makeSpot(id, x, y, radius)}, id,
        {{"feather", feather}, {"opacity", opacity}}).first().toMap();
    if (mode == QLatin1String("clone")) spot.insert(QStringLiteral("mode"), mode);
    list.append(spot);
    setSpots(list, true, QStringLiteral("spot_add:") + id);
    // On the engine's thread: snap to the speck and choose the source, once; the
    // result is stored with the spot.
    requestSpotSource(spot, true);
    return id;
}

QString EngineController::addStroke(const QVariantList& points, double radius, const QString& mode,
                                    double feather, double opacity)
{
    if (currentFile_.isEmpty() || points.isEmpty()) return {};
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    QVariantMap stroke = makeStroke(id, points, radius, imageInfo_.value(QStringLiteral("width")).toInt(),
                                    imageInfo_.value(QStringLiteral("height")).toInt());
    stroke = withSpotUpdated({stroke}, id, {{"feather", feather}, {"opacity", opacity}}).first().toMap();
    if (mode == QLatin1String("clone")) stroke.insert(QStringLiteral("mode"), mode);
    QVariantList list = spots();
    list.append(stroke);
    setSpots(list, true, QStringLiteral("spot_add:") + id);
    requestSpotSource(stroke, false);   // a stroke is where it was painted: no snapping
    return id;
}

void EngineController::findDust(double sensitivity)
{
    if (currentFile_.isEmpty() || findingDust_) return;
    dfee::NativeFindDustRequest request;
    request.filename = currentFile_.toStdString();
    request.sensitivity = static_cast<float>(std::clamp(sensitivity, 0.0, 1.0));
    request.existing = engineSpots(spots());
    findingDust_ = true;
    emit spotSessionChanged();
    const QString file = currentFile_;
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, file]() {
        worker->findDust(request, file);
    }, Qt::QueuedConnection);
}

void EngineController::onDustFound(const QString& file, const QVariantList& found, const QString& error)
{
    findingDust_ = false;
    emit spotSessionChanged();
    if (file != currentFile_) return;
    if (!error.isEmpty()) {
        status_ = QStringLiteral("Find dust failed: ") + error;
        emit statusChanged();
        return;
    }
    status_ = found.isEmpty() ? QStringLiteral("No dust found.")
        : found.size() == 1 ? QStringLiteral("Found 1 speck of dust.")
        : QStringLiteral("Found %1 specks of dust.").arg(found.size());
    emit statusChanged();
    if (found.isEmpty()) return;
    QVariantList list = spots();
    list.append(withFreshIds(found, [] { return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8); }));
    setSpots(list, true, QStringLiteral("find_dust"));
}

void EngineController::updateSpot(const QString& id, const QVariantMap& fields)
{
    const bool commit = fields.value(QStringLiteral("commit"), true).toBool();
    setSpots(withSpotUpdated(spots(), id, fields), commit);
}

void EngineController::removeSpot(const QString& id)
{
    const QVariantList list = spots();
    const QVariantList remaining = withoutSpot(list, id);
    if (remaining.size() == list.size()) return;
    setSpots(remaining, true);
}

void EngineController::clearSpots()
{
    if (spots().isEmpty()) return;
    setSpots({}, true);
}

int EngineController::syncSpotsTo(const QStringList& photoPaths)
{
    if (!store_ || currentFile_.isEmpty()) return 0;
    const QVariantList mine = spots();
    int updated = 0;
    for (const QString& path : photoPaths) {
        if (isOpenPhoto(path)) continue;
        const auto rec = store_->load(path);
        QVariantMap controls = rec ? mergeOnDefaults(rec->controls) : defaultFilmControls();
        controls.insert(QStringLiteral("spots"), withFreshIds(mine, [] {
            return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        }));
        const QString stock = rec && stockIds_.contains(rec->stock) ? rec->stock : QStringLiteral("none");
        writeStepToStore(path, stock, controls, QStringLiteral("Sync spots"));
        ++updated;
    }
    return updated;
}

QPointF EngineController::sourceToView(double x, double y) const
{
    return ::sourceToView(filmControls_, imageInfo_.value(QStringLiteral("width")).toInt(),
                          imageInfo_.value(QStringLiteral("height")).toInt(), QPointF(x, y));
}

QPointF EngineController::viewToSource(double x, double y) const
{
    return ::viewToSource(filmControls_, imageInfo_.value(QStringLiteral("width")).toInt(),
                          imageInfo_.value(QStringLiteral("height")).toInt(), QPointF(x, y));
}

double EngineController::sourceLongEdgeToViewWidth(double radius) const
{
    return ::sourceLongEdgeToViewWidth(filmControls_, imageInfo_.value(QStringLiteral("width")).toInt(),
                                       imageInfo_.value(QStringLiteral("height")).toInt(), radius);
}

void EngineController::resetGeometry()
{
    filmControls_.insert("crop_x", 0.0);
    filmControls_.insert("crop_y", 0.0);
    filmControls_.insert("crop_w", 1.0);
    filmControls_.insert("crop_h", 1.0);
    filmControls_.insert("straighten_deg", 0.0);
    filmControls_.insert("rotate_quadrant", 0);
    filmControls_.insert("flip_h", false);
    filmControls_.insert("flip_v", false);
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Reset crop & rotate"));
    scheduleRender();
}

void EngineController::setAutoGrain(bool enabled)
{
    const bool isAuto = filmControls_.value("grain_auto").toBool();
    if (enabled == isAuto || grainResolving_) return;
    // Off starts the sliders at the film's own grain (100/100/50): no engine round-trip.
    setGrainAuto(filmControls_, enabled);
    emit filmControlsChanged();
    recordHistory(enabled ? QStringLiteral("Grain: auto") : QStringLiteral("Grain: custom"), "grain_auto");
    scheduleRender();
}

void EngineController::openFile(const QUrl& url)
{
    if (exporting_) {
        status_ = "Finish the current export before opening another image.";
        emit statusChanged();
        return;
    }

    // Spots placed on the photo being left become its one History step; the
    // session itself stays open for the next photo (see loadEditsFor).
    if (spotSession_.active) {
        commitSpotSession();
        spotSession_.active = true;
    }
    const QString file = url.toLocalFile();
    prefetchTimer_.stop();
    // A build of another photo is now a wrong guess; one of this photo is the open's
    // own work and is kept (the open waits for it, see postOpenToWorker).
    cancelPrefetchUnless(file);
    ++requestedOpenRevision_;
    logPreviewRevision("request", ++requestedPreviewRevision_);
    // Frames of the photo being left are older than this and are never shown again.
    photoFirstRevision_.store(requestedPreviewRevision_.load());
    setColorPickerActive(false);
    ++exposureComparisonEpoch_;
    if (exposureComparisonReady_) {
        exposureComparisonReady_ = false;
        emit exposureComparisonChanged();
    }
    previewDebounceTimer_.stop();
    // hasImageChanged is emitted only after currentFile names the new photo: the
    // canvas stand-in (embedded preview) binds to both and must not ask for the old one.
    const bool hadImage = std::exchange(hasImage_, false);
    status_ = "Loading " + QFileInfo(file).fileName();
    emit statusChanged();
    // The new image's history is set up by loadEditsFor when the open actually
    // dispatches (restored, or seeded on its first preview). Setting the seed flag
    // here instead would let a still-running render of the OUTGOING photo re-seed
    // that photo's history just before it is saved.

    if (workerBusy_) {
        // Stop an open of another photo still decoding: its result would never be
        // shown. Thread-safe; if the worker is rendering instead, the next open
        // resets the flag unused.
        if (file != currentFile_ && cancelOpens_) session_->cancel_pending_open();
        // Latch the latest file for the pending open; mark it as an open (not
        // a plain re-render) so onWorkerBusyChanged posts openAndRender, which
        // runs select_file + decode_raw before rendering.
        pendingFile_  = file;
        dirty_        = true;
        dirtyIsOpen_  = true;
        emit currentFileChanged();
        if (hadImage) emit hasImageChanged();
        // Do NOT update currentFile_ yet — the in-flight operation still owns
        // the session's decoded buffer.  currentFile_ is updated when the
        // deferred open actually fires.
        return;
    }

    flushEdits();                         // persist the outgoing photo first
    currentFile_ = file;
    emit currentFileChanged();
    if (hadImage) emit hasImageChanged();
    imageInfo_.clear();
    emit imageInfoChanged();
    resetLookTiles();
    if (!peekStock_.isEmpty()) { peekStock_.clear(); emit peekChanged(); }
    loadEditsFor(file);                   // before the first preview request
    workerBusy_  = true;
    postOpenToWorker();
}

// Posts the open of currentFile_ (workerBusy_ is already set). When that photo is being
// prefetched, the open waits for the build instead of decoding it a second time beside it.
void EngineController::postOpenToWorker()
{
    if (prefetchRunning_ && currentFile_ == prefetchInFlight_) {
        deferredOpen_ = true;
        return;
    }
    dfee::NativePreviewRenderRequest request = buildPreviewRequest();
    request.visualize_spots = visualizeSpots_;
    request.visualize_spots_threshold = static_cast<float>(visualizeSpotsThreshold_);
    const int detailMaxEdge = previewDetailMaxEdge_;
    const quint64 revision = requestedPreviewRevision_;
    const quint64 openRevision = requestedOpenRevision_;
    logPreviewRevision("dispatch", revision);
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, detailMaxEdge, revision, openRevision]() {
        worker->openAndRender(request, detailMaxEdge, revision, openRevision);
    }, Qt::QueuedConnection);
}

void EngineController::scheduleRender(bool fastGeometry)
{
    ++exposureComparisonEpoch_;
    if (exposureComparisonReady_) {
        exposureComparisonReady_ = false;
        emit exposureComparisonChanged();
    }
    if (currentFile_.isEmpty() || exporting_) return;
    logPreviewRevision("request", ++requestedPreviewRevision_);
    lastEditClock_.start();

    if (workerBusy_) {
        dirty_ = true;
        dirtyFastGeometry_ = fastGeometry;
        return;
    }

    // Coalesce high-frequency slider updates before taking the worker. This
    // keeps the GUI responsive and prevents an early drag value from starting
    // an expensive render that will immediately be superseded.
    // Throttle, not debounce: an idle worker starts on the next event-loop turn (which
    // still coalesces values that arrive together), and a busy worker keeps only the
    // latest request (dirty_). A restarting 90 ms debounce never fired during a drag.
    const bool fast = throttlePreviews_ || (fastGeometry && previewDetailMaxEdge_ <= 1024 &&
        stockId_ != QLatin1String("none") &&
        qgetenv("DFEE_RESEARCH_GEOMETRY_FAST_DISPATCH") != "0" &&
        qgetenv("DFEE_RESEARCH_GEOMETRY_CHECKPOINT") != "0");
    previewDebounceTimer_.start(fast ? 0 : 90);
}

void EngineController::requestExposureComparison()
{
    if (!hasImage_ || currentFile_.isEmpty() || exporting_ || exposureComparisonPending_ || !peekStock_.isEmpty()) return;
    if (workerBusy_ || previewDebounceTimer_.isActive()) {
        status_ = QStringLiteral("Wait for the current preview before comparing exposure.");
        emit statusChanged();
        return;
    }
    const auto request = buildPreviewRequest();
    const double ev = filmControls_.value(QStringLiteral("film_exposure_ev")).toDouble();
    const QVariantList values{std::clamp(ev - 1.0, -3.0, 3.0), ev, std::clamp(ev + 1.0, -3.0, 3.0)};
    const QString file = currentFile_;
    const QString stock = stockId_;
    const QVariantMap controls = filmControls_;
    const quint64 epoch = exposureComparisonEpoch_;
    exposureComparisonReady_ = false;
    exposureComparisonPending_ = true;
    workerBusy_ = true;
    emit exposureComparisonChanged();
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, values, file, stock, controls, epoch]() {
        worker->renderExposureComparison(request, values, file, stock, controls, epoch);
    }, Qt::QueuedConnection);
}

void EngineController::onExposureComparisonReady(const std::array<QImage, 3>& images, const QVariantList& values,
                                                 const QString& file, const QString& stock, const QVariantMap& controls,
                                                 quint64 epoch)
{
    exposureComparisonPending_ = false;
    exposureComparisonReady_ = epoch == exposureComparisonEpoch_ && file == currentFile() && stock == stockId_ && peekStock_.isEmpty() && controls == filmControls_
        && !images[0].isNull() && !images[1].isNull() && !images[2].isNull();
    if (exposureComparisonReady_) {
        provider_->setExposureImages(images);
        exposureComparisonValues_ = values;
        ++exposureComparisonRevision_;
    } else if (epoch == exposureComparisonEpoch_ && file == currentFile() && stock == stockId_ && controls == filmControls_) {
        status_ = QStringLiteral("Exposure comparison could not be rendered.");
        emit statusChanged();
    }
    emit exposureComparisonChanged();
}

void EngineController::selectExposureComparison(int index)
{
    if (!exposureComparisonReady_ || index < 0 || index >= exposureComparisonValues_.size()) return;
    setFilmControl(QStringLiteral("film_exposure_ev"), exposureComparisonValues_.at(index));
}

void EngineController::setColorPickerActive(bool active)
{
    active = active && hasImage_ && !currentStockMonochrome();
    if (colorPickerActive_ == active) return;
    colorPickerActive_ = active;
    emit colorPickerChanged();
}

void EngineController::pickColorFamily(double x, double y)
{
    if (!colorPickerActive_) return;
    setColorPickerActive(false);
    const int family = filmColorFamilyAt(provider_->imageForSampling(), x, y);
    if (family < 0) {
        status_ = QStringLiteral("No reliable color family in the selected area.");
        emit statusChanged();
        return;
    }
    emit colorFamilyPicked(family);
}

void EngineController::dispatchScheduledRender()
{
    if (currentFile_.isEmpty() || exporting_) return;

    if (workerBusy_) {
        dirty_ = true;
        return;
    }

    workerBusy_ = true;
    dfee::NativePreviewRenderRequest request = buildPreviewRequest();
    request.visualize_spots = visualizeSpots_;
    request.visualize_spots_threshold = static_cast<float>(visualizeSpotsThreshold_);
    const int detailMaxEdge = previewDetailMaxEdge_;
    const quint64 revision = requestedPreviewRevision_;
    logPreviewRevision("dispatch", revision);
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, detailMaxEdge, revision]() {
        worker->render(request, detailMaxEdge, revision);
    }, Qt::QueuedConnection);
}

void EngineController::setPreviewDetail(int maxEdge)
{
    const int bounded = maxEdge > 1024 ? 2048 : 1024;
    if (previewDetailMaxEdge_ == bounded) return;
    previewDetailMaxEdge_ = bounded;
    emit previewDetailChanged();
    if (hasImage_) scheduleRender();
}

dfee::NativePreviewRenderRequest EngineController::buildPreviewRequest() const
{
    return buildPreviewRequestFrom(filmControls_);
}

dfee::NativePreviewRenderRequest EngineController::buildPreviewRequestFrom(const QVariantMap& controls) const
{
    dfee::NativePreviewRenderRequest request;
    request.filename = currentFile_.toStdString();
    request.stock = (peekStock_.isEmpty() ? stockId_ : peekStock_).toStdString();
    request.effect_pipeline_version = "filmic_v5"; // negative/scan pipeline: grain on the negative, film spill bloom
    request.scene_analysis_version = 2;
    const QVariantMap character = controls.value(QStringLiteral("film_character")).toMap();
    if (character.value(QStringLiteral("version")).toInt() == 2)
        request.film_character_edit = QJsonDocument(QJsonObject::fromVariantMap(character)).toJson(QJsonDocument::Compact).toStdString();
    request.spots = engineSpots(controls.value(QStringLiteral("spots")).toList());
    request.exposure_placement = controls.value("exposure_placement").toString().toStdString();
    request.film_exposure_ev = static_cast<float>(controls.value("film_exposure_ev").toDouble());
    request.adaptive = controls.value("adaptive").toBool();
    request.highlight_rolloff = static_cast<float>(controls.value("highlight_rolloff").toDouble());
    request.film_contrast = static_cast<float>(controls.value("film_contrast").toDouble());
    request.crossover = static_cast<float>(controls.value("crossover").toDouble());
    request.develop_push = static_cast<float>(controls.value("develop_push").toDouble());
    request.scan_auto = controls.value("scan_auto").toBool();
    request.scan_punch = static_cast<float>(controls.value("scan_punch").toDouble());
    request.scan_highlights = static_cast<float>(controls.value("scan_highlights").toDouble());
    request.scan_shadows = static_cast<float>(controls.value("scan_shadows").toDouble());
    request.scan_fade = static_cast<float>(controls.value("scan_fade").toDouble());
    request.scan_fade_color = controls.value("scan_fade_color").toString().toStdString();
    request.scan_color = static_cast<float>(controls.value("scan_color").toDouble());
    request.scan_palette = static_cast<float>(controls.value("scan_palette").toDouble());
    request.scan_balance_warmth = static_cast<float>(controls.value("scan_balance_warmth").toDouble());
    request.scan_balance_tint = static_cast<float>(controls.value("scan_balance_tint").toDouble());
    request.scan_black = static_cast<float>(controls.value("scan_black").toDouble());
    request.scan_white = static_cast<float>(controls.value("scan_white").toDouble());
    request.profile_strength = static_cast<float>(controls.value("profile_strength").toDouble());
    request.shadow_lift = static_cast<float>(controls.value("shadow_lift").toDouble());
    request.film_color_density = static_cast<float>(controls.value("film_color_density").toDouble());
    request.emulsion_color_density = static_cast<float>(controls.value("emulsion_color_density").toDouble());
    request.highlight_color_hold = static_cast<float>(controls.value("highlight_color_hold").toDouble());
    request.shadow_color_retention = static_cast<float>(controls.value("shadow_color_retention").toDouble());
    const bool grainAuto = controls.value("grain_auto").toBool();
    request.grain = grainAuto ? "Auto" : "Custom";
    request.grain_strength = static_cast<float>(controls.value("grain_strength").toDouble());
    request.grain_size = static_cast<float>(controls.value("grain_size").toDouble());
    request.grain_roughness = static_cast<float>(controls.value("grain_roughness").toDouble());
    request.grain_amount_rel = static_cast<float>(controls.value("grain_amount_rel", -1.0).toDouble());
    request.grain_size_rel = static_cast<float>(controls.value("grain_size_rel", -1.0).toDouble());
    request.grain_character = static_cast<float>(controls.value("grain_character", -1.0).toDouble());
    request.grain_correlated = controls.value("grain_correlated").toBool();
    request.grain_model = controls.value("grain_model").toString().toStdString();
    request.halation = "Auto";
    request.halation_strength = static_cast<float>(controls.value("halation_strength").toDouble());
    request.halation_threshold = static_cast<float>(controls.value("halation_threshold").toDouble());
    request.halation_saturation = static_cast<float>(controls.value("halation_saturation").toDouble());
    request.halation_color = static_cast<float>(controls.value("halation_color").toDouble());
    request.bloom = static_cast<float>(controls.value("bloom").toDouble());

    // Shorthand: pull a numeric film control as float.
    const auto f = [&controls](const char* key) {
        return static_cast<float>(controls.value(key).toDouble());
    };

    // Rendered-input handling (every input: TIFFs and natively developed RAWs). We deliberately
    // do NOT plumb film_color_compression or palette_range: both are retired in the
    // engine (compression follows film_color_density; the palette_range pass was
    // removed), so their neutral struct defaults are correct. adaptation is a live
    // engine control but intentionally not surfaced, so its 1.0 default stands too.
    request.rendered_input = f("rendered_input");

    // Basic tone/colour
    request.exposure = f("exposure");
    request.contrast = f("contrast");
    request.highlights = f("highlights");
    request.shadows = f("shadows");
    request.whites = f("whites");
    request.blacks = f("blacks");
    request.midtones = f("midtones");
    request.temp = f("temp");
    request.tint = f("tint");
    request.saturation = f("saturation");
    request.vibrance = f("vibrance");

    // Detail & optics
    request.texture = f("texture");
    request.clarity = f("clarity");
    request.dehaze = f("dehaze");
    request.sharpness = f("sharpness");
    request.sharpness_mask = f("sharpness_mask");

    // Print finish
    request.print_stock = controls.value("print_stock").toString().toStdString();
    request.paper_finish = controls.value("paper_finish").toString().toStdString();
    request.print_strength = f("print_strength");
    request.print_c = f("print_c");
    request.print_m = f("print_m");
    request.print_y = f("print_y");
    request.print_contrast = f("print_contrast");
    request.print_black_point = f("print_black_point");
    request.print_auto_timing = controls.value("print_auto_timing", false).toBool();
    request.print_density = f("print_density");
    request.print_light_c = f("print_light_c");
    request.print_light_m = f("print_light_m");
    request.print_light_y = f("print_light_y");

    // Geometry (Phase 1)
    request.crop_x = f("crop_x");
    request.crop_y = f("crop_y");
    request.crop_w = f("crop_w");
    request.crop_h = f("crop_h");
    request.straighten_deg = f("straighten_deg");
    request.rotate_quadrant = controls.value("rotate_quadrant").toInt();
    request.flip_h = controls.value("flip_h").toBool();
    request.flip_v = controls.value("flip_v").toBool();

    // Colour grading — 3-way + global
    request.cg_shadow_hue = f("cg_shadow_hue");
    request.cg_shadow_sat = f("cg_shadow_sat");
    request.cg_shadow_lum = f("cg_shadow_lum");
    request.cg_midtone_hue = f("cg_midtone_hue");
    request.cg_midtone_sat = f("cg_midtone_sat");
    request.cg_midtone_lum = f("cg_midtone_lum");
    request.cg_highlight_hue = f("cg_highlight_hue");
    request.cg_highlight_sat = f("cg_highlight_sat");
    request.cg_highlight_lum = f("cg_highlight_lum");
    request.cg_global_hue = f("cg_global_hue");
    request.cg_global_sat = f("cg_global_sat");
    request.cg_global_lum = f("cg_global_lum");
    request.cg_balance = f("cg_balance");
    request.cg_blending = f("cg_blending");
    request.cg_crossbalance = f("cg_crossbalance");

    // HSL — 8 bands
    request.hsl_red_h = f("hsl_red_h");     request.hsl_red_s = f("hsl_red_s");         request.hsl_red_l = f("hsl_red_l");
    request.hsl_orange_h = f("hsl_orange_h"); request.hsl_orange_s = f("hsl_orange_s"); request.hsl_orange_l = f("hsl_orange_l");
    request.hsl_yellow_h = f("hsl_yellow_h"); request.hsl_yellow_s = f("hsl_yellow_s"); request.hsl_yellow_l = f("hsl_yellow_l");
    request.hsl_green_h = f("hsl_green_h");   request.hsl_green_s = f("hsl_green_s");     request.hsl_green_l = f("hsl_green_l");
    request.hsl_aqua_h = f("hsl_aqua_h");     request.hsl_aqua_s = f("hsl_aqua_s");       request.hsl_aqua_l = f("hsl_aqua_l");
    request.hsl_blue_h = f("hsl_blue_h");     request.hsl_blue_s = f("hsl_blue_s");       request.hsl_blue_l = f("hsl_blue_l");
    request.hsl_purple_h = f("hsl_purple_h"); request.hsl_purple_s = f("hsl_purple_s");   request.hsl_purple_l = f("hsl_purple_l");
    request.hsl_magenta_h = f("hsl_magenta_h"); request.hsl_magenta_s = f("hsl_magenta_s"); request.hsl_magenta_l = f("hsl_magenta_l");

    return request;
}

QVariantMap EngineController::exportSizePreview() const
{
    const int width = imageInfo_.value(QStringLiteral("width")).toInt();
    const int height = imageInfo_.value(QStringLiteral("height")).toInt();
    if (width <= 0 || height <= 0 || !exportPrefs_) return {};
    const dfee::NativePreviewRenderRequest r = buildPreviewRequest();
    dfee::GeometryParams g;
    g.crop_x = r.crop_x;
    g.crop_y = r.crop_y;
    g.crop_w = r.crop_w;
    g.crop_h = r.crop_h;
    g.straighten_deg = r.straighten_deg;
    g.rotate_quadrant = r.rotate_quadrant;
    g.flip_h = r.flip_h;
    g.flip_v = r.flip_v;
    const auto [frameW, frameH] = dfee::geometry_output_size(width, height, g);
    const dfee::NativeExportRequest request = applyExportPrefs({}, *exportPrefs_);
    const dfee::ExportSize size = dfee::resolve_export_size(frameW, frameH, request.size);
    // frame: the photo as cropped and rotated, for the locked ratio and the "from" size.
    return {{QStringLiteral("width"), size.width},
            {QStringLiteral("height"), size.height},
            {QStringLiteral("frameWidth"), frameW},
            {QStringLiteral("frameHeight"), frameH},
            {QStringLiteral("cropped"), size.cover_width != size.width || size.cover_height != size.height},
            {QStringLiteral("limited"), size.limited_by_source}};
}

dfee::NativeExportRequest EngineController::buildExportRequest() const
{
    dfee::NativeExportRequest request;
    static_cast<dfee::NativePreviewRenderRequest&>(request) = buildPreviewRequest();
    request.write_report = false;   // the desktop keeps no JSON report beside photos
    if (exportPrefs_) request = applyExportPrefs(std::move(request), *exportPrefs_);
    // No app version set: leave it empty so the engine writes "FilmLab <engine version>".
    const QString appVersion = QCoreApplication::applicationVersion();
    if (!appVersion.isEmpty()) request.software = ("FilmLab " + appVersion).toStdString();
    if (lightroomRoundTrip_) {
        // Lightroom's working TIFF: full size, unsharpened, no profile or metadata of ours.
        request.export_format = "tiff";
        request.tiff_compression = "none";
        request.size = dfee::ExportSizeSettings{};
        request.sharpening = dfee::OutputSharpening{};
        request.jpeg_max_kb = 0;
        request.embed_color_profile = false;
        request.metadata.strip_all = true;
        request.output_path = std::filesystem::path(currentFile_.toStdString());
    } else if (!pendingExportPath_.isEmpty()) {
        request.output_path = std::filesystem::path(QDir::toNativeSeparators(pendingExportPath_).toStdWString());
    }
    return request;
}

// --- Callbacks marshalled back to the GUI thread ---

void EngineController::onSpotModes(const QStringList& modes)
{
    if (modes == spotModes_) return;
    spotModes_ = modes;
    emit spotModesChanged();
}

void EngineController::onSpotSourceSuggested(const QString& file, const QString& id, const QVariantMap& result)
{
    if (!result.value("ok").toBool() || file != currentFile_) return;
    const bool resample = result.value("resample").toBool();
    for (const QVariant& entry : spots()) {
        const QVariantMap spot = entry.toMap();
        if (spot.value("id").toString() != id) continue;
        // A new spot takes its source once, unless the user has set one meanwhile.
        const bool hasSource = spot.value("source_dx").toDouble() != 0.0 || spot.value("source_dy").toDouble() != 0.0;
        if (hasSource && !resample) return;
        QVariantMap fields{{"source_dx", result.value("source_dx")}, {"source_dy", result.value("source_dy")}};
        if (!resample && result.value("snapped").toBool()) {
            fields.insert("x", result.value("x"));
            fields.insert("y", result.value("y"));
            fields.insert("radius", result.value("radius"));
        }
        const QVariantList updated = withSpotUpdated(spots(), id, fields);
        if (spotSession_.active) {
            // Part of the edit that placed (or re-sourced) the spot: no undo step of its own.
            filmControls_.insert(QStringLiteral("spots"), updated);
            emit filmControlsChanged();
            markEditsDirty();
            scheduleRender();
        } else {
            setSpots(updated, true, QStringLiteral("spot_add:") + id);
        }
        return;
    }
}

void EngineController::onScanAutoBalance(const QVariantMap& balance)
{
    if (balance == scanAutoBalance_) return;
    scanAutoBalance_ = balance;
    emit scanAutoBalanceChanged();
}

void EngineController::onPreviewReady(quint64 revision)
{
    logPreviewRevision("ready", revision);
    shownPreviewRevision_ = revision;
    if (pendingSeed_) {
        pendingSeed_ = false;
        seedHistory(QStringLiteral("Import"));
    }
    if (dirtyIsOpen_) return;
    hasImage_ = true;
    emit hasImageChanged();
    maybeSchedulePrefetch();
    previewRevision_++;
    emit previewChanged();
    if (unsupportedCharacter(filmControls_.value(QStringLiteral("film_character"))))
        status_ = QStringLiteral("Unsupported film character data preserved; its appearance is not applied.");
    else
        status_.clear();
    emit statusChanged();
}

void EngineController::onBeforeReady(bool ok)
{
    hasBefore_ = ok;
    beforeRevision_++;
    emit beforeChanged();
}

void EngineController::onHistogram(
    const QVariantList& r, const QVariantList& g, const QVariantList& b, const QVariantList& scope)
{
    histogramR_ = r;
    histogramG_ = g;
    histogramB_ = b;
    vectorscope_ = scope;
    emit histogramChanged();
}

void EngineController::exportImage()
{
    if (currentFile_.isEmpty()) return;
    if (exporting_) return;
    pendingExportPath_.clear();
    if (!lightroomRoundTrip_) {
        const QVariantMap target = exportTarget();
        if (target.value(QStringLiteral("skip")).toBool()) {
            status_ = QStringLiteral("Skipped: %1 already exists in %2")
                          .arg(target.value(QStringLiteral("fileName")).toString(),
                               QDir::toNativeSeparators(target.value(QStringLiteral("folder")).toString()));
            emit statusChanged();
            return;
        }
        const QString folder = target.value(QStringLiteral("folder")).toString();
        if (!QDir().mkpath(folder)) {
            status_ = QStringLiteral("Export failed: can't create the folder %1").arg(QDir::toNativeSeparators(folder));
            emit statusChanged();
            return;
        }
        pendingExportPath_ = target.value(QStringLiteral("path")).toString();
    }
    endPeek();                            // export the applied film, never a hovered one
    flushEdits();
    // The export snapshot is built below, so a queued preview would only spend
    // memory and CPU on an image the user is about to save at full resolution.
    previewDebounceTimer_.stop();
    dirty_ = false;
    status_ = "Exporting…";
    emit statusChanged();
    exporting_ = true;
    emit exportingChanged();
    status_ = lightroomRoundTrip_
        ? "Rendering and saving the Lightroom working TIFF..."
        : "Exporting full resolution...";
    emit statusChanged();
    const dfee::NativeExportRequest request = buildExportRequest();
    cancelPrefetchUnless(QString());      // free memory and cores for the full-resolution export
    QMetaObject::invokeMethod(worker_, [worker = worker_, request]() {
        worker->exportImage(request);
    }, Qt::QueuedConnection);
}

void EngineController::onExportDone(const QString& msg)
{
    exporting_ = false;
    emit exportingChanged();
    maybeSchedulePrefetch();
    if (!lightroomRoundTrip_ && msg.startsWith(QLatin1String("Exported:")) && !pendingExportPath_.isEmpty()) {
        lastExportPath_ = pendingExportPath_;
        emit lastExportPathChanged();
        if (exportPrefs_) exportPrefs_->noteExported(lastExportPath_);
    }
    pendingExportPath_.clear();
    const bool savedToLightroom = lightroomRoundTrip_ && msg.startsWith("Exported:");
    status_ = savedToLightroom ? "Saved. Returning to Lightroom..." : msg;
    emit statusChanged();
    qDebug() << "DFEE export:" << msg;
    if (savedToLightroom) {
        // Lightroom owns the external-editor session and refreshes its TIFF
        // after the editor process returns. Close only after the atomic
        // replacement has completed; failed exports intentionally stay open.
        QTimer::singleShot(350, this, []() { QCoreApplication::quit(); });
    } else {
        // Starting the export dropped any pending preview (an ended peek, an edit made
        // just before): bring the canvas back to the applied look. That render going
        // idle also restarts the Films tiles.
        scheduleRender();
    }
}

void EngineController::onAutoGrainResolved(bool ok, double strength, double size,
                                           double roughness, const QString& error)
{
    grainResolving_ = false;
    emit grainResolvingChanged();
    if (grainRequestFile_ != currentFile_) return;  // the photo changed while resolving
    if (!ok) {
        status_ = "Could not resolve Auto grain: " + error;
        emit statusChanged();
        if (qEnvironmentVariableIsSet("DFEE_SELFTEST_GRAIN")) {
            qDebug() << "SELFTEST Auto grain resolution failed:" << error;
        }
        return;
    }
    filmControls_.insert("grain_auto", false);
    filmControls_.insert("grain_strength", strength);
    filmControls_.insert("grain_size", size);
    filmControls_.insert("grain_roughness", roughness);
    emit filmControlsChanged();
    recordHistory(QStringLiteral("Grain: custom"), "grain_auto");
    if (qEnvironmentVariableIsSet("DFEE_SELFTEST_GRAIN")) {
        qDebug() << "SELFTEST Auto grain materialized" << strength << size << roughness;
    }
    scheduleRender();
}

void EngineController::onRenderFailed(const QString& msg)
{
    status_ = msg;
    emit statusChanged();
    qDebug() << "DFEE:" << msg;
}

void EngineController::onOpenFailed(const QString& msg)
{
    // A newer open queued behind this one keeps its own file; only clear if the
    // failed file is still the current one.
    if (!dirtyIsOpen_) {
        currentFile_.clear();
        emit currentFileChanged();
        imageInfo_.clear();
        emit imageInfoChanged();
        pendingSeed_ = false;
        if (hasImage_) {
            hasImage_ = false;
            emit hasImageChanged();
        }
        if (hasBefore_) {
            hasBefore_ = false;
            emit beforeChanged();
        }
    }
    status_ = msg;
    emit statusChanged();
    qDebug() << "DFEE:" << msg;
}

void EngineController::onWorkerBusyChanged(bool busy)
{
    workerBusy_ = busy;
    if (!busy && dirty_) {
        dirty_ = false;

        if (dirtyIsOpen_) {
            // A new file was opened while the worker was busy.  We must run
            // select_file + decode_raw for the new file before rendering — a
            // plain render() would use the OLD decoded buffer.
            dirtyIsOpen_  = false;
            dirtyFastGeometry_ = false;
            flushEdits();                 // the outgoing photo's state is still loaded
            currentFile_  = pendingFile_;
            pendingFile_.clear();
            emit currentFileChanged();
            imageInfo_.clear();
            emit imageInfoChanged();
            resetLookTiles();
            if (!peekStock_.isEmpty()) { peekStock_.clear(); emit peekChanged(); }
            loadEditsFor(currentFile_);

            workerBusy_ = true;
            postOpenToWorker();
        } else {
            // Just a parameter change (stock / exposure / shadow lift); the
            // file is already decoded — a render-only kick is correct.
            const bool fastGeometry = dirtyFastGeometry_;
            dirtyFastGeometry_ = false;
            scheduleRender(fastGeometry);
        }
    } else if (!busy) {
        pumpLookTiles();
    }
}

// ── Prefetch (fix 6b) ───────────────────────────────────────────────────
// The neighbour photo is decoded on its own low-priority thread with a small core
// budget, so it never blocks the render worker: edits and renders run beside it. Only
// the finished result is installed into the session, on the render worker.

namespace {
constexpr int kPrefetchDelayMs = 300;    // after the photo is shown
}

void EngineController::setPrefetchHint(const QUrl& url)
{
    prefetchHint_ = url.isEmpty() ? QString() : url.toLocalFile();
    maybeSchedulePrefetch();
}

void EngineController::maybeSchedulePrefetch()
{
    if (!prefetchNext_ || prefetchRunning_ || prefetchHint_.isEmpty() || prefetchHint_ == currentFile_ ||
        !hasImage_ || exporting_) {
        return;
    }
    if (currentFile_ + QLatin1Char('\n') + prefetchHint_ == prefetchAttempted_) return;
    prefetchTimer_.start(kPrefetchDelayMs);
}

void EngineController::startPrefetch()
{
    if (!prefetchNext_ || prefetchRunning_ || prefetchHint_.isEmpty() || prefetchHint_ == currentFile_ ||
        !hasImage_ || exporting_) {
        return;
    }
    const QString key = currentFile_ + QLatin1Char('\n') + prefetchHint_;
    if (key == prefetchAttempted_) return;
    prefetchAttempted_ = key;
    prefetchRunning_ = true;
    prefetchInFlight_ = prefetchHint_;
    // Armed only while no build runs (prefetchRunning_ was false), so this never
    // un-cancels a build that is still stopping.
    session_->allow_prefetch();
    const QString file = prefetchHint_;
    const int threads = prefetchThreads_;
    dfee::EngineSession* session = session_.get();
    QMetaObject::invokeMethod(&prefetchContext_, [this, session, file, threads]() {
        QElapsedTimer clock;
        clock.start();
        std::shared_ptr<dfee::EngineSession::PrefetchBuild> build;
        {
            const dfee::ScopedThreadBudget budget(threads);
            dfee::NativeSelectRequest request;
            request.filename = file.toStdString();
            build = session->build_prefetch(request);
        }
        const qint64 ms = clock.elapsed();
        QMetaObject::invokeMethod(this, [this, file, build, ms]() { onPrefetchBuilt(file, build, ms); },
                                  Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void EngineController::cancelPrefetchUnless(const QString& keep)
{
    if (prefetchRunning_ && prefetchInFlight_ != keep) session_->cancel_prefetch();
}

void EngineController::onPrefetchBuilt(const QString& file,
                                       const std::shared_ptr<dfee::EngineSession::PrefetchBuild>& build,
                                       qint64 ms)
{
    prefetchRunning_ = false;
    prefetchInFlight_.clear();
    const QString status = build ? QString::fromStdString(dfee::EngineSession::prefetch_build_status(*build))
                                 : QStringLiteral("error");
    // A cancelled build (wrong guess, export) may be tried again later.
    if (status == QLatin1String("cancelled")) prefetchAttempted_.clear();
    // Installed on the render worker, the session's thread, ahead of any open posted
    // after this point, so that open finds it.
    QMetaObject::invokeMethod(worker_, [worker = worker_, build, file, status, ms]() {
        worker->installPrefetch(build, file, status, ms);
    }, Qt::QueuedConnection);
    if (deferredOpen_) {
        deferredOpen_ = false;
        if (dirty_ && dirtyIsOpen_) {
            // The user has already moved on from the photo that waited for this build.
            onWorkerBusyChanged(false);
        } else {
            postOpenToWorker();
        }
    }
    maybeSchedulePrefetch();
}

void EngineController::stopPrefetchThread()
{
    prefetchTimer_.stop();
    if (session_) session_->cancel_prefetch();
    prefetchThread_.quit();
    prefetchThread_.wait();
}

// ── Peek ────────────────────────────────────────────────────────────────

void EngineController::beginPeek(const QString& stockId)
{
    if (stockId == stockId_) { endPeek(); return; }   // hovering the applied film
    if (peekStock_ == stockId || currentFile_.isEmpty()) return;
    peekStock_ = stockId;
    emit peekChanged();
    scheduleRender();
}

void EngineController::endPeek()
{
    if (peekStock_.isEmpty()) return;
    peekStock_.clear();
    emit peekChanged();
    scheduleRender();
}

// ── Films tiles ─────────────────────────────────────────────────────────

namespace { constexpr int kLookTileEdge = 256; }

QVariantMap EngineController::lookTiles() const
{
    QVariantMap tiles;
    for (auto it = tileEpochs_.cbegin(); it != tileEpochs_.cend(); ++it) {
        tiles.insert(it.key(), static_cast<int>(it.value()));
    }
    return tiles;
}

void EngineController::requestLookTiles(const QStringList& stockIds)
{
    wantedTiles_ = stockIds;
    rebuildTileQueue();
    pumpLookTiles();
}

void EngineController::bumpLookEpoch()
{
    ++lookEpoch_;
    failedTiles_.clear();
    rebuildTileQueue();                  // old tiles stay visible until replaced
    // Not now: the edit that bumped the epoch schedules its preview right after this
    // signal returns. Pumping on the next turn sees that preview's debounce and lets
    // it go first.
    QTimer::singleShot(0, this, &EngineController::pumpLookTiles);
}

void EngineController::resetLookTiles()
{
    ++lookEpoch_;
    tileEpochs_.clear();
    failedTiles_.clear();
    if (lookProvider_) lookProvider_->clear();
    rebuildTileQueue();
}

void EngineController::rebuildTileQueue()
{
    tileQueue_.clear();
    for (const QString& id : std::as_const(wantedTiles_)) {
        if (id == tileInFlight_ || failedTiles_.contains(id)) continue;
        if (tileEpochs_.value(id, 0) != lookEpoch_) tileQueue_.append(id);
    }
    if (developTilesWanted_) {
        for (const DevelopLook& look : developLooks()) {
            const QString id = QStringLiteral("look:") + look.id;
            if (id == tileInFlight_ || failedTiles_.contains(id)) continue;
            if (tileEpochs_.value(id, 0) != lookEpoch_) tileQueue_.append(id);
        }
    }
    emit lookTilesChanged();
}

// Tiles are the lowest priority: only when the worker is idle and nothing else
// waits — a pending open/preview (dirty_), a slider debounce, an export or an
// auto-grain resolve all go first. One tile in flight at a time.
void EngineController::pumpLookTiles()
{
    if (workerBusy_ || dirty_ || exporting_ || grainResolving_ || !hasImage_ || !lookProvider_ ||
        currentFile_.isEmpty() || previewDebounceTimer_.isActive() || tileQueue_.isEmpty()) {
        return;
    }
    if (holdTilesWhileEditing_) {
        const int hold = preview_scheduling::tileHoldRemainingMs(
            lastEditClock_.isValid() ? lastEditClock_.elapsed() : -1);
        if (hold > 0) {
            tileHoldTimer_.start(hold);
            return;
        }
    }
    const QString stock = tileQueue_.takeFirst();
    tileInFlight_ = stock;
    workerBusy_ = true;
    dfee::NativeLookProxyRequest request;
    if (stock.startsWith(QStringLiteral("look:"))) {
        // A Develop Look on the current film: the Look's controls over the current edit.
        request.look = buildPreviewRequestFrom(
            ::applyDevelopLook(filmControls_, stock.mid(5), reversalStocks_.value(stockId_, false)));
    } else {
        request.look = buildPreviewRequest();
        request.look.stock = stock.toStdString();
    }
    request.max_edge = kLookTileEdge;
    const qulonglong epoch = lookEpoch_;
    QMetaObject::invokeMethod(worker_, [worker = worker_, request, stock, epoch]() {
        worker->renderLookProxy(request, stock, epoch);
    }, Qt::QueuedConnection);
    emit lookTilesChanged();
}

void EngineController::onLookProxyReady(const QString& stockId, qulonglong epoch, const QImage& image)
{
    tileInFlight_.clear();
    if (epoch == lookEpoch_) {
        if (image.isNull()) {
            failedTiles_.insert(stockId);
        } else {
            if (lookProvider_) lookProvider_->setImage(stockId, image);
            tileEpochs_.insert(stockId, epoch);
        }
    } else if (wantedTiles_.contains(stockId) && !tileQueue_.contains(stockId)) {
        tileQueue_.append(stockId);      // rendered for an older look: do it again
    }
    emit lookTilesChanged();
}

// ── Edit history ────────────────────────────────────────────────────────

bool EngineController::isPerPhotoKey(const QString& key)
{
    return ::isPerPhotoKey(key);
}

QString EngineController::friendlyLabel(const QString& key)
{
    // History labels use the inspector's names (desktop/qml/v2/inspector), so a step
    // reads the same as the control that made it.
    static const QHash<QString, QString> names = {
        {"exposure_placement", "Exposure placement"}, {"film_exposure_ev", "Film exposure"},
        {"adaptive", "Adaptive scene tone"}, {"rendered_input", "Preserve rendered tone"},
        {"highlight_rolloff", "Highlight rolloff"}, {"film_contrast", "Film contrast"},
        {"crossover", "Tonal cast"}, {"develop_push", "Push/Pull"}, {"profile_strength", "Film strength"},
        {"shadow_lift", "Shadow lift"}, {"film_color_density", "Color density"},
        {"emulsion_color_density", "Color boost"}, {"highlight_color_hold", "Highlight saturation"},
        {"shadow_color_retention", "Shadow saturation"}, {"grain_strength", "Grain strength"},
        {"grain_size", "Grain size"}, {"grain_roughness", "Grain roughness"},
        {"grain_amount_rel", "Grain amount"}, {"grain_size_rel", "Grain size"}, {"grain_character", "Grain character"},
        {"halation_strength", "Halation strength"}, {"halation_threshold", "Halation threshold"},
        {"halation_saturation", "Halation saturation"}, {"halation_color", "Halation color"},
        {"bloom", "Bloom"}, {"exposure", "Brightness"}, {"contrast", "Contrast"},
        {"highlights", "Highlights"}, {"shadows", "Shadow detail"}, {"whites", "Whites"},
        {"blacks", "Shadow depth"}, {"midtones", "Midtones"}, {"temp", "Temperature"},
        {"tint", "Tint"}, {"saturation", "Saturation"}, {"vibrance", "Vibrance"},
        {"texture", "Texture"}, {"clarity", "Clarity"}, {"dehaze", "Dehaze"},
        {"sharpness", "Sharpening"}, {"sharpness_mask", "Sharpening mask"},
        {"print_stock", "Print stock"}, {"paper_finish", "Paper finish"}, {"print_strength", "Print strength"},
        {"print_c", "Color head: cyan"}, {"print_m", "Color head: magenta"}, {"print_y", "Color head: yellow"},
        {"print_contrast", "Print contrast"}, {"print_black_point", "Paper black"},
        {"print_auto_timing", "Auto timing"}, {"print_density", "Print density"},
        {"print_light_c", "Printer light: cyan"}, {"print_light_m", "Printer light: magenta"},
        {"print_light_y", "Printer light: yellow"},
        {"straighten_deg", "Straighten"}, {"cg_crossbalance", "Split toning"},
        {"flip_h", "Flip horizontal"}, {"flip_v", "Flip vertical"}, {"grain_auto", "Auto grain"},
        {"grain_correlated", "Correlated grain"},
    };
    const auto it = names.constFind(key);
    if (it != names.cend()) return it.value();
    if (const auto scan = scanControlLabels().constFind(key); scan != scanControlLabels().cend()) return scan.value();
    if (key.startsWith(QStringLiteral("cg_"))) return QStringLiteral("Color grading");
    if (key.startsWith(QStringLiteral("hsl_"))) return QStringLiteral("Color mixer");
    if (key.startsWith(QStringLiteral("crop_"))) return QStringLiteral("Crop");
    return key;
}

void EngineController::recordHistory(const QString& label, const QString& coalesceKey)
{
    if (currentFile_.isEmpty() || historyIndex_ < 0) return;  // no history before baseline
    // Drop any redo tail — a new edit replaces the abandoned future.
    if (historyIndex_ < int(history_.size()) - 1) {
        history_.erase(history_.begin() + historyIndex_ + 1, history_.end());
    }
    HistoryEntry entry{label, coalesceKey, stockId_, filmControls_};
    if (!coalesceKey.isEmpty() && !history_.isEmpty()
        && history_.last().coalesceKey == coalesceKey) {
        history_.last() = entry;      // merge consecutive same-control edits
    } else {
        history_.append(entry);
        historyIndex_ = int(history_.size()) - 1;
    }
    emit historyChanged();
    markEditsDirty();
}

void EngineController::seedHistory(const QString& label)
{
    // A spot session carries on to the next photo, starting from that photo's spots.
    if (spotSession_.active) beginSpotSession();
    history_.clear();
    history_.append(HistoryEntry{label, QString(), stockId_, filmControls_});
    historyIndex_ = 0;
    emit historyChanged();
}

void EngineController::restoreHistory(int internalIndex)
{
    if (internalIndex < 0 || internalIndex >= int(history_.size())) return;
    historyIndex_ = internalIndex;
    const HistoryEntry& e = history_.at(internalIndex);
    filmControls_ = e.controls;
    filmExposure_ = filmControls_.value("film_exposure_ev").toDouble();
    shadowLift_ = filmControls_.value("shadow_lift").toDouble();
    if (stockId_ != e.stock) {
        stockId_ = e.stock;
        emit stockChanged();
    }
    emit filmControlsChanged();
    emit paramsChanged();
    emit historyChanged();
    scheduleRender();
    markEditsDirty();
    // Jumping in History during a spot session restarts the session from there.
    if (spotSession_.active) beginSpotSession();
}

// ── Per-photo memory ────────────────────────────────────────────────────

QVariantMap EngineController::sparseControls(const QVariantMap& controls)
{
    const QVariantMap defaults = defaultFilmControls();
    QVariantMap sparse;
    for (auto it = controls.cbegin(); it != controls.cend(); ++it) {
        if (!defaults.contains(it.key()) || scanKeyAlwaysStored(it.key())) { sparse.insert(it.key(), it.value()); continue; }
        if (!sameControls({{it.key(), it.value()}}, {{it.key(), defaults.value(it.key())}})) {
            sparse.insert(it.key(), it.value());
        }
    }
    return sparse;
}

QVariantMap EngineController::mergeOnDefaults(const QVariantMap& sparse)
{
    QVariantMap controls = defaultFilmControls();
    for (auto it = sparse.cbegin(); it != sparse.cend(); ++it) {
        controls.insert(it.key(), it.value());
    }
    if (!sparse.contains("grain_model") && sparse.contains("grain_correlated"))
        controls.insert("grain_model", sparse.value("grain_correlated").toBool() ? "correlated" : "classic");
    migrateStoredScan(controls, sparse);   // edits saved before Develop & Scan render as before
    migrateStoredPrint(controls);          // Editorial Matte is now the Matte paper finish
    return controls;
}

// Value-wise equality that treats 150 and 150.0 as equal (JSON returns doubles).
bool EngineController::sameControls(const QVariantMap& a, const QVariantMap& b)
{
    if (a.size() != b.size()) return false;
    for (auto it = a.cbegin(); it != a.cend(); ++it) {
        const auto other = b.constFind(it.key());
        if (other == b.cend()) return false;
        const QVariant& x = it.value();
        const QVariant& y = other.value();
        if (x.metaType().id() == QMetaType::QVariantMap || y.metaType().id() == QMetaType::QVariantMap) {
            if (x.metaType().id() != QMetaType::QVariantMap || y.metaType().id() != QMetaType::QVariantMap ||
                !sameControls(x.toMap(), y.toMap())) return false;
            continue;
        }
        if (x.metaType().id() == QMetaType::QVariantList || y.metaType().id() == QMetaType::QVariantList) {
            if (x != y) return false;
            continue;
        }
        bool okX = false, okY = false;
        const double dx = x.toDouble(&okX);
        const double dy = y.toDouble(&okY);
        const bool numeric = okX && okY && x.typeId() != QMetaType::QString && y.typeId() != QMetaType::QString;
        if (numeric ? !qFuzzyCompare(dx + 1.0, dy + 1.0) : x.toString() != y.toString()) return false;
    }
    return true;
}

bool EngineController::isEdited() const
{
    return stockId_ != QStringLiteral("none") || !sameControls(filmControls_, defaultFilmControls());
}

void EngineController::loadEditsFor(const QString& file)
{
    saveTimer_.stop();
    filmControls_ = defaultFilmControls();
    QString stock = QStringLiteral("none");
    history_.clear();
    historyIndex_ = -1;
    pendingSeed_ = true;                  // seed "Import" on first preview unless restored
    if (store_ && !lightroomRoundTrip_) {
        if (const auto rec = store_->load(file)) {
            filmControls_ = mergeOnDefaults(rec->controls);
            stock = stockIds_.contains(rec->stock) ? rec->stock : QStringLiteral("none");
            for (const StoredHistoryStep& s : rec->history) {
                history_.append(HistoryEntry{s.label, s.coalesceKey,
                    stockIds_.contains(s.stock) ? s.stock : QStringLiteral("none"),
                    mergeOnDefaults(s.controls)});
            }
            if (!history_.isEmpty()) {
                historyIndex_ = std::clamp(rec->historyIndex, 0, int(history_.size()) - 1);
                pendingSeed_ = false;
            }
        }
    }
    const QVariant character = filmControls_.value(QStringLiteral("film_character"));
    QString characterError;
    if (character.metaType().id() != QMetaType::QVariantMap ||
        (!character.toMap().isEmpty() && !FilmCharacterEdit::validate(QJsonObject::fromVariantMap(character.toMap()), &characterError))) {
        status_ = QStringLiteral("Unsupported film character data preserved; its appearance is not applied.");
        emit statusChanged();
    }
    filmExposure_ = filmControls_.value("film_exposure_ev").toDouble();
    shadowLift_ = filmControls_.value("shadow_lift").toDouble();
    if (stockId_ != stock) {
        stockId_ = stock;
        emit stockChanged();
    }
    if (grainResolving_) {
        grainResolving_ = false;
        emit grainResolvingChanged();
    }
    emit filmControlsChanged();
    emit paramsChanged();
    emit historyChanged();
    // A spot session carries on to this photo, starting from its own spots.
    if (spotSession_.active) beginSpotSession();
}

void EngineController::saveEditsFor(const QString& file)
{
    if (!store_ || lightroomRoundTrip_ || file.isEmpty() || history_.isEmpty()) return;
    EditRecord rec;
    rec.stock = stockId_;
    rec.controls = sparseControls(filmControls_);
    for (const HistoryEntry& e : history_) {
        rec.history.append({e.label, e.coalesceKey, e.stock, sparseControls(e.controls)});
    }
    rec.historyIndex = historyIndex_;
    store_->save(file, rec, isEdited());
}

void EngineController::markEditsDirty()
{
    if (store_ && !lightroomRoundTrip_) saveTimer_.start();
}

void EngineController::flushEdits()
{
    saveTimer_.stop();
    saveEditsFor(currentFile_);
}

void EngineController::onImageInfo(const QVariantMap& info)
{
    imageInfo_ = info;
    emit imageInfoChanged();
}

QVariantList EngineController::history() const
{
    QVariantList out;                 // newest-first for the UI
    for (int i = int(history_.size()) - 1; i >= 0; --i) {
        QVariantMap m;
        m["label"] = history_.at(i).label;
        out.append(m);
    }
    return out;
}

void EngineController::undo()      { if (canUndo()) restoreHistory(historyIndex_ - 1); }
void EngineController::redo()      { if (canRedo()) restoreHistory(historyIndex_ + 1); }
void EngineController::jumpToHistory(int displayRow)
{
    restoreHistory(int(history_.size()) - 1 - displayRow);
}

// ── Presets ─────────────────────────────────────────────────────────────

QString EngineController::presetsDir() const
{
    // DFEE_PRESETS_DIR keeps UI tests out of the user's Documents.
    const QString override = qEnvironmentVariable("DFEE_PRESETS_DIR");
    const QString dir = !override.isEmpty()
        ? override
        : QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
              + QStringLiteral("/Film Lab/Presets");
    QDir().mkpath(dir);
    return dir;
}

QVariantMap EngineController::captureRecipe() const
{
    QVariantMap controls;
    for (auto it = filmControls_.cbegin(); it != filmControls_.cend(); ++it) {
        if (!isPerPhotoKey(it.key())) controls.insert(it.key(), it.value());
    }
    QVariantMap recipe;
    recipe["stock"] = stockId_;
    recipe["controls"] = controls;
    return recipe;
}

void EngineController::applyRecipe(const QVariantMap& recipe, const QString& label)
{
    const QString newStock = recipe.value("stock").toString();
    QVariantMap controls = recipe.value("controls").toMap();
    migrateStoredPrint(controls);   // a preset saved with Editorial Matte: its stock file has moved
    const QString characterKey = QStringLiteral("film_character");
    if (unsupportedCharacter(filmControls_.value(characterKey)) && controls.contains(characterKey) &&
        controls.value(characterKey) != filmControls_.value(characterKey)) {
        status_ = QStringLiteral("Look not applied: unsupported film character data would be replaced.");
        emit statusChanged();
        return;
    }
    for (auto it = controls.cbegin(); it != controls.cend(); ++it) {
        if (isPerPhotoKey(it.key())) continue;
        filmControls_.insert(it.key(), it.value());
    }
    if (!controls.contains("grain_model") && controls.contains("grain_correlated"))
        filmControls_.insert("grain_model", controls.value("grain_correlated").toBool() ? "correlated" : "classic");
    const QVariant character = filmControls_.value(QStringLiteral("film_character"));
    QString characterError;
    if (character.metaType().id() != QMetaType::QVariantMap ||
        (!character.toMap().isEmpty() && !FilmCharacterEdit::validate(QJsonObject::fromVariantMap(character.toMap()), &characterError))) {
        status_ = QStringLiteral("Unsupported film character data preserved; its appearance is not applied.");
        emit statusChanged();
    }
    filmExposure_ = filmControls_.value("film_exposure_ev").toDouble();
    shadowLift_ = filmControls_.value("shadow_lift").toDouble();
    if (!newStock.isEmpty() && stockId_ != newStock) {
        stockId_ = newStock;
        emit stockChanged();
    }
    emit filmControlsChanged();
    emit paramsChanged();
    recordHistory(label);
    scheduleRender();
}

// ── Copy look / Paste look ──────────────────────────────────────────────

QString EngineController::copiedLookLabel() const
{
    if (copiedLook_.isEmpty()) return {};
    const QString stock = copiedLook_.value(QStringLiteral("stock")).toString();
    if (stock == QLatin1String("none")) return QStringLiteral("No film");
    const int i = stockIds_.indexOf(stock);
    return i >= 0 ? stockNames_.at(i) : stock;
}

void EngineController::setCopiedLook(const QVariantMap& look)
{
    copiedLook_ = look;
    uiSettings()->setValue(kCopiedLookKey,
        QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(look)).toJson(QJsonDocument::Compact)));
    emit copiedLookChanged();
}

bool EngineController::isOpenPhoto(const QString& photoPath) const
{
    const auto norm = [](const QString& p) { return QDir::cleanPath(QDir::fromNativeSeparators(p)); };
    return !currentFile_.isEmpty() && norm(photoPath).compare(norm(currentFile_), Qt::CaseInsensitive) == 0;
}

void EngineController::copyLook()
{
    if (currentFile_.isEmpty()) return;
    setCopiedLook(captureRecipe());
}

void EngineController::copyLookFrom(const QString& photoPath)
{
    if (isOpenPhoto(photoPath)) { copyLook(); return; }
    if (!store_) return;
    const auto rec = store_->load(photoPath);
    QVariantMap controls;
    const QVariantMap full = rec ? mergeOnDefaults(rec->controls) : defaultFilmControls();
    for (auto it = full.cbegin(); it != full.cend(); ++it) {
        if (!isPerPhotoKey(it.key())) controls.insert(it.key(), it.value());
    }
    const QString stock = rec && stockIds_.contains(rec->stock) ? rec->stock : QStringLiteral("none");
    setCopiedLook({{QStringLiteral("stock"), stock}, {QStringLiteral("controls"), controls}});
}

void EngineController::pasteLook()
{
    if (currentFile_.isEmpty() || copiedLook_.isEmpty()) return;
    applyRecipe(copiedLook_, QStringLiteral("Paste look"));
}

void EngineController::pasteLookTo(const QString& photoPath)
{
    if (copiedLook_.isEmpty()) return;
    if (isOpenPhoto(photoPath)) { pasteLook(); return; }
    if (!store_) return;
    const auto rec = store_->load(photoPath);
    QVariantMap controls = rec ? mergeOnDefaults(rec->controls) : defaultFilmControls();  // keeps its geometry
    const QVariantMap look = copiedLook_.value(QStringLiteral("controls")).toMap();
    const QString characterKey = QStringLiteral("film_character");
    if (unsupportedCharacter(controls.value(characterKey)) && look.contains(characterKey) &&
        look.value(characterKey) != controls.value(characterKey)) {
        status_ = QStringLiteral("Look not applied: unsupported film character data would be replaced.");
        emit statusChanged();
        return;
    }
    for (auto it = look.cbegin(); it != look.cend(); ++it) {
        if (!isPerPhotoKey(it.key())) controls.insert(it.key(), it.value());
    }
    QString stock = copiedLook_.value(QStringLiteral("stock")).toString();
    if (!stockIds_.contains(stock)) stock = QStringLiteral("none");
    writeStepToStore(photoPath, stock, controls, QStringLiteral("Paste look"));
}

void EngineController::resetEditsOf(const QString& photoPath)
{
    if (isOpenPhoto(photoPath)) { resetAllEdits(); return; }
    if (!store_ || !store_->load(photoPath)) return;   // never edited: nothing to reset
    writeStepToStore(photoPath, QStringLiteral("none"), defaultFilmControls(), QStringLiteral("Reset all"));
}

void EngineController::writeStepToStore(const QString& photoPath, const QString& stock,
                                        const QVariantMap& controls, const QString& label)
{
    if (!store_ || lightroomRoundTrip_) return;
    EditRecord rec = store_->load(photoPath).value_or(EditRecord{});
    if (rec.history.isEmpty()) {
        // The state before this step becomes the baseline, as opening the photo would seed it.
        rec.history.append({QStringLiteral("Import"), QString(),
                            rec.stock.isEmpty() ? QStringLiteral("none") : rec.stock, rec.controls});
        rec.historyIndex = 0;
    }
    // Like an edit on the open photo, a new step drops any redo branch.
    const int keep = std::clamp(rec.historyIndex + 1, 1, int(rec.history.size()));
    rec.history.resize(keep);
    rec.history.append({label, QString(), stock, sparseControls(controls)});
    rec.historyIndex = int(rec.history.size()) - 1;
    rec.stock = stock;
    rec.controls = sparseControls(controls);
    const bool edited = stock != QLatin1String("none") || !sameControls(controls, defaultFilmControls());
    store_->save(photoPath, rec, edited);
}

void EngineController::showInExplorer(const QString& photoPath) const
{
    if (photoPath.isEmpty()) return;
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,"), QDir::toNativeSeparators(photoPath)});
}

void EngineController::refreshPresets()
{
    presets_.clear();
    presetGroups_.clear();
    const QDir root(presetsDir());

    // Read every *.json in a directory into presets_, tagged with its group.
    const auto readDir = [this](const QDir& dir, const QString& group) {
        const QStringList files = dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        for (const QString& f : files) {
            QFile file(dir.filePath(f));
            if (!file.open(QIODevice::ReadOnly)) continue;
            const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
            const QString base = QFileInfo(f).completeBaseName();
            QVariantMap m;
            m["id"] = group.isEmpty() ? base : (group + QStringLiteral("/") + base);
            m["name"] = obj.value("name").toString(base);
            m["group"] = group;
            m["stock"] = obj.value("stock").toString();
            presets_.append(m);
        }
    };

    readDir(root, QString());                                   // ungrouped (root)
    const QStringList subdirs =
        root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& d : subdirs) {                          // one level of groups
        presetGroups_.append(d);
        readDir(QDir(root.filePath(d)), d);
    }
    emit presetsChanged();
}

bool EngineController::savePreset(const QString& name, const QString& group)
{
    const QString displayName = name.trimmed();
    const QString safeName = sanitizeComponent(displayName);
    if (safeName.isEmpty() || currentFile_.isEmpty()) return false;

    QDir dir(presetsDir());
    const QString safeGroup = sanitizeComponent(group);
    if (!safeGroup.isEmpty()) {
        dir = QDir(dir.filePath(safeGroup));
        if (!QDir().mkpath(dir.absolutePath())) return false;
    }

    const QVariantMap recipe = captureRecipe();
    QJsonObject obj;
    obj["schemaVersion"] = 1;
    obj["name"] = displayName;
    obj["group"] = safeGroup;
    obj["stock"] = recipe.value("stock").toString();
    obj["controls"] = QJsonObject::fromVariantMap(recipe.value("controls").toMap());
    obj["createdAt"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    QFile file(dir.filePath(safeName + QStringLiteral(".json")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    file.close();
    refreshPresets();
    return true;
}

void EngineController::applyPreset(const QString& id)
{
    QFile file(QDir(presetsDir()).filePath(id + QStringLiteral(".json")));
    if (!file.open(QIODevice::ReadOnly)) return;
    const QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
    QVariantMap recipe;
    recipe["stock"] = obj.value("stock").toString();
    recipe["controls"] = obj.value("controls").toObject().toVariantMap();
    const QString shown = obj.value("name").toString(QFileInfo(id).completeBaseName());
    applyRecipe(recipe, QStringLiteral("Preset: ") + shown);
}

void EngineController::tidyGroupDir(const QString& group)
{
    if (group.isEmpty()) return;
    const QDir root(presetsDir());
    const QDir gdir(root.filePath(group));
    if (gdir.exists() && gdir.entryList({QStringLiteral("*.json")}, QDir::Files).isEmpty()) {
        root.rmdir(group);      // no-op if the folder still holds other files
    }
}

bool EngineController::deletePreset(const QString& id)
{
    const QDir root(presetsDir());
    const bool ok = QFile::remove(root.filePath(id + QStringLiteral(".json")));
    if (ok) {
        const int slash = id.indexOf(QLatin1Char('/'));
        if (slash > 0) tidyGroupDir(id.left(slash));
        refreshPresets();
    }
    return ok;
}

bool EngineController::editPreset(const QString& id, const QString& newName, const QString& newGroup)
{
    const QDir root(presetsDir());
    const QString oldPath = root.filePath(id + QStringLiteral(".json"));
    QFile in(oldPath);
    if (!in.open(QIODevice::ReadOnly)) return false;
    QJsonObject obj = QJsonDocument::fromJson(in.readAll()).object();
    in.close();

    const QString displayName = newName.trimmed();
    const QString safeName = sanitizeComponent(displayName);
    if (safeName.isEmpty()) return false;
    const QString safeGroup = sanitizeComponent(newGroup);

    QDir destDir(root);
    if (!safeGroup.isEmpty()) {
        destDir = QDir(root.filePath(safeGroup));
        if (!QDir().mkpath(destDir.absolutePath())) return false;
    }
    const QString newPath = destDir.filePath(safeName + QStringLiteral(".json"));
    const bool samePath =
        QFileInfo(newPath).absoluteFilePath() == QFileInfo(oldPath).absoluteFilePath();

    obj["name"] = displayName;
    obj["group"] = safeGroup;
    QFile out(newPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    out.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    out.close();

    if (!samePath) {
        QFile::remove(oldPath);
        const int slash = id.indexOf(QLatin1Char('/'));
        if (slash > 0) tidyGroupDir(id.left(slash));   // source group may now be empty
    }
    refreshPresets();
    return true;
}

bool EngineController::renameGroup(const QString& oldName, const QString& newName)
{
    const QString safeNew = sanitizeComponent(newName);
    if (safeNew.isEmpty() || oldName.isEmpty()) return false;
    if (safeNew == oldName) return true;
    QDir root(presetsDir());
    if (QFileInfo::exists(root.filePath(safeNew))) return false;   // don't clobber
    const bool ok = root.rename(oldName, safeNew);
    if (ok) refreshPresets();
    return ok;
}

bool EngineController::deleteGroup(const QString& name)
{
    if (name.isEmpty()) return false;
    QDir gdir(QDir(presetsDir()).filePath(name));
    const bool ok = gdir.removeRecursively();   // group folder + its presets
    if (ok) refreshPresets();
    return ok;
}

bool EngineController::createGroup(const QString& name)
{
    const QString safe = sanitizeComponent(name);
    if (safe.isEmpty()) return false;
    const bool ok = QDir().mkpath(QDir(presetsDir()).filePath(safe));
    if (ok) refreshPresets();
    return ok;
}

bool EngineController::presetExists(const QString& name, const QString& group) const
{
    QDir dir(presetsDir());
    const QString safeGroup = sanitizeComponent(group);
    if (!safeGroup.isEmpty()) dir = QDir(dir.filePath(safeGroup));
    return QFile::exists(dir.filePath(sanitizeComponent(name) + QStringLiteral(".json")));
}
