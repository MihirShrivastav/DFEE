#pragma once

#include "dfee/analyzer.hpp"
#include "dfee/bridge_types.hpp"
#include "dfee/image.hpp"
#include "dfee/profile.hpp"
#include "dfee/solver.hpp"

#include <cmath>
#include <vector>
#include <memory>

#ifndef DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
#define DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT 1
#endif
#ifndef DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
#define DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT 1
#endif

namespace dfee {

#if DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
enum class GrainIdentityPolicy { Legacy, Material };

struct GrainFieldIdentity {
    GrainIdentityPolicy policy = GrainIdentityPolicy::Legacy;
    std::uint32_t seed = 0;
    std::uint64_t source_id = 0;
};

struct GrainFieldInfo {
    int full_width = 0;
    int full_height = 0;
    GrainFieldIdentity identity;
    std::uint32_t resolved_seed = 0;
    std::size_t unique_storage_bytes = 0;
    bool tiled = false;
    bool cache_hit = false;
};

struct GrainFieldData;

// Immutable, shared noise planes in full-frame integer coordinates. Holding a
// field across cache replacement intentionally extends that field's lifetime.
class GrainField {
public:
    [[nodiscard]] GrainFieldInfo info() const;
    [[nodiscard]] std::array<float, 3> sample(int source_x, int source_y) const;
    // filmic_v5 coarse plane (quarter resolution, shared by the channels), bilinear at
    // (x/4, y/4). Returns 0 when the field has no coarse plane.
    [[nodiscard]] float sample_coarse(float source_x, float source_y) const;
    [[nodiscard]] bool shares_storage_with(const GrainField& other) const noexcept;

private:
    friend class FilmRenderer;
    std::shared_ptr<const GrainFieldData> data_;
    bool cache_hit_ = false;
};
#endif

class GrainField;

// filmic_v5: grain generated in negative density inside the tone stage. `field` covers the
// full frame; (origin_x, origin_y) are the frame coordinates of the image's pixel (0, 0).
// An empty NegativeGrain (no field) renders exactly like no grain.
struct NegativeGrain {
    const GrainField* field = nullptr;
    int origin_x = 0;
    int origin_y = 0;
    const MaterialEffectsPlan* effects = nullptr;
};

// Phase 1 geometry (Geometry tab): a final spatial transform on the rendered image.
// Composition order: flip -> 90-degree quadrant rotate -> straighten (fine angle,
// auto-cropped to the largest inscribed axis-aligned rect so there are no black
// corners) -> normalized crop. crop_* are in [0,1] on the flipped/rotated/straightened
// image. Identity defaults leave the image untouched (byte-identical, no resample).
struct GeometryParams {
    float crop_x = 0.0F;
    float crop_y = 0.0F;
    float crop_w = 1.0F;
    float crop_h = 1.0F;
    float straighten_deg = 0.0F;  // -45..45, positive = clockwise
    int rotate_quadrant = 0;      // 0..3, 90-degree clockwise steps
    bool flip_h = false;
    bool flip_v = false;

    [[nodiscard]] bool is_identity() const {
        return crop_x == 0.0F && crop_y == 0.0F && crop_w == 1.0F && crop_h == 1.0F &&
               straighten_deg == 0.0F && rotate_quadrant == 0 && !flip_h && !flip_v;
    }
};

// Compact scene-exposure emitter proxy for the filmic halation/bloom stage. It is
// built before the stock characteristic curve, then composited over the finished
// film image. Keeping only the proxy avoids retaining another full-resolution
// frame during export.
struct FilmicHalationSource {
    int image_width = 0;
    int image_height = 0;
    int width = 0;
    int height = 0;
    std::vector<float> glow;
    std::vector<float> bloom_rgb;

    [[nodiscard]] bool is_valid() const {
        const std::size_t pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        return image_width > 0 && image_height > 0 && width > 0 && height > 0 &&
            glow.size() == pixels && bloom_rgb.size() == pixels * 3U;
    }
};

// The early (V2) halation path adds the halo into the negative as exposure. Its source is
// measured at the scan's printed placement, so the halo goes in at the real exposure (scaled
// by the scan's re-centring), and the scan prints it back down with the image. Identity under
// filmic_v4, with Auto scan off and at EV 0.
[[nodiscard]] inline FilmicHalationSource exposed_halation_source(
    FilmicHalationSource source, const FilmResponsePlan& film) {
    const float gain = std::exp2(scan_recentre_ev(film));
    if (gain != 1.0F)
        for (float& g : source.glow) g *= gain;
    return source;
}

// Applies the geometry transform. No-op (returns the input) when g.is_identity().
[[nodiscard]] // The width and height apply_geometry produces for a source of this size.
[[nodiscard]] std::pair<int, int> geometry_output_size(int width, int height, const GeometryParams& g);
Image apply_geometry(const Image& rgb, const GeometryParams& g);

class FilmRenderer {
public:
    [[nodiscard]] Image render(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const SpatialMasks& spatial_masks,
        const RenderPlan& render_plan) const;

