#include "dfee/analyzer.hpp"
#include "dfee/film_density.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
void close(float a, float b, float tolerance = 1e-5F) { require(std::abs(a - b) <= tolerance, "Numerical comparison failed"); }
dfee::DensityPrototypeProfile profile() {
    return dfee::load_density_prototype_profile(std::filesystem::path(DFEE_REPO_ROOT) / "profiles/experimental/portra_400_density_v0.yaml");
}
void test_material_response() {
    const dfee::FilmDensityPrototype film(profile());
    const auto mid = film.evaluate({0.18F, 0.18F, 0.18F});
    close(mid.density[0], 0.8884F);
    for (int c = 0; c < 3; ++c) {
        close(mid.preview_prophoto[c], 0.18F);
        close(mid.transmittance[c], std::pow(10.0F, -mid.density[c]));
    }
    const auto a = film.evaluate({0.12F, 0.18F, 0.27F}, 1, 0.2F);
    const auto b = film.evaluate({0.24F, 0.36F, 0.54F}, 0, 0.2F);
    for (int c = 0; c < 3; ++c) { close(a.density[c], b.density[c]); close(a.preview_prophoto[c], b.preview_prophoto[c]); }
    const auto uncoupled = film.evaluate({0.12F, 0.18F, 0.27F}, 1, 0);
    require(std::abs(a.density[0] - uncoupled.density[0]) > 1e-3F, "Coupling control must have a local effect");
    for (float ev : {-6.0F, -2.0F, 0.0F, 2.0F, 6.0F}) {
        const auto plain = film.evaluate({0.18F, 0.18F, 0.18F}, ev, 0);
        const auto coupled = film.evaluate({0.18F, 0.18F, 0.18F}, ev, 0.25F);
        for (int c = 0; c < 3; ++c) close(plain.density[c], coupled.density[c]);
    }
    for (int c = 0; c < 3; ++c) {
        float last = -1;
        for (int i = 0; i <= 1000; ++i) {
            const float d = film.density_at(c, -5 + i * 0.01F);
            require(d >= last - 1e-6F && std::isfinite(d), "Density must be monotonic and finite");
            last = d;
        }
        for (const auto& knot : film.profile().curves[c]) close(film.density_at(c, knot[0]), knot[1]);
    }
    const auto black = film.evaluate({0, 0, 0});
    const auto extreme = film.evaluate({1e20F, -1, 0.18F}, 16, 0.25F);
    require(extreme.nonpositive_records == 1 && extreme.high_tail_records > 0, "Domain projection and extrapolation must be observable");
    for (int c = 0; c < 3; ++c) {
        require(black.preview_prophoto[c] == 0, "Black diagnostic view must remain black");
        require(std::isfinite(extreme.preview_prophoto[c]) && extreme.preview_prophoto[c] >= 0 && extreme.preview_prophoto[c] <= 1, "Finite bounded diagnostic view");
    }
    const auto rejected = [](auto action) { try { action(); } catch (const std::invalid_argument&) { return true; } return false; };
    auto bad = profile(); bad.curves[0][1][1] = -1;
    require(rejected([&] { dfee::FilmDensityPrototype invalid(bad); }), "Reject malformed density curves");
    bad = profile(); bad.calibration_status = "measured";
    require(rejected([&] { dfee::FilmDensityPrototype invalid(bad); }), "Do not represent the prototype as calibrated");
    require(rejected([&] { (void)film.evaluate({std::numeric_limits<float>::quiet_NaN(), 0, 0}); }), "Reject non-finite material input");
}

