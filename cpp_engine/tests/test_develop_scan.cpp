// Develop & Scan stage: tone, colour and Auto scan invariants.
#include "dfee/develop_scan.hpp"
#include "dfee/tone_controls.hpp"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <numbers>
#include <optional>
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


// --- Task 2: colour ---------------------------------------------------------------

std::array<float, 3> lab_of(float r, float g, float b) {
    const float l = std::cbrt(0.4122214708F * r + 0.5363325363F * g + 0.0514459929F * b);
    const float m = std::cbrt(0.2119034982F * r + 0.6806995451F * g + 0.1073969566F * b);
    const float s = std::cbrt(0.0883024619F * r + 0.2817188376F * g + 0.6299787005F * b);
    return {0.2104542553F * l + 0.7936177850F * m - 0.0040720468F * s,
            1.9779984951F * l - 2.4285922050F * m + 0.4505937099F * s,
            0.0259040371F * l + 0.7827717612F * m - 0.8086757983F * s};
}

std::array<float, 3> rgb_of_lab(float L, float a, float b) {
    const float lp = L + 0.3963377774F * a + 0.2158017574F * b;
    const float mp = L - 0.1055613458F * a - 0.0638541728F * b;
    const float sp = L - 0.0894841775F * a - 1.2914855480F * b;
    const float l = lp * lp * lp, m = mp * mp * mp, s = sp * sp * sp;
    return {4.0767416621F * l - 3.3077115913F * m + 0.2309699292F * s,
            -1.2684380046F * l + 2.6097574011F * m - 0.3413193965F * s,
            -0.0041960863F * l - 0.7034186147F * m + 1.7076147010F * s};
}

std::array<float, 3> lab_at(const dfee::Image& img, int i) {
    return lab_of(img.pixels[i * 3], img.pixels[i * 3 + 1], img.pixels[i * 3 + 2]);
}

float hue_deg(const std::array<float, 3>& lab) {
    return std::atan2(lab[2], lab[1]) * 180.0F / std::numbers::pi_v<float>;
}

dfee::Image patch(float r, float g, float b) { return filled(4, 4, {r, g, b}); }

dfee::LuminanceImage proxy_for(const dfee::Image& img) {
    dfee::LuminanceImage proxy(img.width, img.height);
    for (auto& v : proxy.values) v = 0.0F;
    return proxy;
}

dfee::Image grey_ramp(int n, float top) {
    dfee::Image img(n, 1, 3);
    for (int i = 0; i < n; ++i) {
        const float v = top * static_cast<float>(i) / static_cast<float>(n - 1);
        img.pixels[i * 3] = img.pixels[i * 3 + 1] = img.pixels[i * 3 + 2] = v;
    }
    return img;
}

void test_neutrals_untouched() {
    const auto ramp = grey_ramp(64, 1.0F);
    const auto proxy = proxy_for(ramp);
    for (const char* k : {"color", "palette"}) {
        for (float v : {-1.0F, 1.0F}) {
            dfee::DevelopScanParams p;
            (std::string(k) == "color" ? p.color : p.palette) = v;
            const auto out = dfee::apply_develop_scan(ramp, p, {}, &proxy);
            for (int i = 0; i < 64; ++i) {
                const auto a = lab_at(ramp, i), b = lab_at(out, i);
                check(std::abs(b[1]) < 1e-4F && std::abs(b[2]) < 1e-4F, std::string(k) + " keeps neutrals neutral");
                check(std::abs(a[0] - b[0]) < 1e-4F, std::string(k) + " keeps neutral L");
            }
        }
    }
    std::cout << "test_neutrals_untouched passed\n";
}

