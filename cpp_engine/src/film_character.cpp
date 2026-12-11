#include "dfee/film_character.hpp"
#include "dfee/monotone_response.hpp"
#include "dfee/color_spaces.hpp"
#include "dfee/emulation_analysis.hpp"
#include "dfee/parallel.hpp"

#include <atomic>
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

const Matrix& developed_to_scene() {
    static const Matrix inverse = [] {
        const auto r = working_rgb_to_linear_srgb({1, 0, 0}, WorkingRgbSpace::LinearProphotoD50);
        const auto g = working_rgb_to_linear_srgb({0, 1, 0}, WorkingRgbSpace::LinearProphotoD50);
        const auto b = working_rgb_to_linear_srgb({0, 0, 1}, WorkingRgbSpace::LinearProphotoD50);
        return Matrix(r[0], g[0], b[0], r[1], g[1], b[1], r[2], g[2], b[2]).inv();
    }();
    return inverse;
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
            {"hue_lightness_ev", z.hue_lightness_ev}, {"relative_chroma_curve", z.relative_chroma_curve},
            {"compression_threshold", z.compression_threshold}, {"cast_per_lightness", z.cast_per_lightness}});
    Json result = {{"id", p.id}, {"enabled", p.enabled}, {"evidence", "authored_not_stock_calibration"},
        {"zones_shadow_mid_highlight", zones}, {"hue_nodes", "12_uniform_radian_centres_from_zero"},
        {"hue_kernel", "normalized_periodic_exp_4_cos_minus_one"}, {"tone_ev_curve", p.tone_ev_curve},
        {"response_revision", "local-response.v2"}};
    if (p.cast_protection_relative_chroma > 0) {
        result["cast_protection_relative_chroma"] = p.cast_protection_relative_chroma;
        result["response_revision"] = "local-response.v3";
    }
    return result;
}

struct CompiledCharacter {
    const CharacterProfile& profile;
    MonotoneResponse tone;
    std::array<MonotoneResponse, 3> chroma;
    bool selective_gain = false, hue_shift = false, compression = false, chroma_gain = false;
    bool cast = false, density = false, chroma_curve = false, identity = false;

    explicit CompiledCharacter(const CharacterProfile& p) : profile(p), tone(p.tone_ev_curve, true),
        chroma{MonotoneResponse(p.zones[0].relative_chroma_curve),
               MonotoneResponse(p.zones[1].relative_chroma_curve), MonotoneResponse(p.zones[2].relative_chroma_curve)} {
        p.validate(); identity = p.identity();
        for (int i = 0; i < 3; ++i) {
            const auto& z = p.zones[i];
            selective_gain |= std::ranges::any_of(z.hue_chroma_gain, [](double v) { return v != 1; });
            hue_shift |= std::ranges::any_of(z.hue_shift_degrees, [](double v) { return v != 0; });
            density |= std::ranges::any_of(z.hue_lightness_ev, [](double v) { return v != 0; });
            chroma_curve |= !chroma[i].identity();
            compression |= z.compression_strength != 0; chroma_gain |= z.chroma_gain != 1;
            cast |= z.cast_per_lightness != std::array<double, 2>{};
        }
    }
};

