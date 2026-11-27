#include "dfee/scene_input.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace dfee {
namespace {
using Json = nlohmann::json;
constexpr dcp::Mat3 kProphotoToXyz{0.7977, 0.1352, 0.0313,
    0.2880, 0.7119, 0.0001, 0, 0, 0.8249};

void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

const char* policy_name(SceneHighlightPolicy policy) {
    switch (policy) {
    case SceneHighlightPolicy::Nominal: return "nominal";
    case SceneHighlightPolicy::ObservedPlateau: return "observed-common-ceiling";
    }
    throw std::invalid_argument("Unsupported highlight policy");
}

const char* mode_name(SceneHighlightMode mode) {
    switch (mode) {
    case SceneHighlightMode::PlateauElseNominal: return "observed_plateau_else_nominal_v1";
    case SceneHighlightMode::Nominal: return "nominal";
    case SceneHighlightMode::ObservedPlateau: return "observed-common-ceiling";
    }
    throw std::invalid_argument("Unsupported highlight mode");
}

std::uint64_t unsigned_field(const Json& value) {
    require(value.is_number_integer() && !value.is_boolean(), "Expected integer evidence");
    if (value.is_number_unsigned()) return value.get<std::uint64_t>();
    require(value.get<std::int64_t>() >= 0, "Negative integer evidence");
    return static_cast<std::uint64_t>(value.get<std::int64_t>());
}

void require_label(const std::string& value) {
    require(!value.empty() && value.size() <= 4096 &&
        std::none_of(value.begin(), value.end(), [](unsigned char c) { return c < 32; }),
        "Missing or invalid scene identity/version");
}

double signed_y(std::span<const float> row, int x) {
    const auto i = static_cast<std::size_t>(x) * 3;
    return kProphotoToXyz[3] * row[i] + kProphotoToXyz[4] * row[i + 1]
        + kProphotoToXyz[5] * row[i + 2];
}

SceneCeilingEvidence capture_evidence(const Json& capture, int width, int height) {
    require(capture.at("schema") == "dfee.raw-float-cfa.v1", "Unsupported float capture schema");
    const auto w = unsigned_field(capture.at("width"));
    const auto h = unsigned_field(capture.at("height"));
    require(w > 0 && h > 0 && w <= 16384 && h <= 16384 && w * h <= 64000000,
        "Invalid full-frame geometry");
    const auto flip = unsigned_field(capture.at("output_flip"));
    require(flip <= 7 && static_cast<std::uint64_t>(width) == ((flip & 4) ? h : w)
        && static_cast<std::uint64_t>(height) == ((flip & 4) ? w : h),
        "Oriented pixels do not match full-frame capture");
    const auto& margins = capture.at("raw_margins");
    const auto& extent = capture.at("raw_extent");
    require(margins.is_array() && margins.size() == 2 && extent.is_array() && extent.size() == 2,
        "Missing sensor geometry");
    const auto raw_w = unsigned_field(extent[0]), raw_h = unsigned_field(extent[1]);
    const auto left = unsigned_field(margins[0]), top = unsigned_field(margins[1]);
    require(raw_w >= w && raw_h >= h && left <= raw_w - w && top <= raw_h - h,
        "Capture extends outside sensor");
    require(capture.at("cropbox").is_array() && capture.at("cropbox").size() == 4,
        "Missing decoder crop request");
    for (const auto& v : capture.at("cropbox")) (void)unsigned_field(v);
    require(capture.at("source_wb_applied") == false
        && capture.at("ceiling_is_verified_sensor_saturation") == false,
        "Unsupported capture WB or saturation claim");
    const auto& tile = capture.at("cfa_tile_rgb");
    require(tile.is_array() && (tile.size() == 2 || tile.size() == 6), "Unsupported CFA period");
    const auto period = tile.size();
    SceneCeilingEvidence evidence;
    std::array<int, 3> tile_counts{};
    for (std::size_t y = 0; y < period; ++y) {
        require(tile[y].is_array() && tile[y].size() == period, "Malformed CFA tile");
        for (std::size_t x = 0; x < period; ++x) {
            const auto c = unsigned_field(tile[y][x]);
            require(c < 3, "Unsupported CFA channel");
            ++tile_counts[c];
            evidence.channel_sites[c] += ((w + period - 1 - x) / period)
                * ((h + period - 1 - y) / period);
        }
    }
    require(tile_counts == (period == 2 ? std::array<int, 3>{1, 2, 1}
        : std::array<int, 3>{8, 20, 8}), "Unsupported CFA channel occupancy");
    const auto nominal = unsigned_field(capture.at("normalization_denominator"));
    require(nominal > 0 && nominal <= std::numeric_limits<std::uint32_t>::max(),
        "Invalid normalization denominator");
    evidence.nominal = static_cast<std::uint32_t>(nominal);
    const auto& maxima = capture.at("corrected_channel_maxima");
    const auto& counts = capture.at("at_observed_maximum_sites");
    const auto& ceilings = capture.at("at_processing_ceiling_sites");
    require(maxima.is_array() && maxima.size() == 3 && counts.is_array() && counts.size() == 3
        && ceilings.is_array() && ceilings.size() == 3, "Malformed ceiling evidence");
    for (int c = 0; c < 3; ++c) {
        const auto maximum = unsigned_field(maxima[c]);
        require(maximum <= std::numeric_limits<std::uint32_t>::max(), "Invalid channel maximum");
        evidence.maxima[c] = static_cast<std::uint32_t>(maximum);
        evidence.maximum_sites[c] = unsigned_field(counts[c]);
        const auto ceiling_count = unsigned_field(ceilings[c]);
        require(ceiling_count <= evidence.channel_sites[c]
            && ((maximum < nominal && ceiling_count == 0)
                || (maximum >= nominal && ceiling_count >= evidence.maximum_sites[c])),
            "Inconsistent processing ceiling counts");
    }
    return evidence;
}
} // namespace

