#include "RenderWorker.h"

#include "EngineController.h"
#include "PreviewImageProvider.h"
#include "ImageInfo.h"
#include "SpotModel.h"

#include "dfee/session.hpp"
#include "dfee/bridge_types.hpp"

#include <QImage>
#include <QMetaObject>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QVariantList>
#include <QDebug>
#include <QCryptographicHash>
#include <algorithm>

namespace {
constexpr int kVectorscopeSize = 64;

double totalEngineMilliseconds(const dfee::NativeEngineMetadata& metadata, const char* totalStage)
{
    for (const dfee::NativeStageTiming& timing : metadata.timings) {
        if (timing.stage == totalStage) {
            return timing.milliseconds;
        }
    }
    return 0.0;
}

// Compute a 256-bin per-channel histogram from a preview image. Runs on the
// worker thread; the preview is small (~1k px edge) so a full scan is cheap.
void computeHistogram(const QImage& src, QVariantList& r, QVariantList& g, QVariantList& b) {
    int binR[256] = {0}, binG[256] = {0}, binB[256] = {0};
    const QImage im = src.convertToFormat(QImage::Format_RGB888);
    for (int y = 0; y < im.height(); ++y) {
        const uchar* line = im.constScanLine(y);
        for (int x = 0; x < im.width(); ++x) {
            const uchar* px = line + x * 3;
            ++binR[px[0]];
            ++binG[px[1]];
            ++binB[px[2]];
        }
    }
    r.clear(); g.clear(); b.clear();
    r.reserve(256); g.reserve(256); b.reserve(256);
    for (int i = 0; i < 256; ++i) {
        r.append(binR[i]);
        g.append(binG[i]);
        b.append(binB[i]);
    }
}

// Rec.709 Cb/Cr density field from the rendered preview. Sampling is capped:
// the scope is a live compositional diagnostic, not a full-resolution export.
void computeVectorscope(const QImage& src, QVariantList& scope) {
    int bins[kVectorscopeSize * kVectorscopeSize] = {};
    const QImage im = src.convertToFormat(QImage::Format_RGB888);
    const int step = im.width() * im.height() > 250000 ? 2 : 1;
    for (int y = 0; y < im.height(); y += step) {
        const uchar* line = im.constScanLine(y);
        for (int x = 0; x < im.width(); x += step) {
            const uchar* px = line + x * 3;
            const float red = static_cast<float>(px[0]) / 255.0F;
            const float green = static_cast<float>(px[1]) / 255.0F;
            const float blue = static_cast<float>(px[2]) / 255.0F;
            const float luma = 0.2126F * red + 0.7152F * green + 0.0722F * blue;
            const float cb = (blue - luma) / 1.8556F;
            const float cr = (red - luma) / 1.5748F;
            const int sx = std::clamp(
                static_cast<int>(((cb / 0.5F + 1.0F) * 0.5F) * (kVectorscopeSize - 1) + 0.5F),
                0, kVectorscopeSize - 1);
            const int sy = std::clamp(
                static_cast<int>(((-cr / 0.5F + 1.0F) * 0.5F) * (kVectorscopeSize - 1) + 0.5F),
                0, kVectorscopeSize - 1);
            ++bins[sy * kVectorscopeSize + sx];
        }
    }
    scope.clear();
    scope.reserve(kVectorscopeSize * kVectorscopeSize);
    for (int value : bins) scope.append(value);
}
}  // namespace

RenderWorker::RenderWorker(dfee::EngineSession* session,
                           EngineController*    controller,
                           PreviewImageProvider* provider,
                           QObject* parent)
    : QObject(parent)
    , session_(session)
    , controller_(controller)
    , provider_(provider)
{}

