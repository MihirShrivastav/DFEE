// Develop & Scan stage: tone, colour and Auto scan invariants.
#include "dfee/develop_scan.hpp"
#include "dfee/tone_controls.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void check(bool ok, const std::string& what) {
    if (!ok) throw std::runtime_error("check failed: " + what);
}

dfee::Image filled(int w, int h, const std::vector<float>& values) {
    dfee::Image img(w, h, 3);
    for (std::size_t i = 0; i < img.pixels.size(); ++i) img.pixels[i] = values[i % values.size()];
    return img;
}

void test_identity_is_exact() {
    const dfee::DevelopScanParams p;
    check(dfee::develop_scan_is_identity(p), "default params are identity");
    const auto in = filled(7, 5, {-0.05F, 0.0F, 0.18F, 1.0F, 3.5F, 0.42F, 0.7F});
    const auto out = dfee::apply_develop_scan(in, p, dfee::ScanBaseline{}, nullptr);
    check(out.width == in.width && out.height == in.height, "identity keeps size");
    check(out.pixels == in.pixels, "identity is pixel-exact");
    std::cout << "test_identity_is_exact passed\n";
}

dfee::DevelopScanParams with(const char* which, float v) {
    dfee::DevelopScanParams p;
    const std::string k = which;
    if (k == "punch") p.punch = v;
    else if (k == "highlights") p.highlights = v;
    else if (k == "shadows") p.shadows = v;
    else if (k == "fade") p.fade = v;
    return p;
}

void test_tone_black_and_white_held() {
    const dfee::ScanBaseline base;
    for (const char* k : {"punch", "highlights", "shadows"}) {
        for (float v : {-1.0F, -0.5F, 0.5F, 1.0F}) {
            const auto p = with(k, v);
            check(dfee::scan_tone_L(0.0F, p, base) == 0.0F, std::string(k) + " keeps black at " + std::to_string(v));
            check(std::abs(dfee::scan_tone_L(1.0F, p, base) - 1.0F) < 1e-6F, std::string(k) + " keeps white at " + std::to_string(v));
        }
    }
    std::cout << "test_tone_black_and_white_held passed\n";
}

void test_tone_monotonic() {
    const dfee::ScanBaseline base;
    const auto run = [&](const char* k, float v) {
        const auto p = with(k, v);
        float prev = dfee::scan_tone_L(0.0F, p, base);
        for (int i = 1; i <= 1200; ++i) {
            const float y = dfee::scan_tone_L(static_cast<float>(i) * 0.001F, p, base);
            check(y >= prev - 1e-7F, std::string(k) + " monotonic at " + std::to_string(v) + " L=" + std::to_string(i * 0.001));
            prev = y;
        }
    };
    for (const char* k : {"punch", "highlights", "shadows"})
        for (float v : {-1.0F, -0.5F, 0.5F, 1.0F}) run(k, v);
    for (float v : {0.5F, 1.0F}) run("fade", v);
    std::cout << "test_tone_monotonic passed\n";
}

void test_punch_direction() {
    const dfee::ScanBaseline base;
    const auto up = with("punch", 1.0F), down = with("punch", -1.0F);
    check(dfee::scan_tone_L(0.3F, up, base) <= 0.3F - 0.02F, "punch darkens L 0.3");
    check(dfee::scan_tone_L(0.8F, up, base) >= 0.8F + 0.02F, "punch brightens L 0.8");
    check(dfee::scan_tone_L(0.3F, down, base) >= 0.3F + 0.02F, "soft lifts L 0.3");
    check(dfee::scan_tone_L(0.8F, down, base) <= 0.8F - 0.02F, "soft lowers L 0.8");
    check(std::abs(dfee::scan_tone_L(0.56F, up, base) - 0.56F) < 1e-4F, "punch pivots at 0.56");
    std::cout << "test_punch_direction passed\n";
}

void test_highlights_direction() {
    const dfee::ScanBaseline base;
    const auto open = with("highlights", 1.0F), held = with("highlights", -1.0F);
    check(dfee::scan_tone_L(0.85F, open, base) >= 0.87F, "open raises L 0.85");
    check(dfee::scan_tone_L(0.85F, held, base) <= 0.83F, "held lowers L 0.85");
    check(std::abs(dfee::scan_tone_L(0.3F, open, base) - 0.3F) < 0.005F, "open leaves L 0.3");
    check(std::abs(dfee::scan_tone_L(0.3F, held, base) - 0.3F) < 0.005F, "held leaves L 0.3");
    for (int i = 0; i <= 1000; ++i)
        check(dfee::scan_tone_L(i * 0.001F, open, base) <= 1.0F, "open never exceeds white");
    std::cout << "test_highlights_direction passed\n";
}

void test_shadows_is_shared_toe() {
    const dfee::ScanBaseline base;
    for (float a : {-0.7F, 0.7F}) {
        const auto p = with("shadows", a);
        for (int i = 0; i <= 100; ++i) {
            const float x = i * 0.01F;
            check(dfee::scan_tone_L(x, p, base) == dfee::shadow_toe(x, a), "shadows uses the shared toe");
        }
        check(dfee::shadow_toe(0.0F, a) == 0.0F, "toe keeps black");
    }
    std::cout << "test_shadows_is_shared_toe passed\n";
}

void test_fade_is_the_only_haze() {
    const dfee::ScanBaseline base;
    const auto full = with("fade", 1.0F), half = with("fade", 0.5F);
    check(std::abs(dfee::scan_tone_L(0.0F, full, base) - 0.12F) < 1e-6F, "fade 1 lifts black to 0.12");
    check(std::abs(dfee::scan_tone_L(1.0F, full, base) - 0.94F) < 1e-6F, "fade 1 lowers white to 0.94");
    check(std::abs(dfee::scan_tone_L(0.0F, half, base) - 0.06F) < 1e-6F, "fade 0.5 lifts black to 0.06");
    check(std::abs(dfee::scan_tone_L(1.0F, half, base) - 0.97F) < 1e-6F, "fade 0.5 lowers white to 0.97");
    std::cout << "test_fade_is_the_only_haze passed\n";
}

}  // namespace

int main() {
    try {
        test_identity_is_exact();
        test_tone_black_and_white_held();
        test_tone_monotonic();
        test_punch_direction();
        test_highlights_direction();
        test_shadows_is_shared_toe();
        test_fade_is_the_only_haze();
        std::cout << "dfee_develop_scan_tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "dfee_develop_scan_tests exception: " << e.what() << '\n';
        return 1;
    }
}
