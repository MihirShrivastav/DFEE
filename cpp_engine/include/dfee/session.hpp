#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "dfee/cancel.hpp"
#include "dfee/bridge_types.hpp"
#include "dfee/cuda_runtime.hpp"
#include "dfee/raw_decode.hpp"
#include "dfee/profile.hpp"
#include "dfee/raw_metadata.hpp"
#include "dfee/solver.hpp"

namespace dfee {

// Pipeline classification helpers. These are free functions so that tests and
// other translation units can call them independently of EngineSession.

// Returns true when the given effect_pipeline_version runs the subtractive
// colour-density stages (filmic_v3 and filmic_v4).
[[nodiscard]] bool is_subtractive_effect_pipeline(const std::string& value);

// Returns true only when the pipeline uses the characteristic-curve path
// (filmic_v4 and later).
[[nodiscard]] bool is_characteristic_curve_pipeline(const std::string& value);

// Returns nullopt when the version is accepted, or a NativeError otherwise.
[[nodiscard]] std::optional<NativeError> validate_effect_pipeline_version(const std::string& value);

class EngineSession {
public:
    explicit EngineSession(std::filesystem::path project_root);

    [[nodiscard]] const std::filesystem::path& project_root() const noexcept;
    [[nodiscard]] NativeProfilesResponse list_profiles() const;
    [[nodiscard]] NativeSelectResponse select_file(const NativeSelectRequest& request);
    // Thread-safe: stops the select_file in progress (status "cancelled"), e.g. when
    // the user has already moved to another photo. The session stays usable; the next
    // select_file starts uncancelled.
    void cancel_pending_open() noexcept { open_cancel_.cancel(); }
    // Decodes and analyses a photo ahead of time (the likely next one) so that
    // select_file can open it without decoding. Runs on the session's thread like any
    // other call; it keeps one prefetched photo and never changes the open one.
    [[nodiscard]] NativePrefetchResponse prefetch_file(const NativeSelectRequest& request);
    // prefetch_file in two halves, so the heavy part can run on its own thread:
    // - build_prefetch is thread-safe. It reads only the session's fixed paths and the
    //   prefetch token, and decodes, previews and analyses into a standalone result. It
    //   may run while the session renders on another thread.
    // - install_prefetch stores the result. Call it on the session's thread.
    class PrefetchBuild;
    [[nodiscard]] std::shared_ptr<PrefetchBuild> build_prefetch(const NativeSelectRequest& request) const;
    NativePrefetchResponse install_prefetch(std::shared_ptr<PrefetchBuild> build);
    // built | cancelled | disabled | error
    [[nodiscard]] static const std::string& prefetch_build_status(const PrefetchBuild& build);
    // Thread-safe. allow_prefetch arms the prefetch token before a prefetch is queued;
    // cancel_prefetch stops a queued or running prefetch (status "cancelled") so that
    // user work never waits for it.
    void allow_prefetch() noexcept { prefetch_cancel_.reset(); }
    void cancel_prefetch() noexcept { prefetch_cancel_.cancel(); }
    [[nodiscard]] NativeRawMetadataResponse read_raw_metadata(const NativeRawMetadataRequest& request) const;
    [[nodiscard]] NativeRawDecodeResponse decode_raw(const NativeRawDecodeRequest& request);
    [[nodiscard]] NativeRawPreviewResponse raw_preview(const NativeRawPreviewRequest& request);
    [[nodiscard]] NativeGrainResolutionResponse resolve_auto_grain(const NativePreviewRenderRequest& request);
    [[nodiscard]] NativePreviewRenderResponse render_preview(const NativePreviewRenderRequest& request);
    [[nodiscard]] NativeLookProxyResponse render_look_proxy(const NativeLookProxyRequest& request);
    // Suggests a source patch for a spot on the photo's preview source.
    [[nodiscard]] NativeSpotSourceResponse suggest_spot_source(const NativeSpotSourceRequest& request);
    [[nodiscard]] NativeFindDustResponse find_dust(const NativeFindDustRequest& request);
    [[nodiscard]] NativeExportResponse export_image(const NativeExportRequest& request);
    [[nodiscard]] NativeSessionCacheStateResponse cache_state() const;
    [[nodiscard]] CudaStatus cuda_status() const noexcept;

    // Returns true when the given effect_pipeline_version is accepted by this
    // native engine build (parity_v1, filmic_v2, filmic_v3, filmic_v4, filmic_v5). Empty
    // resolves to the default (parity_v1).
    [[nodiscard]] static bool is_effect_pipeline_supported(const std::string& version);

private:
    struct CachedDecode {
        std::string filename;
        bool draft_mode = true;
        DecodedRawImage decoded;
    };

