#include "dfee/scene_analysis.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <numeric>
#include <nlohmann/json.hpp>
#include <opencv2/imgproc.hpp>
#include <stdexcept>

namespace dfee {
namespace {
using Json = nlohmann::json;

double quantile(const std::vector<double>& sorted, double fraction) {
    const double position = fraction * (sorted.size() - 1);
    const auto low = static_cast<std::size_t>(position);
    const auto high = std::min(low + 1, sorted.size() - 1);
    return sorted[low] + (sorted[high] - sorted[low]) * (position - low);
}

Json color_json(const ColorAnalysis& c) {
    return {{"mean_chroma", c.mean_chroma}, {"chroma_p95", c.sat_p95},
        {"relative_chroma_mean", c.relative_chroma_mean}, {"relative_chroma_p95", c.relative_chroma_p95},
        {"neutral_ratio", c.neutral_ratio}, {"unreliable_hue_ratio", c.unreliable_hue_ratio},
        {"nonpositive_lightness_ratio", c.nonpositive_lightness_ratio}, {"high_chroma_ratio", c.high_chroma_ratio},
        {"zone_chroma_means", {c.sat_shadow_mean, c.sat_mid_mean, c.sat_highlight_mean}},
        {"zone_chroma_semantics", "fixed_anchor_seven_zone_indices_1_3_5_not_grouped_three_zones"},
        {"neon_risk_heuristic", c.neon_risk}, {"dominant_hue_bins", c.dominant_hue_bins},
        {"reliable_hue_distribution", c.reliable_hue_distribution}, {"hue_entropy", c.hue_entropy},
        {"red_orange_density", c.red_orange_density}, {"green_yellow_density", c.green_yellow_density},
        {"warm_cool_ratio", c.warm_cool_ratio}, {"cyan_blue_mass", c.cyan_blue_ratio}};
}

Json spatial_json(const SpatialAnalysis& s) {
    Json regions = Json::array();
    for (const auto& r : s.bright_regions)
        regions.push_back({{"bounds_normalized_proxy", {r.left, r.top, r.right, r.bottom}},
            {"area_fraction", r.area_fraction}, {"peak_luminance", r.peak_luminance},
            {"excess_energy_per_pixel", r.excess_energy_per_pixel}});
    return {{"status", "available_descriptive"}, {"qualification", "proxy_scale_heuristic_not_capture_truth"},
        {"texture_density", s.texture_density}, {"smooth_area_ratio", s.smooth_area_ratio},
        {"edge_density", s.edge_density}, {"digital_sharpness_score", s.digital_sharpness_score},
        {"specular_point_ratio_heuristic", s.specular_point_ratio},
        {"large_highlight_area_ratio_heuristic", s.large_highlight_area_ratio},
        {"fine_detail_energy", s.fine_detail_energy}, {"coarse_structure_energy", s.coarse_structure_energy},
        {"noise_sigma_estimate", s.noise_sigma_estimate}, {"noise_evidence_confidence_heuristic", s.noise_evidence_confidence},
        {"bright_pixel_ratio", s.bright_pixel_ratio}, {"compact_bright_ratio", s.compact_bright_ratio},
        {"broad_bright_ratio", s.broad_bright_ratio}, {"bright_region_count", s.bright_region_count},
        {"bright_regions", regions}, {"light_source_classification", "unavailable"},
        {"legacy_effect_masks", "discarded_not_film_transport"}};
}
} // namespace

void SceneAnalysis::validate(const SceneInput& scene) const {
    if (!instance_id_ || scene.instance_id() != instance_id_ || scene.width() != width_
        || scene.height() != height_ || scene.descriptor().source_identity != source_
        || scene.descriptor().pixel_revision != revision_ || scene.scene_exposure_ev() != scene_ev_)
        throw std::invalid_argument("Scene analysis belongs to a different input instance/revision/geometry");
}

std::vector<SceneColorSample> SceneAnalysis::local_row(const SceneInput& scene, int y) const {
    validate(scene);
    const auto source = scene.row(y);
    std::vector<SceneColorSample> result;
    result.reserve(scene.width());
    for (int x = 0; x < scene.width(); ++x) {
        const auto i = static_cast<std::size_t>(x) * 3;
        result.push_back(analyze_scene_color_sample({source[i], source[i + 1], source[i + 2]}));
    }
    return result;
}

SceneAnalysis analyze_scene(const SceneInput& scene, SceneAnalysisOptions options) {
    if (options.max_edge < 16 || options.max_edge > 1024 || scene.width() <= 0 || scene.height() <= 0)
        throw std::invalid_argument("Scene analysis max edge must be 16..1024 on a live input");
    const auto start = std::chrono::steady_clock::now();
    SceneAnalysis result;
    result.instance_id_ = scene.instance_id();
    result.source_ = scene.descriptor().source_identity;
    result.revision_ = scene.descriptor().pixel_revision;
    result.width_ = scene.width();
    result.height_ = scene.height();
    result.scene_ev_ = scene.scene_exposure_ev();

    // SceneInput owns immutable pixels, potentially with padding between rows.
    // OpenCV reads this temporary
    // header only; resizing writes to a separate bounded proxy.
    cv::Mat source(scene.height(), scene.width(), CV_32FC3,
        const_cast<float*>(scene.row(0).data()), scene.row_stride_bytes());
    const double scale = std::min(1.0, double(options.max_edge) / std::max(scene.width(), scene.height()));
    const int width = std::max(1, int(std::lround(scene.width() * scale)));
    const int height = std::max(1, int(std::lround(scene.height() * scale)));
    result.grid_ = {scene.width(), scene.height(), width, height,
        double(scene.width()) / width, double(scene.height()) / height};
    cv::Mat proxy;
    cv::resize(source, proxy, {width, height}, 0, 0, cv::INTER_AREA);
    Image rgb(width, height, 3);
    LuminanceImage nonnegative(width, height);
    std::vector<double> positive_ev;
    positive_ev.reserve(rgb.pixel_count());
    std::array<std::uint64_t, 64> ev_hist{};
    std::array<double, ColorAnalysis::exposure_bins * ColorAnalysis::hue_bins * ColorAnalysis::chroma_bins> occupancy{};
    std::uint64_t negative = 0, zero = 0, low = 0, high = 0, chroma_tail = 0;
    for (int y = 0; y < height; ++y) {
        const auto* row = proxy.ptr<float>(y);
        for (int x = 0; x < width; ++x) {
            const auto i = static_cast<std::size_t>(y) * width + x;
            const std::array<float, 3> pixel{row[x * 3], row[x * 3 + 1], row[x * 3 + 2]};
            std::copy(pixel.begin(), pixel.end(), rgb.pixels.begin() + i * 3);
            const auto f = analyze_scene_color_sample(pixel);
            nonnegative.values[i] = static_cast<float>(std::max(0.0, f.signed_y));
            negative += f.signed_y < 0;
            zero += f.signed_y == 0;
            if (!f.exposure_ev) continue;
            const double ev = *f.exposure_ev;
            positive_ev.push_back(ev);
            low += ev < -10;
            high += ev >= 6;
            chroma_tail += f.relative_chroma >= .8F;
            if (ev >= -10 && ev < 6) ++ev_hist[static_cast<std::size_t>((ev + 10) * 4)];
            const int e = std::clamp(int(std::floor(ev + 10)), 0, 15);
            const int h = std::clamp(int(f.oklch[2] * (6 / std::acos(-1.0))), 0, 11);
            const int c = std::clamp(int(std::min(f.relative_chroma / .8F, 1.0F) * 8), 0, 7);
            occupancy[(e * 13 + h) * 8 + c] += f.hue_reliability;
            occupancy[(e * 13 + 12) * 8 + c] += 1 - f.hue_reliability;
        }
    }
    ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(nonnegative, .18F);
    result.color_ = analyzer.analyze_color(rgb, zones, WorkingRgbSpace::LinearProphotoD50);
    // Publish a corrected occupancy alongside legacy descriptive color summaries:
    // positive-Y denominator, explicit exclusions and separately counted tails.
    for (std::size_t i = 0; i < occupancy.size(); ++i)
        result.color_.exposure_hue_chroma[i] = positive_ev.empty() ? 0 : float(occupancy[i] / positive_ev.size());
    const bool spatial_safe = std::ranges::all_of(nonnegative.values, [](float y) {
        return y < std::sqrt(std::numeric_limits<float>::max()) / 64;
    });
    if (options.include_spatial && spatial_safe) result.spatial_ = analyzer.analyze_spatial(nonnegative).first;
    std::sort(positive_ev.begin(), positive_ev.end());
    auto& t = result.tonal_;
    t.positive_samples = positive_ev.size(); t.negative_y = negative; t.zero_y = zero;
    t.below_range = low; t.above_range = high; t.chroma_upper_tail = chroma_tail; t.ev_histogram = ev_hist;
    Json tonal = {{"status", positive_ev.empty() ? "no_positive_luminance" : "available"},
        {"positive_samples", positive_ev.size()}, {"negative_y", negative}, {"zero_y", zero},
        {"ev_reference_y", .18}, {"ev_bin_edges", {-10, 6}}, {"ev_bin_width", .25},
        {"ev_histogram_counts", ev_hist}, {"below_range", low}, {"above_or_equal_range", high}};
    if (!positive_ev.empty()) {
        Json percentiles = Json::array();
        t.percentiles_ev.emplace();
        constexpr std::array<double, 9> levels{.01, .05, .25, .5, .75, .95, .98, .99, .995};
        for (std::size_t i = 0; i < levels.size(); ++i) {
            (*t.percentiles_ev)[i] = quantile(positive_ev, levels[i]);
            percentiles.push_back((*t.percentiles_ev)[i]);
        }
        t.minimum_ev = positive_ev.front(); t.maximum_ev = positive_ev.back();
        t.mean_ev = std::accumulate(positive_ev.begin(), positive_ev.end(), 0.0) / positive_ev.size();
        const double p01 = quantile(positive_ev, .01), p99 = quantile(positive_ev, .99);
        tonal.update({{"percentile_levels", {1, 5, 25, 50, 75, 95, 98, 99, 99.5}},
            {"percentiles_ev", percentiles}, {"minimum_ev", positive_ev.front()}, {"maximum_ev", positive_ev.back()},
            {"image_key_ev", quantile(positive_ev, .5)}, {"mean_ev", *t.mean_ev}, {"occupied_range_p01_p99_ev", p99 - p01}});
    } else {
        tonal.update({{"percentiles_ev", nullptr}, {"minimum_ev", nullptr}, {"maximum_ev", nullptr},
            {"mean_ev", nullptr}, {"image_key_ev", nullptr}, {"occupied_range_p01_p99_ev", nullptr}});
    }
    const Json input = Json::parse(scene.report_json());
    Json probes = Json::array();
    for (const auto point : {cv::Point{0, 0}, cv::Point{scene.width() / 2, scene.height() / 2},
                            cv::Point{scene.width() - 1, scene.height() - 1}}) {
        const auto row = scene.row(point.y);
        const auto i = static_cast<std::size_t>(point.x) * 3;
        const auto f = analyze_scene_color_sample({row[i], row[i + 1], row[i + 2]});
        probes.push_back({{"xy_full_frame", {point.x, point.y}}, {"signed_y", f.signed_y},
            {"exposure_ev", f.exposure_ev ? Json(*f.exposure_ev) : Json(nullptr)},
            {"oklch", f.oklch}, {"relative_chroma", f.relative_chroma},
            {"hue_reliability", f.hue_reliability}, {"exposure_weights", f.exposure_weights}});
    }
    result.report_ = Json{{"schema", "dfee.film-analysis-input.v1"}, {"algorithm", "scene_proxy_features.v1"},
        {"source_identity", result.source_}, {"pixel_revision", result.revision_},
        {"native_instance_id", result.instance_id_}, {"binding", "immutable_native_instance_not_deserializable"},
        {"working_space", "linear_prophoto_d50"}, {"rgb_to_xyz", input["pixels"]["rgb_to_xyz"]},
        {"scene_ev", result.scene_ev_}, {"geometry", {{"full_frame", {scene.width(), scene.height()}},
            {"proxy", {width, height}}, {"origin_xy", {0, 0}},
            {"pixel_footprint_xy", {double(scene.width()) / width, double(scene.height()) / height}},
            {"sampling", "AREA_linear_RGB_before_nonlinear_analysis"}}},
        {"full_frame_statistics", input["statistics"]}, {"tonal", tonal},
        {"color", {{"status", "available_descriptive"}, {"algorithm", "existing_prophoto_oklch_color.v1"},
            {"sampling", "analysis_proxy_all_pixels_including_nonpositive"},
            {"units", "Oklab_chroma_and_C_over_L_not_spectral_saturation"},
            {"denominator", rgb.pixel_count()}, {"values", color_json(result.color_)}}},
        {"occupancy", {{"status", positive_ev.empty() ? "no_positive_luminance" : "available"},
            {"shape", {16, 13, 8}}, {"values", result.color_.exposure_hue_chroma},
            {"denominator", positive_ev.size()}, {"excluded_nonpositive_y", negative + zero},
            {"exposure_tail_counts", {low, high}}, {"relative_chroma_upper_tail_count", chroma_tail},
            {"tails_folded_into_terminal_bins", true}}},
        {"spatial", result.spatial_ ? spatial_json(*result.spatial_) : Json{{"status", "unavailable"},
            {"reason", options.include_spatial ? "outside_safe_float_spatial_domain" : "disabled_by_request"}}},
        {"highlight_reliability", {{"status", "summary_only"}, {"evidence", input["highlights"]},
            {"pixel_maps", "unavailable"}, {"sensor_saturation_verified", false}}},
        {"local_signals", {{"status", "available_on_demand"}, {"algorithm", "signed_prophoto_oklch_fixed_ev.v1"},
            {"fields", {"signed_y", "positive_y_ev", "oklch", "relative_chroma", "hue_reliability", "exposure_weights"}},
            {"hue_reliability", "authored_coordinate_heuristic_not_capture_confidence"}}},
        {"local_probes", probes},
        {"consumed_by_film", false}, {"pixel_changes", false},
        {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}}.dump();
    return result;
}
} // namespace dfee