SceneHighlightSelection select_scene_highlight_policy(const SceneCeilingEvidence& evidence,
    SceneHighlightMode mode) {
    (void)mode_name(mode);
    require(evidence.nominal > 0, "Invalid nominal ceiling");
    for (int c = 0; c < 3; ++c)
        require(evidence.channel_sites[c] > 0 && evidence.maximum_sites[c] > 0
            && evidence.maximum_sites[c] <= evidence.channel_sites[c]
            && (evidence.maxima[c] != 0 || evidence.maximum_sites[c] == evidence.channel_sites[c]),
            "Invalid observed-maximum evidence");
    SceneHighlightSelection selection;
    if (evidence.maxima[0] != evidence.maxima[1] || evidence.maxima[1] != evidence.maxima[2])
        selection.ineligibility_reasons.emplace_back("unequal_channel_maxima");
    const double ratio = static_cast<double>(evidence.maxima[0]) / evidence.nominal;
    if (ratio < 0.98 || ratio > 1)
        selection.ineligibility_reasons.emplace_back("outside_near_nominal_interval");
    if (*std::min_element(evidence.maximum_sites.begin(), evidence.maximum_sites.end()) < 100)
        selection.ineligibility_reasons.emplace_back("insufficient_plateau_sites");
    if (mode == SceneHighlightMode::ObservedPlateau)
        require(selection.ineligibility_reasons.empty(), "Explicit observed plateau is ineligible");
    if (mode != SceneHighlightMode::Nominal && selection.ineligibility_reasons.empty()) {
        selection.policy = SceneHighlightPolicy::ObservedPlateau;
        selection.threshold = static_cast<float>(ratio);
    }
    return selection;
}

SceneHighlightSelection select_scene_highlights_from_capture(const std::string& capture_json,
    SceneHighlightMode mode) {
    try {
        const auto capture = Json::parse(capture_json);
        const auto w = unsigned_field(capture.at("width"));
        const auto h = unsigned_field(capture.at("height"));
        const auto flip = unsigned_field(capture.at("output_flip"));
        require(w <= 16384 && h <= 16384 && flip <= 7, "Invalid capture dimensions/orientation");
        return select_scene_highlight_policy(capture_evidence(capture,
            static_cast<int>((flip & 4) ? h : w), static_cast<int>((flip & 4) ? w : h)), mode);
    } catch (const Json::exception& error) {
        throw std::invalid_argument(std::string("Malformed capture evidence: ") + error.what());
    }
}