void test_color_direction() {
    const auto in = patch(0.6F, 0.3F, 0.1F);
    const auto lab = lab_at(in, 0);
    const float c0 = std::hypot(lab[1], lab[2]);
    dfee::DevelopScanParams dense; dense.color = 1.0F;
    dfee::DevelopScanParams muted; muted.color = -1.0F;
    const auto d = lab_at(dfee::apply_develop_scan(in, dense, {}, nullptr), 0);
    const auto m = lab_at(dfee::apply_develop_scan(in, muted, {}, nullptr), 0);
    check(std::hypot(d[1], d[2]) >= c0 * 1.15F, "dense raises chroma");
    check(d[0] < lab[0] - 1e-3F, "dense colour darkens");
    check(std::hypot(m[1], m[2]) <= c0 * 0.85F, "muted lowers chroma");
    std::cout << "test_color_direction passed\n";
}

void test_palette_direction_and_bound() {
    const auto in = patch(0.6F, 0.3F, 0.1F);
    const auto proxy = proxy_for(in);
    const float h0 = hue_deg(lab_at(in, 0));
    dfee::DevelopScanParams golden; golden.palette = -1.0F;
    dfee::DevelopScanParams cool; cool.palette = 1.0F;
    const float hg = hue_deg(lab_at(dfee::apply_develop_scan(in, golden, {}, &proxy), 0));
    const float hc = hue_deg(lab_at(dfee::apply_develop_scan(in, cool, {}, &proxy), 0));
    check(hg - h0 >= 8.0F && hg - h0 <= 18.0F, "golden turns orange toward yellow (" + std::to_string(hg - h0) + ")");
    check(hc < h0 - 8.0F, "cool turns orange toward pink (" + std::to_string(hc - h0) + ")");
    dfee::Image ring(36, 1, 3);
    for (int i = 0; i < 36; ++i) {
        const float t = static_cast<float>(i) * 10.0F * std::numbers::pi_v<float> / 180.0F;
        const auto rgb = rgb_of_lab(0.65F, 0.08F * std::cos(t), 0.08F * std::sin(t));
        for (int c = 0; c < 3; ++c) ring.pixels[i * 3 + c] = rgb[c];
    }
    const auto ring_proxy = proxy_for(ring);
    for (float v : {-1.0F, 1.0F}) {
        dfee::DevelopScanParams p; p.palette = v;
        const auto out = dfee::apply_develop_scan(ring, p, {}, &ring_proxy);
        for (int i = 0; i < 36; ++i) {
            float dh = hue_deg(lab_at(out, i)) - hue_deg(lab_at(ring, i));
            if (dh > 180.0F) dh -= 360.0F;
            if (dh < -180.0F) dh += 360.0F;
            check(std::abs(dh) <= 18.0F, "palette shift stays within 18 degrees (" + std::to_string(dh) + ")");
        }
    }
    std::cout << "test_palette_direction_and_bound passed\n";
}

// Beyond hue: cool deepens and enriches blues, golden makes yellow-greens lusher.
void test_palette_blue_depth_and_lush_greens() {
    const auto run = [](const std::array<float, 3>& rgb, float palette) {
        const auto in = patch(rgb[0], rgb[1], rgb[2]);
        const auto proxy = proxy_for(in);
        dfee::DevelopScanParams p; p.palette = palette;
        return lab_at(dfee::apply_develop_scan(in, p, {}, &proxy), 0);
    };
    const auto chroma = [](const std::array<float, 3>& lab) { return std::hypot(lab[1], lab[2]); };
    const auto blue = rgb_of_lab(0.55F, -0.03F, -0.12F);
    const auto blue_cool = run(blue, 1.0F), blue_golden = run(blue, -1.0F);
    check(blue_cool[0] < blue_golden[0] - 0.01F, "cool blues are deeper (" + std::to_string(blue_cool[0]) + " vs " +
          std::to_string(blue_golden[0]) + ")");
    check(std::hypot(blue_cool[1], blue_cool[2]) > chroma(blue_golden) * 1.08F, "cool blues are richer");
    const auto green = rgb_of_lab(0.70F, -0.06F, 0.10F);
    check(chroma(run(green, -1.0F)) > chroma(run(green, 1.0F)) * 1.08F, "golden yellow-greens are lusher");
    std::cout << "test_palette_blue_depth_and_lush_greens passed\n";
}

