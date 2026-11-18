#include "dfee/analyzer.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <numeric>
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
} // namespace

int main() {
    try {
        test_neutral_palette();
        test_chroma_exposure_and_joint_distribution();
        test_neutral_background_does_not_change_palette();
        test_tonal_states_and_invalid_input();
        std::cout << "Scene analysis tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Scene analysis failure: " << error.what() << '\n';
        return 1;
    }
}
