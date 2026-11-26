#include "dfee/film_character.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <nlohmann/json.hpp>
#include <numbers>
#include <opencv2/imgproc.hpp>
#include <stdexcept>

namespace dfee {
namespace {
using Json = nlohmann::json;
using Matrix = cv::Matx33d;
constexpr double pi = std::numbers::pi_v<double>;

const Matrix& rgb_to_lms() {
    // Same PCS, Bradford and linear-sRGB coefficients as the technical analyzer.
    static const Matrix m = Matrix(.4122214708, .5363325363, .0514459929,
        .2119034982, .6806995451, .1073969566, .0883024619, .2817188376, .6299787005)
        * Matrix(3.2404542, -1.5371385, -.4985314, -.9692660, 1.8760108, .0415560,
            .0556434, -.2040259, 1.0572252)
        * Matrix(.9555766, -.0230393, .0631636, -.0282895, 1.0099416, .0210077,
            .0122982, -.0204830, 1.3299098)
        * Matrix(.7977, .1352, .0313, .2880, .7119, .0001, 0, 0, .8249);
    return m;
}

const Matrix& lms_to_lab() {
    static const Matrix m(.2104542553, .7936177850, -.0040720468,
        1.9779984951, -2.4285922050, .4505937099, .0259040371, .7827717612, -.8086757983);
    return m;
}

void bounded(double value, double low, double high) {
    if (!std::isfinite(value) || value < low || value > high)
        throw std::invalid_argument("Character parameter outside its finite authored bounds");
}

void finite_color(const std::array<double, 3>& value) {
    if (std::ranges::any_of(value, [](double v) { return !std::isfinite(v) || std::abs(v) > 1e20; }))
        throw std::invalid_argument("Character color outside finite supported coordinates");
}

Json profile_json(const CharacterProfile& p) {
    Json zones = Json::array();
    for (const auto& z : p.zones)
        zones.push_back({{"chroma_gain", z.chroma_gain}, {"hue_chroma_gain", z.hue_chroma_gain},
            {"hue_shift_degrees", z.hue_shift_degrees}, {"compression_strength", z.compression_strength},
            {"compression_threshold", z.compression_threshold}, {"cast_per_lightness", z.cast_per_lightness}});
    return {{"id", p.id}, {"enabled", p.enabled}, {"evidence", "authored_not_stock_calibration"},
        {"zones_shadow_mid_highlight", zones}, {"hue_nodes", "12_uniform_radian_centres_from_zero"},
        {"hue_kernel", "normalized_periodic_exp_4_cos_minus_one"}};
}
} // namespace

std::array<double, 3> character_scene_to_oklab(const std::array<double, 3>& rgb) {
    finite_color(rgb);
    auto v = rgb_to_lms() * cv::Vec3d(rgb[0], rgb[1], rgb[2]);
    for (auto& x : v.val) x = std::cbrt(x);
    v = lms_to_lab() * v;
    return {v[0], v[1], v[2]};
}

std::array<double, 3> character_oklab_to_scene(const std::array<double, 3>& lab) {
    finite_color(lab);
    static const Matrix inverse_lab = lms_to_lab().inv(), inverse_rgb = rgb_to_lms().inv();
    auto v = inverse_lab * cv::Vec3d(lab[0], lab[1], lab[2]);
    for (auto& x : v.val) x = x * x * x;
    v = inverse_rgb * v;
    const std::array<double, 3> result{v[0], v[1], v[2]};
    finite_color(result);
    return result;
}

double character_compress_chroma(double r, double t, double k) {
    bounded(r, 0, 1e20); bounded(t, .02, .8); bounded(k, 0, 4);
    return r <= t || k == 0 ? r : t + (r - t) / (1 + k * (r - t));
}

void CharacterProfile::validate() const {
    if (id.empty() || id.size() > 128 || std::ranges::any_of(id, [](unsigned char c) { return c < 32; }))
        throw std::invalid_argument("Invalid character profile identity");
    for (const auto& z : zones) {
        bounded(z.chroma_gain, 0, 2);
        bounded(z.compression_threshold, .02, .8); bounded(z.compression_strength, 0, 4);
        for (double g : z.hue_chroma_gain) { bounded(g, 0, 2); bounded(g * z.chroma_gain, 0, 2); }
        for (double h : z.hue_shift_degrees) bounded(h, -30, 30);
        bounded(z.cast_per_lightness[0], -.05, .05); bounded(z.cast_per_lightness[1], -.05, .05);
        bounded(std::hypot(z.cast_per_lightness[0], z.cast_per_lightness[1]), 0, .05);
    }
}

bool CharacterProfile::identity() const {
    if (!enabled) return true;
    for (const auto& z : zones)
        if (z.chroma_gain != 1 || z.compression_strength != 0 || z.cast_per_lightness != std::array<double, 2>{}
            || std::ranges::any_of(z.hue_chroma_gain, [](double v) { return v != 1; })
            || std::ranges::any_of(z.hue_shift_degrees, [](double v) { return v != 0; })) return false;
    return true;
}

CharacterResult render_character(const SceneInput& scene, const SceneAnalysis& analysis,
    const CharacterProfile& profile, CharacterGrid grid, double film_ev) {
    analysis.validate(scene); profile.validate(); bounded(film_ev, -16, 16);
    if (grid.width == 0 && grid.height == 0 && grid.left == 0 && grid.top == 0) {
        grid.width = scene.width(); grid.height = scene.height();
    }
    if (grid.max_edge < 16 || grid.max_edge > 2048 || grid.left < 0 || grid.top < 0
        || grid.width <= 0 || grid.height <= 0 || grid.left >= scene.width() || grid.top >= scene.height()
        || grid.width > scene.width() - grid.left || grid.height > scene.height() - grid.top)
        throw std::invalid_argument("Invalid character render grid");
    const auto start = std::chrono::steady_clock::now();
    const double factor = std::min(1., double(grid.max_edge) / std::max(grid.width, grid.height));
    const int width = std::max(1, int(std::lround(grid.width * factor)));
    const int height = std::max(1, int(std::lround(grid.height * factor)));
    const cv::Mat source(scene.height(), scene.width(), CV_32FC3,
        const_cast<float*>(scene.row(0).data()), scene.row_stride_bytes());
    cv::Mat proxy;
    cv::resize(source(cv::Rect(grid.left, grid.top, grid.width, grid.height)), proxy, {width, height}, 0, 0, cv::INTER_AREA);
    CharacterResult result{Image(width, height, 3), {}};
    const bool identity = profile.identity();
    bool selective_gain = false, hue_shift = false, compression = false, chroma_gain = false, cast = false;
    for (const auto& z : profile.zones) {
        selective_gain |= std::ranges::any_of(z.hue_chroma_gain, [](double v) { return v != 1; });
        hue_shift |= std::ranges::any_of(z.hue_shift_degrees, [](double v) { return v != 0; });
        compression |= z.compression_strength != 0; chroma_gain |= z.chroma_gain != 1;
        cast |= z.cast_per_lightness != std::array<double, 2>{};
    }
    const double exposure_gain = std::exp2(film_ev);
    std::uint64_t bypass = 0, processed = 0, changed = 0, negative = 0, above = 0;
    double max_delta = 0, max_y_delta = 0;
    for (int y = 0; y < height; ++y) {
        const auto* row = proxy.ptr<float>(y);
        for (int x = 0; x < width; ++x) {
            std::array<float, 3> pixel{};
            for (int c = 0; c < 3; ++c) pixel[c] = static_cast<float>(row[x * 3 + c] * exposure_gain);
            std::array<double, 3> output{pixel[0], pixel[1], pixel[2]};
            finite_color(output);
            if (!identity) {
                const auto features = analyze_scene_color_sample(pixel);
                auto lab = character_scene_to_oklab(output);
                if (!features.exposure_ev || lab[0] <= 0) {
                    ++bypass;
                } else {
                    ++processed;
                    std::array<double, 12> hue_weights{};
                    double sum = 1;
                    if (selective_gain || hue_shift) {
                        sum = 0;
                        for (int h = 0; h < 12; ++h) {
                            hue_weights[h] = std::exp(4 * (std::cos(features.oklch[2] - h * pi / 6) - 1));
                            sum += hue_weights[h];
                        }
                    }
                    double gain = 0, rotation = 0, strength = 0, threshold = 0, cast_a = 0, cast_b = 0;
                    for (int z = 0; z < 3; ++z) {
                        const auto& control = profile.zones[z];
                        const double w = features.exposure_weights[z];
                        double selected_gain_delta = 0, selected_rotation = 0;
                        if (selective_gain || hue_shift) for (int h = 0; h < 12; ++h) {
                            selected_gain_delta += hue_weights[h] / sum * (control.hue_chroma_gain[h] - 1);
                            selected_rotation += hue_weights[h] / sum * control.hue_shift_degrees[h];
                        }
                        gain += w * control.chroma_gain * (1 + features.hue_reliability * selected_gain_delta);
                        rotation += w * features.hue_reliability * selected_rotation * pi / 180;
                        strength += w * control.compression_strength;
                        threshold += w * control.compression_threshold;
                        cast_a += w * control.cast_per_lightness[0]; cast_b += w * control.cast_per_lightness[1];
                    }
                    // Normalized float zone weights may sum a few ulps off unity.
                    const double zone_sum = features.exposure_weights[0] + double(features.exposure_weights[1]) + features.exposure_weights[2];
                    gain /= zone_sum; rotation /= zone_sum; strength /= zone_sum;
                    threshold /= zone_sum; cast_a /= zone_sum; cast_b /= zone_sum;
                    strength = std::clamp(strength, 0., 4.);
                    threshold = std::clamp(threshold, .02, .8);
                    const double chroma = std::hypot(lab[1], lab[2]);
                    const double r = chroma * gain / lab[0];
                    double adjusted = chroma * gain;
                    if (strength > 0 && r > threshold)
                        adjusted = character_compress_chroma(r, threshold, strength) * lab[0];
                    if (adjusted != chroma || rotation != 0 || cast_a != 0 || cast_b != 0) {
                        const double scale_c = chroma > 0 ? adjusted / chroma : 0;
                        const double a = lab[1], b = lab[2];
                        lab[1] = scale_c * (a * std::cos(rotation) - b * std::sin(rotation)) + lab[0] * cast_a;
                        lab[2] = scale_c * (a * std::sin(rotation) + b * std::cos(rotation)) + lab[0] * cast_b;
                        output = character_oklab_to_scene(lab);
                    }
                }
            }
            bool different = false;
            for (int c = 0; c < 3; ++c) {
                const float value = static_cast<float>(output[c]);
                result.rgb.at(x, y, c) = value;
                different |= value != pixel[c];
                negative += value < 0; above += value > 1;
                max_delta = std::max(max_delta, std::abs(double(value) - pixel[c]));
                output[c] = value;
            }
            changed += different;
            const double dy = .288 * (output[0] - pixel[0]) + .7119 * (output[1] - pixel[1]) + .0001 * (output[2] - pixel[2]);
            max_y_delta = std::max(max_y_delta, std::abs(dy));
        }
    }
    Json consumed = Json::array(), modules = Json::array();
    if (!identity) {
        consumed = {"local_exposure", "fixed_exposure_weights", "positive_lightness"};
        if (chroma_gain || selective_gain || compression) consumed.push_back("chroma");
        if (selective_gain || hue_shift) { consumed.push_back("hue"); consumed.push_back("hue_reliability"); }
        if (compression) consumed.push_back("relative_chroma");
        if (chroma_gain || selective_gain) modules.push_back("chroma_gain");
        if (hue_shift) modules.push_back("hue_shift");
        if (compression) modules.push_back("compression");
        if (cast) modules.push_back("cast");
    }
    result.report_json = Json{{"schema", "dfee.film-character-render.v1"}, {"profile", profile_json(profile)},
        {"source_identity", scene.descriptor().source_identity}, {"pixel_revision", scene.descriptor().pixel_revision},
        {"source_instance_id", scene.instance_id()}, {"working_space", "linear_prophoto_d50"},
        {"source_scene_ev_already_applied", scene.scene_exposure_ev()}, {"film_ev", film_ev},
        {"view_ev_applied", false}, {"identity_color_bypass", identity},
        {"geometry", {{"crop_xywh", {grid.left, grid.top, grid.width, grid.height}}, {"render_wh", {width, height}},
            {"pixel_footprint_xy", {double(grid.width) / width, double(grid.height) / height}}, {"sampling", "AREA_RGB_then_local_features"}}},
        {"consumed_capabilities", consumed}, {"active_modules", modules},
        {"unconsumed_capabilities", {"global_color_occupancy", "global_tonal_summary", "spatial_estimates", "capture_reliability_summary"}},
        {"relative_chroma_consumption", !identity && compression ? "matched_double_color_pair_C_over_L" : "not_requested"},
        {"pixels", result.rgb.pixel_count()}, {"processed_pixels", processed}, {"unsupported_color_bypass_pixels", bypass},
        {"color_changed_pixels", changed}, {"output_negative_channels", negative}, {"output_above_one_channels", above},
        {"maximum_color_channel_delta", max_delta}, {"maximum_Y_delta", max_y_delta},
        {"clipping_applied", false}, {"tone_shaping", "identity_existing_view_only"}, {"stock_calibrated", false},
        {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}}.dump();
    return result;
}
} // namespace dfee