void test_wide_gamut_analysis() {
    const dfee::ImageStateAnalyzer analyzer;
    const auto analyze = [&](const std::array<float, 3>& pixel, dfee::WorkingRgbSpace space) {
        dfee::Image image(1, 1); image.pixels.assign(pixel.begin(), pixel.end());
        const auto y = dfee::compute_working_luminance(image, space);
        return analyzer.analyze_color(image, analyzer.generate_zone_masks(y, 0.18F), space);
    };
    const auto prophoto = dfee::WorkingRgbSpace::LinearProphotoD50;
    const auto srgb = dfee::WorkingRgbSpace::LinearSrgb;
    close(dfee::working_rgb_luminance({1, 0, 0}, prophoto), 0.288F);
    const auto gray = analyze({2, 2, 2}, prophoto);
    require(gray.neutral_ratio == 1 && gray.dominant_hue_bins[0] == "None", "Wide-gamut gray must not invent hue");
    const std::array<float, 3> color{0.2F, 0.15F, 0.1F};
    const auto wide = analyze(color, prophoto);
    const auto narrow = analyze(dfee::working_rgb_to_linear_srgb(color, prophoto), srgb);
    close(wide.relative_chroma_mean, narrow.relative_chroma_mean);
    require(wide.dominant_hue_bins == narrow.dominant_hue_bins, "Equivalent colorimetry must preserve palette");
    const auto green = dfee::working_rgb_to_linear_srgb({0, 1, 0}, prophoto);
    require(green[0] < 0, "Wide-gamut conversion must preserve signed coordinates");
    const auto raw_green = analyze({0, 4, 0}, prophoto);
    const auto dim_green = analyze({0, 0.5F, 0}, prophoto);
    close(raw_green.relative_chroma_mean, dim_green.relative_chroma_mean);
    const auto signed_color = analyze({-0.1F, 0.4F, 0.05F}, prophoto);
    close(std::accumulate(signed_color.exposure_hue_chroma.begin(), signed_color.exposure_hue_chroma.end(), 0.0F), 1);
    const auto negative_y = analyze({-1, -1, -1}, prophoto);
    require(negative_y.unreliable_hue_ratio == 1 && negative_y.dominant_hue_bins[0] == "None", "Nonphysical negative lightness must not invent reliable hue");
    require(negative_y.nonpositive_lightness_ratio == 1 && negative_y.relative_chroma_mean == 0,
        "Nonpositive lightness must not create extreme false C/L measurements");
    require(negative_y.neutral_ratio == 0, "Undefined colorfulness is not positive neutral evidence");
}

void test_reference_and_view_separation() {
    const dfee::FilmDensityPrototype film(profile());
    for (int c = 0; c < 3; ++c) {
        for (int i = 1; i < 100; ++i) {
            const auto& knots = film.profile().curves[c];
            const float x = knots.front()[0] + (knots.back()[0] - knots.front()[0]) * i / 100.0F;
            close(film.log_h_at_density(c, film.density_at(c, x)), x, 2e-4F);
        }
    }
    for (float target : {0.77F, 0.82F, 0.87F}) {
        auto anchored = profile();
        anchored.reference_log_h = film.log_h_at_density(0, target);
        const dfee::FilmDensityPrototype adjusted(anchored);
        const auto gray = adjusted.evaluate({0.18F, 0.18F, 0.18F});
        close(gray.density[0], target);
        for (float value : gray.preview_prophoto) close(value, 0.18F);
        // Placement changes neither the published curve nor its absolute density axis.
        for (const auto& knot : anchored.curves[0]) close(adjusted.density_at(0, knot[0]), knot[1]);
    }
    const auto material = film.evaluate_material({0.12F, 0.18F, 0.27F}, 0, 0.15F);
    const auto legacy = film.evaluate({0.12F, 0.18F, 0.27F}, 0, 0.15F);
    const auto unchanged = material;
    const auto normal = film.diagnostic_positive(material, {0, film.profile().scan_exponent});
    const auto brighter = film.diagnostic_positive(material, {1, film.profile().scan_exponent});
    for (int c = 0; c < 3; ++c) {
        close(normal[c], legacy.preview_prophoto[c], 0);
        close(material.density[c], legacy.density[c], 0);
        close(material.transmittance[c], legacy.transmittance[c], 0);
        close(brighter[c], 2 * normal[c] / (1 + normal[c]));
        require(brighter[c] > normal[c], "View exposure must brighten without changing material exposure");
    }
    require(material.density == unchanged.density && material.transmittance == unchanged.transmittance,
        "View controls must not mutate material data");
    const auto black = film.evaluate_material({0, 0, 0});
    for (float value : film.diagnostic_positive(black, {16, 4}))
        require(value == 0, "View must not fabricate lost low-tail detail");
    const auto rejects = [](auto action) {
        try { action(); } catch (const std::invalid_argument&) { return true; }
        return false;
    };
    require(rejects([&] { (void)film.log_h_at_density(0, 0); }), "Reject unsupported inverse density");
    require(rejects([&] { (void)film.log_h_at_density(3, 1); }), "Reject invalid inverse record");
    require(rejects([&] { (void)film.diagnostic_positive(material, {17, 1.5F}); }), "Reject invalid view exposure");
    require(rejects([&] { (void)film.diagnostic_positive(material, {0, 0}); }), "Reject invalid view exponent");
    auto invalid = material; invalid.density[1] = std::numeric_limits<float>::quiet_NaN();
    require(rejects([&] { (void)film.diagnostic_positive(invalid, {}); }), "Reject nonfinite view density");
    auto plateau = profile(); plateau.curves[0][2][1] = plateau.curves[0][1][1];
    const dfee::FilmDensityPrototype flat(plateau);
    require(rejects([&] { (void)flat.log_h_at_density(0, plateau.curves[0][1][1]); }), "Reject ambiguous plateau inverse");
}

