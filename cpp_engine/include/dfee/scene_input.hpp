#pragma once

#include "dfee/dcp_developer.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dfee {

struct SceneSpatialControls;

enum class SceneHighlightMode { PlateauElseNominal, Nominal, ObservedPlateau };
enum class SceneHighlightPolicy { Nominal, ObservedPlateau };

struct SceneCeilingEvidence {
    std::uint32_t nominal = 0;
    std::array<std::uint32_t, 3> maxima{};
    std::array<std::uint64_t, 3> channel_sites{};
    std::array<std::uint64_t, 3> maximum_sites{};
};

struct SceneHighlightSelection {
    SceneHighlightPolicy policy = SceneHighlightPolicy::Nominal;
    float threshold = 1.0F;
    std::vector<std::string> ineligibility_reasons;
};

// Selection only: does not reconstruct pixels or convert evidence into saturation proof.
[[nodiscard]] SceneHighlightSelection select_scene_highlight_policy(
    const SceneCeilingEvidence& evidence,
    SceneHighlightMode mode = SceneHighlightMode::PlateauElseNominal);

// Validates capture geometry/level summaries before reconstruction or RGB transport.
[[nodiscard]] SceneHighlightSelection select_scene_highlights_from_capture(
    const std::string& capture_json,
    SceneHighlightMode mode = SceneHighlightMode::PlateauElseNominal);

struct SceneInputDescriptor {
    std::string source_identity;
    std::string producer_version;
    std::string pixel_revision;
    std::string demosaic_id;
    std::string demosaic_version;
    SceneHighlightMode requested_highlights = SceneHighlightMode::PlateauElseNominal;
    bool reconstruction_applied = false;
    std::string reconstruction_version;
    std::optional<SceneHighlightPolicy> applied_policy;
    std::optional<float> applied_threshold;
};

struct SceneInputStatistics {
    std::uint64_t pixels = 0;
    std::uint64_t negative_channels = 0, above_one_channels = 0;
    std::uint64_t negative_y = 0, zero_y = 0, positive_y = 0;
    float minimum = 0, maximum = 0;
    double minimum_y = 0, maximum_y = 0;
};

struct SceneExposureSummary {
    std::string schema = "dfee.scene-analysis.v1";
    std::string algorithm = "positive_signed_y_ev_summary.v1";
    std::string pixel_revision;
    std::string status = "no_positive_luminance";
    std::string working_space = "linear_prophoto_d50";
    int width = 0, height = 0;
    float scene_exposure_ev = 0;
    std::uint64_t positive_samples = 0, excluded_nonpositive = 0;
    std::optional<double> minimum_ev, maximum_ev, mean_ev;
};

// Full-frame float-CFA technical input only in this first implementation.
// No mutable cv::Mat escapes; moving unique ownership avoids another image copy.
class SceneInput {
public:
    SceneInput(SceneInput&&) noexcept = default;
    SceneInput& operator=(SceneInput&&) noexcept = default;
    SceneInput(const SceneInput&) = delete;
    SceneInput& operator=(const SceneInput&) = delete;

    [[nodiscard]] int width() const noexcept { return rgb_.cols; }
    [[nodiscard]] int height() const noexcept { return rgb_.rows; }
    [[nodiscard]] std::size_t row_stride_bytes() const noexcept { return rgb_.step[0]; }
    [[nodiscard]] std::span<const float> row(int y) const;
    [[nodiscard]] const SceneInputStatistics& statistics() const noexcept { return statistics_; }
    [[nodiscard]] const SceneHighlightSelection& highlight_selection() const noexcept { return highlights_; }
    [[nodiscard]] std::string report_json() const;
    [[nodiscard]] SceneExposureSummary exposure_summary() const;
    [[nodiscard]] const SceneInputDescriptor& descriptor() const noexcept { return descriptor_; }
    [[nodiscard]] float scene_exposure_ev() const noexcept { return scene_exposure_ev_; }
    [[nodiscard]] std::uint64_t instance_id() const noexcept { return instance_id_; }

private:
    SceneInput() = default;
    friend SceneInput make_scene_input(dcp::SceneLinearRaw&&, SceneInputDescriptor);
    friend std::optional<SceneInput> apply_scene_spatial(const SceneInput&, const SceneSpatialControls&, double);
    cv::Mat rgb_;
    SceneInputDescriptor descriptor_;
    SceneInputStatistics statistics_;
    SceneHighlightSelection highlights_;
    std::string technical_context_;
    std::string spatial_context_;
    float scene_exposure_ev_ = 0;
    std::uint64_t instance_id_ = 0;
};

// Throws invalid_argument on unsupported provenance, aliased pixels or malformed data.
// On validation failure ownership stays with the caller. No WB/EV/view is applied.
[[nodiscard]] SceneInput make_scene_input(dcp::SceneLinearRaw&& source,
    SceneInputDescriptor descriptor);

} // namespace dfee