void test_balance_uniform() {
    dfee::Image in(2, 1, 3);
    const float px[6] = {0.6F, 0.3F, 0.1F, 0.1F, 0.25F, 0.5F};
    for (int i = 0; i < 6; ++i) in.pixels[i] = px[i];
    dfee::DevelopScanParams p; p.balance_warmth = 0.5F; p.balance_tint = -0.3F;
    const auto out = dfee::apply_develop_scan(in, p, {}, nullptr);
    for (int i = 0; i < 2; ++i) {
        const auto a = lab_at(in, i), b = lab_at(out, i);
        check(std::abs((b[1] - a[1]) - -0.009F) < 1e-4F, "balance tint is a uniform a offset");
        check(std::abs((b[2] - a[2]) - 0.015F) < 1e-4F, "balance warmth is a uniform b offset");
    }
    std::cout << "test_balance_uniform passed\n";
}

void test_monochrome_ignores_colour() {
    const auto in = filled(6, 4, {0.6F, 0.3F, 0.1F, 0.2F, 0.2F, 0.2F, 0.05F, 0.4F, 0.7F});
    const auto proxy = proxy_for(in);
    dfee::ScanBaseline base; base.balance_a = 0.01F; base.balance_b = -0.01F;
    dfee::DevelopScanParams tone; tone.monochrome = true; tone.punch = 0.5F; tone.auto_scan = true;
    dfee::DevelopScanParams all = tone;
    all.color = 1.0F; all.palette = 1.0F; all.balance_warmth = 0.5F; all.balance_tint = 0.5F;
    const auto a = dfee::apply_develop_scan(in, tone, base, &proxy);
    const auto b = dfee::apply_develop_scan(in, all, base, &proxy);
    check(a.pixels == b.pixels, "monochrome ignores colour, palette and balance");
    std::cout << "test_monochrome_ignores_colour passed\n";
}

void test_fade_tint_resolution() {
    using dfee::FadeColor; using dfee::StockType;
    const std::optional<std::array<float, 2>> none;
    const auto eq = [](std::array<float, 2> v, float a, float b) { return std::abs(v[0] - a) < 1e-7F && std::abs(v[1] - b) < 1e-7F; };
    check(eq(dfee::resolve_fade_tint(FadeColor::Stock, StockType::ColorNegative, none), 0.012F, 0.030F), "negative base is warm orange");
    check(eq(dfee::resolve_fade_tint(FadeColor::Stock, StockType::ColorReversal, none), -0.004F, -0.012F), "reversal base is neutral-cool");
    check(eq(dfee::resolve_fade_tint(FadeColor::Stock, StockType::Monochrome, none), 0.0F, 0.0F), "monochrome base is neutral");
    check(eq(dfee::resolve_fade_tint(FadeColor::Warm, StockType::Monochrome, none), 0.0F, 0.0F), "monochrome is always neutral");
    check(eq(dfee::resolve_fade_tint(FadeColor::Neutral, StockType::ColorNegative, none), 0.0F, 0.0F), "neutral");
    check(eq(dfee::resolve_fade_tint(FadeColor::Warm, StockType::ColorNegative, none), 0.010F, 0.030F), "warm");
    check(eq(dfee::resolve_fade_tint(FadeColor::Cool, StockType::ColorNegative, none), -0.006F, -0.024F), "cool");
    const std::optional<std::array<float, 2>> over{{0.01F, 0.02F}};
    check(eq(dfee::resolve_fade_tint(FadeColor::Stock, StockType::ColorNegative, over), 0.01F, 0.02F), "stock override");
    check(eq(dfee::resolve_fade_tint(FadeColor::Cool, StockType::ColorNegative, over), -0.006F, -0.024F), "override only replaces Stock");
    std::cout << "test_fade_tint_resolution passed\n";
}