std::array<double, 3> evaluate_character(const std::array<float, 3>& pixel, const CompiledCharacter& c,
    bool& bypass, CharacterSampleTrace* trace = nullptr, const double* exposure_ev = nullptr) {
    std::array<double, 3> output{pixel[0], pixel[1], pixel[2]};
    finite_color(output);
    if (trace) trace->exposed = trace->toned = trace->chroma_mapped = trace->density_mapped = output;
    if (c.identity) return output;
    // A local exposure replaces the sample's own, and only where it has one.
    const auto features = exposure_ev ? analyze_scene_color_sample_at_exposure(pixel, *exposure_ev)
                                      : analyze_scene_color_sample(pixel);
    auto lab = character_scene_to_oklab(output);
    if (!features.exposure_ev || lab[0] <= 0) {
        bypass = true;
        return output;
    }
    const double source_relative_chroma = c.profile.cast_protection_relative_chroma > 0
        ? std::hypot(lab[1], lab[2]) / lab[0] : 0;
    bool modified = false;
    if (!c.tone.identity()) {
        const double ev = *features.exposure_ev;
        const double delta = c.tone(ev) - ev;
        if (delta != 0) {
            const double scale = std::exp2(delta / 3);
            for (auto& v : lab) v *= scale;
            modified = true;
        }
    }
    if (trace && modified) trace->toned = character_oklab_to_scene(lab);
    std::array<double, 12> hue_weights{};
    double sum = 1;
    const bool selective = c.selective_gain || c.hue_shift || c.density;
    if (selective) {
        sum = 0;
        for (int h = 0; h < 12; ++h) {
            hue_weights[h] = std::exp(4 * (std::cos(features.oklch[2] - h * pi / 6) - 1));
            sum += hue_weights[h];
        }
    }
    double gain = 0, rotation = 0, strength = 0, threshold = 0, cast_a = 0, cast_b = 0, density_ev = 0;
    for (int z = 0; z < 3; ++z) {
        const auto& control = c.profile.zones[z];
        const double w = features.exposure_weights[z];
        double selected_gain_delta = 0, selected_rotation = 0, selected_density = 0;
        if (selective) for (int h = 0; h < 12; ++h) {
            selected_gain_delta += hue_weights[h] / sum * (control.hue_chroma_gain[h] - 1);
            selected_rotation += hue_weights[h] / sum * control.hue_shift_degrees[h];
            selected_density += hue_weights[h] / sum * control.hue_lightness_ev[h];
        }
        gain += w * control.chroma_gain * (1 + features.hue_reliability * selected_gain_delta);
        rotation += w * features.hue_reliability * selected_rotation * pi / 180;
        density_ev += w * features.hue_reliability * selected_density;
        strength += w * control.compression_strength; threshold += w * control.compression_threshold;
        cast_a += w * control.cast_per_lightness[0]; cast_b += w * control.cast_per_lightness[1];
    }
    const double zone_sum = features.exposure_weights[0] + double(features.exposure_weights[1]) + features.exposure_weights[2];
    gain /= zone_sum; rotation /= zone_sum; strength /= zone_sum;
    threshold /= zone_sum; cast_a /= zone_sum; cast_b /= zone_sum; density_ev /= zone_sum;
    strength = std::clamp(strength, 0., 4.); threshold = std::clamp(threshold, .02, .8);
    const double chroma = std::hypot(lab[1], lab[2]);
    double r = chroma * gain / lab[0];
    double adjusted = chroma * gain;
    if (c.chroma_curve) {
        double mapped = 0;
        for (int z = 0; z < 3; ++z) mapped += features.exposure_weights[z] * c.chroma[z](r);
        r = mapped / zone_sum;
        adjusted = r * lab[0];
    }
    if (strength > 0 && r > threshold)
        adjusted = character_compress_chroma(r, threshold, strength) * lab[0];
    if (adjusted != chroma || rotation != 0) {
        const double scale_c = chroma > 0 ? adjusted / chroma : 0;
        const double a = lab[1], b = lab[2];
        lab[1] = scale_c * (a * std::cos(rotation) - b * std::sin(rotation));
        lab[2] = scale_c * (a * std::sin(rotation) + b * std::cos(rotation));
        modified = true;
    }
    if (trace) trace->chroma_mapped = modified ? character_oklab_to_scene(lab) : output;
    if (density_ev != 0) {
        lab[0] *= std::exp2(density_ev / 3);
        modified = true;
    }
    if (trace) trace->density_mapped = modified ? character_oklab_to_scene(lab) : output;
    if (cast_a != 0 || cast_b != 0) {
        if (c.profile.cast_protection_relative_chroma > 0) {
            // Protect existing chromaticities without selecting objects or hues.
            const double knee = c.profile.cast_protection_relative_chroma;
            const double weight = knee / std::hypot(knee, source_relative_chroma);
            cast_a *= weight * weight; cast_b *= weight * weight;
        }
        lab[1] += lab[0] * cast_a; lab[2] += lab[0] * cast_b;
        modified = true;
    }
    if (modified) output = character_oklab_to_scene(lab);
    return output;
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

CharacterProfile character_profile_from_edit_json(const std::string& text) {
    Json edit;
    try { edit = Json::parse(text); }
    catch (const Json::exception&) { throw std::invalid_argument("Invalid film character JSON"); }
    if (!edit.is_object() || !edit.contains("version") || !edit["version"].is_number_integer() || edit["version"] != 2)
        throw std::invalid_argument("Unsupported film character edit version");
    const auto object = [](const Json& parent, const char* key) -> Json {
        if (!parent.contains(key)) return Json::object();
        if (!parent[key].is_object()) throw std::invalid_argument("Invalid film character object");
        return parent[key];
    };
    const auto number = [](const Json& obj, const char* key, double limit) {
        if (!obj.contains(key)) return 0.0;
        if (!obj[key].is_number()) throw std::invalid_argument("Invalid film character offset");
        const double value = obj[key].get<double>();
        bounded(value, -limit, limit);
        return value;
    };
    const Json palette = object(edit, "palette"), crossover = object(edit, "crossover");
    const Json neutral = object(crossover, "neutral"), families = object(crossover, "families");
    constexpr std::array<const char*, 7> names{"red", "orange", "yellow", "green", "cyan", "blue", "magenta"};
    constexpr std::array<double, 7> angles{29, 55, 105, 145, 200, 260, 330};
    constexpr std::array<const char*, 3> zones{"shadow", "midtone", "highlight"};
    CharacterProfile profile;
    profile.id = "authored:developed-character-edit.v2";
    for (int z = 0; z < 3; ++z) {
        const Json cast = object(neutral, zones[z]);
        profile.zones[z].cast_per_lightness = {number(cast, "a", .05), number(cast, "b", .05)};
        for (int h = 0; h < 12; ++h) {
            double sum = 0, hue = 0, chroma = 0, depth = 0;
            for (int f = 0; f < 7; ++f) {
                const Json base = object(palette, names[f]);
                const Json family = object(families, names[f]);
                const Json anchor = object(family, zones[z]);
                const double weight = std::exp(4 * (std::cos((h * 30.0 - angles[f]) * pi / 180) - 1));
                sum += weight;
                hue += weight * (number(base, "hue", 30) + number(anchor, "hue", 30));
                chroma += weight * (number(base, "chroma", 1) + number(anchor, "chroma", 1));
                depth += weight * (number(base, "depth", 1) + number(anchor, "depth", 1));
            }
            profile.zones[z].hue_shift_degrees[h] = hue / sum;
            profile.zones[z].hue_chroma_gain[h] = 1 + chroma / sum;
            profile.zones[z].hue_lightness_ev[h] = depth / sum;
        }
    }
    profile.validate();
    return profile;
}

void CharacterProfile::validate() const {
    bounded(cast_protection_relative_chroma, 0, 1);
    if (id.empty() || id.size() > 128 || std::ranges::any_of(id, [](unsigned char c) { return c < 32; }))
        throw std::invalid_argument("Invalid character profile identity");
    for (const auto& p : tone_ev_curve) {
        bounded(p[0], -16, 16); bounded(p[1], -20, 20); bounded(p[1] - p[0], -4, 4);
    }
    (void)MonotoneResponse(tone_ev_curve, true);
    for (const auto& z : zones) {
        bounded(z.chroma_gain, 0, 2);
        bounded(z.compression_threshold, .02, .8); bounded(z.compression_strength, 0, 4);
        for (double g : z.hue_chroma_gain) { bounded(g, 0, 2); bounded(g * z.chroma_gain, 0, 2); }
        for (double h : z.hue_shift_degrees) bounded(h, -30, 30);
        for (double ev : z.hue_lightness_ev) bounded(ev, -1, 1);
        for (const auto& p : z.relative_chroma_curve) { bounded(p[0], 0, 4); bounded(p[1], 0, 4); }
        if (!z.relative_chroma_curve.empty() && z.relative_chroma_curve.front() != std::array<double, 2>{0, 0})
            throw std::invalid_argument("Chroma response must start at exact zero");
        (void)MonotoneResponse(z.relative_chroma_curve);
        bounded(z.cast_per_lightness[0], -.05, .05); bounded(z.cast_per_lightness[1], -.05, .05);
        bounded(std::hypot(z.cast_per_lightness[0], z.cast_per_lightness[1]), 0, .05);
    }
}

bool CharacterProfile::identity() const {
    if (!enabled) return true;
    if (!MonotoneResponse(tone_ev_curve, true).identity()) return false;
    for (const auto& z : zones)
        if (z.chroma_gain != 1 || z.compression_strength != 0 || z.cast_per_lightness != std::array<double, 2>{}
            || std::ranges::any_of(z.hue_chroma_gain, [](double v) { return v != 1; })
            || std::ranges::any_of(z.hue_shift_degrees, [](double v) { return v != 0; })
            || std::ranges::any_of(z.hue_lightness_ev, [](double v) { return v != 0; })
            || !MonotoneResponse(z.relative_chroma_curve).identity()) return false;
    return true;
}

CharacterSampleTrace trace_character_sample(const std::array<float, 3>& rgb, const CharacterProfile& profile, double film_ev) {
    bounded(film_ev, -16, 16);
    const CompiledCharacter compiled(profile);
    CharacterSampleTrace trace;
    std::array<float, 3> exposed{};
    for (int c = 0; c < 3; ++c) {
        trace.input[c] = rgb[c];
        exposed[c] = static_cast<float>(rgb[c] * std::exp2(film_ev));
    }
    trace.output = evaluate_character(exposed, compiled, trace.unsupported_color_bypass, &trace);
    for (auto& v : trace.output) v = static_cast<float>(v);
    return trace;
}

CharacterSampleTrace trace_character_sample_with_exposure(const std::array<float, 3>& rgb,
    const CharacterProfile& profile, double exposure_ev) {
    bounded(exposure_ev, -20, 20);
    const CompiledCharacter compiled(profile);
    CharacterSampleTrace trace;
    for (int c = 0; c < 3; ++c) trace.input[c] = rgb[c];
    trace.output = evaluate_character(rgb, compiled, trace.unsupported_color_bypass, &trace, &exposure_ev);
    for (auto& v : trace.output) v = static_cast<float>(v);
    return trace;
}

std::array<float, 3> character_developed_sample(const std::array<float, 3>& linear_srgb,
    const CharacterProfile& profile, double exposure_ev) {
    bounded(exposure_ev, -20, 20);
    finite_color({linear_srgb[0], linear_srgb[1], linear_srgb[2]});
    profile.validate();
    if (profile.identity()) return linear_srgb;
    const cv::Vec3d p = developed_to_scene() * cv::Vec3d(linear_srgb[0], linear_srgb[1], linear_srgb[2]);
    const auto result = trace_character_sample_with_exposure(
        {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])}, profile, exposure_ev);
    return working_rgb_to_linear_srgb({static_cast<float>(result.output[0]), static_cast<float>(result.output[1]),
        static_cast<float>(result.output[2])}, WorkingRgbSpace::LinearProphotoD50);
}