void RenderWorker::openAndRender(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision, quint64 openRevision)
{
    // Notify controller we're busy.
    QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                              Qt::QueuedConnection, Q_ARG(bool, true));
    try {
        dfee::NativeSelectRequest sel;
        sel.filename = request.filename;
        const auto selected = session_->select_file(sel);
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
            for (const auto& timing : selected.engine.timings) {
                qInfo().noquote() << "DFEE open stage" << QString::fromStdString(timing.stage)
                                  << "ms=" + QString::number(timing.milliseconds, 'f', 3);
            }
            if (selected.from_prefetch) qInfo().noquote() << "DFEE open from_prefetch=1";
        }
        if (selected.status == "cancelled") {
            // The user moved to another photo (EngineController::openFile cancelled
            // this open); that photo's open is already latched and runs next.
            if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
                qInfo().noquote() << "DFEE open cancelled revision=" + QString::number(revision);
            QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                      Qt::QueuedConnection, Q_ARG(bool, false));
            return;
        }

        dfee::NativeRawDecodeRequest dec;
        dec.filename  = request.filename;
        dec.draft_mode = true;
        QElapsedTimer decodeClock;
        decodeClock.start();
        const dfee::NativeRawDecodeResponse decoded = session_->decode_raw(dec);
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
            qInfo().noquote() << "DFEE open decode_raw ms=" + QString::number(decodeClock.elapsed());
        if (!decoded.ok) {
            // e.g. an unsupported camera or a Nikon HE* RAW: the engine's user_message
            // explains what to do, so show it rather than a later render failure.
            const QString msg = "Open failed: " + QString::fromStdString(decoded.error.user_message);
            qWarning().noquote() << "DFEE open failed" << QString::fromStdString(decoded.error.code)
                                 << QString::fromStdString(decoded.error.detail);
            QMetaObject::invokeMethod(controller_, [controller = controller_, openRevision, msg]() {
                if (controller->isCurrentOpenRevision(openRevision)) controller->onOpenFailed(msg);
            }, Qt::QueuedConnection);
            QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                      Qt::QueuedConnection, Q_ARG(bool, false));
            return;
        }
        const auto info = imageInfoFromMetadata(decoded.metadata);
        QMetaObject::invokeMethod(controller_, [controller = controller_, openRevision, info]() {
            if (controller->isCurrentOpenRevision(openRevision)) controller->onImageInfo(info);
        }, Qt::QueuedConnection);
    } catch (const std::exception& e) {
        const QString msg = QString("Open failed: %1").arg(e.what());
        QMetaObject::invokeMethod(controller_, [controller = controller_, openRevision, msg]() {
            if (controller->isCurrentOpenRevision(openRevision)) controller->onRenderFailed(msg);
        }, Qt::QueuedConnection);
        QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                  Qt::QueuedConnection, Q_ARG(bool, false));
        return;
    }

    // Neutral "before" preview for the before/after compare view. Cheap + cached
    // in the session; produced once per open (it does not change with edits).
    try {
        dfee::NativeRawPreviewRequest rp;
        rp.filename = request.filename;
        rp.max_edge = 1600;
        QElapsedTimer beforeClock;
        beforeClock.start();
        const dfee::NativeRawPreviewResponse before = session_->raw_preview(rp);
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
            qInfo().noquote() << "DFEE open before_preview ms=" + QString::number(beforeClock.elapsed());
        QImage bimg;
        if (before.ok && !before.jpeg_bytes.empty()) {
            bimg.loadFromData(before.jpeg_bytes.data(),
                              static_cast<int>(before.jpeg_bytes.size()), "JPG");
        }
        QMetaObject::invokeMethod(controller_, [controller = controller_, provider = provider_, openRevision, bimg]() {
            if (!controller->isCurrentOpenRevision(openRevision)) return;
            if (provider) provider->setBeforeImage(bimg);
            controller->onBeforeReady(!bimg.isNull());
        }, Qt::QueuedConnection);
    } catch (const std::exception&) {
        QMetaObject::invokeMethod(controller_, [controller = controller_, provider = provider_, openRevision]() {
            if (!controller->isCurrentOpenRevision(openRevision)) return;
            if (provider) provider->setBeforeImage(QImage());
            controller->onBeforeReady(false);
        }, Qt::QueuedConnection);
    }

    if (qgetenv("DFEE_RESEARCH_SKIP_OBSOLETE_OPEN") != "0" &&
        !controller_->isCurrentPreviewRevision(revision)) {
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
            qInfo().noquote() << "DFEE obsolete open render skipped revision=" + QString::number(revision);
        QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                  Qt::QueuedConnection, Q_ARG(bool, false));
        return;
    }
    doRender(request, detailMaxEdge, revision);
}

