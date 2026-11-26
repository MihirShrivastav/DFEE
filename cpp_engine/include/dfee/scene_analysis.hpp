#pragma once

#include "dfee/analyzer.hpp"
#include "dfee/scene_input.hpp"

namespace dfee {

struct SceneAnalysisOptions {
    int max_edge = 512;
    bool include_spatial = true;
};

struct SceneTonalFeatures {
    std::uint64_t positive_samples = 0, negative_y = 0, zero_y = 0;
    std::uint64_t below_range = 0, above_range = 0, chroma_upper_tail = 0;
    std::array<std::uint64_t, 64> ev_histogram{};
    // Percentiles 1, 5, 25, 50, 75, 95, 98, 99, 99.5 of positive-Y EV.
    std::optional<std::array<double, 9>> percentiles_ev;
    std::optional<double> minimum_ev, maximum_ev, mean_ev;
};

struct SceneAnalysisGrid {
    int full_width = 0, full_height = 0, proxy_width = 0, proxy_height = 0;
    double footprint_x = 0, footprint_y = 0;
};

// Immutable after construction. Local signals are streamed rather than retained
// as full-frame feature maps. Serialized reports cannot be rebound as native data.
class SceneAnalysis {
public:
    SceneAnalysis(const SceneAnalysis&) = default;
    SceneAnalysis(SceneAnalysis&&) noexcept = default;
    SceneAnalysis& operator=(const SceneAnalysis&) = default;
    SceneAnalysis& operator=(SceneAnalysis&&) noexcept = default;
    [[nodiscard]] const SceneTonalFeatures& tonal() const noexcept { return tonal_; }
    [[nodiscard]] const SceneAnalysisGrid& grid() const noexcept { return grid_; }
    [[nodiscard]] const ColorAnalysis& color() const noexcept { return color_; }
    [[nodiscard]] const std::optional<SpatialAnalysis>& spatial() const noexcept { return spatial_; }
    [[nodiscard]] std::string report_json() const { return report_; }
    void validate(const SceneInput& scene) const;
    [[nodiscard]] std::vector<SceneColorSample> local_row(const SceneInput& scene, int y) const;

private:
    SceneAnalysis() = default;
    friend SceneAnalysis analyze_scene(const SceneInput&, SceneAnalysisOptions);
    std::uint64_t instance_id_ = 0;
    std::string source_, revision_, report_;
    int width_ = 0, height_ = 0;
    float scene_ev_ = 0;
    ColorAnalysis color_;
    SceneTonalFeatures tonal_;
    SceneAnalysisGrid grid_;
    std::optional<SpatialAnalysis> spatial_;
};

[[nodiscard]] SceneAnalysis analyze_scene(const SceneInput& scene, SceneAnalysisOptions options = {});

} // namespace dfee
