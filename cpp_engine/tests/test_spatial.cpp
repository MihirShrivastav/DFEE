#include "dfee/renderer.hpp"
#include "dfee/solver.hpp"
#include "dfee/raw_development.hpp"

#include <cstring>
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>
#include <thread>
#include <exception>
#include <limits>

#include <opencv2/core.hpp>
#if DFEE_HAS_OPENMP
#include <omp.h>
#endif
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

namespace {
using Clock = std::chrono::steady_clock;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void test_halation_controls() {
    dfee::FilmStockProfile stock;
    stock.stock_type = dfee::StockType::ColorNegative;
    stock.numeric_values = {{"halation.strength", 0.4}, {"halation.threshold", 0.68}};
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.adaptive = false;
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    const dfee::RenderPlanSolver solver;
    const auto effects_at = [&](float threshold) {
        controls.halation_threshold = threshold;
        auto effects = solver.solve(input, stock, controls).material_effects;
        effects.bloom_strength = 0.0F;
        return effects;
    };
    const auto low = effects_at(0);
    const auto normal = effects_at(50);
    const auto high = effects_at(100);
    require(low.halation_threshold < normal.halation_threshold &&
        normal.halation_threshold < high.halation_threshold,
        "lower UI threshold must make halation easier, not harder, to trigger");
    require(std::fabs(normal.halation_threshold - 0.68F) < 1e-6F,
        "neutral threshold must preserve stock onset");
    const auto defaults = solver.solve(input, stock, controls).material_effects;
    require(defaults.halation_saturation == 100 && defaults.halation_color == 0 &&
        defaults.halation_core_weight == 1 && defaults.halation_fringe_weight == 1 &&
        defaults.bloom_strength == .10F, "missing new profile/control fields retain neutral defaults");
    controls.halation_saturation = 400;
    controls.halation_color = -400;
    const auto clamped = solver.solve(input, stock, controls).material_effects;
    require(clamped.halation_saturation == 200 && clamped.halation_color == -100,
        "solver clamps new halation controls");

    dfee::Image scene(160, 160, 3);
    std::fill(scene.pixels.begin(), scene.pixels.end(), 0.08F);
    for (int y = 70; y < 90; ++y)
        for (int x = 70; x < 90; ++x)
            for (int c = 0; c < 3; ++c) scene.at(x, y, c) = 0.72F;
    const dfee::FilmRenderer renderer;
    const dfee::ZoneMasks zones;
    const dfee::SpatialMasks masks;
    const auto render = [&](const dfee::MaterialEffectsPlan& effects) {
        const auto source = renderer.build_filmic_halation_source(scene, 0, effects);
        return renderer.apply_filmic_halation_bloom(scene, source, zones, masks, effects);
    };
    const auto easy = render(low);
    const auto hard = render(high);
    require(easy.at(69, 80, 0) > hard.at(69, 80, 0) + 0.001F,
        "lower UI threshold must produce a stronger visible halo");
    require(easy.at(69, 80, 0) - scene.at(69, 80, 0) >
        2 * (easy.at(69, 80, 2) - scene.at(69, 80, 2)), "halo must remain warm");
    auto off = low;
    off.halation_strength = 0;
    require(render(off).pixels == scene.pixels, "zero halation and bloom must be exact no-op");
    auto stronger = low;
    stronger.halation_strength *= 2;
    require(render(stronger).at(69, 80, 0) > easy.at(69, 80, 0), "strength must increase halo");

    auto upper = normal;
    upper.halation_threshold = 0.85F;
    std::fill(scene.pixels.begin(), scene.pixels.end(), 0.82F);
    const auto source = renderer.build_filmic_halation_source(scene, 0, upper);
    require(*std::max_element(source.glow.begin(), source.glow.end()) == 0,
        "renderer must honor solver thresholds up to 0.85 without silently lowering them");
}

void test_halation_locality() {
    const dfee::FilmRenderer renderer;
    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = .6F;
    effects.bloom_strength = 0;
    effects.halation_threshold = .55F;
    effects.halation_radius_inner = 8;
    effects.halation_radius_outer = 28;
    dfee::Image scene(512, 512, 3);
    for (int y = 0; y < scene.height; ++y)
        for (int x = 0; x < scene.width; ++x) {
            scene.at(x, y, 0) = .98F;
            scene.at(x, y, 1) = scene.at(x, y, 2) = .1F;
        }
    const auto render = [&](const dfee::MaterialEffectsPlan& plan) {
        const auto source = renderer.build_filmic_halation_source(scene, 0, plan);
        return renderer.apply_filmic_halation_bloom(scene, source, {}, {}, plan);
    };
    require(render(effects).pixels == scene.pixels,
        "enabled halation with no qualifying emitter must be an exact no-op");
    auto bloom = effects;
    bloom.halation_strength = 0;
    bloom.bloom_strength = .6F;
    require(render(bloom).pixels == scene.pixels,
        "enabled material bloom with no qualifying emitter must be an exact no-op");
    for (int y = 190; y < 322; ++y)
        for (int x = 190; x < 322; ++x)
            for (int c = 0; c < 3; ++c) scene.at(x, y, c) = .95F;
    for (const auto& plan : {effects, bloom}) {
        const auto output = render(plan);
        for (int c = 0; c < 3; ++c)
            require(output.at(0, 0, c) == scene.at(0, 0, c),
                "distant uninfluenced pixels must remain exact when another region emits");
        require(output.at(189, 256, 0) >= scene.at(189, 256, 0),
            "positive scattered light must not apply an unrelated darkening to saturated receivers");
        auto faint = renderer.build_filmic_halation_source(scene, 0, plan);
        for (float& value : faint.glow) value *= 1e-7F;
        for (float& value : faint.bloom_rgb) value *= 1e-7F;
        const auto tiny = renderer.apply_filmic_halation_bloom(scene, faint, {}, {}, plan);
        require(std::abs(tiny.at(189, 256, 0) - scene.at(189, 256, 0)) < 1e-6F,
            "vanishing scattered light must not cause a discontinuous color change");
    }
}

void test_halation_color_controls() {
    const dfee::FilmRenderer renderer;
    dfee::Image scene(512, 512, 3);
    std::fill(scene.pixels.begin(), scene.pixels.end(), .04F);
    for (int y = 190; y < 322; ++y)
        for (int x = 190; x < 322; ++x)
            for (int c = 0; c < 3; ++c) scene.at(x, y, c) = .95F;
    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = .4F;
    effects.halation_threshold = .55F;
    effects.bloom_strength = 0;
    const auto source = renderer.build_filmic_halation_source(scene, 0, effects);
    const auto render = [&] { return renderer.apply_filmic_halation_bloom(scene, source, {}, {}, effects); };
    const auto stock = render();
    effects.halation_saturation = 0;
    const auto neutral = render();
    for (int c = 1; c < 3; ++c)
        require(std::abs(neutral.at(189, 256, c) - neutral.at(189, 256, 0)) < 1e-6,
            "zero saturation must make only the halo neutral on a neutral background");
    effects.halation_saturation = 200;
    const auto saturated = render();
    require(saturated.at(189, 256, 0) - saturated.at(189, 256, 1) >
        stock.at(189, 256, 0) - stock.at(189, 256, 1), "saturation must increase halo color separation");
    effects.halation_saturation = 100;
    effects.halation_color = -100;
    const auto red = render();
    effects.halation_color = 100;
    const auto amber = render();
    require(amber.at(189, 256, 1) > red.at(189, 256, 1), "color must move from red toward amber");
    require(amber.at(189, 256, 0) == red.at(189, 256, 0), "color shift must preserve the red anchor");
    effects.halation_strength = 0;
    effects.bloom_strength = .2F;
    const auto bloom_tinted_controls = render();
    effects.halation_saturation = 100;
    effects.halation_color = 0;
    require(render().pixels == bloom_tinted_controls.pixels, "halation color controls must never recolor bloom");
    effects.bloom_strength = 0;
    effects.halation_strength = .4F;
    require(render().pixels == stock.pixels, "neutral control defaults must exactly preserve stock colors");
}

void test_scene_halation_response() {
    const dfee::FilmRenderer renderer;
    dfee::MaterialEffectsPlan effects;
    effects.halation_scene_response = true;
    effects.halation_exposure_gain = 3;
    effects.halation_strength = .4F;
    effects.halation_threshold = .68F;
    effects.bloom_strength = .06F;
    dfee::Image scene(64, 64, 3);
    std::fill(scene.pixels.begin(), scene.pixels.end(), .02F);
    const auto source_at = [&](float value) {
        for (int y = 24; y < 40; ++y)
            for (int x = 24; x < 40; ++x)
                for (int c = 0; c < 3; ++c) scene.at(x, y, c) = value;
        const auto baseline = dfee::apply_raw_baseline_develop(scene);
        return renderer.build_filmic_halation_source(baseline, 0, effects, &scene);
    };
    const auto one = source_at(1);
    const auto two = source_at(2);
    const auto four = source_at(4);
    const auto peak = [](const auto& source) { return *std::max_element(source.glow.begin(), source.glow.end()); };
    require(peak(two) > peak(one) && peak(four) > peak(two) && peak(four) < 6,
        "over-white exposure must keep increasing halation below a smooth finite ceiling");
    dfee::Image diffuse(64, 64, 3);
    std::fill(diffuse.pixels.begin(), diffuse.pixels.end(), 4);
    require(peak(renderer.build_filmic_halation_source(diffuse, 0, effects)) == 0,
        "uniform bright exposure must not generate a blanket red veil");
    const auto baseline = dfee::apply_raw_baseline_develop(scene);
    auto alternative = scene;
    std::fill(alternative.pixels.begin(), alternative.pixels.end(), 8);
    const auto alternate_source = renderer.build_filmic_halation_source(baseline, 0, effects, &alternative);
    require(alternate_source.bloom_rgb == four.bloom_rgb, "scene emitter changes must not alter the bloom source");
    auto bloom_only = effects;
    bloom_only.halation_strength = 0;
    require(renderer.build_filmic_halation_source(baseline, 0, bloom_only).bloom_rgb == four.bloom_rgb,
        "turning halation off must not change bloom or require a scene source");
    auto legacy = effects;
    legacy.halation_scene_response = false;
    const auto old_source = renderer.build_filmic_halation_source(baseline, 0, legacy);
    const auto old_with_scene = renderer.build_filmic_halation_source(baseline, 0, legacy, &alternative);
    require(old_source.glow == old_with_scene.glow && old_source.bloom_rgb == old_with_scene.bloom_rgb,
        "stocks without scene response must ignore the new source and remain exact");
    std::fill(scene.pixels.begin(), scene.pixels.end(), 0);
    scene.at(32, 32, 0) = 1;
    const auto red = renderer.build_filmic_halation_source(scene, 0, effects);
    require(peak(red) > 0, "bright saturated red must generate halation despite low photopic luminance");
    scene.at(32, 32, 0) = 0;
    scene.at(32, 32, 2) = 1;
    require(peak(renderer.build_filmic_halation_source(scene, 0, effects)) == 0,
        "saturated blue alone must not be mistaken for a white emitter");
    scene.at(32, 32, 2) = 0;
    const auto empty = renderer.build_filmic_halation_source(scene, 0, effects);
    require(renderer.apply_filmic_halation_bloom(scene, empty, {}, {}, effects).pixels == scene.pixels,
        "scene response with no emitter remains an exact bypass");
    const auto rendered = renderer.apply_filmic_halation_bloom(baseline, four, {}, {}, effects);
    for (float value : rendered.pixels)
        require(std::isfinite(value) && value >= 0 && value <= 1, "strong scene response stays finite and bounded");
    require(rendered.at(32, 32, 0) >= baseline.at(32, 32, 0), "halation must not dim the bright core");
    dfee::Image point(2048, 1024, 3);
    point.at(1000, 500, 0) = point.at(1000, 500, 1) = point.at(1000, 500, 2) = 4;
    require(peak(renderer.build_filmic_halation_source(point, 0, effects)) > 0,
        "emitter proxy pooling must retain an isolated over-white light");
    auto reference = effects;
    reference.halation_reference_v2 = true;
    reference.bloom_strength = 0;
    dfee::Image reference_scene(64, 64, 3);
    const auto reference_peak = [&](const float value) {
        std::fill(reference_scene.pixels.begin(), reference_scene.pixels.end(), 0.0F);
        for (int y = 24; y < 40; ++y)
            for (int x = 24; x < 40; ++x)
                for (int c = 0; c < 3; ++c) reference_scene.at(x, y, c) = value;
        return peak(renderer.build_filmic_halation_source(reference_scene, 0, reference));
    };
    const float reference_one = reference_peak(1);
    const float reference_two = reference_peak(2);
    const float reference_four = reference_peak(4);
    require(reference_four > reference_two && reference_two > reference_one,
        "reference emitter must increase with source exposure before development");
    const auto reference_source = renderer.build_filmic_halation_source(baseline, 0, reference, &alternative);
    const auto reference_render = renderer.apply_filmic_halation_bloom(baseline, reference_source, {}, {}, reference);
    require(reference_render.pixels != baseline.pixels, "opt-in reference halation must contribute");
    for (float value : reference_render.pixels)
        require(std::isfinite(value), "reference halation must remain finite");
    reference.halation_strength = 0;
    require(renderer.apply_filmic_halation_bloom(baseline, reference_source, {}, {}, reference).pixels == baseline.pixels,
        "reference halation at zero strength must bypass exactly");
}

#if DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
void test_grain_structure_boundaries() {
    const dfee::FilmRenderer renderer;
    dfee::MaterialEffectsPlan effects;
    effects.grain_size = 1.0F;
    const auto samples_at = [&](float roughness) {
        effects.grain_roughness = roughness;
        // Evict first: the retained 0.001 cache quantization must not hide the
        // actual zero/epsilon mapping when the generator is rebuilt.
        (void)renderer.prepare_filmic_grain_field(256, 160,
            {dfee::GrainIdentityPolicy::Legacy, 918274, 0}, effects);
        const auto field = renderer.prepare_filmic_grain_field(256, 160,
            {dfee::GrainIdentityPolicy::Legacy, 918273, 0}, effects);
        std::vector<float> values;
        double sum = 0, squares = 0;
        for (int y = 0; y < 160; ++y) {
            for (int x = 0; x < 256; ++x) {
                const float value = field.sample(x, y)[0];
                require(std::isfinite(value), "candidate field must be finite");
                values.push_back(value);
                sum += value;
                squares += value * value;
            }
        }
        require(std::abs(sum / values.size()) < 1e-5, "candidate field mean must remain zero");
        require(std::abs(squares / values.size() - 1.0) < 1e-4, "candidate field variance must remain one");
        return values;
    };
    const auto zero = samples_at(0);
    const auto epsilon = samples_at(0.0001F);
    const auto one = samples_at(1);
    float epsilon_difference = 0, endpoint_difference = 0;
    for (std::size_t i = 0; i < zero.size(); ++i) {
        epsilon_difference = std::max(epsilon_difference, std::abs(zero[i] - epsilon[i]));
        endpoint_difference = std::max(endpoint_difference, std::abs(zero[i] - one[i]));
    }
    require(epsilon_difference < 0.001F, "roughness must be continuous at zero after cache eviction");
    require(endpoint_difference > 0.001F, "roughness endpoints must not be identical");
}

void test_grain_control_response() {
    const dfee::FilmRenderer renderer;
    for (const std::uint32_t seed : {918273U, 184275U, 722119U}) {
        dfee::MaterialEffectsPlan effects;
        effects.grain_size = 1;
        effects.grain_roughness = .5F;
        effects.grain_strength = .6F;
        const dfee::GrainFieldIdentity identity{dfee::GrainIdentityPolicy::Legacy, seed, 0};
        const auto field = renderer.prepare_filmic_grain_field(2048, 384, identity, effects);
        dfee::Image flat(512, 256, 3);
        double previous = 0;
        for (const float tone : {.02F, .18F, .6F}) {
            std::fill(flat.pixels.begin(), flat.pixels.end(), tone);
            previous = 0;
            for (const float strength : {.6F, 1.0F, 1.5F, 2.0F}) {
                effects.grain_strength = strength;
                require(field.shares_storage_with(renderer.prepare_filmic_grain_field(2048, 384,
                    identity, effects)), "strength changes must reuse the existing field");
                const auto output = renderer.apply_filmic_grain_region(flat, field, 200, 40, effects);
                double sum = 0, squares = 0;
                for (std::size_t i = 0; i < output.pixels.size(); i += 3) {
                    const double residual = output.pixels[i] - tone;
                    require(std::isfinite(residual), "grain output must stay finite");
                    sum += residual;
                    squares += residual * residual;
                }
                const double count = flat.width * flat.height;
                const double mean = sum / count;
                const double deviation = std::sqrt(squares / count - mean * mean);
                require(previous == 0 || deviation > previous * 1.15,
                    "upper strength steps must not flatten across shadow, midtone and highlight");
                require(std::abs(mean) < .002, "grain controls must not substantially shift a flat tone");
                previous = deviation;
            }
        }
        const auto measure = [&](float size, float roughness) {
            effects.grain_size = size;
            effects.grain_roughness = roughness;
            const auto shaped = renderer.prepare_filmic_grain_field(2048, 384, identity, effects);
            double square = 0, fourth = 0, lag = 0;
            for (int y = 40; y < 296; ++y)
                for (int x = 200; x < 712; ++x) {
                    const double v = shaped.sample(x, y)[0];
                    square += v * v;
                    fourth += v * v * v * v;
                    // At this 2048px reference width the fine endpoint is
                    // subpixel, so adjacent-pixel correlation measures scale.
                    lag += v * shaped.sample(x + 1, y)[0];
                }
            const double count = 512 * 256;
            return std::array<double, 3>{square / count, fourth * count / (square * square), lag / square};
        };
        const auto fine = measure(.65F, .5F);
        const auto stock = measure(.48F, .5F);
        const auto medium = measure(1.0F, .5F);
        const auto large = measure(2, .5F);
        require(stock[2] < fine[2] && fine[2] < medium[2],
            "grain scale must increase across stock and manual size settings");
        require(large[2] > fine[2] + .25, "size must visibly broaden grain correlation");
        const auto smooth = measure(1, 0);
        const auto rough = measure(1, 1);
        require(rough[1] > smooth[1] + .5, "roughness must change normalized texture distribution");
        require(std::abs(rough[0] - smooth[0]) < .08, "roughness must not act as another strength knob");
        require(field.sample(300, 100) == renderer.prepare_filmic_grain_field(2048, 384,
            identity, dfee::MaterialEffectsPlan{.grain_strength = .6F, .grain_size = 1,
                .grain_roughness = .5F}).sample(300, 100), "control changes must retain deterministic seeds");
    }
}
#endif

template <class F> void rejects(F&& operation) {
    bool rejected = false;
    try { operation(); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "invalid grain geometry/identity/shape must be rejected");
}

// Pins the exact full-frame field of a 61 MP frame (both tiled octaves and the
// filmic_v5 coarse plane). Values recorded from the serial builder: a faster build
// must reproduce them bit for bit, so preview, tiles and exports keep their grain.
// (Recorded with this MSVC standard library and OpenCV; another toolchain's
// std::normal_distribution would need its own values.)
void test_grain_field_fingerprint() {
    const dfee::FilmRenderer renderer;
    const auto fingerprint = [](const dfee::GrainField& field) {
        std::uint64_t hash = 1469598103934665603ULL;
        const auto mix = [&](float value) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &value, sizeof bits);
            hash = (hash ^ bits) * 1099511628211ULL;
        };
        // x, y < 2048 covers every texel of the 2048 octave and the 1728 octave.
        for (int y = 0; y < 2048; ++y)
            for (int x = 0; x < 2048; ++x)
                for (const float v : field.sample(x, y)) mix(v);
        for (int y = 0; y < 2048; y += 4)
            for (int x = 0; x < 2048; x += 4) mix(field.sample_coarse(float(x), float(y)));
        return hash;
    };
    struct Case { const char* name; float chroma; bool correlated; bool on_negative; std::uint64_t expected; };
    const Case cases[] = {
        {"colour", 0.18F, false, false, 0xdaeb74d2b253550dULL},
        {"mono", 0.0F, false, false, 0x15b0a5a3470438eeULL},
        {"colour correlated on-negative", 0.18F, true, true, 0x1be7bd6da5ef26dULL},
    };
    for (const auto& c : cases) {
        dfee::MaterialEffectsPlan effects;
        effects.grain_strength = 0.6F;
        effects.grain_size = 0.55F;
        effects.grain_roughness = 0.4F;
        effects.grain_chroma_strength = c.chroma;
        effects.grain_layer_correlation = 0.7F;
        effects.grain_correlated = c.correlated;
        effects.grain_on_negative = c.on_negative;
        // main() pins one thread; build with all cores so the parallel shaping is what
        // the fingerprint checks.
#if DFEE_HAS_OPENMP
        omp_set_num_threads(omp_get_num_procs());
#endif
        const auto started = std::chrono::steady_clock::now();
        const auto field = renderer.prepare_filmic_grain_field(6336, 9504,
            {dfee::GrainIdentityPolicy::Legacy, 424242U, 0}, effects);
        const double build_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
#if DFEE_HAS_OPENMP
        omp_set_num_threads(1);
#endif
        std::cout << "grain field build " << c.name << " ms=" << static_cast<int>(build_ms) << '\n';
        require(!field.info().cache_hit, "fingerprint fields are built, not cached");
        const std::uint64_t actual = fingerprint(field);
        std::cout << "grain field fingerprint " << c.name << " = 0x" << std::hex << actual << std::dec << "ULL\n";
        require(actual == c.expected, (std::string("grain field changed: ") + c.name).c_str());
    }
}