void RenderWorker::installPrefetch(const std::shared_ptr<dfee::EngineSession::PrefetchBuild>& build,
                                   const QString& file, const QString& buildStatus, const qint64 buildMs)
{
    QString status = buildStatus;
    try {
        if (build) status = QString::fromStdString(session_->install_prefetch(build).status);
    } catch (const std::exception& error) {
        status = QStringLiteral("error");
        qWarning().noquote() << "DFEE prefetch install failed" << error.what();
    }
    if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
        const auto cache = session_->cache_state().cache;
        qInfo().noquote() << "DFEE prefetch status=" + status << "build=" + buildStatus
                          << "ms=" + QString::number(buildMs) << "file=" + QFileInfo(file).fileName()
                          << "session_mb=" + QString::number(cache.total_estimated_bytes / (1024 * 1024));
    }
}

void RenderWorker::render(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision)
{
    QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                              Qt::QueuedConnection, Q_ARG(bool, true));
    doRender(request, detailMaxEdge, revision);
}

void RenderWorker::renderExposureComparison(const dfee::NativePreviewRenderRequest& request,
                                             const QVariantList& values, const QString& file,
                                             const QString& stock, const QVariantMap& controls, quint64 epoch)
{
    std::array<QImage, 3> images;
    try {
        for (int i = 0; i < 3; ++i) {
            auto variant = request;
            variant.film_exposure_ev = static_cast<float>(values.at(i).toDouble());
            const auto response = session_->render_preview(variant);
            if (!response.ok || response.jpeg_bytes.empty() ||
                !images[i].loadFromData(response.jpeg_bytes.data(),
                                        static_cast<int>(response.jpeg_bytes.size()), "JPG")) {
                images = {};
                break;
            }
            images[i] = images[i].scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
    } catch (const std::exception& e) {
        qWarning() << "Exposure comparison failed:" << e.what();
        images = {};
    }
    QMetaObject::invokeMethod(controller_, [controller = controller_, images, values, file, stock, controls, epoch]() {
        controller->onExposureComparisonReady(images, values, file, stock, controls, epoch);
        controller->onWorkerBusyChanged(false);
    }, Qt::QueuedConnection);
}

void RenderWorker::exportImage(const dfee::NativeExportRequest& request)
{
    QString msg;
    QElapsedTimer elapsed;
    elapsed.start();
    try {
        const dfee::NativeExportResponse resp = session_->export_image(request);
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
            for (const auto& timing : resp.engine.timings) {
                qInfo().noquote() << "DFEE export stage" << QString::fromStdString(timing.stage)
                                  << "ms=" + QString::number(timing.milliseconds, 'f', 1);
            }
        }
        if (resp.ok) {
            msg = "Exported: " + QString::fromStdString(resp.output_path.string());
            // e.g. the JPEG size limit could not be met.
            if (!resp.notice.empty()) msg += " " + QString::fromStdString(resp.notice);
            qInfo().noquote() << "DFEE export complete"
                              << "format=" + QString::fromStdString(resp.export_format)
                              << "elapsed_ms=" + QString::number(elapsed.elapsed())
                              << "engine_ms=" + QString::number(
                                  totalEngineMilliseconds(resp.engine, "export_image_total"), 'f', 1);
            if (qEnvironmentVariableIsSet("DFEE_SELFTEST_EXPORT")) {
                qDebug() << "SELFTEST_EXPORT output_path:" << QString::fromStdString(resp.output_path.string());
            }
        } else {
            msg = "Export failed: " + QString::fromStdString(resp.error.user_message);
            qWarning().noquote() << "DFEE export failed"
                                 << "code=" + QString::fromStdString(resp.error.code)
                                 << "elapsed_ms=" + QString::number(elapsed.elapsed())
                                 << QString::fromStdString(resp.error.detail);
        }
    } catch (const std::exception& e) {
        msg = QString("Export failed: ") + e.what();
        qCritical().noquote() << "DFEE export threw after" << elapsed.elapsed() << "ms:" << e.what();
    }

    QMetaObject::invokeMethod(controller_, "onExportDone",
                              Qt::QueuedConnection, Q_ARG(QString, msg));
}

