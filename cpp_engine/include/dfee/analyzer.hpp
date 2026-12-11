#pragma once

#include <array>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "dfee/image.hpp"
#include "dfee/color_spaces.hpp"

namespace dfee {

// Describes the pixels we measured, not a claim to have recovered scene radiance.
struct AnalysisProvenance {
    int schema_version = 2;
    std::string input_kind = "unknown";
    std::string light_domain = "unknown";
    std::string working_space = "linear_srgb";
    std::string clipping_origin = "working_rgb_threshold_0.99";
    bool sensor_headroom_known = false;
    int proxy_width = 0;
    int proxy_height = 0;
    // developed_raw only: shooting light from the recorded white balance; 0 when unknown.
    float scene_cct_k = 0.0F;
    float scene_tint = 0.0F;
};

struct TonalDistribution {
    float luma_p01 = 0.0F;
    float luma_p05 = 0.0F;
    float luma_p25 = 0.0F;
    float luma_p50 = 0.0F;
    float luma_p75 = 0.0F;
    float luma_p95 = 0.0F;
    float luma_p98 = 0.0F;
    float luma_p99 = 0.0F;
    float luma_p995 = 0.0F;
    float dynamic_range_stops = 0.0F;
    float midtone_anchor = 0.18F;
    float highlight_headroom = 0.0F;
    float shadow_depth = 0.0F;
    std::string tonal_skew = "normal";
    float contrast_index = 0.0F;
    float black_point_actual = 0.0F;
    float white_point_actual = 0.0F;
    float occupied_range_stops = 0.0F;
    float image_key_ev = 0.0F;
    bool low_key = false;
    bool high_key = false;
    bool highlight_stressed = false;
};

struct ZoneMasks {
    std::array<LuminanceImage, 7> zones;
    LuminanceImage exposure_ev;
};

[[nodiscard]] std::array<float, 3> exposure_zone_weights(float exposure_ev);

struct SceneColorSample {
    double signed_y = 0;
    std::optional<double> exposure_ev;
    std::array<float, 3> oklch{};
    float relative_chroma = 0;
    float hue_reliability = 0;
    std::array<float, 3> exposure_weights{};
};

// Technical scene coordinates only; no floor is presented as an observed EV.
[[nodiscard]] SceneColorSample analyze_scene_color_sample(const std::array<float, 3>& rgb);
// Same local color features in a declared working space. Developed sRGB values
// describe the app input, not recovered scene radiance.
[[nodiscard]] SceneColorSample analyze_working_color_sample(const std::array<float, 3>& rgb, WorkingRgbSpace space);
// analyze_scene_color_sample, then a local exposure in place of the sample's own (only
// where the sample has one, signed_y > 0). Skips computing the replaced values.
[[nodiscard]] SceneColorSample analyze_scene_color_sample_at_exposure(const std::array<float, 3>& rgb,
                                                                      double exposure_ev);

struct ColorAnalysis {
    float sat_shadow_mean = 0.0F;
    float sat_mid_mean = 0.0F;
    float sat_highlight_mean = 0.0F;
    float sat_p95 = 0.0F;
    float neon_risk = 0.0F;
    std::array<std::string, 3> dominant_hue_bins{"None", "None", "None"};
    float hue_entropy = 0.0F;
    float red_orange_density = 0.0F;
    float green_yellow_density = 0.0F;
    float warm_cool_ratio = 0.0F;
    float cyan_blue_ratio = 0.0F;
    float mean_chroma = 0.0F;
    // C/L is exposure-scale invariant for positive, unclipped linear RGB. It is
    // not a measured illuminant, a gamut distance, or a physical saturation unit.
    float relative_chroma_mean = 0.0F;
    float relative_chroma_p95 = 0.0F;
    float neutral_ratio = 0.0F;
    float unreliable_hue_ratio = 0.0F;
    float nonpositive_lightness_ratio = 0.0F;
    float high_chroma_ratio = 0.0F;
    std::array<float, 12> reliable_hue_distribution{};

    // Normalized occupancy, indexed [exposure][hue][relative chroma]. The last
    // hue bucket is neutral/unreliable; outer exposure/chroma bins include tails.
    static constexpr int exposure_bins = 16;
    static constexpr int hue_bins = 13;
    static constexpr int chroma_bins = 8;
    static constexpr float exposure_min_ev = -10.0F;
    static constexpr float exposure_max_ev = 6.0F;
    static constexpr float chroma_max = 0.8F;
    std::array<float, exposure_bins * hue_bins * chroma_bins> exposure_hue_chroma{};
};

struct BrightRegion {
    float left = 0.0F;
    float top = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    float area_fraction = 0.0F;
    float peak_luminance = 0.0F;
    float excess_energy_per_pixel = 0.0F;
};

struct SpatialAnalysis {
    float texture_density = 0.0F;
    float smooth_area_ratio = 0.0F;
    float edge_density = 0.0F;
    float digital_sharpness_score = 0.0F;
    float specular_point_ratio = 0.0F;
    float large_highlight_area_ratio = 0.0F;
    float fine_detail_energy = 0.0F;
    float coarse_structure_energy = 0.0F;
    float noise_sigma_estimate = 0.0F;
    float noise_evidence_confidence = 0.0F;
    float bright_pixel_ratio = 0.0F;
    float compact_bright_ratio = 0.0F;
    float broad_bright_ratio = 0.0F;
    int bright_region_count = 0;
    // At most 32 regions, ranked by energy. Bounds are normalized proxy bounds.
    std::vector<BrightRegion> bright_regions;
};

struct SpatialMasks {
    LuminanceImage grain_receptivity_mask;
    LuminanceImage halation_source_mask;
    LuminanceImage halation_receiver_mask;
};

class ImageStateAnalyzer {
public:
    [[nodiscard]] TonalDistribution analyze_tonal(
        const LuminanceImage& luminance,
        const std::unordered_map<std::string, float>& clipping_ratios) const;

    [[nodiscard]] ZoneMasks generate_zone_masks(
        const LuminanceImage& luminance,
        float midtone_anchor) const;

    [[nodiscard]] ColorAnalysis analyze_color(
        const Image& rgb_linear,
        const ZoneMasks& zone_masks,
        WorkingRgbSpace space = WorkingRgbSpace::LinearSrgb) const;

    [[nodiscard]] std::pair<SpatialAnalysis, SpatialMasks> analyze_spatial(
        const LuminanceImage& luminance) const;
};

}  // namespace dfee