void test_extreme_inputs_stay_finite() {
    const auto in = filled(9, 7, {-0.05F, 0.0F, 0.02F, 0.18F, 0.5F, 1.0F, 1.8F, 4.0F, 0.33F, 2.5F, -0.01F});
    const auto ramp = grey_ramp(200, 1.73F);   // OKLab L up to ~1.2
    for (float s : {-1.0F, 1.0F}) {
        dfee::DevelopScanParams p;
        p.punch = p.highlights = p.shadows = p.color = p.palette = p.balance_warmth = p.balance_tint = s;
        p.fade = 1.0F; p.fade_tint_ab = {0.012F, 0.030F};
        dfee::ScanBaseline base; base.black_l = 0.03F; base.white_l = 0.95F;
        const auto pi = proxy_for(in);
        for (float v : dfee::apply_develop_scan(in, p, base, &pi).pixels) check(std::isfinite(v), "output stays finite");
        const auto pr = proxy_for(ramp);
        const auto out = dfee::apply_develop_scan(ramp, p, base, &pr);
        float prev = -1.0F;
        for (int i = 0; i < 200; ++i) {
            const float L = lab_at(out, i)[0];
            check(std::isfinite(L) && L >= prev - 1e-5F, "ramp keeps its order at extremes");
            prev = L;
        }
    }
    std::cout << "test_extreme_inputs_stay_finite passed\n";
}

// --- Task 3: Auto scan baseline ------------------------------------------------------

dfee::Image lab_image(int w, int h, const std::function<std::array<float, 3>(int, int)>& lab) {
    dfee::Image img(w, h, 3);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto v = lab(x, y);
            const auto rgb = rgb_of_lab(v[0], v[1], v[2]);
            for (int c = 0; c < 3; ++c) img.pixels[(static_cast<std::size_t>(y) * w + x) * 3 + c] = rgb[c];
        }
    return img;
}

dfee::DevelopScanParams auto_on() { dfee::DevelopScanParams p; p.auto_scan = true; return p; }

void test_baseline_off_is_identity() {
    const auto img = lab_image(8, 8, [](int x, int) { return std::array<float, 3>{0.1F + 0.05F * x, 0.02F, 0.0F}; });
    const auto b = dfee::estimate_scan_baseline(img, dfee::DevelopScanParams{});
    check(b.black_l == 0.0F && b.white_l == 1.0F && b.balance_a == 0.0F && b.balance_b == 0.0F, "off is identity");
    std::cout << "test_baseline_off_is_identity passed\n";
}

void test_baseline_levels_partial() {
    const auto img = lab_image(701, 3, [](int x, int) { return std::array<float, 3>{0.10F + 0.001F * x, 0.0F, 0.0F}; });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(std::abs(b.black_l - 0.035F) < 0.005F, "black point moves 35% toward the darkest tone (" + std::to_string(b.black_l) + ")");
    check(std::abs(b.white_l - 0.9475F) < 0.005F, "white point moves 35%, capped (" + std::to_string(b.white_l) + ")");
    std::cout << "test_baseline_levels_partial passed\n";
}

// Black point / White point: slider offsets on Auto scan's levels. 100 = 0.06 L. The
// applied level stays within the film's own black and white (never lifts black).
void test_baseline_manual_levels_without_auto() {
    const auto img = lab_image(701, 3, [](int x, int) { return std::array<float, 3>{0.10F + 0.001F * x, 0.0F, 0.0F}; });
    dfee::DevelopScanParams p;
    p.black = 0.5F;
    p.white = 0.5F;
    check(!dfee::develop_scan_is_identity(p), "a black or white point is not the identity");
    const auto b = dfee::estimate_scan_baseline(img, p);
    check(std::abs(b.black_l - 0.03F) < 1e-5F, "Black point 50 without Auto is 0.03 L (" + std::to_string(b.black_l) + ")");
    check(std::abs(b.white_l - 0.97F) < 1e-5F, "White point 50 without Auto is 0.97 L (" + std::to_string(b.white_l) + ")");
    check(b.auto_black_l == 0.0F && b.auto_white_l == 1.0F, "no Auto levels without Auto scan");
    p.black = -0.5F;
    p.white = -0.5F;
    const auto floor = dfee::estimate_scan_baseline(img, p);
    check(floor.black_l == 0.0F && floor.white_l == 1.0F, "levels never pass the film's own black and white");
    std::cout << "test_baseline_manual_levels_without_auto passed\n";
}

