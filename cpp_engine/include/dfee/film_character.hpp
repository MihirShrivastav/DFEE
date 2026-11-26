#pragma once

#include "dfee/scene_analysis.hpp"

namespace dfee {

struct CharacterZone {
    double chroma_gain = 1;
    std::array<double, 12> hue_chroma_gain = [] { std::array<double, 12> a; a.fill(1); return a; }();
    std::array<double, 12> hue_shift_degrees{};
    double compression_strength = 0, compression_threshold = .2;
    std::array<double, 2> cast_per_lightness{};
};

struct CharacterProfile {
    std::string id = "authored:identity.v1";
    bool enabled = true;
    std::array<CharacterZone, 3> zones;
    void validate() const;
    [[nodiscard]] bool identity() const;
};

struct CharacterGrid {
    // All-zero extent selects the complete oriented frame. No implicit crop.
    int left = 0, top = 0, width = 0, height = 0;
    int max_edge = 1024;
};

struct CharacterResult {
    Image rgb;
    std::string report_json;
};

// Matched double-precision transforms, without gamut clipping or RGB floors.
[[nodiscard]] std::array<double, 3> character_scene_to_oklab(const std::array<double, 3>& rgb);
[[nodiscard]] std::array<double, 3> character_oklab_to_scene(const std::array<double, 3>& lab);

// Conventional monotonic shoulder on relative chroma, not display gamut mapping.
[[nodiscard]] double character_compress_chroma(double relative_chroma, double threshold, double strength);

[[nodiscard]] CharacterResult render_character(const SceneInput& scene, const SceneAnalysis& analysis,
    const CharacterProfile& profile, CharacterGrid grid = {}, double film_ev = 0);

} // namespace dfee