Image apply_developed_character(const Image& input, const LuminanceImage& proxy,
    const CharacterProfile& profile, float material_exposure_ev) {
    if (input.channels != 3 || input.empty() || input.pixels.size() != input.pixel_count() * 3)
        throw std::invalid_argument("Invalid developed character input");
    // Every value is checked; rows in parallel (a full-size export has ~180 M values).
    std::atomic<bool> invalid{false};
    parallel_for_rows(input.height, [&](const int y) {
        const auto row = input.pixels.begin() + static_cast<std::ptrdiff_t>(y) * input.width * 3;
        if (!std::all_of(row, row + static_cast<std::ptrdiff_t>(input.width) * 3,
                [](float v) { return std::isfinite(v) && std::abs(v) <= 1e10F; }))
            invalid.store(true, std::memory_order_relaxed);
    });
    if (invalid.load()) throw std::invalid_argument("Invalid developed character input");
    const EmulationExposureV2 exposure(proxy, input.width, input.height, material_exposure_ev);
    const CompiledCharacter compiled(profile);
    if (compiled.identity) return input;
    Image out(input.width, input.height, 3);
    const Matrix& matrix = developed_to_scene();
    parallel_for_index(static_cast<std::ptrdiff_t>(input.pixel_count()), [&](std::ptrdiff_t i) {
        const cv::Vec3d p = matrix * cv::Vec3d(input.pixels[i * 3], input.pixels[i * 3 + 1], input.pixels[i * 3 + 2]);
        const std::array<float, 3> pixel{float(p[0]), float(p[1]), float(p[2])};
        const double ev = std::clamp(double(exposure.at(int(i % input.width), int(i / input.width))), -20.0, 20.0);
        bool bypass = false;
        const auto result = evaluate_character(pixel, compiled, bypass, nullptr, &ev);
        if (bypass) {
            for (int c = 0; c < 3; ++c) out.pixels[i * 3 + c] = input.pixels[i * 3 + c];
        } else {
            const auto rgb = working_rgb_to_linear_srgb({float(result[0]), float(result[1]), float(result[2])}, WorkingRgbSpace::LinearProphotoD50);
            for (int c = 0; c < 3; ++c) out.pixels[i * 3 + c] = rgb[c];
        }
    });
    return out;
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
    const CompiledCharacter compiled(profile);
    const bool identity = compiled.identity;
    const double exposure_gain = std::exp2(film_ev);
    std::uint64_t bypass = 0, processed = 0, changed = 0, negative = 0, above = 0;
    double max_delta = 0, max_y_delta = 0;
    for (int y = 0; y < height; ++y) {
        const auto* row = proxy.ptr<float>(y);
        for (int x = 0; x < width; ++x) {
            std::array<float, 3> pixel{};
            for (int c = 0; c < 3; ++c) pixel[c] = static_cast<float>(row[x * 3 + c] * exposure_gain);
            bool pixel_bypass = false;
            auto output = evaluate_character(pixel, compiled, pixel_bypass);
            bypass += pixel_bypass;
            processed += !identity && !pixel_bypass;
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
    const bool protected_cast = compiled.cast && profile.cast_protection_relative_chroma > 0;
    if (!identity) {
        consumed = {"local_exposure", "fixed_exposure_weights", "positive_lightness"};
        if (compiled.chroma_gain || compiled.selective_gain || compiled.compression || compiled.chroma_curve || protected_cast) consumed.push_back("chroma");
        if (compiled.selective_gain || compiled.hue_shift || compiled.density) { consumed.push_back("hue"); consumed.push_back("hue_reliability"); }
        if (compiled.compression || compiled.chroma_curve || protected_cast) consumed.push_back("relative_chroma");
        if (compiled.chroma_gain || compiled.selective_gain) modules.push_back("chroma_gain");
        if (compiled.hue_shift) modules.push_back("hue_shift");
        if (compiled.compression) modules.push_back("compression");
        if (compiled.cast) modules.push_back("cast");
        if (protected_cast) modules.push_back("cast_chroma_protection");
        if (compiled.density) modules.push_back("hue_lightness");
        if (compiled.chroma_curve) modules.push_back("chroma_response");
        if (!compiled.tone.identity()) modules.push_back("scene_tone");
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
        {"relative_chroma_consumption", !identity && (compiled.compression || compiled.chroma_curve || protected_cast) ? "matched_double_color_pair_C_over_L" : "not_requested"},
        {"control_selection", "once_from_exposed_input_not_recomputed_after_tone_or_density"},
        {"density_semantics", "Oklab_L_times_exp2_EV_over_3_at_constant_C_not_physical_density"},
        {"pixels", result.rgb.pixel_count()}, {"processed_pixels", processed}, {"unsupported_color_bypass_pixels", bypass},
        {"color_changed_pixels", changed}, {"output_negative_channels", negative}, {"output_above_one_channels", above},
        {"maximum_color_channel_delta", max_delta}, {"maximum_Y_delta", max_y_delta},
        {"clipping_applied", false}, {"tone_shaping", !identity && !compiled.tone.identity() ? "scene_EV_PCHIP_before_view" : "identity_existing_view_only"}, {"stock_calibrated", false},
        {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}}.dump();
    return result;
}
} // namespace dfee