void test_baseline_manual_levels_offset_auto() {
    const auto img = lab_image(701, 3, [](int x, int) { return std::array<float, 3>{0.10F + 0.001F * x, 0.0F, 0.0F}; });
    const auto a = dfee::estimate_scan_baseline(img, auto_on());
    check(a.auto_black_l == a.black_l && a.auto_white_l == a.white_l, "Auto alone applies its own levels");
    auto p = auto_on();
    p.black = 0.2F;
    p.white = 1.0F;
    const auto b = dfee::estimate_scan_baseline(img, p);
    check(std::abs(b.black_l - (a.black_l + 0.012F)) < 1e-5F, "Black point +20 deepens Auto's black by 0.012 L");
    check(std::abs(b.white_l - 0.94F) < 1e-5F, "White point is capped at 100 (0.94 L)");
    check(b.auto_black_l == a.auto_black_l && b.auto_white_l == a.auto_white_l, "offsets do not move Auto's levels");
    p.black = -1.0F;
    check(dfee::estimate_scan_baseline(img, p).black_l == 0.0F, "pulling below Auto stops at the film's black");
    std::cout << "test_baseline_manual_levels_offset_auto passed\n";
}

void test_baseline_balance() {
    const auto img = lab_image(32, 32, [](int, int) { return std::array<float, 3>{0.55F, 0.01F, 0.0F}; });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(std::abs(b.balance_a - 0.01F) < 0.002F && std::abs(b.balance_b) < 0.002F, "grey balance measures the cast");
    auto p = auto_on(); p.light_cast_ab = {0.01F, 0.0F};
    const auto kept = dfee::estimate_scan_baseline(img, p);
    check(std::abs(kept.balance_a) < 0.002F, "the Light character cast survives Auto scan");
    std::cout << "test_baseline_balance passed\n";
}

void test_baseline_balance_clamped() {
    const auto img = lab_image(32, 32, [](int, int) { return std::array<float, 3>{0.5F, 0.0F, 0.025F}; });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(std::abs(b.balance_b - 0.012F) < 1e-6F, "grey balance is capped at 0.012");
    std::cout << "test_baseline_balance_clamped passed\n";
}

// Negative-scan design phase 1 (2026-12-06-negative-scan-separation-design.md, section 4).
void test_balance_ignores_pale_sky() {
    // Half true grey, half pale blue sky that is under the old 0.03 neutral chroma limit.
    const auto img = lab_image(32, 32, [](int x, int) {
        return x < 16 ? std::array<float, 3>{0.55F, 0.0F, 0.0F} : std::array<float, 3>{0.62F, -0.008F, -0.025F};
    });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(std::abs(b.balance_a) < 0.002F && std::abs(b.balance_b) < 0.002F,
          "pale sky is not mistaken for a cast (" + std::to_string(b.balance_a) + ", " + std::to_string(b.balance_b) + ")");
    std::cout << "test_balance_ignores_pale_sky passed\n";
}

void test_balance_robust_to_tinted_neutrals() {
    // Most neutrals carry a small cast; a fifth are warm-tinted surfaces still under 0.03.
    const auto img = lab_image(40, 40, [](int x, int) {
        return x < 32 ? std::array<float, 3>{0.55F, 0.006F, 0.0F} : std::array<float, 3>{0.55F, 0.025F, 0.010F};
    });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(std::abs(b.balance_a - 0.006F) < 0.001F && std::abs(b.balance_b) < 0.001F,
          "tinted surfaces do not drag the balance (" + std::to_string(b.balance_a) + ", " + std::to_string(b.balance_b) + ")");
    std::cout << "test_balance_robust_to_tinted_neutrals passed\n";
}