    [[nodiscard]] Image apply_pre_film_normalization(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const PreFilmNormalization& pre_film) const;

    [[nodiscard]] Image apply_panchromatic_conversion(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    [[nodiscard]] Image apply_film_tone_response(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;
    [[nodiscard]] Image apply_film_tone_response(
        const Image& rgb_linear,
        const FilmResponsePlan& response,
        const NegativeGrain& grain) const;

    [[nodiscard]] Image apply_dye_contamination(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    [[nodiscard]] Image apply_color_response(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const FilmResponsePlan& response) const;

    [[nodiscard]] Image apply_color_response_and_coupling(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const FilmResponsePlan& response,
        NativeEngineMetadata* metadata = nullptr,
        const char* timing_prefix = nullptr,
        const Image* analysis_source = nullptr) const;

    [[nodiscard]] Image apply_luminance_chroma_coupling(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    // filmic_v3 subtractive density: reduce OKLab L proportional to normalized
    // chroma (saturated colours get denser/darker), hue and chroma preserved, a
    // low-luminance limiter protects deep shadows. No-op when the effective
    // amount is zero (monochrome / neutral / film_color_density == 0).
    [[nodiscard]] Image apply_subtractive_density(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    // filmic_v3 colour compression: a chroma shoulder that soft-compresses high
    // chroma toward a ceiling (reduced colour dynamic range), plus a bounded,
    // chroma-gated neighbour-lean (red->orange, blue->cyan). Hue-honest;
    // neutrals preserved; no-op when the effective amounts are zero.
    [[nodiscard]] Image apply_color_compression(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    // filmic_v3 per-hue chroma gain: bounded, smooth per-hue-family chroma
    // multiply (from the stock's hue_chroma_gain map) so a stock can emphasise
    // its signature hues (e.g. Kodachrome reds) realistically. Proportional to
    // existing chroma (neutrals untouched); total gain clamped; no-op if empty.
    [[nodiscard]] Image apply_hue_saturation(
        const Image& rgb_linear,
        const FilmResponsePlan& response) const;

    [[nodiscard]] Image apply_acutance_shaping(
        const Image& rgb_linear,
        const MaterialEffectsPlan& effects,
        float pixel_scale = 1.0F) const;

    [[nodiscard]] Image apply_clarity(
        const Image& rgb_linear,
        float amount) const;

    [[nodiscard]] Image apply_texture(
        const Image& rgb_linear,
        float amount) const;

    [[nodiscard]] Image apply_dehaze(
        const Image& rgb_linear,
        float amount) const;

    [[nodiscard]] Image apply_halation_bloom(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const SpatialMasks& spatial_masks,
        const MaterialEffectsPlan& effects) const;

    [[nodiscard]] FilmicHalationSource build_filmic_halation_source(
        const Image& rgb_exposure,
        float film_exposure_stops,
        const MaterialEffectsPlan& effects,
        const Image* scene_exposure = nullptr) const;

    [[nodiscard]] Image apply_filmic_halation_bloom(
        const Image& rgb_linear,
        const FilmicHalationSource& source,
        const ZoneMasks& zone_masks,
        const SpatialMasks& spatial_masks,
        const MaterialEffectsPlan& effects) const;

    // Compatibility/test helper. Production preview/export builds the source before
    // the stock curve through build_filmic_halation_source(...).
    [[nodiscard]] Image apply_filmic_halation_bloom(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        const SpatialMasks& spatial_masks,
        const MaterialEffectsPlan& effects) const;

    [[nodiscard]] Image apply_film_grain(
        const Image& rgb_linear,
        const SpatialMasks& spatial_masks,
        const MaterialEffectsPlan& effects) const;

    [[nodiscard]] Image apply_filmic_grain(
        const Image& rgb_linear,
        const SpatialMasks& spatial_masks,
        const MaterialEffectsPlan& effects) const;

#if DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
    [[nodiscard]] GrainField prepare_filmic_grain_field(
        int full_width, int full_height,
        const GrainFieldIdentity& identity,
        const MaterialEffectsPlan& effects) const;

    // Box-average the source field over each view pixel. Never renormalizes
    // reduced noise: cancellation of fine grain is part of downsampling.
    [[nodiscard]] GrainField project_filmic_grain_field(
        const GrainField& source, int view_width, int view_height) const;

    // Same-scale ROI only; origin is in the prepared field's full-frame pixels.
    [[nodiscard]] Image apply_filmic_grain_region(
        const Image& rgb_linear, const GrainField& field,
        int origin_x, int origin_y, const MaterialEffectsPlan& effects) const;
#endif

    [[nodiscard]] Image apply_print_finish(
        const Image& rgb_linear,
        const PrintFinishPlan& print_finish) const;
};

}  // namespace dfee