    struct CachedPreview {
        std::string filename;
        int source_width = 0;
        int source_height = 0;
        Image rgb_linear;
        LuminanceImage luminance;
        bool rendered_input = false;  // display-referred source (TIFF or developed RAW)
    };

    struct CachedRawPreviewJpeg {
        std::string filename;
        int max_edge = 1024;
        std::vector<std::uint8_t> jpeg_bytes;
    };

    struct CachedPreviewAnalysis {
        std::string filename;
        SolverInput solver_input;
        ZoneMasks zone_masks;
        SpatialMasks spatial_masks;
    };

    struct ResearchGeometryCheckpoint {
        NativePreviewRenderRequest request;
        Image image;
        NativeScanAutoBalance scan_auto_balance;
        std::vector<std::pair<std::filesystem::file_time_type, std::uintmax_t>> stamps;
    };

    struct ResearchPostFilmCheckpoint {
        NativePreviewRenderRequest request;
        Image image;
        RenderPlan render_plan;
        NativeScanAutoBalance scan_auto_balance;
        std::vector<std::string> identities;
    };

    struct ResearchProxyGeometryCheckpoint {
        NativePreviewRenderRequest request;
        Image image;
        std::vector<std::pair<std::filesystem::file_time_type, std::uintmax_t>> stamps;
        int max_edge = 0;
        bool include_grain = false;
        bool scale_pixel_effects = false;
        bool use_draft_source = false;
    };

    struct ResearchRecentPhoto {
        std::string filename;
        std::filesystem::file_time_type modified;
        std::uintmax_t size = 0;
        std::string file_identity;
        std::string developer_identity;
        std::string color_space;
        std::optional<CachedDecode> draft;
        std::optional<CachedPreview> preview;
        std::optional<CachedRawPreviewJpeg> raw_preview;
        std::optional<CachedPreviewAnalysis> analysis;
    };

public:
    class PrefetchBuild {
    public:
        std::string filename;
        std::string color_space;
        std::string status;
        NativeError error;
        std::optional<ResearchRecentPhoto> photo;
    };

private:
    struct CachedExportAnalysis {
        std::string filename;
        SolverInput solver_input;
        ZoneMasks zone_masks;
        SpatialMasks spatial_masks;
    };

    // The preview source downscaled for proxies (one photo, one size at a time).
    struct CachedProxySource {
        std::string filename;
        int max_edge = 0;
        bool use_draft_source = false;
        Image rgb_linear;
        ZoneMasks zone_masks;
        SpatialMasks spatial_masks;
    };

    template <typename Profile>
    struct CachedProfile {
        std::filesystem::file_time_type mtime;
        Profile profile;
        std::optional<std::string> identity;
    };

    [[nodiscard]] std::string resolve_filename(const std::string& filename) const;
    [[nodiscard]] NativeRawDecodeResponse decode_raw_impl(const NativeRawDecodeRequest& request, bool defer_budget);
    void populate_preview_analysis_cache(
        const std::string& filename,
        SolverInput& solver_input,
        ZoneMasks& zone_masks,
        SpatialMasks& spatial_masks);
    void enforce_session_cache_budget();
    [[nodiscard]] std::uint64_t estimated_session_cache_bytes() const;
    void clear_decode_caches();
    void refresh_preview_cache_from_draft();
    [[nodiscard]] static CachedPreview make_preview_cache(const CachedDecode& draft);
    [[nodiscard]] static CachedPreviewAnalysis analyze_preview_caches(
        const std::string& filename, const CachedDecode& draft, const CachedPreview& preview);
    [[nodiscard]] static NativeRawPreviewResponse encode_preview_cache(
        const CachedPreview& preview, const std::string& filename, int max_edge);
    [[nodiscard]] static std::uint64_t recent_photo_bytes(const ResearchRecentPhoto& photo);
    // Parsed profiles, cached by id and re-read when the YAML's mtime changes.
    [[nodiscard]] FilmStockProfile film_profile(const std::string& stock_id);
    [[nodiscard]] PrintStockProfile print_profile(const std::string& print_stock_id);
    [[nodiscard]] PrintStockProfile paper_profile(const std::string& paper_finish_id);
    // A cached render source: the scene-linear working image plus the analysis that
    // drives the solver and the masks at the same resolution.
    struct PipelineSource {
        const Image* rgb_linear = nullptr;
        bool rendered_input = false;
        const SolverInput* solver_input = nullptr;
        const ZoneMasks* zone_masks = nullptr;
        const SpatialMasks* spatial_masks = nullptr;
    };
    struct PipelineOptions {
        std::string stage_prefix = "render_preview";  // stage timer names: <prefix>_<stage>
        bool include_grain = true;
        bool apply_geometry = true;
        bool dump_stages = true;                       // DFEE_STAGE_DUMP debugging
        float pixel_scale = 1.0F;                      // render size / preview size
        NativeScanAutoBalance* scan_auto_out = nullptr; // receives Auto scan's balance
        std::optional<std::string> research_source_identity;
        std::optional<std::string> research_developer_identity;
    };
    // The film look: profiles -> plan -> film stages -> post -> geometry. Returns the
    // final scene-linear image, or nullopt with `error` set when a profile cannot load.
    [[nodiscard]] std::optional<Image> run_film_pipeline(
        const NativePreviewRenderRequest& request,
        const std::string& filename,
        const PipelineSource& source,
        const PipelineOptions& options,
        NativeEngineMetadata& engine,
        NativeError& error);
    // "No film": neutral scene placement, baseline develop, post and geometry.
    [[nodiscard]] Image run_neutral_pipeline(
        const NativePreviewRenderRequest& request,
        const PipelineSource& source,
        const PipelineOptions& options,
        NativeEngineMetadata& engine);
    [[nodiscard]] NativeRawPreviewResponse encode_raw_preview(const std::string& filename, int max_edge) const;