void test_balance_measured_on_scene_keeps_stock_cast() {
    // The scene carries a camera cast; the film adds the stock's own warm neutral on top.
    const auto scene = lab_image(32, 32, [](int, int) { return std::array<float, 3>{0.55F, 0.008F, 0.0F}; });
    const auto film = lab_image(32, 32, [](int, int) { return std::array<float, 3>{0.57F, 0.008F, 0.010F}; });
    const auto measured = dfee::estimate_scan_balance(scene, auto_on());
    const auto b = dfee::estimate_scan_baseline(film, auto_on(), measured);
    check(std::abs(b.balance_a - 0.008F) < 0.001F, "the camera cast is removed");
    check(std::abs(b.balance_b) < 0.001F, "the stock's own warm neutral survives Auto scan");
    std::cout << "test_balance_measured_on_scene_keeps_stock_cast passed\n";
}

void test_parallel_balance_matches_serial() {
    const char* original = std::getenv("DFEE_RESEARCH_PARALLEL_SCAN_BALANCE");
    const std::optional<std::string> saved = original ? std::optional<std::string>(original) : std::nullopt;
    const auto set_flag = [](const char* value) {
#ifdef _WIN32
        _putenv_s("DFEE_RESEARCH_PARALLEL_SCAN_BALANCE", value);
#else
        if (*value) setenv("DFEE_RESEARCH_PARALLEL_SCAN_BALANCE", value, 1);
        else unsetenv("DFEE_RESEARCH_PARALLEL_SCAN_BALANCE");
#endif
    };
    for (const auto& img : {
             filled(128, 128, {0.18F, 0.2F, 0.21F, 0.0F, 0.0F, 0.0F, 1.0F, 0.05F, 0.02F}),
             filled(128, 128, {1.0F, 0.0F, 0.0F}),
             filled(1025, 1025, {0.18F, 0.2F, 0.21F})}) {
        set_flag("0");
        const auto serial = dfee::estimate_scan_balance(img, auto_on());
        set_flag("1");
        const auto parallel = dfee::estimate_scan_balance(img, auto_on());
        check(serial == parallel, "parallel balance and large-image fallback match serial");
    }
    set_flag(saved ? saved->c_str() : "");
}

void test_baseline_balance_needs_neutrals() {
    const auto img = lab_image(32, 32, [](int x, int) {
        const float t = 0.2F * static_cast<float>(x);
        return std::array<float, 3>{0.6F, 0.1F * std::cos(t), 0.1F * std::sin(t)};
    });
    const auto b = dfee::estimate_scan_baseline(img, auto_on());
    check(b.balance_a == 0.0F && b.balance_b == 0.0F, "no neutrals, no balance");
    auto mono = auto_on(); mono.monochrome = true;
    const auto grey = lab_image(16, 16, [](int, int) { return std::array<float, 3>{0.55F, 0.01F, 0.0F}; });
    const auto m = dfee::estimate_scan_baseline(grey, mono);
    check(m.balance_a == 0.0F && m.balance_b == 0.0F, "monochrome has no balance");
    std::cout << "test_baseline_balance_needs_neutrals passed\n";
}

void test_baseline_flat_frame_safe() {
    for (float L : {0.0F, 0.5F, 1.0F}) {
        const auto img = lab_image(16, 16, [L](int, int) { return std::array<float, 3>{L, 0.0F, 0.0F}; });
        const auto p = auto_on();
        const auto b = dfee::estimate_scan_baseline(img, p);
        check(b.white_l - b.black_l >= 0.5F, "flat frame keeps a usable range");
        for (float v : dfee::apply_develop_scan(img, p, b, nullptr).pixels) check(std::isfinite(v), "flat frame output is finite");
    }
    std::cout << "test_baseline_flat_frame_safe passed\n";
}