void RenderWorker::suggestSpotSource(const dfee::NativeSpotSourceRequest& request, const QString& file, const QString& id)
{
    dfee::NativeSpotSourceResponse response;
    try {
        response = session_->suggest_spot_source(request);
    } catch (const std::exception& e) {
        response.ok = false;
        qWarning().noquote() << "DFEE spot source failed" << e.what();
    }
    QVariantMap result{{"ok", response.ok}, {"snapped", response.speck_found},
                       {"x", static_cast<double>(response.x)}, {"y", static_cast<double>(response.y)},
                       {"radius", static_cast<double>(response.radius)},
                       {"source_dx", static_cast<double>(response.source_dx)},
                       {"source_dy", static_cast<double>(response.source_dy)}, {"resample", !request.snap}};
    QMetaObject::invokeMethod(controller_, "onSpotSourceSuggested", Qt::QueuedConnection,
                              Q_ARG(QString, file), Q_ARG(QString, id), Q_ARG(QVariantMap, result));
}

void RenderWorker::findDust(const dfee::NativeFindDustRequest& request, const QString& file)
{
    QVariantList spots;
    QString error;
    try {
        const dfee::NativeFindDustResponse response = session_->find_dust(request);
        if (response.ok) {
            for (const dfee::Spot& s : response.spots) spots.append(storedSpot(s, QString()));
        } else {
            error = QString::fromStdString(response.error.user_message.empty() ? response.error.code
                                                                                 : response.error.user_message);
            if (error.isEmpty()) error = QStringLiteral("the photo could not be read");
        }
    } catch (const std::exception& e) {
        error = QString::fromUtf8(e.what());
        qWarning().noquote() << "DFEE find dust failed" << e.what();
    }
    QMetaObject::invokeMethod(controller_, "onDustFound", Qt::QueuedConnection,
                              Q_ARG(QString, file), Q_ARG(QVariantList, spots), Q_ARG(QString, error));
}

void RenderWorker::resolveAutoGrain(const dfee::NativePreviewRenderRequest& request)
{
    try {
        const dfee::NativeGrainResolutionResponse response = session_->resolve_auto_grain(request);
        QMetaObject::invokeMethod(controller_, "onAutoGrainResolved", Qt::QueuedConnection,
                                  Q_ARG(bool, response.ok),
                                  Q_ARG(double, static_cast<double>(response.grain_strength)),
                                  Q_ARG(double, static_cast<double>(response.grain_size)),
                                  Q_ARG(double, static_cast<double>(response.grain_roughness)),
                                  Q_ARG(QString, QString::fromStdString(response.error.user_message)));
    } catch (const std::exception& e) {
        QMetaObject::invokeMethod(controller_, "onAutoGrainResolved", Qt::QueuedConnection,
                                  Q_ARG(bool, false), Q_ARG(double, 0.0), Q_ARG(double, 0.0),
                                  Q_ARG(double, 0.0), Q_ARG(QString, QString::fromUtf8(e.what())));
    }
}