    std::filesystem::path project_root_;
    std::filesystem::path raw_dir_;
    std::filesystem::path stocks_dir_;
    std::filesystem::path print_stocks_dir_;
    std::filesystem::path paper_finishes_dir_;
    std::string selected_filename_;
    std::optional<CachedDecode> draft_decode_cache_;
    std::optional<CachedDecode> full_decode_cache_;
    std::optional<CachedPreview> preview_cache_;
    std::optional<CachedRawPreviewJpeg> raw_preview_jpeg_cache_;
    std::optional<CachedPreviewAnalysis> preview_analysis_cache_;
    std::optional<ResearchGeometryCheckpoint> research_geometry_checkpoint_;
    // Spot-healed render sources, most recent first: the preview and the look proxy
    // each keep theirs. Keyed by size, a content fingerprint of the source and the spots.
    struct HealedSource {
        std::string key;
        Image image;
        std::vector<std::string> modes;
    };
    std::list<HealedSource> healed_source_cache_;
    const HealedSource& healed_source(const Image& source, const std::vector<Spot>& spots);
    // The source with spots healed when the request has any; the input otherwise.
    [[nodiscard]] PipelineSource with_spots(const NativePreviewRenderRequest& request, const PipelineSource& source);
    std::optional<ResearchPostFilmCheckpoint> research_post_film_checkpoint_;
    std::optional<ResearchProxyGeometryCheckpoint> research_proxy_geometry_checkpoint_;
    std::optional<ResearchRecentPhoto> research_recent_photo_;
    std::optional<std::filesystem::file_time_type> research_selected_modified_;
    std::uintmax_t research_selected_size_ = 0;
    std::optional<std::string> research_selected_identity_;
    std::optional<std::string> research_selected_developer_identity_;
    // The RAW developer identity enumerates every Adobe Standard DCP (~150 ms). Profiles
    // change only when Adobe updates them, so one reading serves for a short time.
    struct DeveloperIdentityReading {
        std::optional<std::string> identity;
        std::chrono::steady_clock::time_point read_at;
    };
    std::optional<DeveloperIdentityReading> developer_identity_reading_;
    CancelToken open_cancel_;
    // Fix 6b: one photo decoded ahead of time; consumed by select_file when it matches.
    std::optional<ResearchRecentPhoto> prefetched_photo_;
    // All session caches together, prefetched photo included; above it the prefetch is dropped.
    static constexpr std::uint64_t kPrefetchSessionLimitBytes = 512ULL * 1024 * 1024;
    CancelToken prefetch_cancel_;
    [[nodiscard]] std::optional<std::string> developer_identity_for(const std::filesystem::path& source);
    std::string research_selected_color_space_;
    std::optional<CachedExportAnalysis> export_analysis_cache_;
    std::unordered_map<std::string, CachedProfile<FilmStockProfile>> film_profile_cache_;
    std::unordered_map<std::string, CachedProfile<PrintStockProfile>> print_profile_cache_;
    std::unordered_map<std::string, CachedProfile<PrintStockProfile>> paper_profile_cache_;
    std::size_t profile_loads_ = 0;
    std::optional<CachedProxySource> proxy_source_cache_;
};

}  // namespace dfee
