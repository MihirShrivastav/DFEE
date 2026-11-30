#include "dfee/analyzer.hpp"
#include "dfee/bias.hpp"
#include "dfee/emulation_analysis.hpp"
#include "dfee/renderer.hpp"
#include "dfee/solver.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

dfee::ColorAnalysis color_analysis(const dfee::Image& image) {
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(dfee::compute_luminance(image), 0.18F);
    return analyzer.analyze_color(image, zones);
}

void test_emulation_exposure_contract() {
    dfee::LuminanceImage proxy(2, 1);
    proxy.values = {-2.0F, 2.0F};
    const dfee::EmulationExposureV2 fit(proxy, 2, 1, 1.0F);
    require(fit.at(0, 0) == -1.0F && fit.at(1, 0) == 3.0F,
        "Material exposure must be applied once to the lookup coordinate");
    const dfee::EmulationExposureV2 export_view(proxy, 4, 1, 1.0F);
    require(std::abs(export_view.at(1, 0)) < 1.0e-6F &&
            std::abs(export_view.at(2, 0) - 2.0F) < 1.0e-6F,
        "Proxy sampling must follow the shared preview/export geometry");
    bool rejected = false;
    try { dfee::EmulationExposureV2 invalid(proxy, 0, 1, 0.0F); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Invalid geometry must be rejected");
    proxy.values[0] = std::numeric_limits<float>::quiet_NaN();
    rejected = false;
    try { dfee::EmulationExposureV2 invalid(proxy, 2, 1, 0.0F); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Nonfinite exposure proxy must be rejected");
}

void test_neutral_palette() {
    dfee::Image gray(64, 1);
    for (int x = 0; x < gray.width; ++x)
        for (int channel = 0; channel < 3; ++channel)
            gray.at(x, 0, channel) = static_cast<float>(x) / 63.0F;
    const auto result = color_analysis(gray);
    require(result.neutral_ratio == 1.0F, "Gray must be neutral at every brightness");
    require(result.dominant_hue_bins[0] == "None", "Gray must not invent a dominant hue");
    require(result.hue_entropy == 0.0F, "Gray must have no chromatic entropy");
    const float mass = std::accumulate(result.exposure_hue_chroma.begin(), result.exposure_hue_chroma.end(), 0.0F);
    require(std::abs(mass - 1.0F) < 1.0e-5F, "Joint histogram must conserve pixel mass");
}

void test_chroma_exposure_and_joint_distribution() {
    dfee::Image bright(1, 1);
    bright.pixels = {1.0F, 0.01F, 0.01F};
    auto dark = bright;
    for (auto& value : dark.pixels) value *= 0.125F;
    const auto a = color_analysis(bright);
    const auto b = color_analysis(dark);
    require(a.mean_chroma > b.mean_chroma, "Absolute chroma must remain distinct from relative chroma");
    require(std::abs(a.relative_chroma_mean - b.relative_chroma_mean) < 1.0e-5F,
        "Relative chroma must be exposure invariant before clipping");
    require(a.high_chroma_ratio == b.high_chroma_ratio, "Color stress must not change only with exposure");
    require(a.dominant_hue_bins == b.dominant_hue_bins, "Exposure must not change hue identity");
    const auto exposure_centroid = [](const dfee::ColorAnalysis& result) {
        float total = 0.0F;
        for (int e = 0; e < dfee::ColorAnalysis::exposure_bins; ++e)
            for (int h = 0; h < dfee::ColorAnalysis::hue_bins; ++h)
                for (int c = 0; c < dfee::ColorAnalysis::chroma_bins; ++c)
                    total += e * result.exposure_hue_chroma[(e * dfee::ColorAnalysis::hue_bins + h)
                        * dfee::ColorAnalysis::chroma_bins + c];
        return total;
    };
    require(std::abs(exposure_centroid(a) - exposure_centroid(b) - 3.0F) < 1.0e-5F,
        "Joint distribution must retain the three-stop exposure difference");
}

void test_neutral_background_does_not_change_palette() {
    dfee::Image red(1, 1);
    red.pixels = {0.8F, 0.03F, 0.02F};
    dfee::Image wall(100, 1);
    for (auto& value : wall.pixels) value = 0.3F;
    for (int c = 0; c < 3; ++c) wall.at(0, 0, c) = red.at(0, 0, c);
    const auto a = color_analysis(red);
    const auto b = color_analysis(wall);
    require(a.dominant_hue_bins[0] == b.dominant_hue_bins[0], "A neutral wall must not replace a real hue");
    require(b.dominant_hue_bins[1] == "None", "Neutral pixels must not add a second hue");
}

void test_tonal_states_and_invalid_input() {
    const dfee::ImageStateAnalyzer analyzer;
    dfee::LuminanceImage luminance(2, 1);
    luminance.values = {0.02F, 0.02F};
    const auto tonal = analyzer.analyze_tonal(luminance, {{"R", 0.02F}});
    require(tonal.low_key && tonal.highlight_stressed, "Low key and clipping must coexist");
    require(tonal.occupied_range_stops == 0.0F, "Flat occupied range must be zero");
    luminance.values[0] = std::numeric_limits<float>::quiet_NaN();
    bool rejected = false;
    try { (void)analyzer.analyze_tonal(luminance, {}); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Non-finite input must fail analysis explicitly");
}

void test_highlight_components_preserve_peaks_and_bound_storage() {
    dfee::ImageStateAnalyzer analyzer;
    dfee::LuminanceImage line(4096, 4);
    std::fill(line.values.begin(), line.values.end(), 0.01F);
    line.at(2047, 2) = 1.0F;
    const auto source = analyzer.analyze_spatial(line).first;
    require(source.bright_region_count == 1, "A one-pixel emitter must survive proxy reduction");
    require(source.bright_regions[0].peak_luminance == 1.0F, "Peak luminance must survive pooling");
    require(std::abs(source.bright_pixel_ratio - 1.0F / line.values.size()) < 1.0e-7F,
        "Source area must use original pixel counts, not expanded proxy cells");
    dfee::LuminanceImage many(130, 130);
    for (int y = 5; y < 125; y += 12)
        for (int x = 5; x < 125; x += 12) many.at(x, y) = 0.95F;
    const auto components = analyzer.analyze_spatial(many).first;
    require(components.bright_region_count == 100, "All disconnected sources must be counted");
    require(components.bright_regions.size() == 32, "Detailed source storage must be bounded");
}

void test_noise_estimate_does_not_confuse_coherent_detail() {
    dfee::LuminanceImage noisy(128, 128), checker(128, 128);
    std::mt19937 random(42);
    std::normal_distribution<float> noise(0.0F, 0.01F);
    for (int y = 0; y < noisy.height; ++y) {
        for (int x = 0; x < noisy.width; ++x) {
            noisy.at(x, y) = 0.3F + noise(random);
            checker.at(x, y) = 0.3F + ((x + y) % 2 == 0 ? 0.08F : -0.08F);
        }
    }
    dfee::ImageStateAnalyzer analyzer;
    const auto a = analyzer.analyze_spatial(noisy).first;
    const auto b = analyzer.analyze_spatial(checker).first;
    require(a.noise_sigma_estimate > 0.005F && a.noise_sigma_estimate < 0.02F,
        "Noise estimate should track known Gaussian noise on smooth input");
    require(a.noise_evidence_confidence > b.noise_evidence_confidence + 0.1F,
        "Coherent checker detail must not receive the same noise confidence as random residuals");
}

void test_bias_abstains_without_distributed_neutral_evidence() {
    dfee::Image scene(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            scene.at(x, y, 0) = 0.01F;
            scene.at(x, y, 1) = 0.02F;
            scene.at(x, y, 2) = 0.3F;
        }
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            for (int c = 0; c < 3; ++c) scene.at(x, y, c) = 0.3F;
    dfee::DecodedRawChannelMasks clipping;
    clipping.red.resize(scene.pixel_count());
    clipping.green.resize(scene.pixel_count());
    clipping.blue.resize(scene.pixel_count());
    const auto zones = dfee::ImageStateAnalyzer().generate_zone_masks(dfee::compute_luminance(scene), 0.18F);
    const auto result = dfee::CameraBiasEstimator().estimate_bias(scene, clipping, zones);
    require(!result.correction_supported && result.neutral_confidence < 0.25F,
        "One small neutral patch must not authorize a global correction");
    require(result.blue_excess_index == 0.0F, "Blue objects must not supply a camera-bias correction");
}

void test_opt_in_red_chroma_protection() {
    dfee::Image image(3, 1);
    const std::array<std::array<float, 3>, 3> colors{{
        {0.20F, 0.20F, 0.20F}, {0.30F, 0.20F, 0.16F}, {0.80F, 0.05F, 0.02F}}};
    for (int x = 0; x < 3; ++x)
        for (int c = 0; c < 3; ++c) image.at(x, 0, c) = colors[x][c];
    const auto zones = dfee::ImageStateAnalyzer().generate_zone_masks(dfee::compute_luminance(image), 0.18F);
    dfee::FilmResponsePlan plan;
    plan.exposure_referenced_zones = true;
    plan.red_orange_compression = 0.5F;
    const dfee::FilmRenderer renderer;
    const auto baseline = renderer.apply_color_response_and_coupling(image, zones, plan);
    plan.red_orange_chroma_protection = 0.75F;
    const auto active = renderer.apply_color_response_and_coupling(image, zones, plan);
    const auto difference = [&](int x) {
        float total = 0;
        for (int c = 0; c < 3; ++c) total += std::abs(active.at(x, 0, c) - baseline.at(x, 0, c));
        return total;
    };
    require(difference(0) < 1.0e-6F, "Neutral must not receive a hue-specific adjustment");
    require(difference(2) > difference(1) + 1.0e-4F, "Strong red must respond more than a low-chroma warm patch");
    plan.exposure_referenced_zones = false;
    const auto legacy_active = renderer.apply_color_response_and_coupling(image, zones, plan);
    plan.red_orange_chroma_protection = 0.0F;
    const auto legacy_baseline = renderer.apply_color_response_and_coupling(image, zones, plan);
    require(legacy_active.pixels == legacy_baseline.pixels, "Legacy analysis mode must ignore the new option");

    plan.exposure_referenced_zones = true;
    plan.red_source_chroma_protection = 0.75F;
    bool rejected = false;
    try { (void)renderer.apply_color_response_and_coupling(image, zones, plan); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Source-aware option must reject missing analysis input");
    const auto source_active = renderer.apply_color_response_and_coupling(image, zones, plan, nullptr, nullptr, &image);
    require(std::abs(source_active.at(2, 0, 0) - baseline.at(2, 0, 0)) > 1.0e-4F,
        "Source relative chroma must change a saturated red");
    for (int c = 0; c < 3; ++c)
        require(std::abs(source_active.at(0, 0, c) - baseline.at(0, 0, c)) < 1.0e-6F,
            "Unreliable neutral hue must not trigger source-aware response");
    const auto neutral = dfee::analyze_working_color_sample({0.2F, 0.2F, 0.2F}, dfee::WorkingRgbSpace::LinearSrgb);
    require(neutral.hue_reliability == 0.0F, "Neutral input hue must be unreliable");
}

void test_material_response_is_independent_of_composition() {
    const auto stock = dfee::load_film_stock_profile(std::filesystem::path(DFEE_REPO_ROOT)
        / "profiles/stocks/portra_400.yaml");
    dfee::Image dark(32, 16), bright(32, 16);
    std::fill(dark.pixels.begin(), dark.pixels.end(), 0.01F);
    std::fill(bright.pixels.begin(), bright.pixels.end(), 0.7F);
    const std::array<float, 3> patch{0.21F, 0.14F, 0.08F};
    for (int channel = 0; channel < 3; ++channel)
        dark.at(16, 8, channel) = bright.at(16, 8, channel) = patch[channel];
    const dfee::ImageStateAnalyzer analyzer;
    dfee::SolverInput a, b;
    a.tonal_distribution = analyzer.analyze_tonal(dfee::compute_luminance(dark), {});
    b.tonal_distribution = analyzer.analyze_tonal(dfee::compute_luminance(bright), {});
    const auto dark_zones = analyzer.generate_zone_masks(dfee::compute_luminance(dark), a.tonal_distribution.midtone_anchor);
    const auto bright_zones = analyzer.generate_zone_masks(dfee::compute_luminance(bright), b.tonal_distribution.midtone_anchor);
    dfee::SolverControls controls;
    controls.scene_analysis_v2 = true;
    controls.characteristic_pipeline = true;
    controls.subtractive_pipeline = true;
    controls.exposure_intent = "Preserve";
    const dfee::RenderPlanSolver solver;
    const auto plan_a = solver.solve(a, stock, controls);
    const auto plan_b = solver.solve(b, stock, controls);
    require(plan_a.pre_film_normalization.exposure_compensation_stops == 0.0F
        && plan_b.pre_film_normalization.exposure_compensation_stops == 0.0F, "As Shot must preserve exposure");
    require(plan_a.film_response.highlight_desaturation == plan_b.film_response.highlight_desaturation,
        "Composition must not retune highlight chemistry");
    const dfee::FilmRenderer renderer;
    const auto render = [&](const dfee::Image& image, const dfee::ZoneMasks& zones, const dfee::RenderPlan& plan) {
        auto output = renderer.apply_film_tone_response(image, plan.film_response);
        return renderer.apply_color_response_and_coupling(output, zones, plan.film_response);
    };
    const auto output_a = render(dark, dark_zones, plan_a);
    const auto output_b = render(bright, bright_zones, plan_b);
    for (int c = 0; c < 3; ++c)
        require(std::abs(output_a.at(16, 8, c) - output_b.at(16, 8, c)) < 1.0e-6F,
            "Same exposure/color patch must render identically across compositions");

    controls.film_exposure_ev = 1.0F;
    const auto pushed = solver.solve(a, stock, controls);
    require(pushed.film_response.scene_exposure_shift == plan_a.film_response.scene_exposure_shift,
        "Film Exposure must not be applied again in the characteristic-curve shift");
    require(std::abs(pushed.film_response.material_exposure_ev - plan_a.film_response.material_exposure_ev - 1.0F) < 1.0e-6F,
        "One stop of exposure must move material zones one stop");
    a.raw_iso = 100; b.raw_iso = 6400;
    require(solver.solve(a, stock, controls).material_effects.grain_strength
        == solver.solve(b, stock, controls).material_effects.grain_strength,
        "Digital ISO must not be interpreted as virtual push processing");
    for (float ev : {-20.0F, -5.0F, 0.0F, 5.0F, 20.0F}) {
        const auto weights = dfee::exposure_zone_weights(ev);
        require(std::abs(weights[0] + weights[1] + weights[2] - 1.0F) < 1.0e-6F,
            "Material zone weights must partition even the exposure tails");
    }
}
} // namespace

int main() {
    try {
        test_emulation_exposure_contract();
        test_neutral_palette();
        test_chroma_exposure_and_joint_distribution();
        test_neutral_background_does_not_change_palette();
        test_tonal_states_and_invalid_input();
        test_highlight_components_preserve_peaks_and_bound_storage();
        test_noise_estimate_does_not_confuse_coherent_detail();
        test_bias_abstains_without_distributed_neutral_evidence();
        test_opt_in_red_chroma_protection();
        test_material_response_is_independent_of_composition();
        std::cout << "Scene analysis tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Scene analysis failure: " << error.what() << '\n';
        return 1;
    }
}