void test_baseline_scale_stable() {
    const auto big = lab_image(400, 300, [](int x, int y) {
        float L = 0.08F + 0.8F * static_cast<float>(x) / 399.0F;
        float a = 0.004F, b = -0.006F;
        if (y > 200 && x < 150) { a = 0.09F; b = 0.05F; }        // a saturated patch
        if (y < 60 && x > 300) { L = 0.92F; }
        return std::array<float, 3>{L, a, b};
    });
    dfee::Image small(100, 75, 3);
    for (int y = 0; y < 75; ++y)
        for (int x = 0; x < 100; ++x)
            for (int c = 0; c < 3; ++c) {
                float sum = 0.0F;
                for (int dy = 0; dy < 4; ++dy)
                    for (int dx = 0; dx < 4; ++dx)
                        sum += big.pixels[((static_cast<std::size_t>(y) * 4 + dy) * 400 + x * 4 + dx) * 3 + c];
                small.pixels[(static_cast<std::size_t>(y) * 100 + x) * 3 + c] = sum / 16.0F;
            }
    const auto a = dfee::estimate_scan_baseline(big, auto_on());
    const auto b = dfee::estimate_scan_baseline(small, auto_on());
    check(std::abs(a.black_l - b.black_l) < 0.005F && std::abs(a.white_l - b.white_l) < 0.005F, "levels are scale-stable");
    check(std::abs(a.balance_a - b.balance_a) < 0.005F && std::abs(a.balance_b - b.balance_b) < 0.005F, "balance is scale-stable");
    std::cout << "test_baseline_scale_stable passed\n";
}
}  // namespace

// --- Film behaviour of the tone controls and Color (2026-12-04 redesign) -------------

dfee::Image lab_patch(float L, float a, float b) {
    const auto rgb = rgb_of_lab(L, a, b);
    return patch(rgb[0], rgb[1], rgb[2]);
}

float chroma_of(const std::array<float, 3>& lab) { return std::hypot(lab[1], lab[2]); }

void test_muted_color_lightens() {
    const auto in = patch(0.6F, 0.3F, 0.1F);
    const auto lab = lab_at(in, 0);
    dfee::DevelopScanParams muted; muted.color = -1.0F;
    const auto m = lab_at(dfee::apply_develop_scan(in, muted, {}, nullptr), 0);
    check(m[0] > lab[0] + 1e-3F, "muted colour lightens like thinner dye");
    check(m[0] <= 1.0F, "muted colour never passes white");
    std::cout << "test_muted_color_lightens passed\n";
}

void test_contrast_color_follows_slope() {
    dfee::DevelopScanParams hard; hard.punch = 1.0F;
    const auto mid = lab_patch(0.56F, 0.05F, 0.04F);
    const auto deep = lab_patch(0.15F, 0.03F, 0.02F);
    const float c_mid = chroma_of(lab_at(mid, 0)), c_deep = chroma_of(lab_at(deep, 0));
    const float c_mid2 = chroma_of(lab_at(dfee::apply_develop_scan(mid, hard, {}, nullptr), 0));
    const float c_deep2 = chroma_of(lab_at(dfee::apply_develop_scan(deep, hard, {}, nullptr), 0));
    check(c_mid2 >= c_mid * 1.18F, "harder grade enriches steepened mids (" + std::to_string(c_mid2 / c_mid) + ")");
    check(c_mid2 <= c_mid * 1.21F, "contrast colour gain is bounded");
    check(c_deep2 < c_deep, "harder grade thins compressed shadows (" + std::to_string(c_deep2 / c_deep) + ")");
    std::cout << "test_contrast_color_follows_slope passed\n";
}

void test_highlights_color_follows_dye() {
    const auto in = lab_patch(0.85F, 0.02F, 0.035F);
    const float c0 = chroma_of(lab_at(in, 0));
    dfee::DevelopScanParams open; open.highlights = 1.0F;
    dfee::DevelopScanParams held; held.highlights = -1.0F;
    const float co = chroma_of(lab_at(dfee::apply_develop_scan(in, open, {}, nullptr), 0));
    const float ch = chroma_of(lab_at(dfee::apply_develop_scan(in, held, {}, nullptr), 0));
    check(co < c0 * 0.95F, "open highlights thin toward white (" + std::to_string(co / c0) + ")");
    check(ch > c0 * 1.01F && ch <= c0 * 1.151F, "held highlights regain a little density (" + std::to_string(ch / c0) + ")");
    std::cout << "test_highlights_color_follows_dye passed\n";
}