void test_grain_field() {
    const dfee::FilmRenderer renderer;
    const dfee::SpatialMasks masks;
    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.6F;
    effects.grain_size = 0.55F;
    effects.grain_roughness = 0.4F;
    effects.grain_seed = 918273;
    for (const auto [w, h] : {std::pair{256, 160}, std::pair{2304, 2176}}) {
        for (const float chroma : {0.0F, 0.18F}) {
            effects.grain_chroma_strength = chroma;
            const dfee::GrainFieldIdentity identity{dfee::GrainIdentityPolicy::Legacy, effects.grain_seed, 0};
            const auto field = renderer.prepare_filmic_grain_field(w, h, identity, effects);
            require(!field.info().cache_hit, "new geometry/color key must miss cache");
            const auto shared = renderer.prepare_filmic_grain_field(w, h, identity, effects);
            require(shared.info().cache_hit && field.shares_storage_with(shared), "cache hit must share immutable planes");
            const std::size_t pixels = w <= 2048 ? std::size_t(w) * h
                : std::size_t(2048) * 2048 + std::size_t(1728) * 1728;
            require(field.info().unique_storage_bytes == pixels * sizeof(float) * (chroma == 0 ? 1 : 3),
                "field storage must count unique mono aliases and both color octaves exactly");
            dfee::Image scene(w, h, 3);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    for (int c = 0; c < 3; ++c)
                        scene.at(x, y, c) = 0.28F + float((x / 3 + y / 5 + c) % 7) * 0.025F;
            const auto full = renderer.apply_filmic_grain(scene, masks, effects);
            require(full.pixels == renderer.apply_filmic_grain_region(scene, field, 0, 0, effects).pixels,
                "explicit legacy field and shipping wrapper must be exact");
            for (const auto [ox, oy] : {std::pair{w > 2048 ? 1700 : 120, h > 2048 ? 1700 : 70}, std::pair{0, 0}}) {
                const int rw = std::min(400, w - ox), rh = std::min(400, h - oy);
                dfee::Image roi(rw, rh, 3);
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                        for (int c = 0; c < 3; ++c) roi.at(x, y, c) = scene.at(x + ox, y + oy, c);
                const auto output = renderer.apply_filmic_grain_region(roi, field, ox, oy, effects);
                for (int y = 0; y < rh; ++y)
                    for (int x = 0; x < rw; ++x)
                        for (int c = 0; c < 3; ++c)
                            require(output.at(x, y, c) == full.at(x + ox, y + oy, c),
                                "ROI must sample the same full-frame field across both tile boundaries");
            }
            const auto saved = field.sample(w - 1, h - 1);
            const auto replacement = renderer.prepare_filmic_grain_field(w, h,
                {dfee::GrainIdentityPolicy::Legacy, effects.grain_seed + 1, 0}, effects);
            require(!replacement.info().cache_hit && !field.shares_storage_with(replacement), "changed seed must replace cache");
            require(field.sample(w - 1, h - 1) == saved, "held immutable field must survive cache replacement");
            const auto rebuilt = renderer.prepare_filmic_grain_field(w, h, identity, effects);
            require(!rebuilt.info().cache_hit && rebuilt.sample(w - 1, h - 1) == saved,
                "single-entry eviction must regenerate the same deterministic field");
            if (chroma == 0) require(saved[0] == saved[1] && saved[1] == saved[2], "mono field must remain neutral");
            auto off = effects;
            off.grain_strength = 0;
            require(renderer.apply_filmic_grain_region(scene, field, 0, 0, off).pixels == scene.pixels, "ROI grain-off exact no-op");
            rejects([&] { (void)field.sample(-1, 0); });
            rejects([&] { (void)field.sample(w, h - 1); });
            rejects([&] { (void)renderer.apply_filmic_grain_region(scene, field, 1, 0, effects); });
            rejects([&] { (void)renderer.apply_filmic_grain_region(scene, field, std::numeric_limits<int>::max(), 0, effects); });
            auto wrong_shape = effects;
            wrong_shape.grain_size += 0.1F;
            rejects([&] { (void)renderer.apply_filmic_grain_region(scene, field, 0, 0, wrong_shape); });
            std::cout << "grain field legacy " << w << 'x' << h << " chroma=" << chroma
                << " unique_bytes=" << field.info().unique_storage_bytes << " ROI/cache checks passed\n";
        }
    }
    const dfee::GrainFieldIdentity material{dfee::GrainIdentityPolicy::Material, 12345, 67890};
    const auto field = renderer.prepare_filmic_grain_field(80, 64, material, effects);
    auto output_changes = effects;
    output_changes.grain_seed += 77; // Simulates legacy print/output-derived reseeding.
    output_changes.grain_strength = 1.5F;
    output_changes.grain_target_pgi += 20;
    output_changes.halation_strength = 0;
    const auto unchanged = renderer.prepare_filmic_grain_field(80, 64, material, output_changes);
    require(field.shares_storage_with(unchanged), "material identity must ignore legacy output-derived seed/amplitude");
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
    auto correlated = effects;
    correlated.grain_correlated = true;
    const auto correlated_field = renderer.prepare_filmic_grain_field(80, 64, material, correlated);
    require(!field.shares_storage_with(correlated_field), "grain models must not share cached fields");
    require(correlated_field.shares_storage_with(renderer.prepare_filmic_grain_field(80, 64, material, correlated)),
        "correlated grain should reuse its own cached field");
    require(field.sample(20, 30) != correlated_field.sample(20, 30), "grain models must produce different texture");
    dfee::Image sample(80, 64, 3);
    rejects([&] { (void)renderer.apply_filmic_grain_region(sample, field, 0, 0, correlated); });
#endif
    require(field.info().resolved_seed != 0 && field.info().identity.source_id == 67890, "material identity must be explicit");
    const auto another = renderer.prepare_filmic_grain_field(80, 64,
        {dfee::GrainIdentityPolicy::Material, 12345, 67891}, effects);
    require(field.sample(20, 30) != another.sample(20, 30), "source identity must change material realization");
    rejects([&] { (void)dfee::GrainField{}.info(); });
    rejects([&] { (void)renderer.prepare_filmic_grain_field(0, 64, material, effects); });
    rejects([&] { (void)renderer.prepare_filmic_grain_field(80, 64, {dfee::GrainIdentityPolicy::Material, 0, 1}, effects); });
    rejects([&] { (void)renderer.prepare_filmic_grain_field(80, 64, {dfee::GrainIdentityPolicy::Material, 1, 0}, effects); });
    auto invalid = effects;
    invalid.grain_roughness = std::numeric_limits<float>::quiet_NaN();
    rejects([&] { (void)renderer.prepare_filmic_grain_field(80, 64, material, invalid); });

    std::array<dfee::GrainField, 2> thread_fields;
    std::array<std::exception_ptr, 2> errors;
    std::array<std::thread, 2> workers;
    for (int i = 0; i < 2; ++i) workers[i] = std::thread([&, i] {
        try {
            thread_fields[i] = renderer.prepare_filmic_grain_field(80, 64, material, effects);
            require(!thread_fields[i].info().cache_hit, "thread must have a separate cold cache");
            require(renderer.prepare_filmic_grain_field(80, 64, material, effects).info().cache_hit, "thread warm cache");
        } catch (...) { errors[i] = std::current_exception(); }
    });
    for (auto& worker : workers) worker.join();
    for (const auto& error : errors) if (error) std::rethrow_exception(error);
    require(!thread_fields[0].shares_storage_with(thread_fields[1]), "per-thread caches must not silently share storage");
    require(thread_fields[0].sample(20, 30) == thread_fields[1].sample(20, 30), "thread caches must produce identical fields after thread exit");
}