void RenderWorker::doRender(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision)
{
    dfee::NativePreviewRenderResponse resp;
    QImage img;
    QElapsedTimer elapsed;
    elapsed.start();
    if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
        qInfo().noquote() << "DFEE preview revision start" << "revision=" + QString::number(revision)
                          << "monotonic_ms=" + QString::number(elapsed.msecsSinceReference());
    }
    try {
        // Visualize Spots is drawn by the preview path only.
        if (detailMaxEdge > 1024 && !request.visualize_spots) {
            dfee::NativeLookProxyRequest detail;
            detail.look = request;
            detail.max_edge = std::min(detailMaxEdge, 2048);
            detail.include_grain = true;
            detail.use_draft_source = true;
            const auto rendered = session_->render_look_proxy(detail);
            if (rendered.ok && qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
                const QByteArray bytes(reinterpret_cast<const char*>(rendered.rgb8.data()),
                                       static_cast<qsizetype>(rendered.rgb8.size()));
                qInfo().noquote() << "DFEE detail sha256"
                                  << QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
            }
            resp.ok = rendered.ok;
            resp.error = rendered.error;
            resp.engine = rendered.engine;
            if (rendered.ok && rendered.width > 0 && rendered.height > 0)
                img = QImage(rendered.rgb8.data(), rendered.width, rendered.height,
                    rendered.width * 3, QImage::Format_RGB888).copy();
            if (rendered.ok && img.isNull()) {
                resp.ok = false;
                resp.error = {.code = "DETAIL_PREVIEW_IMAGE_FAILED",
                    .user_message = "The detail preview could not be displayed.",
                    .detail = "Native detail output could not be copied into a QImage."};
            }
        } else {
            resp = session_->render_preview(request);
        }
    } catch (const std::exception& e) {
        const QString msg = QString("Render failed: %1").arg(e.what());
        QMetaObject::invokeMethod(controller_, [controller = controller_, revision, msg]() {
            if (controller->isCurrentPreviewRevision(revision)) controller->onRenderFailed(msg);
        }, Qt::QueuedConnection);
        QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                  Qt::QueuedConnection, Q_ARG(bool, false));
        return;
    }

    if (!resp.ok) {
        const QString msg = QString("Render failed: %1").arg(
            QString::fromStdString(resp.error.user_message));
        qWarning().noquote() << "DFEE preview failed"
                             << "code=" + QString::fromStdString(resp.error.code)
                             << QString::fromStdString(resp.error.detail);
        QMetaObject::invokeMethod(controller_, [controller = controller_, revision, msg]() {
            if (controller->isCurrentPreviewRevision(revision)) controller->onRenderFailed(msg);
        }, Qt::QueuedConnection);
        QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                                  Qt::QueuedConnection, Q_ARG(bool, false));
        return;
    }

    if (!resp.jpeg_bytes.empty()) {
        img.loadFromData(resp.jpeg_bytes.data(),
                         static_cast<int>(resp.jpeg_bytes.size()), "JPG");
    }

    if (qEnvironmentVariableIsSet("DFEE_SELFTEST") ||
        qEnvironmentVariableIsSet("DFEE_SELFTEST2")) {
        qDebug() << "SELFTEST preview" << img.width() << img.height();
    }

    // The detail view renders a proxy, which does not measure Auto scan or report spots.
    const bool hasAutoBalance = detailMaxEdge <= 1024;
    const bool hasSpotModes = detailMaxEdge <= 1024 || request.visualize_spots;
    QStringList spotModes;
    for (const auto& mode : resp.spot_modes) spotModes.append(QString::fromStdString(mode));
    const QVariantMap autoBalance{
            {QStringLiteral("measured"), resp.scan_auto_balance.measured},
            {QStringLiteral("warmth"), static_cast<double>(resp.scan_auto_balance.warmth)},
            {QStringLiteral("tint"), static_cast<double>(resp.scan_auto_balance.tint)},
            {QStringLiteral("black"), static_cast<double>(resp.scan_auto_balance.black)},
            {QStringLiteral("white"), static_cast<double>(resp.scan_auto_balance.white)},
            {QStringLiteral("printBackEv"), static_cast<double>(resp.scan_auto_balance.print_back_ev)}};
    QVariantList hr, hg, hb, scope;
    if (!img.isNull()) {
        computeHistogram(img, hr, hg, hb);
        computeVectorscope(img, scope);
    }

    qInfo().noquote() << "DFEE preview complete"
                      << "elapsed_ms=" + QString::number(elapsed.elapsed())
                      << "engine_ms=" + QString::number(
                          totalEngineMilliseconds(resp.engine, detailMaxEdge > 1024
                              ? "render_look_proxy_total" : "render_preview_total"), 'f', 1)
                      << "detail_max_edge=" + QString::number(detailMaxEdge)
                      << "size=" + QString::number(img.width()) + "x" + QString::number(img.height());
    if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS")) {
        if (!resp.jpeg_bytes.empty()) {
            const QByteArray bytes(reinterpret_cast<const char*>(resp.jpeg_bytes.data()),
                                   static_cast<qsizetype>(resp.jpeg_bytes.size()));
            qInfo().noquote() << "DFEE preview sha256"
                              << QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        }
        for (const auto& timing : resp.engine.timings) {
            qInfo().noquote() << "DFEE preview stage"
                              << QString::fromStdString(timing.stage)
                              << "ms=" + QString::number(timing.milliseconds, 'f', 3);
        }
    }

    QMetaObject::invokeMethod(controller_, [controller = controller_, provider = provider_, revision,
                                               img, autoBalance, hasAutoBalance, spotModes, hasSpotModes,
                                               hr, hg, hb, scope]() {
            if (!controller->shouldPublishPreview(revision)) {
                if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
                    qInfo().noquote() << "DFEE preview revision discarded revision=" + QString::number(revision);
                return;
            }
            if (provider) provider->setImage(img);
            if (hasAutoBalance) controller->onScanAutoBalance(autoBalance);
            if (hasSpotModes) controller->onSpotModes(spotModes);
            if (!img.isNull()) controller->onHistogram(hr, hg, hb, scope);
            controller->onPreviewReady(revision);
    }, Qt::QueuedConnection);
    QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                              Qt::QueuedConnection, Q_ARG(bool, false));
}