SceneInput make_scene_input(dcp::SceneLinearRaw&& source, SceneInputDescriptor descriptor) {
    require_label(descriptor.source_identity);
    require_label(descriptor.producer_version);
    require_label(descriptor.pixel_revision);
    require_label(descriptor.demosaic_id);
    require_label(descriptor.demosaic_version);
    require(source.rgb.type() == CV_32FC3 && source.rgb.dims == 2 && !source.rgb.empty()
        && source.rgb.u && source.rgb.u->refcount == 1,
        "Scene input requires uniquely owned float RGB pixels");
    require(std::isfinite(source.exposure_ev) && std::abs(source.exposure_ev) <= 16,
        "Unsupported scene exposure");
    SceneInput result;
    try {
        const auto context = Json::parse(source.context_json);
        require(context.at("schema_version") == 1 && context.at("kind") == "research_raw_context_v1",
            "Unsupported technical scene context");
        require(context.at("camera_to_working_matrix").is_array()
            && context.at("camera_to_working_matrix").size() == 9, "Malformed applied matrix");
        require(context.at("camera_to_working_matrix").get<dcp::Mat3>() == source.camera_to_working
            && context.at("explicit_exposure_ev").get<float>() == source.exposure_ev
            && context.at("explicit_exposure_gain").get<double>() == std::exp2(source.exposure_ev),
            "Scene matrix or exposure ledger mismatch");
        for (double v : source.camera_to_working) require(std::isfinite(v), "Nonfinite scene matrix");
        const cv::Mat matrix(3, 3, CV_64F, source.camera_to_working.data());
        const double determinant = cv::determinant(matrix);
        require(std::isfinite(determinant) && determinant != 0, "Singular technical transform");
        require(context.at("baseline_exposure_applied") == false
            && context.at("white_balance_fallback") == false
            && context.at("white_is_measured_spd") == false
            && context.at("sensor_headroom_known") == false, "Unsupported scene processing claims");
        require(context.at("selected_camera_neutral").is_array() && context.at("selected_camera_neutral").size() == 3
            && context.at("camera_white_applied").is_array() && context.at("camera_white_applied").size() == 3,
            "Malformed technical WB arrays");
        const auto neutral = context.at("selected_camera_neutral").get<std::array<double, 3>>();
        const auto white = context.at("camera_white_applied").get<std::array<double, 3>>();
        for (int c = 0; c < 3; ++c)
            require(std::isfinite(neutral[c]) && neutral[c] > 0 && std::isfinite(white[c])
                && white[c] >= .001 && white[c] <= 1, "Invalid technical WB evidence");
        require_label(context.at("camera").at("make").get<std::string>());
        require_label(context.at("camera").at("model").get<std::string>());
        const auto& profile = context.at("profile");
        require(profile.is_object(), "Missing camera profile");
        for (const auto* name : {"color1", "color2", "forward1", "forward2"}) {
            require(profile.at(name).is_array() && profile.at(name).size() == 9, "Malformed profile matrix");
            const auto values = profile.at(name).get<dcp::Mat3>();
            for (double v : values) require(std::isfinite(v), "Nonfinite profile matrix");
        }
        require(profile.at("source_file").is_string() && profile.at("source_fnv1a64").is_string(),
            "Missing profile provenance");
        (void)unsigned_field(profile.at("source_bytes"));
        require(profile.at("illuminants").is_array() && profile.at("illuminants").size() == 2,
            "Missing profile illuminants");
        const auto& decode = context.at("decode");
        require(decode.at("schema_version") == 1
            && decode.at("source") == "shared_decoder_float_cfa_external_demosaic"
            && decode.at("actual_output_bits") == 32
            && decode.at("source_wb_already_applied") == false,
            "Only technical full-frame float CFA input is supported");
        require_label(decode.at("libraw_version").get<std::string>());
        require(decode.at("settings").is_object(), "Missing decoder settings");
        require(decode.at("float_reference").at("integer_demosaic_skipped") == true,
            "Integer demosaic was not skipped");
        const auto evidence = capture_evidence(decode.at("float_reference"), source.rgb.cols, source.rgb.rows);
        result.highlights_ = select_scene_highlight_policy(evidence, descriptor.requested_highlights);
        if (descriptor.reconstruction_applied) {
            require_label(descriptor.reconstruction_version);
            require(descriptor.applied_policy && descriptor.applied_threshold
                && *descriptor.applied_policy == result.highlights_.policy
                && *descriptor.applied_threshold == result.highlights_.threshold,
                "Applied reconstruction differs from selected policy");
        } else {
            require(!descriptor.applied_policy && !descriptor.applied_threshold
                && descriptor.reconstruction_version.empty(), "Disabled reconstruction has applied settings");
        }
    } catch (const Json::exception& error) {
        throw std::invalid_argument(std::string("Malformed scene provenance: ") + error.what());
    }
    auto& stats = result.statistics_;
    stats.pixels = source.rgb.total();
    stats.minimum = std::numeric_limits<float>::infinity();
    stats.maximum = -stats.minimum;
    stats.minimum_y = std::numeric_limits<double>::infinity();
    stats.maximum_y = -stats.minimum_y;
    for (int y = 0; y < source.rgb.rows; ++y) {
        const std::span<const float> row(source.rgb.ptr<float>(y), static_cast<std::size_t>(source.rgb.cols) * 3);
        for (float value : row) {
            require(std::isfinite(value), "Nonfinite scene pixel");
            stats.minimum = std::min(stats.minimum, value);
            stats.maximum = std::max(stats.maximum, value);
            stats.negative_channels += value < 0;
            stats.above_one_channels += value > 1;
        }
        for (int x = 0; x < source.rgb.cols; ++x) {
            const double value = signed_y(row, x);
            stats.minimum_y = std::min(stats.minimum_y, value);
            stats.maximum_y = std::max(stats.maximum_y, value);
            stats.negative_y += value < 0;
            stats.zero_y += value == 0;
            stats.positive_y += value > 0;
        }
    }
    result.descriptor_ = std::move(descriptor);
    result.scene_exposure_ev_ = source.exposure_ev;
    result.technical_context_ = std::move(source.context_json);
    result.rgb_ = std::move(source.rgb);
    static std::atomic<std::uint64_t> next_instance{1};
    result.instance_id_ = next_instance.fetch_add(1, std::memory_order_relaxed);
    return result;
}