#endif

#if DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
void test_grain_projection() {
    const dfee::FilmRenderer renderer;
    dfee::MaterialEffectsPlan effects;
    effects.grain_size = 0.48F;
    effects.grain_roughness = 0.5F;
    effects.grain_strength = 0.34F;
    for (const auto dimensions : {std::pair{96, 80}, std::pair{2112, 72}}) {
        for (const float chroma : {0.0F, 0.18F}) {
            effects.grain_chroma_strength = chroma;
            const auto source = renderer.prepare_filmic_grain_field(dimensions.first, dimensions.second,
                {dfee::GrainIdentityPolicy::Legacy, 918273, 0}, effects);
            require(renderer.project_filmic_grain_field(source, dimensions.first, dimensions.second)
                .shares_storage_with(source), "identity projection must not allocate");
            for (const auto size : {std::pair{32, 20}, std::pair{37, 23}}) {
                const auto view = renderer.project_filmic_grain_field(source, size.first, size.second);
                require(renderer.project_filmic_grain_field(source, size.first, size.second)
                    .shares_storage_with(view), "repeated projection must reuse storage");
                const double sx = double(dimensions.first)/size.first;
                const double sy = double(dimensions.second)/size.second;
                for (const auto point : {std::pair{0, 0}, std::pair{size.first-1, size.second-1},
                                         std::pair{size.first/2, size.second/2}}) {
                    std::array<double, 3> expected{};
                    const double left=point.first*sx, right=(point.first+1)*sx;
                    const double top=point.second*sy, bottom=(point.second+1)*sy;
                    for (int y=int(top); y<int(std::ceil(bottom)); ++y) {
                        for (int x=int(left); x<int(std::ceil(right)); ++x) {
                            const double weight = (std::min(right,double(x+1))-std::max(left,double(x))) *
                                (std::min(bottom,double(y+1))-std::max(top,double(y)))/(sx*sy);
                            if (weight <= 0) continue;
                            const auto noise = source.sample(x,y);
                            for (int c=0;c<3;++c) expected[c] += weight*noise[c];
                        }
                    }
                    const auto actual=view.sample(point.first,point.second);
                    for (int c=0;c<3;++c)
                        require(std::abs(actual[c]-expected[c])<2e-6, "projection must integrate exact source pixels including tile seams");
                }
                dfee::Image flat(size.first,size.second,3);
                std::fill(flat.pixels.begin(),flat.pixels.end(),0.18F);
                const auto rendered=renderer.apply_filmic_grain_region(flat,view,0,0,effects);
                for(float value:rendered.pixels) require(std::isfinite(value), "projected grain must remain finite");
                auto off=effects;
                off.grain_strength=0;
                require(renderer.apply_filmic_grain_region(flat,view,0,0,off).pixels==flat.pixels,
                    "projected grain off must be exact");
            }
            bool rejected=false;
            try { (void)renderer.project_filmic_grain_field(source,dimensions.first+1,dimensions.second); }
            catch(const std::invalid_argument&) { rejected=true; }
            require(rejected,"projection must reject enlargement");
        }
    }
}
#endif