void RenderWorker::renderLookProxy(const dfee::NativeLookProxyRequest& request,
                                   const QString& stockId,
                                   qulonglong epoch)
{
    QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                              Qt::QueuedConnection, Q_ARG(bool, true));
    QImage image;
    QElapsedTimer tileClock;
    tileClock.start();
    try {
        const dfee::NativeLookProxyResponse proxy = session_->render_look_proxy(request);
        if (qEnvironmentVariableIsSet("DFEE_PREVIEW_TIMINGS"))
            qInfo().noquote() << "DFEE look tile" << stockId << "ms=" + QString::number(tileClock.elapsed())
                              << "monotonic_ms=" + QString::number(tileClock.msecsSinceReference());
        if (proxy.ok && proxy.width > 0 && proxy.height > 0) {
            image = QImage(proxy.rgb8.data(), proxy.width, proxy.height, proxy.width * 3,
                           QImage::Format_RGB888).copy();   // own the pixels
        } else {
            qWarning().noquote() << "DFEE look tile failed" << stockId
                                 << QString::fromStdString(proxy.error.code)
                                 << QString::fromStdString(proxy.error.detail);
        }
    } catch (const std::exception& e) {
        qWarning().noquote() << "DFEE look tile failed" << stockId << e.what();
    }
    QMetaObject::invokeMethod(controller_, "onLookProxyReady", Qt::QueuedConnection,
                              Q_ARG(QString, stockId), Q_ARG(qulonglong, epoch), Q_ARG(QImage, image));
    QMetaObject::invokeMethod(controller_, "onWorkerBusyChanged",
                              Qt::QueuedConnection, Q_ARG(bool, false));
}
