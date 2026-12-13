#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVariantList>

#include "dfee/bridge_types.hpp"
#include "dfee/session.hpp"
#include <memory>

namespace dfee { class EngineSession; }
class EngineController;
class PreviewImageProvider;

// Runs on the worker QThread.  The EngineSession* is owned by EngineController
// but may only be touched from within this worker's thread.
class RenderWorker : public QObject {
    Q_OBJECT
public:
    explicit RenderWorker(dfee::EngineSession* session,
                          EngineController* controller,
                          PreviewImageProvider* provider,
                          QObject* parent = nullptr);

public slots:
    // Decode (select + decode_raw) then render.  Called when a new file is opened.
    void openAndRender(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision, quint64 openRevision);

    // Re-render only (file already decoded in session cache).
    void render(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision);
    void renderExposureComparison(const dfee::NativePreviewRenderRequest& request,
                                  const QVariantList& values, const QString& file,
                                  const QString& stock, const QVariantMap& controls, quint64 epoch);

    // Export full-resolution image. Lightroom mode supplies the exact working TIFF path.
    void exportImage(const dfee::NativeExportRequest& request);

    // Resolves Auto grain through the same native solver without rendering.
    void resolveAutoGrain(const dfee::NativePreviewRenderRequest& request);

    // Chooses a source patch for a newly placed spot (stored with it by the controller).
    void suggestSpotSource(const dfee::NativeSpotSourceRequest& request, const QString& file, const QString& id);
    // Finds dust across the photo; the controller adds it as spots.
    void findDust(const dfee::NativeFindDustRequest& request, const QString& file);

    // Stores a prefetch built on the prefetch thread into the session (fix 6b).
    void installPrefetch(const std::shared_ptr<dfee::EngineSession::PrefetchBuild>& build,
                         const QString& file, const QString& buildStatus, qint64 buildMs);

    // A small render of the open photo in another stock (a Films tile).
    void renderLookProxy(const dfee::NativeLookProxyRequest& request, const QString& stockId, qulonglong epoch);

private:
    void doRender(const dfee::NativePreviewRenderRequest& request, int detailMaxEdge, quint64 revision);

    dfee::EngineSession* session_;       // not owned
    EngineController*    controller_;    // not owned, GUI thread
    PreviewImageProvider* provider_;     // not owned, thread-safe via its own mutex
};