std::uint64_t hash_pixels(const dfee::Image& image) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (float v : image.pixels) {
        const auto bits = std::bit_cast<std::uint32_t>(v);
        for (int shift = 0; shift < 32; shift += 8) {
            hash ^= (bits >> shift) & 0xffU;
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

std::uint64_t peak_working_bytes() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        throw std::runtime_error("cannot read process memory counters");
    return counters.PeakWorkingSetSize;
#else
    return 0; // Not available: never report this as a measured zero-byte peak.
#endif
}

double p95(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    return samples[static_cast<std::size_t>(std::ceil(samples.size() * 0.95)) - 1];
}

// A fixed wall budget applies to the complete run, not separately to each image.
int grain_baseline(const std::filesystem::path& directory, const int timeout_seconds) {
    require(!std::filesystem::exists(directory), "baseline destination must not already exist");
    std::filesystem::create_directories(directory);
    std::ofstream report(directory / "events.csv");
    require(report.good(), "cannot open baseline report");
    report << std::setprecision(17);
    report << "width,height,chroma,pattern,phase,iteration,ms,hash,peak_working_bytes\n";
    std::cout << "Grain baseline budget_seconds=" << timeout_seconds
              << " OpenCV_threads=" << cv::getNumThreads() << std::endl;
    const auto start = Clock::now();
    const auto check_budget = [&] {
        if (std::chrono::duration<double>(Clock::now() - start).count() >= timeout_seconds)
            throw std::runtime_error("TEX-01A baseline stopped: total budget exhausted; incomplete evidence is not qualification");
    };
    const dfee::FilmRenderer renderer;
    const dfee::SpatialMasks masks;
    for (auto [width, height] : std::array<std::pair<int, int>, 4>{
        {{512, 512}, {2048, 2048}, {2304, 2176}, {4096, 3072}}}) {
        for (float chroma : {0.0F, 0.18F}) {
            dfee::Image scene(width, height, 3);
            dfee::MaterialEffectsPlan effects;
            effects.grain_strength = 0.6F;
            effects.grain_size = 0.55F;
            effects.grain_roughness = 0.4F;
            effects.grain_chroma_strength = chroma;
            effects.grain_seed = 918273;
            for (int pattern = 0; pattern < 3; ++pattern) {
                for (int y = 0; y < height; ++y) {
                    for (int x = 0; x < width; ++x) {
                        const float value = pattern == 0 ? 0.36F : pattern == 1
                            ? float(x) / float(width - 1)
                            : 0.36F + (((x / 3 + y / 5) % 2) ? 0.09F : -0.09F);
                        for (int c = 0; c < 3; ++c) scene.at(x, y, c) = value;
                    }
                }
                effects.grain_seed = 918273;
                effects.grain_strength = 0;
                check_budget();
                require(renderer.apply_filmic_grain(scene, masks, effects).pixels == scene.pixels,
                    "grain-off output changed");
                effects.grain_strength = 0.6F;
                check_budget();
                const auto output = renderer.apply_filmic_grain(scene, masks, effects);
                const auto hash = hash_pixels(output);
                report << width << ',' << height << ',' << chroma << ',' << pattern
                       << ",fixture,0,0," << hash << ',' << peak_working_bytes() << std::endl;
                // Persist exact floats for later bytewise comparison, not only a checksum.
                const auto name = std::to_string(width) + "x" + std::to_string(height) +
                    (chroma == 0 ? "-mono-" : "-color-") + std::to_string(pattern) + ".f32";
                std::ofstream pixels(directory / name, std::ios::binary);
                pixels.write(reinterpret_cast<const char*>(output.pixels.data()),
                    static_cast<std::streamsize>(output.pixels.size() * sizeof(float)));
                require(pixels.good(), "failed to persist baseline pixels");
            }
            for (bool cold : {true, false}) {
                std::vector<double> timings;
                for (int iteration = 0; iteration < (cold ? 10 : 30); ++iteration) {
                    check_budget();
                    if (cold) ++effects.grain_seed;
                    const auto before = Clock::now();
                    const auto output = renderer.apply_filmic_grain(scene, masks, effects);
                    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - before).count();
                    timings.push_back(ms);
                    report << width << ',' << height << ',' << chroma << ",2,"
                           << (cold ? "cold" : "warm") << ',' << iteration << ',' << ms
                           << ',' << hash_pixels(output) << ',' << peak_working_bytes() << std::endl;
                }
                std::cout << width << 'x' << height << " chroma=" << chroma
                          << (cold ? " cold" : " warm") << " p95_ms=" << p95(timings) << std::endl;
            }
        }
    }
    check_budget();
    report.close();
    require(!report.fail(), "failed to finish baseline report");
    std::ofstream complete(directory / "COMPLETE");
    complete << "baseline complete; one OpenCV/OpenMP thread; exact f32 fixtures; budget_seconds="
             << timeout_seconds << '\n';
    complete.close();
    require(!complete.fail(), "failed to write baseline completion marker");
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    cv::setNumThreads(1);
#if DFEE_HAS_OPENMP
    omp_set_num_threads(1);
#endif
    try {
        if ((argc == 3 || argc == 5) && std::string(argv[1]) == "--grain-baseline") {
            int timeout_seconds = 900;
            if (argc == 5) {
                require(std::string(argv[3]) == "--timeout-seconds", "expected --timeout-seconds SECONDS");
                const std::string value(argv[4]);
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), timeout_seconds);
                require(error == std::errc{} && end == value.data() + value.size() &&
                    timeout_seconds >= 1 && timeout_seconds <= 86400, "timeout must be an integer from 1 to 86400 seconds");
            }
            return grain_baseline(argv[2], timeout_seconds);
        }
        require(argc == 1, "usage: dfee_spatial_tests [--grain-baseline NEW_DIRECTORY [--timeout-seconds SECONDS]]");
        test_halation_controls();
        test_halation_locality();
        test_halation_color_controls();
        test_scene_halation_response();
#if DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT
        test_grain_field_fingerprint();
        test_grain_field();
        test_grain_projection();
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
        test_grain_structure_boundaries();
        test_grain_control_response();
#endif
#endif
        std::cout << "Spatial material tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