void test_shadows_color_behaviour() {
    const auto in = lab_patch(0.30F, 0.04F, 0.045F);
    const auto lab = lab_at(in, 0);
    const float c0 = chroma_of(lab);
    dfee::DevelopScanParams deepen; deepen.shadows = -1.0F;
    dfee::DevelopScanParams opened; opened.shadows = 1.0F;
    const auto d = lab_at(dfee::apply_develop_scan(in, deepen, {}, nullptr), 0);
    const auto o = lab_at(dfee::apply_develop_scan(in, opened, {}, nullptr), 0);
    const float purity0 = c0 / lab[0], purity_d = chroma_of(d) / d[0];
    check(std::abs(purity_d / purity0 - 1.0F) < 0.03F, "deepened shadows keep their purity (" + std::to_string(purity_d / purity0) + ")");
    const float rl = o[0] / lab[0], rc = chroma_of(o) / c0;
    check(rc > 1.0F && rc < rl, "opened shadow colour grows slower than its tone (L x" + std::to_string(rl) +
          ", C x" + std::to_string(rc) + ")");
    std::cout << "test_shadows_color_behaviour passed\n";
}

void test_tone_controls_keep_neutrals_neutral() {
    const auto ramp = grey_ramp(64, 1.0F);
    for (const char* k : {"punch", "highlights", "shadows"}) {
        for (float v : {-1.0F, 1.0F}) {
            dfee::DevelopScanParams p;
            (std::string(k) == "punch" ? p.punch : std::string(k) == "highlights" ? p.highlights : p.shadows) = v;
            const auto out = dfee::apply_develop_scan(ramp, p, {}, nullptr);
            for (int i = 0; i < 64; ++i) {
                const auto b = lab_at(out, i);
                check(std::abs(b[1]) < 1e-4F && std::abs(b[2]) < 1e-4F, std::string(k) + " keeps neutrals neutral");
            }
            check(lab_at(out, 0)[0] < 1e-4F, std::string(k) + " keeps black");
        }
    }
    std::cout << "test_tone_controls_keep_neutrals_neutral passed\n";
}

int main() {
    try {
        test_identity_is_exact();
        test_tone_black_and_white_held();
        test_tone_monotonic();
        test_punch_direction();
        test_highlights_direction();
        test_shadows_is_shared_toe();
        test_fade_is_the_only_haze();
        test_neutrals_untouched();
        test_color_direction();
        test_muted_color_lightens();
        test_contrast_color_follows_slope();
        test_highlights_color_follows_dye();
        test_shadows_color_behaviour();
        test_tone_controls_keep_neutrals_neutral();
        test_palette_direction_and_bound();
        test_palette_blue_depth_and_lush_greens();
        test_balance_uniform();
        test_monochrome_ignores_colour();
        test_fade_tint_resolution();
        test_extreme_inputs_stay_finite();
        test_baseline_off_is_identity();
        test_baseline_levels_partial();
        test_baseline_manual_levels_without_auto();
        test_baseline_manual_levels_offset_auto();
        test_baseline_balance();
        test_baseline_balance_clamped();
        test_balance_ignores_pale_sky();
        test_balance_robust_to_tinted_neutrals();
        test_balance_measured_on_scene_keeps_stock_cast();
        test_parallel_balance_matches_serial();
        test_baseline_balance_needs_neutrals();
        test_baseline_flat_frame_safe();
        test_baseline_scale_stable();
        std::cout << "dfee_develop_scan_tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "dfee_develop_scan_tests exception: " << e.what() << '\n';
        return 1;
    }
}