std::span<const float> SceneInput::row(int y) const {
    if (y < 0 || y >= height()) throw std::out_of_range("Scene row outside image");
    return {rgb_.ptr<float>(y), static_cast<std::size_t>(width()) * 3};
}

SceneExposureSummary SceneInput::exposure_summary() const {
    SceneExposureSummary summary;
    summary.pixel_revision = descriptor_.pixel_revision;
    summary.width = width();
    summary.height = height();
    summary.scene_exposure_ev = scene_exposure_ev_;
    summary.excluded_nonpositive = statistics_.negative_y + statistics_.zero_y;
    for (int y = 0; y < height(); ++y) {
        const auto samples = row(y);
        for (int x = 0; x < width(); ++x) {
            const double luminance = signed_y(samples, x);
            if (luminance <= 0) continue;
            const double ev = std::log2(luminance / .18);
            if (summary.positive_samples++ == 0) {
                summary.minimum_ev = summary.maximum_ev = summary.mean_ev = ev;
            } else {
                summary.minimum_ev = std::min(*summary.minimum_ev, ev);
                summary.maximum_ev = std::max(*summary.maximum_ev, ev);
                *summary.mean_ev += (ev - *summary.mean_ev) / summary.positive_samples;
            }
        }
    }
    if (summary.positive_samples) summary.status = "available";
    return summary;
}

std::string SceneInput::report_json() const {
    const auto& s = statistics_;
    Json applied_policy = nullptr, applied_threshold = nullptr;
    if (descriptor_.applied_policy) applied_policy = policy_name(*descriptor_.applied_policy);
    if (descriptor_.applied_threshold) applied_threshold = *descriptor_.applied_threshold;
    return Json{{"schema", "dfee.scene-input.v1"}, {"implementation", "native_float_full_frame.v1"},
        {"source_identity", descriptor_.source_identity}, {"producer_version", descriptor_.producer_version},
        {"pixel_revision", descriptor_.pixel_revision},
        {"pixels", {{"width", width()}, {"height", height()}, {"row_stride_bytes", rgb_.step[0]},
            {"dtype", "float32"}, {"channel_order", "RGB"}, {"working_space", "linear_prophoto_d50"},
            {"rgb_to_xyz", kProphotoToXyz}, {"reference_white", "D50_PCS"}}},
        {"geometry", {{"scope", "full_oriented_frame"}, {"full_frame_width", width()},
            {"full_frame_height", height()}, {"buffer_origin_xy", {0, 0}},
            {"pixel_footprint_xy", {1, 1}}, {"pixel_aspect", 1},
            {"capture_geometry_source", "technical_context.decode.float_reference"}}},
        {"scale", {{"units", "decoder_relative"}, {"film_reference_normalization", nullptr},
            {"absolute_exposure_calibrated", false}}},
        {"technical_context", Json::parse(technical_context_)},
        {"demosaic", {{"id", descriptor_.demosaic_id}, {"version", descriptor_.demosaic_version}}},
        {"highlights", {{"requested_mode", mode_name(descriptor_.requested_highlights)},
            {"selected_policy", policy_name(highlights_.policy)}, {"selected_threshold_float32", highlights_.threshold},
            {"ineligibility_reasons", highlights_.ineligibility_reasons},
            {"reconstruction_applied", descriptor_.reconstruction_applied},
            {"applied_policy", applied_policy}, {"applied_threshold", applied_threshold},
            {"worker_version", descriptor_.reconstruction_version}, {"map_capability", "summary_only"},
            {"sensor_saturation_verified", false}}},
        {"statistics", {{"scope", "full_oriented_frame"}, {"pixels", s.pixels},
            {"channel_samples", s.pixels * 3}, {"minimum", s.minimum}, {"maximum", s.maximum},
            {"negative_channels", s.negative_channels}, {"above_one_channels", s.above_one_channels},
            {"minimum_y", s.minimum_y}, {"maximum_y", s.maximum_y},
            {"negative_y", s.negative_y}, {"zero_y", s.zero_y}, {"positive_y", s.positive_y}}},
        {"user_wb", "identity"}, {"film_illumination", "unknown"},
        {"optional_analysis_attached", false}, {"film_rendering_applied", !spatial_context_.empty()},
        {"spatial_processing", spatial_context_.empty() ? Json(nullptr) : Json::parse(spatial_context_)},
        {"app_changed", false}}.dump();
}
} // namespace dfee