void test_authored_shadow_toe() {
    using Policy = dfee::DensityTailPolicy;
    const dfee::FilmDensityPrototype baseline(profile());
    const dfee::FilmDensityPrototype toe(profile(), Policy::AuthoredAsymptoticToeV1);
    for (int c = 0; c < 3; ++c) {
        const auto& knots = toe.profile().curves[c];
        for (const auto& knot : knots) close(toe.density_at(c, knot[0]), knot[1], 1e-6F);
        const float first_slope = (knots[1][1] - knots[0][1]) / (knots[1][0] - knots[0][0]);
        close(toe.density_slope_at(c, knots[0][0]), first_slope, 1e-6F);
        close(toe.density_slope_at(c, std::nextafter(knots[0][0], 100.0F)), first_slope, 1e-5F);
        close(toe.density_slope_at(c, std::nextafter(knots[0][0], -100.0F)), first_slope, 1e-5F);
        require(toe.base_density()[c] >= 0 && toe.base_density()[c] < knots[0][1], "Estimated base must be bounded below first knot");
        close(toe.density_at(c, -100), static_cast<float>(toe.base_density()[c]), 1e-6F);
        float previous = -1;
        for (int i = 0; i <= 4000; ++i) {
            const float x = -10 + i * 0.004F;
            const float d = toe.density_at(c, x);
            require(std::isfinite(d) && d >= previous - 1e-6F && d >= toe.base_density()[c] - 1e-6,
                "Authored toe must be monotone, finite and above base");
            require(toe.density_slope_at(c, x) >= -1e-6F, "Curve derivative must remain nonnegative");
            if (x >= knots[1][0]) close(d, baseline.density_at(c, x), 1e-6F);
            previous = d;
        }
        for (int i = 0; i <= 100; ++i) {
            const float x = knots[0][0] + (knots[1][0] - knots[0][0]) * i / 100;
            const float d = toe.density_at(c, x);
            require(d >= knots[0][1] - 1e-6F && d <= knots[1][1] + 1e-6F, "First interval cannot overshoot knots");
        }
    }
    std::array<float, 3> previous{};
    for (int i = 0; i <= 16; ++i) {
        const float h = 0.18F * std::exp2(-14 + 0.5F * i);
        const auto sample = toe.evaluate({h, h, h});
        const auto gain = toe.evaluate({h * 2, h * 2, h * 2});
        const auto exposed = toe.evaluate({h, h, h}, 1);
        for (int c = 0; c < 3; ++c) {
            require(sample.preview_prophoto[c] > previous[c], "Shadow wedge must preserve strictly ordered positive gradation");
            close(gain.density[c], exposed.density[c]);
            close(gain.preview_prophoto[c], exposed.preview_prophoto[c]);
        }
        previous = sample.preview_prophoto;
    }
    const auto tiny = toe.evaluate({1e-10F, 1e-10F, 1e-10F});
    for (int c = 0; c < 3; ++c) {
        require(tiny.density[c] == static_cast<float>(toe.base_density()[c]), "Precision regression must exercise total density rounded to base");
        require(tiny.image_density[c] > 0 && tiny.preview_prophoto[c] > 0, "Separate image density must preserve near-base information");
    }
    for (float ev : {-16.0F, 0.0F, 16.0F}) {
        for (float input : {-1.0F, 0.0F, std::numeric_limits<float>::denorm_min(), 1e-30F, 1e-12F, 1e20F}) {
            const auto sample = toe.evaluate_material({input, input, input}, ev, 0.25F);
            const auto before = sample;
            for (const auto view : {dfee::DensityDiagnosticView{-16, 0.1F}, dfee::DensityDiagnosticView{16, 4}}) {
                const auto output = toe.diagnostic_positive(sample, view);
                for (int c = 0; c < 3; ++c) {
                    require(std::isfinite(sample.density[c]) && sample.density[c] >= 0, "Extreme material density must remain finite/nonnegative");
                    require(std::isfinite(sample.transmittance[c]) && sample.transmittance[c] >= 0 && sample.transmittance[c] <= 1, "Valid transmittance");
                    require(std::isfinite(output[c]) && output[c] >= 0 && output[c] <= 1, "Extreme view must remain finite/bounded");
                    if (input <= 0) require(output[c] == 0 && sample.image_density[c] == 0, "Nonpositive exposure must not glow from numerical floor");
                }
            }
            require(before.density == sample.density && before.image_density == sample.image_density
                && before.transmittance == sample.transmittance, "View must not mutate material fields");
        }
    }
    const auto gray = toe.evaluate({0.18F, 0.18F, 0.18F});
    for (float value : gray.preview_prophoto) close(value, 0.18F);
    const auto patch = toe.evaluate({0.001F, 0.0007F, 0.0012F}, 0, 0.15F);
    for (const auto surrounding : {std::array<float, 3>{1, 0, 0}, std::array<float, 3>{0, 0, 0}}) {
        (void)toe.evaluate(surrounding, 0, 0.15F);
        const auto repeated = toe.evaluate({0.001F, 0.0007F, 0.0012F}, 0, 0.15F);
        require(patch.density == repeated.density && patch.preview_prophoto == repeated.preview_prophoto,
            "Pointwise material response must not acquire composition state");
    }
    const auto rejects = [](auto action) {
        try { action(); } catch (const std::invalid_argument&) { return true; }
        return false;
    };
    require(rejects([&] { (void)toe.diagnostic_positive(baseline.evaluate_material({0, 0, 0}), {}); }), "Reject cross-policy samples");
    auto invalid = toe.evaluate_material({0.18F, 0.18F, 0.18F});
    invalid.image_density[0] = std::numeric_limits<double>::quiet_NaN();
    require(rejects([&] { (void)toe.diagnostic_positive(invalid, {}); }), "Reject nonfinite image density");
    invalid = toe.evaluate_material({0.18F, 0.18F, 0.18F}); invalid.image_density[0] += 1;
    require(rejects([&] { (void)toe.diagnostic_positive(invalid, {}); }), "Reject inconsistent total/image densities");
    auto bad = profile(); bad.curves[0][1][1] = bad.curves[0][0][1];
    require(rejects([&] { dfee::FilmDensityPrototype rejected(bad, Policy::AuthoredAsymptoticToeV1); }), "Reject zero initial toe slope");
    bad = profile(); bad.curves[0][0][1] = 0;
    require(rejects([&] { dfee::FilmDensityPrototype rejected(bad, Policy::AuthoredAsymptoticToeV1); }), "Reject negative estimated base");
    require(rejects([&] { dfee::FilmDensityPrototype rejected(profile(), static_cast<Policy>(99)); }), "Reject unknown policy");
}
}
int main() {
    try { test_material_response(); test_wide_gamut_analysis(); test_reference_and_view_separation(); test_authored_shadow_toe(); std::cout << "Density prototype and wide-gamut tests passed\n"; return 0; }
    catch (const std::exception& error) { std::cerr << "Density prototype failure: " << error.what() << '\n'; return 1; }
}
