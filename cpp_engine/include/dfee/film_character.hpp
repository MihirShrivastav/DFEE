#pragma once

#include "dfee/scene_analysis.hpp"
#include <array>
#include <vector>

namespace dfee {

struct CharacterZone {
    double chroma_gain = 1;
    std::array<double, 12> hue_chroma_gain = [] { std::array<double, 12> a; a.fill(1); return a; }();
    std::array<double, 12> hue_shift_degrees{};
    // Hue-selective Oklab lightness change, in neutral-equivalent EV; C is held.
    std::array<double, 12> hue_lightness_ev{};
    std::vector<std::array<double, 2>> relative_chroma_curve;
    double compression_strength = 0, compression_threshold = .2;
    std::array<double, 2> cast_per_lightness{};
};

struct CharacterProfile {
    std::string id = "authored:identity.v1";
    bool enabled = true;
    std::array<CharacterZone, 3> zones;
    // Input/output exposure stops relative to Y=0.18. Empty means exact identity.
    std::vector<std::array<double, 2>> tone_ev_curve;
    // Zero preserves the legacy cast. Otherwise this source C/L gives half opacity.
    double cast_protection_relative_chroma = 0;
    void validate() const;
    [[nodiscard]] bool identity() const;
};

// Version 2 uses degrees, relative chroma gain offsets, lightness EV and
// dimensionless neutral-cast-per-lightness offsets. Version 1 remains inert.
[[nodiscard]] CharacterProfile character_profile_from_edit_json(const std::string& json);

struct CharacterGrid {
    // All-zero extent selects the complete oriented frame. No implicit crop.
    int left = 0, top = 0, width = 0, height = 0;
    int max_edge = 1024;
};

struct CharacterResult {
    Image rgb;
    std::string report_json;
};

struct CharacterSampleTrace {
    std::array<double, 3> input, exposed, toned, chroma_mapped, density_mapped, output;
    bool unsupported_color_bypass = false;
};

// Same evaluator as image rendering. Intermediate RGB remains signed scene linear.
[[nodiscard]] CharacterSampleTrace trace_character_sample(const std::array<float, 3>& rgb,
    const CharacterProfile& profile, double film_ev = 0);

// The pixel is already exposed. exposure_ev selects zones only and is never
// applied to the pixel a second time. Both RGB and output are ProPhoto/D50.
[[nodiscard]] CharacterSampleTrace trace_character_sample_with_exposure(
    const std::array<float, 3>& rgb, const CharacterProfile& profile, double exposure_ev);

// Reference adapter for developed linear-sRGB. No display encoding or clipping.
[[nodiscard]] std::array<float, 3> character_developed_sample(
    const std::array<float, 3>& linear_srgb, const CharacterProfile& profile, double exposure_ev);

// V2 developed-input adapter; exposure proxy is pre-film log2(Y / 0.18).
[[nodiscard]] Image apply_developed_character(const Image& linear_srgb,
    const LuminanceImage& exposure_proxy, const CharacterProfile& profile, float material_exposure_ev);

// Matched double-precision transforms, without gamut clipping or RGB floors.
[[nodiscard]] std::array<double, 3> character_scene_to_oklab(const std::array<double, 3>& rgb);
[[nodiscard]] std::array<double, 3> character_oklab_to_scene(const std::array<double, 3>& lab);

// Conventional monotonic shoulder on relative chroma, not display gamut mapping.
[[nodiscard]] double character_compress_chroma(double relative_chroma, double threshold, double strength);

[[nodiscard]] CharacterResult render_character(const SceneInput& scene, const SceneAnalysis& analysis,
    const CharacterProfile& profile, CharacterGrid grid = {}, double film_ev = 0);

} // namespace dfee
