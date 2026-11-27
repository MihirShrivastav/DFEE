#pragma once

#include "dfee/scene_input.hpp"
#include <array>

namespace dfee {

// Authored scene-linear appearance controls, not measured film/lens parameters.
struct SceneSpatialControls {
    double bloom_fraction = 0;
    double bloom_sigma_mm = .25;
    double halation_gain = 0;
    double halation_sigma_mm = .10;
    std::array<double, 3> return_color{1., .08, .015};
    std::array<double, 2> frame_mm{36., 24.};
    void validate() const;
    [[nodiscard]] bool identity() const noexcept { return bloom_fraction == 0 && halation_gain == 0; }
};

struct SceneSpatialPixels {
    cv::Mat rgb;
    std::string report_json;
};

// Whole-frame signed ProPhoto/D50. Exposure is applied exactly once, before PSFs.
[[nodiscard]] SceneSpatialPixels scene_spatial_pixels(const cv::Mat& source,
    const SceneSpatialControls& controls, double exposure_ev = 0);

// Nullopt means retain the exact original scene/analysis and existing EV path.
[[nodiscard]] std::optional<SceneInput> apply_scene_spatial(const SceneInput& source,
    const SceneSpatialControls& controls, double exposure_ev = 0);

} // namespace dfee
