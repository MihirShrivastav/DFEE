#include "dfee/analyzer.hpp"
#include <chrono>
#include <cstring>
#include "dfee/bias.hpp"
#include "dfee/bridge_utils.hpp"
#include "dfee/cancel.hpp"
#include "dfee/characteristic_curve.hpp"
#include "dfee/color_spaces.hpp"
#include "dfee/curve_mapping.hpp"
#include "dfee/image.hpp"
#include "dfee/light_character.hpp"
#include "dfee/develop_scan.hpp"
#include "dfee/print_density.hpp"
#include "dfee/reversal_density.hpp"
#include "dfee/bw_negative_density.hpp"
#include "dfee/profile.hpp"
#include "dfee/raw_decode.hpp"
#include "dfee/raw_development.hpp"
#include "dfee/renderer.hpp"
#include "dfee/geometry_map.hpp"
#include "dfee/spots.hpp"
#include "dfee/session.hpp"
#include "dfee/solver.hpp"
#include "dfee/tone_controls.hpp"
#include "dfee/color_grading.hpp"
#include "dfee/version.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdlib>
#if defined(_WIN32) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <set>
#include "dfee/parallel.hpp"

#if DFEE_HAS_OPENCV
#include "dfee/film_character.hpp"
#include "dfee/film_spill.hpp"
#include "dfee/color_spaces.hpp"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#endif

namespace {

void require_close(const float actual, const float expected, const float tolerance) {
    assert(std::fabs(actual - expected) <= tolerance);
}

// Throwing check: unlike assert/require_close it is active in Release builds.
void check(const bool condition, const std::string& what) {
    if (!condition) throw std::runtime_error("check failed: " + what);
}

float channel_stddev_gamma(const dfee::Image& rgb, const int channel) {
    double sum = 0.0;
    double sum_sq = 0.0;
    const std::size_t count = rgb.pixel_count();
    for (std::size_t i = 0; i < count; ++i) {
        const float gamma = std::pow(dfee::clamp01(rgb.pixels[i * 3 + static_cast<std::size_t>(channel)]), 1.0F / 2.2F);
        sum += gamma;
        sum_sq += gamma * gamma;
    }
    const double mean = sum / static_cast<double>(count);
    return static_cast<float>(std::sqrt(std::max(0.0, sum_sq / static_cast<double>(count) - mean * mean)));
}

float gamma_luminance_stddev(const dfee::Image& rgb) {
    double sum = 0.0;
    double sum_sq = 0.0;
    const std::size_t count = rgb.pixel_count();
    for (std::size_t i = 0; i < count; ++i) {
        const float r = std::pow(dfee::clamp01(rgb.pixels[i * 3 + 0]), 1.0F / 2.2F);
        const float g = std::pow(dfee::clamp01(rgb.pixels[i * 3 + 1]), 1.0F / 2.2F);
        const float b = std::pow(dfee::clamp01(rgb.pixels[i * 3 + 2]), 1.0F / 2.2F);
        const float y = 0.2126F * r + 0.7152F * g + 0.0722F * b;
        sum += y;
        sum_sq += y * y;
    }
    const double mean = sum / static_cast<double>(count);
    return static_cast<float>(std::sqrt(std::max(0.0, sum_sq / static_cast<double>(count) - mean * mean)));
}

void test_oklab_roundtrip() {
    dfee::Image rgb(1, 1, 3);
    rgb.pixels = {0.42F, 0.18F, 0.72F};
    const dfee::Image roundtrip = dfee::oklab_to_rgb(dfee::rgb_to_oklab(rgb));
    require_close(roundtrip.pixels[0], rgb.pixels[0], 1.0e-4F);
    require_close(roundtrip.pixels[1], rgb.pixels[1], 1.0e-4F);
    require_close(roundtrip.pixels[2], rgb.pixels[2], 1.0e-4F);
}

// ---- Film spill (bloom) stage tests: spec docs/superpowers/specs/2026-12-07-film-bloom-design.md ----
// Synthetic float linear scenes, 1500x1000 (short edge 1000), background 0.02, mid-grey 0.18.
// spill_log_display is a stand-in log film curve (+0.12 per stop) so the tests measure the
// shape of the spill, not a stock.
constexpr int kSpillW = 1500;
constexpr int kSpillH = 1000;
constexpr float kSpillBg = 0.02F;

dfee::Image spill_canvas(const int w = kSpillW, const int h = kSpillH, const float bg = kSpillBg) {
    dfee::Image img(w, h, 3);
    std::fill(img.pixels.begin(), img.pixels.end(), bg);
    return img;
}

void spill_fill(dfee::Image& img, const int x0, const int y0, const int x1, const int y1,
                const float r, const float g, const float b) {
    for (int y = std::max(0, y0); y < std::min(img.height, y1); ++y)
        for (int x = std::max(0, x0); x < std::min(img.width, x1); ++x) {
            img.at(x, y, 0) = r; img.at(x, y, 1) = g; img.at(x, y, 2) = b;
        }
}

float spill_log_display(const float e) {
    return std::clamp(0.5F + 0.12F * std::log2(std::max(e, 1.0e-6F) / 0.18F), 0.0F, 1.0F);
}

float spill_lum(const dfee::Image& img, const int x, const int y) {
    return 0.2126F * img.at(x, y, 0) + 0.7152F * img.at(x, y, 1) + 0.0722F * img.at(x, y, 2);
}

// Least-squares slope and R^2 of ln(excess) over the row's distances [d0, d1] (px from edge_x).
struct SpillFit { double slope; double r2; };
SpillFit spill_log_fit(const std::vector<double>& excess, const int d0, const int d1) {
    double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (int d = d0; d <= d1; ++d) {
        if (excess[static_cast<std::size_t>(d)] <= 0.0) continue;
        const double x = d, y = std::log(excess[static_cast<std::size_t>(d)]);
        n += 1; sx += x; sy += y; sxx += x * x; sxy += x * y; syy += y * y;
    }
    const double cov = sxy - sx * sy / n, vx = sxx - sx * sx / n, vy = syy - sy * sy / n;
    return {cov / vx, vy > 0 ? cov * cov / (vx * vy) : 1.0};
}

// Shape metric shared with the discriminator test: |slope_far| / |slope_near| of ln(excess).
// An exponential tail gives <= 1 (flat or flattening); a Gaussian shoulder steepens (> 1.2).
struct SpillShape { double ratio; double r2_near; double r2_far; };
SpillShape spill_shape(const std::vector<double>& excess, const int near0, const int split, const int far1) {
    const SpillFit a = spill_log_fit(excess, near0, split);
    const SpillFit b = spill_log_fit(excess, split, far1);
    return {std::fabs(b.slope) / std::fabs(a.slope), a.r2, b.r2};
}

dfee::Image spill_energy_canvas() {
    auto in = spill_canvas();
    spill_fill(in, 100, 100, 300, 250, 0.18F * 32, 0.18F * 20, 0.18F * 8);
    spill_fill(in, 900, 600, 930, 640, 0.18F * 4, 0.18F * 16, 0.18F * 64);
    spill_fill(in, 500, 300, 1400, 360, 0.18F, 0.18F, 0.18F);
    return in;
}

// Largest per-channel |sum(out) - sum(in)| / sum(in): the energy metric (spec acceptance 1).
double spill_energy_error(const dfee::Image& in, const dfee::Image& out) {
    double worst = 0;
    for (int c = 0; c < 3; ++c) {
        double si = 0, so = 0;
        for (std::size_t i = 0; i < in.pixel_count(); ++i) { si += in.pixels[i * 3 + c]; so += out.pixels[i * 3 + c]; }
        worst = std::max(worst, std::fabs(so - si) / si);
    }
    return worst;
}

void test_film_spill_energy() {
    const auto in = spill_energy_canvas();
    for (const float glow : {50.0F, 100.0F}) {
        const double err = spill_energy_error(in, dfee::apply_film_spill(in, dfee::film_spill_params(glow)));
        check(err <= 0.005, "film spill conserves mean exposure, glow " + std::to_string(glow) + ": " + std::to_string(err));
    }
}

void test_film_spill_grows_with_exposure() {
    const float bg_l = spill_log_display(kSpillBg);
    int last = -1;
    for (const int ev : {1, 3, 5}) {
        auto in = spill_canvas();
        const float v = 0.18F * static_cast<float>(1 << ev);
        spill_fill(in, 0, 0, 750, kSpillH, v, v, v);
        const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(50.0F));
        int d = 0;
        while (750 + d < kSpillW && spill_log_display(spill_lum(out, 750 + d, 500)) > bg_l + 0.03F) ++d;
        check(d > last, "film spill distance grows with exposure: EV " + std::to_string(ev) + " d=" + std::to_string(d) +
              " prev=" + std::to_string(last));
        last = d;
    }
}

void test_film_spill_far_black() {
    auto in = spill_canvas();
    const float v = 0.18F * 32;
    spill_fill(in, 740, 490, 760, 510, v, v, v);   // 2% of the short edge
    const float bg_l = spill_log_display(kSpillBg);
    for (const auto& [glow, limit] : {std::pair{50.0F, 0.01F}, std::pair{100.0F, 0.03F}}) {
        const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(glow));
        const float dl = spill_log_display(spill_lum(out, 810, 500)) - bg_l;   // 5% of short edge from the edge
        check(dl <= limit, "film spill keeps far black, glow " + std::to_string(glow) + " dL=" + std::to_string(dl));
    }
}

void test_film_spill_keeps_hue() {
    const std::array<std::array<float, 3>, 2> sources{{{0.18F * 8, 0.02F, 0.02F}, {0.02F, 0.02F, 0.18F * 8}}};
    for (const auto& src : sources) {
        auto in = spill_canvas();
        spill_fill(in, 730, 480, 770, 520, src[0], src[1], src[2]);
        const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(50.0F));
        std::array<float, 3> ex{};
        for (int c = 0; c < 3; ++c) ex[c] = out.at(780, 500, c) - in.at(780, 500, c);
        const int dom = src[0] > src[2] ? 0 : 2;
        check(ex[dom] > ex[1] && ex[dom] > ex[2 - dom], "film spill excess keeps the source's dominant channel");
        // Reference: the background plus a scaled copy of the source (a colour-faithful spill of the
        // same strength). Comparing against the raw source would count OKLab's own hue bend when a
        // saturated colour is mixed with grey (18 deg for this blue), which no spill could avoid.
        const float k = ex[dom] / src[dom];
        dfee::Image pair(2, 1, 3);
        pair.pixels = {kSpillBg + k * src[0], kSpillBg + k * src[1], kSpillBg + k * src[2],
                       kSpillBg + ex[0], kSpillBg + ex[1], kSpillBg + ex[2]};
        const auto lab = dfee::rgb_to_oklab(pair);
        const double h_src = std::atan2(lab.at(0, 0, 2), lab.at(0, 0, 1));
        const double h_spill = std::atan2(lab.at(1, 0, 2), lab.at(1, 0, 1));
        double dh = std::fabs(h_src - h_spill) * 180.0 / std::numbers::pi;
        if (dh > 180.0) dh = 360.0 - dh;
        check(dh <= 15.0, "film spill hue within 15 deg of the source: " + std::to_string(dh));
    }
}

void test_film_spill_thin_bar() {
    auto in = spill_canvas();
    const float v = 0.18F * 16;
    spill_fill(in, 0, 0, 747, kSpillH, v, v, v);
    spill_fill(in, 752, 0, kSpillW, kSpillH, v, v, v);   // 5 px (0.5%) dark bar at 747..751
    const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(50.0F));
    const float centre = spill_log_display(spill_lum(out, 749, 500));
    check(centre < 0.35F, "film spill thin bar centre stays dark: " + std::to_string(centre));
    // Narrowing = the bar's dark core shrinks (display level within 0.10 of the background black);
    // with the centre check above this separates edge creep from uniform greying.
    const float core_l = spill_log_display(kSpillBg) + 0.10F;
    int width_in = 0, width_out = 0;
    for (int x = 730; x < 770; ++x) {
        width_in += spill_log_display(spill_lum(in, x, 500)) < core_l;
        width_out += spill_log_display(spill_lum(out, x, 500)) < core_l;
    }
    check(width_out < width_in, "film spill narrows a thin dark bar: " + std::to_string(width_out) + " vs " +
          std::to_string(width_in));
}

void test_film_spill_exponential_shape() {
    auto in = spill_canvas();
    const float v = 0.18F * 32;
    spill_fill(in, 0, 0, 750, kSpillH, v, v, v);
    const auto p = dfee::film_spill_params(50.0F);
    const auto out = dfee::apply_film_spill(in, p);
    std::vector<double> excess(750);
    for (int d = 0; d < 750; ++d) excess[static_cast<std::size_t>(d)] = spill_lum(out, 750 + d, 500) - kSpillBg;
    const int s = static_cast<int>(std::lround(p.short_scale * kSpillH));
    const int l = static_cast<int>(std::lround(p.long_scale * kSpillH));
    const auto shape = spill_shape(excess, 4 * s, l * 3 / 2, 3 * l);
    check(shape.ratio <= 1.2, "film spill tail is exponential, no Gaussian shoulder: ratio " + std::to_string(shape.ratio));
    check(shape.r2_near >= 0.98 && shape.r2_far >= 0.98, "film spill log profile is two straight segments: " +
          std::to_string(shape.r2_near) + ", " + std::to_string(shape.r2_far));
    auto panel = spill_canvas();
    spill_fill(panel, 450, 200, 1050, 800, v, v, v);
    const auto panel_out = dfee::apply_film_spill(panel, p);
    for (const auto& [x, y] : {std::pair{750, 500}, std::pair{501, 500}, std::pair{750, 251}}) {
        const float rel = std::fabs(spill_lum(panel_out, x, y) - v) / v;
        check(rel <= 0.005F, "film spill leaves a large panel's interior unchanged: " + std::to_string(rel));
    }
}

void test_film_spill_rejects_gaussian_glow() {
    // The suite must reject what it replaces. An additive display-space Gaussian glow fails the
    // energy test by construction; its edge profile, at the scale being compared, fails the
    // shape metric.
    const auto p = dfee::film_spill_params(50.0F);
    const int s = static_cast<int>(std::lround(p.short_scale * kSpillH));
    const int l = static_cast<int>(std::lround(p.long_scale * kSpillH));
    const double sigma = l;
    std::vector<double> excess(750);
    for (int d = 0; d < 750; ++d) excess[static_cast<std::size_t>(d)] = 0.5 * std::erfc(d / (sigma * std::numbers::sqrt2));
    const auto shape = spill_shape(excess, 4 * s, l * 3 / 2, 3 * l);
    check(shape.ratio > 1.2, "shape metric rejects a Gaussian glow: ratio " + std::to_string(shape.ratio));
    // Today's display Glow, rebuilt on the energy canvas: a thresholded highlight mask, blurred
    // by a wide Gaussian (short/5) and added. The energy metric must flag it.
    const auto in = spill_energy_canvas();
    cv::Mat mask(in.height, in.width, CV_32FC3);
    for (int y = 0; y < in.height; ++y)
        for (int x = 0; x < in.width; ++x)
            for (int c = 0; c < 3; ++c) mask.at<cv::Vec3f>(y, x)[c] = in.at(x, y, c) > 1.0F ? in.at(x, y, c) : 0.0F;
    cv::Mat blurred;
    cv::GaussianBlur(mask, blurred, cv::Size(0, 0), kSpillH / 5.0, kSpillH / 5.0, cv::BORDER_REFLECT);
    auto glowed = in;
    for (int y = 0; y < in.height; ++y)
        for (int x = 0; x < in.width; ++x)
            for (int c = 0; c < 3; ++c) glowed.at(x, y, c) += 0.3F * blurred.at<cv::Vec3f>(y, x)[c];
    const double err = spill_energy_error(in, glowed);
    check(err > 0.005, "energy metric rejects an additive display glow: " + std::to_string(err));
}

void test_film_spill_core_loss() {
    auto in = spill_canvas();
    const float v = 0.18F * 64;
    spill_fill(in, 749, 499, 752, 502, v, v, v);
    const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(100.0F));
    check(out.at(750, 500, 1) >= 0.55F * v, "film spill specular keeps >= 55% at max glow: " +
          std::to_string(out.at(750, 500, 1) / v));
}

void test_film_spill_small_and_mono() {
    for (const auto& [w, h] : {std::pair{8, 8}, std::pair{1, 300}, std::pair{2000, 3}}) {
        auto in = spill_canvas(w, h);
        spill_fill(in, 0, 0, std::max(1, w / 2), std::max(1, h / 2), 5.0F, 4.0F, 3.0F);
        const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(100.0F));
        check(out.width == w && out.height == h, "film spill keeps size on tiny frames");
        double si = 0, so = 0;
        for (std::size_t i = 0; i < in.value_count(); ++i) { si += in.pixels[i]; so += out.pixels[i]; }
        check(std::fabs(so - si) / si <= 0.005, "film spill conserves energy on tiny frames " + std::to_string(w) + "x" +
              std::to_string(h) + ": " + std::to_string(so / si));
    }
    dfee::Image mono(64, 64, 1);
    std::fill(mono.pixels.begin(), mono.pixels.end(), 0.5F);
    mono.pixels[100] = 9.0F;
    check(dfee::apply_film_spill(mono, dfee::film_spill_params(100.0F)).pixels == mono.pixels,
          "film spill returns non-RGB unchanged");
    auto in = spill_canvas(64, 48);
    spill_fill(in, 10, 10, 20, 20, 7.0F, 7.0F, 7.0F);
    check(dfee::apply_film_spill(in, dfee::film_spill_params(0.0F)).pixels == in.pixels, "film spill glow 0 is identity");
}

// Preview and export render the same frame at different sizes; the spill must be the same in
// frame units. Spill a 1500x1000 edge and its 3x area-downsample; compare the excess profiles
// beyond the short component (x >= 0.3% of the width past the edge) after binning the full one.
void test_film_spill_scale_invariant() {
    const float v = 0.18F * 32;
    auto big = spill_canvas(1500, 1000);
    spill_fill(big, 0, 0, 750, 1000, v, v, v);
    auto small = spill_canvas(500, 333);
    spill_fill(small, 0, 0, 250, 333, v, v, v);
    for (const float glow : {25.0F, 50.0F, 100.0F}) {
        const auto p = dfee::film_spill_params(glow);
        const auto ob = dfee::apply_film_spill(big, p);
        const auto os = dfee::apply_film_spill(small, p, 333);
        double sum_b = 0, sum_s = 0, diff = 0;
        for (int xs = 252; xs < 400; ++xs) {
            double eb = 0;
            for (int k = 0; k < 3; ++k) eb += spill_lum(ob, xs * 3 + k, 500) - kSpillBg;
            eb /= 3;
            const double es = spill_lum(os, xs, 166) - kSpillBg;
            sum_b += eb; sum_s += es; diff += std::fabs(eb - es);
        }
        check(std::fabs(sum_s / sum_b - 1.0) <= 0.10, "film spill is the same in frame units at 1/3 size, glow " +
              std::to_string(glow) + ": " + std::to_string(sum_s / sum_b));
    }
}

// Full-resolution frames run the wide components on deep proxies (about 1/120 at Glow 100 on
// 24 MP). The upsampling must not ring: a lamp's falloff on black, through the log display, must
// never rise. (Bilinear slope kinks were checked visually on full-res exports with shadows x4 and
// do not show; a slope-jump threshold cannot separate them from the kernel's own curvature.)
void test_film_spill_no_proxy_rings() {
    constexpr int W = 6000, H = 4000;
    auto in = spill_canvas(W, H);
    const float v = 0.18F * 256;
    spill_fill(in, 2980, 1980, 3020, 2020, v, v, v);
    const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(100.0F));
    std::vector<double> l;
    for (int d = 0; d < 2000; ++d) {
        const float e = spill_lum(out, 3020 + d, 2000);
        if (e - kSpillBg < 0.02F * kSpillBg) break;
        l.push_back(spill_log_display(e));
    }
    double rise = 0;
    for (std::size_t d = 0; d + 1 < l.size(); ++d) rise = std::max(rise, l[d + 1] - l[d]);
    check(l.size() > 200, "film spill lamp falloff reaches far enough to test: " + std::to_string(l.size()));
    check(rise <= 1.0e-6, "film spill falloff never rises (no rings): " + std::to_string(rise));
}

void test_film_spill_finite() {
    auto in = spill_canvas(200, 120);
    spill_fill(in, 50, 50, 70, 70, 9.0F, 9.0F, 9.0F);
    in.at(10, 10, 0) = -0.01F;
    in.at(100, 60, 1) = std::numeric_limits<float>::quiet_NaN();
    const auto out = dfee::apply_film_spill(in, dfee::film_spill_params(100.0F));
    for (const float x : out.pixels) check(std::isfinite(x), "film spill output is finite");
    check(out.at(10, 10, 0) >= -0.01F, "film spill does not amplify negatives");
}

void test_zone_partition() {
    dfee::LuminanceImage luminance(16, 16);
    for (size_t i = 0; i < luminance.values.size(); ++i) {
        luminance.values[i] = 0.01F + static_cast<float>(i) / static_cast<float>(luminance.values.size());
    }

    const dfee::ImageStateAnalyzer analyzer;
    const auto masks = analyzer.generate_zone_masks(luminance, 0.18F);
    for (size_t i = 0; i < luminance.values.size(); ++i) {
        float sum = 0.0F;
        for (const auto& zone : masks.zones) {
            sum += zone.values[i];
        }
        require_close(sum, 1.0F, 1.0e-5F);
    }
}

void test_tonal_analysis() {
    dfee::LuminanceImage luminance(10, 10);
    for (size_t i = 0; i < luminance.values.size(); ++i) {
        luminance.values[i] = static_cast<float>(i) / 99.0F;
    }

    const dfee::ImageStateAnalyzer analyzer;
    const auto tonal = analyzer.analyze_tonal(luminance, {{"red", 0.0F}, {"green", 0.0F}, {"blue", 0.0F}});
    require_close(tonal.luma_p50, 0.5F, 1.0e-5F);
    assert(tonal.white_point_actual > tonal.black_point_actual);
}

void test_color_analysis() {
    dfee::Image rgb(4, 2, 3);
    rgb.pixels = {
        1.0F, 0.0F, 0.0F,   1.0F, 0.5F, 0.0F,   1.0F, 1.0F, 0.0F,   0.0F, 1.0F, 0.0F,
        0.0F, 1.0F, 1.0F,   0.0F, 0.0F, 1.0F,   1.0F, 0.0F, 1.0F,   0.5F, 0.5F, 0.5F,
    };
    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);
    const auto color = analyzer.analyze_color(rgb, zones);

    assert(color.mean_chroma > 0.0F);
    assert(color.sat_p95 >= color.mean_chroma);
    assert(color.neon_risk > 0.0F);
    assert(color.hue_entropy > 0.0F);
    assert(color.red_orange_density > 0.0F);
    assert(color.cyan_blue_ratio > 0.0F);
    assert(color.warm_cool_ratio > 0.0F);
    assert(!color.dominant_hue_bins[0].empty());
}

void test_spatial_analysis() {
    dfee::LuminanceImage luminance(32, 32);
    for (int y = 0; y < luminance.height; ++y) {
        for (int x = 0; x < luminance.width; ++x) {
            const float gradient = static_cast<float>(x) / static_cast<float>(luminance.width - 1);
            luminance.at(x, y) = 0.05F + 0.25F * gradient;
        }
    }
    for (int y = 8; y < 24; ++y) {
        for (int x = 8; x < 24; ++x) {
            if (((x + y) % 2) == 0) {
                luminance.at(x, y) += 0.15F;
            }
        }
    }
    luminance.at(16, 16) = 1.0F;
    luminance.at(17, 16) = 0.94F;
    luminance.at(16, 17) = 0.92F;
    luminance.at(17, 17) = 0.88F;

    const dfee::ImageStateAnalyzer analyzer;
    const auto [spatial, masks] = analyzer.analyze_spatial(luminance);

    assert(spatial.texture_density > 0.0F);
    assert(spatial.smooth_area_ratio >= 0.0F && spatial.smooth_area_ratio <= 1.0F);
    assert(spatial.edge_density > 0.0F);
    assert(spatial.specular_point_ratio > 0.0F);
    assert(spatial.large_highlight_area_ratio >= 0.0F);
    assert(masks.grain_receptivity_mask.width == luminance.width);
    assert(masks.grain_receptivity_mask.height == luminance.height);
    assert(masks.halation_source_mask.at(16, 16) > 0.0F);
    assert(masks.halation_receiver_mask.at(15, 15) > 0.0F);
}

void test_camera_bias_estimator() {
    dfee::Image rgb(12, 12, 3);
    dfee::DecodedRawChannelMasks clipping_masks;
    clipping_masks.red.assign(rgb.pixel_count(), 0);
    clipping_masks.green.assign(rgb.pixel_count(), 0);
    clipping_masks.blue.assign(rgb.pixel_count(), 0);

    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.38F;
            rgb.at(x, y, 1) = 0.40F;
            rgb.at(x, y, 2) = 0.44F;
        }
    }
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            rgb.at(x, y, 0) = 0.08F;
            rgb.at(x, y, 1) = 0.11F;
            rgb.at(x, y, 2) = 0.20F;
        }
    }
    for (int y = 8; y < 12; ++y) {
        for (int x = 8; x < 12; ++x) {
            rgb.at(x, y, 0) = 0.82F;
            rgb.at(x, y, 1) = 0.83F;
            rgb.at(x, y, 2) = 0.86F;
        }
    }

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);
    const dfee::CameraBiasEstimator estimator;
    const auto bias = estimator.estimate_bias(rgb, clipping_masks, zones);

    assert(bias.neutral_confidence > 0.0F);
    assert(bias.global_cast_lab[0] > 0.0F);
    assert(bias.blue_excess_index >= 0.0F);
    assert(bias.warm_cool_bias < 0.0F);
    // Saturated shadow objects are not neutral references.
    require_close(bias.shadow_cast_lab[2], 0.0F, 1.0e-6F);
}

void test_render_plan_solver() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto print_stock = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "highlight_stressed";
    input.tonal_distribution.dynamic_range_stops = 12.2F;
    input.tonal_distribution.midtone_anchor = 0.11F;
    input.tonal_distribution.highlight_headroom = 0.08F;
    input.tonal_distribution.shadow_depth = 0.01F;
    input.tonal_distribution.luma_p95 = 0.86F;
    input.hue_saturation_state.neon_risk = 0.07F;
    input.spatial_frequency.specular_point_ratio = 0.03F;
    input.spatial_frequency.large_highlight_area_ratio = 0.15F;
    input.clipping_ratios = {{"R", 0.04F}, {"G", 0.01F}, {"B", 0.0F}};
    input.camera_input_bias = dfee::CameraBiasAnalysis{
        .neutral_confidence = 0.2F,
        .global_cast_lab = {0.5F, 0.0F, 0.0F},
        .shadow_cast_lab = {0.3F, -0.01F, -0.04F},
        .midtone_cast_lab = {0.5F, 0.02F, -0.03F},
        .highlight_cast_lab = {0.8F, 0.01F, 0.01F},
        .blue_excess_index = 0.04F,
        .green_magenta_bias = 0.02F,
        .warm_cool_bias = -0.03F,
    };
    input.raw_iso = 1600;

    dfee::SolverControls controls;
    controls.adaptation_strength = 1.0F;
    controls.color_cast_handling = "Auto";
    controls.grain_amount = "Auto";
    controls.halation_amount = "High";
    controls.film_color = 110.0F;
    controls.print_strength = 0.9F;
    controls.print_c = 0.02F;
    controls.print_m = -0.01F;
    controls.print_y = 0.03F;
    controls.print_contrast = 0.1F;
    controls.print_black_point = -0.02F;

    const dfee::RenderPlanSolver solver;
    const auto plan = solver.solve(input, stock, controls, &print_stock);

    assert(plan.stock_type == "color_negative");
    assert(plan.input_diagnosis.tonal_state == "highlight_stressed");
    assert(plan.input_diagnosis.shadow_cast == "normal");
    assert(!plan.warnings.empty());
    assert(std::ranges::find(plan.warnings, "HIGH_CHANNEL_CLIPPING") != plan.warnings.end());
    assert(std::ranges::find(plan.warnings, "SHADOW_NOISE_RISK") != plan.warnings.end());
    assert(std::ranges::find(plan.warnings, "NEON_CHROMA_RISK") != plan.warnings.end());
    assert(std::ranges::find(plan.warnings, "LOW_NEUTRAL_CONFIDENCE") != plan.warnings.end());
    assert(std::ranges::find(plan.warnings, "DIFFUSE_HIGHLIGHT_SUPPRESSION") != plan.warnings.end());

    assert(plan.pre_film_normalization.exposure_compensation_stops > 0.0F);
    assert(plan.pre_film_normalization.highlight_channel_recovery >= 0.1F);
    assert(plan.pre_film_normalization.shadow_blue_normalization > 0.0F);

    assert(plan.film_response.toe_length > 0.0F);
    assert(plan.film_response.shoulder_strength > 0.0F);
    assert(plan.film_response.highlight_desaturation >= 0.6F);
    assert(plan.film_response.channel_toe_mult[0] > 0.0F);
    assert(plan.film_response.chroma_coupling.contains("hi_rolloff_start"));
    assert(plan.film_response.dye_contamination.contains("r_to_g"));
    assert(plan.film_response.film_color == 110.0F);

    assert(plan.material_effects.grain_strength > 0.0F);
    assert(plan.material_effects.grain_size > stock.numeric_values.at("grain.size"));
    assert(plan.material_effects.halation_strength > 0.0F);
    assert(plan.material_effects.bloom_strength > 0.0F);
    assert(plan.material_effects.edge_softening > 0.0F);

    assert(plan.print_finish.has_value());
    assert(plan.print_finish->contrast_boost > 1.0F);
    assert(plan.print_finish->saturation_scale > 1.0F);
    assert(plan.print_finish->grain_size > 0.0F);

    dfee::SolverControls auto_balanced_controls = controls;
    auto_balanced_controls.exposure_intent = "Auto";
    const auto auto_balanced_plan = solver.solve(input, stock, auto_balanced_controls, &print_stock);
    assert(auto_balanced_plan.pre_film_normalization.exposure_compensation_stops >
        plan.pre_film_normalization.exposure_compensation_stops);
}

void test_neutral_scene_placement() {
    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "low_key";
    input.tonal_distribution.midtone_anchor = 0.09F;
    input.tonal_distribution.luma_p98 = 0.36F;
    input.tonal_distribution.highlight_headroom = 0.64F;

    dfee::SolverControls auto_controls;
    auto_controls.exposure_intent = "Auto";
    auto_controls.adaptation_strength = 1.0F;
    const dfee::RenderPlanSolver solver;
    const auto auto_plan = solver.solve_neutral(input, auto_controls);

    assert(auto_plan.stock_type == "neutral");
    require_close(auto_plan.pre_film_normalization.exposure_compensation_stops, 1.0F, 1.0e-4F);
    require_close(auto_plan.pre_film_normalization.contrast_compensation, 0.0F, 1.0e-6F);
    require_close(auto_plan.film_response.toe_strength, 0.0F, 1.0e-6F);
    require_close(auto_plan.material_effects.grain_strength, 0.0F, 1.0e-6F);

    auto_controls.exposure_intent = "Preserve";
    const auto as_shot_plan = solver.solve_neutral(input, auto_controls);
    require_close(as_shot_plan.pre_film_normalization.exposure_compensation_stops, 0.0F, 1.0e-6F);

    // A bright p98 limits the automatic lift before it pushes useful highlight
    // detail above the neutral display ceiling.
    input.tonal_distribution.luma_p98 = 0.70F;
    const auto protected_plan = solver.solve_neutral(input, dfee::SolverControls{
        .adaptation_strength = 1.0F,
        .exposure_intent = "Auto",
    });
    assert(protected_plan.pre_film_normalization.exposure_compensation_stops < 0.25F);

    // A sparse top 1% must not meter a normally exposed scene as high-key, but
    // the p98 sky/daylight guard must remain active.
    input.tonal_distribution.midtone_anchor = 0.055F;
    input.tonal_distribution.luma_p95 = 0.181F;
    input.tonal_distribution.luma_p98 = 0.290F;
    input.tonal_distribution.luma_p99 = 0.519F;
    const auto sparse_specular_plan = solver.solve_neutral(input, dfee::SolverControls{
        .adaptation_strength = 1.0F,
        .exposure_intent = "Auto",
    });
    require_close(sparse_specular_plan.pre_film_normalization.exposure_compensation_stops, 1.5F, 0.02F);
}

void test_render_plan_solver_rich_grain_profile_fields() {
    dfee::FilmStockProfile stock;
    stock.stock_id = "synthetic_grain_profile";
    stock.stock_name = "Synthetic Grain Profile";
    stock.stock_type = dfee::StockType::ColorNegative;
    stock.numeric_values = {
        {"adaptation.base_iso", 400.0},
        {"tone_response.toe_strength", 0.35},
        {"tone_response.toe_length", 0.25},
        {"tone_response.shoulder_strength", 0.5},
        {"tone_response.highlight_rolloff_start", 0.72},
        {"tone_response.black_density_floor", 0.02},
        {"hue_saturation_response.saturation_boost", 1.0},
        {"hue_saturation_response.red_orange_midtone_compression", 0.2},
        {"hue_saturation_response.cyan_blue_highlight_compression", 0.2},
        {"hue_saturation_response.neon_compression", 0.5},
        {"hue_saturation_response.highlight_desaturation", 0.4},
        {"grain.size", 0.48},
        {"grain.strength", 0.52},
        {"grain.roughness", 0.44},
        {"grain.chroma_strength", 0.18},
        {"grain.target_pgi_35mm_4x6", 58.0},
        {"grain.clumpiness", 0.71},
        {"grain.micro_grit", 0.37},
        {"grain.layer_correlation", 0.51},
        {"grain.shadow_response", 1.08},
        {"grain.midtone_response", 1.16},
        {"grain.highlight_response", 0.29},
        {"grain.underexposure_coarsening", 0.49},
        {"grain.overexposure_smoothing", 0.21},
        {"halation.strength", 0.2},
    };
    stock.string_values = {
        {"grain.family", "modern_color_negative_high_speed"},
    };

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 10.0F;
    input.tonal_distribution.midtone_anchor = 0.35F;
    input.tonal_distribution.highlight_headroom = 0.3F;
    input.tonal_distribution.shadow_depth = 0.08F;
    input.tonal_distribution.luma_p95 = 0.78F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{
        .neutral_confidence = 0.95F,
    };
    input.raw_iso = 400;

    dfee::SolverControls controls;
    controls.grain_amount = "Auto";

    const dfee::RenderPlanSolver solver;
    const auto plan = solver.solve(input, stock, controls);

    assert(plan.material_effects.grain_family == "modern_color_negative_high_speed");
    assert(std::fabs(plan.material_effects.grain_target_pgi - 58.0F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_clumpiness - 0.71F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_micro_grit - 0.37F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_layer_correlation - 0.51F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_shadow_response - 1.08F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_midtone_response - 1.16F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_highlight_response - 0.29F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_underexposure_coarsening - 0.49F) < 1.0e-4F);
    assert(std::fabs(plan.material_effects.grain_overexposure_smoothing - 0.21F) < 1.0e-4F);
}

void test_pre_film_normalization() {
    dfee::Image rgb(4, 4, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.18F + 0.02F * static_cast<float>(x);
            rgb.at(x, y, 1) = 0.16F + 0.01F * static_cast<float>(y);
            rgb.at(x, y, 2) = 0.12F;
        }
    }
    rgb.at(3, 3, 0) = 0.96F;
    rgb.at(3, 3, 1) = 0.90F;
    rgb.at(3, 3, 2) = 0.82F;

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    dfee::PreFilmNormalization pre_film;
    pre_film.exposure_compensation_stops = 0.5F;
    pre_film.shadow_blue_normalization = 0.035F;
    pre_film.green_magenta_stabilization = 0.02F;

    const dfee::FilmRenderer renderer;
    const auto normalized = renderer.apply_pre_film_normalization(rgb, zones, pre_film);

    const float src_mid_luma = 0.2126F * rgb.at(1, 1, 0) + 0.7152F * rgb.at(1, 1, 1) + 0.0722F * rgb.at(1, 1, 2);
    const float dst_mid_luma = 0.2126F * normalized.at(1, 1, 0) + 0.7152F * normalized.at(1, 1, 1) + 0.0722F * normalized.at(1, 1, 2);
    assert(dst_mid_luma > src_mid_luma);

    const float src_high_spread = std::max({rgb.at(3, 3, 0), rgb.at(3, 3, 1), rgb.at(3, 3, 2)}) -
        std::min({rgb.at(3, 3, 0), rgb.at(3, 3, 1), rgb.at(3, 3, 2)});
    const float dst_high_spread = std::max({normalized.at(3, 3, 0), normalized.at(3, 3, 1), normalized.at(3, 3, 2)}) -
        std::min({normalized.at(3, 3, 0), normalized.at(3, 3, 1), normalized.at(3, 3, 2)});
    assert(dst_high_spread < src_high_spread);

    const auto src_oklab = dfee::rgb_to_oklab(rgb);
    const auto dst_oklab = dfee::rgb_to_oklab(normalized);
    assert(dst_oklab.at(0, 0, 2) > src_oklab.at(0, 0, 2));

    dfee::Image highlights(2, 1, 3);
    highlights.pixels = {0.60F, 0.60F, 0.60F, 0.80F, 0.80F, 0.80F};
    const auto highlight_zones = analyzer.generate_zone_masks(dfee::compute_luminance(highlights), 0.18F);
    dfee::PreFilmNormalization plus_one;
    plus_one.exposure_compensation_stops = 1.0F;
    plus_one.preserve_film_exposure_headroom = true;
    const auto headroom = renderer.apply_pre_film_normalization(highlights, highlight_zones, plus_one);
    assert(headroom.at(0, 0, 0) > 1.0F);
    assert(headroom.at(1, 0, 0) > headroom.at(0, 0, 0) + 0.3F);
    plus_one.preserve_film_exposure_headroom = false;
    const auto legacy = renderer.apply_pre_film_normalization(highlights, highlight_zones, plus_one);
    assert(legacy.at(0, 0, 0) <= 1.0F && legacy.at(1, 0, 0) <= 1.0F);
}

void test_panchromatic_conversion() {
    dfee::Image rgb(2, 1, 3);
    rgb.pixels = {
        0.8F, 0.2F, 0.1F,
        0.1F, 0.8F, 0.2F,
    };

    dfee::FilmResponsePlan response;
    response.pan_weight_r = 0.25F;
    response.pan_weight_g = 0.55F;
    response.pan_weight_b = 0.20F;

    const dfee::FilmRenderer renderer;
    const auto mono = renderer.apply_panchromatic_conversion(rgb, response);

    require_close(mono.at(0, 0, 0), mono.at(0, 0, 1), 1.0e-6F);
    require_close(mono.at(0, 0, 1), mono.at(0, 0, 2), 1.0e-6F);
    require_close(mono.at(1, 0, 0), mono.at(1, 0, 1), 1.0e-6F);
    require_close(mono.at(1, 0, 1), mono.at(1, 0, 2), 1.0e-6F);
    assert(mono.at(1, 0, 0) > mono.at(0, 0, 0));
}

void test_film_tone_response() {
    dfee::Image rgb(4, 1, 3);
    rgb.pixels = {
        0.02F, 0.02F, 0.02F,
        0.18F, 0.18F, 0.18F,
        0.55F, 0.55F, 0.55F,
        1.35F, 1.35F, 1.35F,
    };

    dfee::FilmResponsePlan response;
    response.toe_strength = 0.46F;
    response.toe_length = 0.30F;
    response.midtone_density = 1.08F;
    response.shoulder_strength = 0.78F;
    response.black_density_floor = 0.01F;
    response.channel_toe_mult = {1.0F, 1.0F, 1.0F};
    response.channel_shoulder_mult = {1.0F, 1.0F, 1.0F};
    response.channel_midtone_mult = {1.0F, 1.0F, 1.0F};

    const dfee::FilmRenderer renderer;
    const auto toned = renderer.apply_film_tone_response(rgb, response);

    assert(toned.at(0, 0, 0) >= response.black_density_floor);
    assert(toned.at(1, 0, 0) > toned.at(0, 0, 0));
    assert(toned.at(2, 0, 0) > toned.at(1, 0, 0));
    assert(toned.at(3, 0, 0) <= 1.0F);
    assert(toned.at(3, 0, 0) > toned.at(1, 0, 0));
    assert(toned.at(3, 0, 0) < toned.at(2, 0, 0));
}

void test_raw_baseline_develop_preserves_chroma_and_gamut() {
    dfee::Image image(4, 1, 3);
    image.pixels = {
        0.18F, 0.18F, 0.18F,
        0.36F, 0.18F, 0.09F,
        0.95F, 0.20F, 0.10F,
        0.95F, 0.95F, 0.95F,
    };

    const auto developed = dfee::apply_raw_baseline_develop(image);
    require_close(dfee::raw_baseline_midtone_power(), 1.28F, 1.0e-5F);
    require_close(developed.at(0, 0, 0), 0.18F, 1.0e-5F);
    require_close(developed.at(0, 0, 1), 0.18F, 1.0e-5F);
    require_close(developed.at(0, 0, 2), 0.18F, 1.0e-5F);

    // Luminance-only development must keep the chromatic RGB proportions intact.
    require_close(
        developed.at(1, 0, 0) / developed.at(1, 0, 1),
        image.at(1, 0, 0) / image.at(1, 0, 1),
        1.0e-5F);
    require_close(
        developed.at(1, 0, 1) / developed.at(1, 0, 2),
        image.at(1, 0, 1) / image.at(1, 0, 2),
        1.0e-5F);

    // Scaling is reduced before any channel can be clipped independently.
    for (const float value : developed.pixels) {
        assert(value >= 0.0F && value <= 1.0F);
    }

    // A bright but recoverable neutral RAW highlight must retain headroom. The
    // previous power-only baseline reached exactly one here, causing Auto Balanced
    // previews to turn broad bright regions into clipped white before film tone.
    assert(developed.at(3, 0, 0) > 0.90F);
    assert(developed.at(3, 0, 0) < 0.99F);
}

void test_toe_length_controls_shadow_latitude() {
    dfee::Image ramp(5, 1, 3);
    const float values[5] = {0.02F, 0.08F, 0.18F, 0.45F, 0.80F};
    for (int x = 0; x < 5; ++x) {
        ramp.at(x, 0, 0) = ramp.at(x, 0, 1) = ramp.at(x, 0, 2) = values[x];
    }

    dfee::FilmResponsePlan short_toe;
    short_toe.toe_strength = 0.40F;
    short_toe.toe_length = 0.18F;
    short_toe.midtone_density = 1.0F;
    short_toe.shoulder_strength = 0.0F;
    short_toe.black_density_floor = 0.0F;

    dfee::FilmResponsePlan long_toe = short_toe;
    long_toe.toe_length = 0.52F;

    const dfee::FilmRenderer renderer;
    const auto short_result = renderer.apply_film_tone_response(ramp, short_toe);
    const auto long_result = renderer.apply_film_tone_response(ramp, long_toe);

    // A longer toe extends shadow compression through the lower mids, while
    // leaving upper-mid and highlight values materially intact.
    assert(long_result.at(1, 0, 0) < short_result.at(1, 0, 0) - 0.005F);
    assert(long_result.at(2, 0, 0) < short_result.at(2, 0, 0) - 0.001F);
    require_close(long_result.at(4, 0, 0), short_result.at(4, 0, 0), 0.002F);
}

void test_cinestill_profile_exposure_ramps_are_distinct() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock_50d = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "cinestill_50d.yaml");
    const auto stock_400d = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "cinestill_400d.yaml");
    const auto stock_800t = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "cinestill_800t.yaml");
    const dfee::RenderPlanSolver solver;

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 8.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.luma_p95 = 0.70F;
    input.tonal_distribution.luma_p98 = 0.82F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 400;

    dfee::SolverControls controls;
    controls.exposure_intent = "Preserve";
    controls.adaptive = false;
    controls.subtractive_pipeline = true;

    const auto plan_50d = solver.solve(input, stock_50d, controls);
    const auto plan_400d = solver.solve(input, stock_400d, controls);
    const auto plan_800t = solver.solve(input, stock_800t, controls);

    dfee::Image ramp(6, 1, 3);
    const float values[6] = {0.02F, 0.08F, 0.18F, 0.42F, 0.70F, 0.92F};
    for (int x = 0; x < 6; ++x) {
        ramp.at(x, 0, 0) = ramp.at(x, 0, 1) = ramp.at(x, 0, 2) = values[x];
    }

    const dfee::FilmRenderer renderer;
    const auto response_50d = renderer.apply_film_tone_response(ramp, plan_50d.film_response);
    const auto response_400d = renderer.apply_film_tone_response(ramp, plan_400d.film_response);
    const auto response_800t = renderer.apply_film_tone_response(ramp, plan_800t.film_response);

    // 400D's authored long toe carries denser lower-mid shadows than 50D.
    assert(response_400d.at(1, 0, 0) < response_50d.at(1, 0, 0) - 0.005F);
    assert(response_400d.at(2, 0, 0) < response_50d.at(2, 0, 0) - 0.003F);
    // 50D enters its protective shoulder earlier, retaining more headroom.
    assert(response_50d.at(5, 0, 0) < response_400d.at(5, 0, 0) - 0.003F);
    // 800T's high-speed tungsten role carries the longest, densest toe. Its
    // rem-jet-free halation is stronger than 400D, but colour casts are kept
    // bounded so scene white balance remains a development decision.
    assert(response_800t.at(1, 0, 0) < response_400d.at(1, 0, 0) - 0.004F);
    assert(response_800t.at(2, 0, 0) < response_400d.at(2, 0, 0) - 0.004F);
    assert(stock_800t.numeric_values.at("grain.size") > stock_400d.numeric_values.at("grain.size"));
    assert(stock_800t.numeric_values.at("grain.strength") > stock_400d.numeric_values.at("grain.strength"));
    assert(stock_800t.numeric_values.at("halation.strength") > stock_400d.numeric_values.at("halation.strength"));
    require_close(plan_50d.material_effects.halation_threshold, 0.78F, 1.0e-5F);
    require_close(plan_400d.material_effects.halation_threshold, 0.80F, 1.0e-5F);
    require_close(plan_800t.material_effects.halation_threshold, 0.68F, 1.0e-5F);

    // CineStill profiles run through v4 with distinct, stock-authored curves.
    // 50D has the clearest low-speed separation; 400D remains the softer
    // daylight option; 800T has higher C-41 contrast than 400D without
    // becoming a hard-clipped teal-orange grade.
    controls.characteristic_pipeline = true;
    const auto v4_50d = solver.solve(input, stock_50d, controls);
    const auto v4_400d = solver.solve(input, stock_400d, controls);
    const auto v4_800t = solver.solve(input, stock_800t, controls);
    auto opt_in_stock = stock_800t;
    opt_in_stock.numeric_values["halation.reference_v2"] = 1.0;
    auto legacy_stock = stock_800t;
    legacy_stock.numeric_values.erase("halation.reference_v2");
    if (solver.solve(input, opt_in_stock, controls).material_effects.halation_reference_v2)
        throw std::runtime_error("reference halation must not activate for analysis v1");
    auto v2_controls = controls;
    v2_controls.scene_analysis_v2 = true;
    if (!solver.solve(input, opt_in_stock, v2_controls).material_effects.halation_reference_v2 ||
        solver.solve(input, legacy_stock, v2_controls).material_effects.halation_reference_v2)
        throw std::runtime_error("reference halation requires an explicit stock opt-in");
    opt_in_stock.string_values["grain.default_model"] = "correlated";
    v2_controls.grain_model = "stock";
    if (!solver.solve(input, opt_in_stock, v2_controls).material_effects.grain_correlated)
        throw std::runtime_error("stock grain model must use the stock preference");
    v2_controls.grain_model = "classic";
    if (solver.solve(input, opt_in_stock, v2_controls).material_effects.grain_correlated)
        throw std::runtime_error("explicit classic grain must override stock preference");
    v2_controls.grain_model = "correlated";
    if (!solver.solve(input, stock_800t, v2_controls).material_effects.grain_correlated)
        throw std::runtime_error("explicit correlated grain must override stock preference");
    assert(v4_50d.film_response.use_characteristic_curve);
    assert(v4_400d.film_response.use_characteristic_curve);
    assert(v4_800t.film_response.use_characteristic_curve);
    assert(v4_50d.film_response.characteristic_curve.gamma >
           v4_400d.film_response.characteristic_curve.gamma);
    assert(v4_50d.film_response.characteristic_curve.latitude_stops >
           v4_400d.film_response.characteristic_curve.latitude_stops);
    assert(v4_800t.film_response.characteristic_curve.gamma >
           v4_400d.film_response.characteristic_curve.gamma);
    assert(v4_800t.film_response.characteristic_curve.latitude_stops <
           v4_50d.film_response.characteristic_curve.latitude_stops);
}

void test_monochrome_profile_exposure_ramps_are_distinct() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto pan_f = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "pan_f_plus_50.yaml");
    const auto fp4 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "fp4_plus_125.yaml");
    const auto tmax_100 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "tmax_100.yaml");
    const auto tmax_400 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "tmax_400.yaml");
    const auto delta_100 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "delta_100.yaml");
    const auto delta_400 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "delta_400.yaml");
    const auto delta_3200 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "delta_3200.yaml");
    const dfee::RenderPlanSolver solver;

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 8.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.luma_p95 = 0.70F;
    input.tonal_distribution.luma_p98 = 0.82F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 400;

    dfee::SolverControls controls;
    controls.exposure_intent = "Preserve";
    controls.adaptive = false;
    controls.subtractive_pipeline = true;

    dfee::Image ramp(6, 1, 3);
    const float values[6] = {0.02F, 0.08F, 0.18F, 0.42F, 0.70F, 0.92F};
    for (int x = 0; x < 6; ++x) {
        ramp.at(x, 0, 0) = ramp.at(x, 0, 1) = ramp.at(x, 0, 2) = values[x];
    }

    const dfee::FilmRenderer renderer;
    const auto tone = [&](const dfee::FilmStockProfile& stock) {
        return renderer.apply_film_tone_response(ramp, solver.solve(input, stock, controls).film_response);
    };
    const auto pan_f_response = tone(pan_f);
    const auto fp4_response = tone(fp4);
    const auto tmax_100_response = tone(tmax_100);
    const auto tmax_400_response = tone(tmax_400);
    const auto delta_100_response = tone(delta_100);
    const auto delta_3200_response = tone(delta_3200);

    // Pan F has the crispest low-speed curve, while FP4 is the more moderate
    // general-purpose low-speed stock.
    assert(pan_f_response.at(2, 0, 0) < fp4_response.at(2, 0, 0) - 0.004F);
    assert(pan_f_response.at(4, 0, 0) > fp4_response.at(4, 0, 0) + 0.004F);

    // T-Max 400 and Delta 3200 deliberately retain a longer, denser toe than
    // their fine-grain ISO 100 counterparts; grain is separately authored.
    assert(tmax_400_response.at(2, 0, 0) < tmax_100_response.at(2, 0, 0) - 0.004F);
    assert(delta_3200_response.at(2, 0, 0) < delta_100_response.at(2, 0, 0) - 0.006F);
    assert(delta_3200.numeric_values.at("grain.size") > delta_100.numeric_values.at("grain.size"));
    assert(delta_3200.numeric_values.at("grain.strength") > delta_100.numeric_values.at("grain.strength"));

    // Delta 400 is the Delta family's fast, fine-grain middle-speed role. Its
    // own normal-development response and anti-halation backing determine this
    // calibration; other B&W stocks are not treated as its reference target.
    controls.characteristic_pipeline = true;
    const auto delta_100_v4 = solver.solve(input, delta_100, controls);
    const auto delta_400_v4 = solver.solve(input, delta_400, controls);
    const auto delta_3200_v4 = solver.solve(input, delta_3200, controls);
    assert(delta_100_v4.film_response.use_characteristic_curve);
    assert(delta_400_v4.film_response.use_characteristic_curve);
    assert(delta_3200_v4.film_response.use_characteristic_curve);
    assert(delta_100.numeric_values.at("grain.size") < delta_400.numeric_values.at("grain.size"));
    assert(delta_400.numeric_values.at("grain.size") < delta_3200.numeric_values.at("grain.size"));
    assert(delta_100.numeric_values.at("grain.strength") < delta_400.numeric_values.at("grain.strength"));
    assert(delta_400.numeric_values.at("grain.strength") < delta_3200.numeric_values.at("grain.strength"));
    assert(delta_3200_v4.film_response.characteristic_curve.gamma <
           delta_400_v4.film_response.characteristic_curve.gamma);
    assert(delta_3200_v4.film_response.characteristic_curve.latitude_stops >=
           delta_400_v4.film_response.characteristic_curve.latitude_stops);
    assert(delta_100_v4.material_effects.halation_strength < 0.05F);
    assert(delta_100_v4.material_effects.halation_threshold >= 0.80F);
    assert(delta_400_v4.material_effects.halation_strength < 0.05F);
    assert(delta_400_v4.material_effects.halation_threshold >= 0.80F);
    assert(delta_3200_v4.material_effects.halation_strength <= 0.05F);
    assert(delta_3200_v4.material_effects.halation_threshold >= 0.80F);
}

void test_double_x_v4_motion_picture_role() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto double_x = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "eastman_double_x.yaml");
    const dfee::RenderPlanSolver solver;

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 8.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.luma_p95 = 0.70F;
    input.tonal_distribution.luma_p98 = 0.82F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 250;

    dfee::SolverControls controls;
    controls.exposure_intent = "Preserve";
    controls.adaptive = false;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;

    const auto plan = solver.solve(input, double_x, controls);
    assert(plan.film_response.use_characteristic_curve);
    assert(double_x.numeric_values.at("adaptation.base_iso") == 250);
    assert(double_x.string_values.at("grain.family") == "bw_cubic");
    assert(double_x.numeric_values.at("grain.size") >= 0.60F);
    assert(plan.film_response.characteristic_curve.gamma <= 1.12F);
    assert(plan.film_response.characteristic_curve.latitude_stops >= 8.8F);
    assert(plan.material_effects.halation_strength < 0.05F);
    assert(plan.material_effects.halation_threshold >= 0.80F);
}

void test_reversal_profile_roles_are_distinct() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto astia = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "astia_100.yaml");
    const auto ektachrome = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "ektachrome_100.yaml");
    const auto kodachrome = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "kodachrome_64.yaml");
    const auto provia = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "provia_100f.yaml");
    const auto velvia_50 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "velvia_50.yaml");
    const auto velvia_100 = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "velvia_100.yaml");

    const auto value = [](const dfee::FilmStockProfile& stock, const char* key) {
        return static_cast<float>(stock.numeric_values.at(key));
    };

    // Astia is the soft portrait option; Provia is the general faithful option.
    // E100 keeps Kodak's documented low-contrast, neutral baseline rather than
    // inheriting a generic high-contrast slide treatment.
    assert(value(astia, "tone_response.midtone_contrast") < value(provia, "tone_response.midtone_contrast"));
    assert(value(ektachrome, "tone_response.midtone_contrast") < value(provia, "tone_response.midtone_contrast"));
    assert(value(astia, "hue_saturation_response.saturation_boost") <
           value(provia, "hue_saturation_response.saturation_boost"));

    // Astia's published RAP100F data identifies it as Fujichrome's softest,
    // subdued-color portrait transparency with smooth skin-tone gradation.
    // Astia retains a gentle authored curve without borrowing negative latitude.
    assert(value(astia, "characteristic_curve.gamma") <
           value(kodachrome, "characteristic_curve.gamma"));
    assert(value(astia, "characteristic_curve.gamma") <
           value(velvia_50, "characteristic_curve.gamma"));
    assert(value(astia, "characteristic_curve.latitude_stops") < 8.0F);
    assert(value(astia, "characteristic_curve.toe_hardness") < 1.0F);
    assert(value(astia, "characteristic_curve.shoulder_hardness") < 1.0F);
    assert(value(astia, "halation.threshold") >= 0.80F);

    // Provia is Fujifilm's medium-contrast, medium-saturation, faithful
    // general-purpose transparency. Its v4 curve should separate it from the
    // soft Astia portrait response without making it a substitute Velvia or
    // Kodachrome, and its restrained halation must begin only at speculars.
    assert(value(provia, "characteristic_curve.gamma") >
           value(astia, "characteristic_curve.gamma"));
    assert(value(provia, "characteristic_curve.gamma") <
           value(kodachrome, "characteristic_curve.gamma"));
    assert(value(provia, "characteristic_curve.latitude_stops") <
           value(astia, "characteristic_curve.latitude_stops"));
    assert(value(provia, "characteristic_curve.latitude_stops") >= 6.0F);
    assert(value(provia, "characteristic_curve.d_max") >
           value(kodachrome, "characteristic_curve.d_max"));
    assert(value(provia, "halation.threshold") >= 0.80F);

    // Kodak specifies E100 as neutral, low contrast, low D-min, and extended
    // in highlight-to-shadow detail. Its v4 response remains a transparency,
    // but it is the open Kodak counterpart to the Fujichrome slide profiles.
    assert(value(ektachrome, "characteristic_curve.gamma") <
           value(provia, "characteristic_curve.gamma"));
    assert(value(ektachrome, "characteristic_curve.latitude_stops") >
           value(provia, "characteristic_curve.latitude_stops"));
    assert(value(ektachrome, "characteristic_curve.latitude_stops") < 8.0F);
    assert(value(ektachrome, "characteristic_curve.d_min") <
           value(astia, "characteristic_curve.d_min"));
    assert(value(ektachrome, "characteristic_curve.d_max") >
           value(provia, "characteristic_curve.d_max"));
    assert(value(ektachrome, "halation.threshold") >= 0.80F);

    // Kodachrome 64 is a separate K-14 material, not a generic E-6 profile:
    // its authored contrast index is higher than Provia but below Velvia.
    // Its rem-jet backing is an explicit anti-halation layer, so any residual
    // material glow must be much smaller than the conventional slide profiles.
    assert(value(kodachrome, "characteristic_curve.gamma") >
           value(provia, "characteristic_curve.gamma"));
    assert(value(kodachrome, "characteristic_curve.gamma") <
           value(velvia_100, "characteristic_curve.gamma"));
    assert(value(kodachrome, "characteristic_curve.latitude_stops") < 8.0F);
    assert(value(kodachrome, "characteristic_curve.latitude_stops") >
           value(velvia_50, "characteristic_curve.latitude_stops"));
    assert(value(kodachrome, "halation.strength") < 0.03F);
    assert(value(kodachrome, "halation.threshold") >= 0.85F);

    // Fujifilm specifies ultra-high saturation for both Velvia speeds. The
    // separation is material: RVP50 is denser/coarser with the firmer curve;
    // RVP100 retains the shared palette at ISO 100 with a slightly more open
    // response and lower RMS grain, rather than a fabricated saturation gap.
    assert(std::abs(value(velvia_50, "hue_saturation_response.saturation_boost") -
                    value(velvia_100, "hue_saturation_response.saturation_boost")) < 0.01F);
    assert(value(velvia_100, "hue_saturation_response.saturation_boost") >
           value(provia, "hue_saturation_response.saturation_boost"));
    assert(value(velvia_50, "characteristic_curve.gamma") >
           value(velvia_100, "characteristic_curve.gamma"));
    assert(value(velvia_50, "characteristic_curve.latitude_stops") <
           value(velvia_100, "characteristic_curve.latitude_stops"));
    assert(value(velvia_50, "grain.size") > value(velvia_100, "grain.size"));
    assert(value(velvia_50, "grain.strength") > value(velvia_100, "grain.strength"));
    assert(value(velvia_50, "halation.threshold") >= 0.80F);
    assert(value(velvia_100, "halation.threshold") >= 0.80F);

    dfee::SolverInput input;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    const dfee::RenderPlanSolver solver;
    require_close(
        solver.solve(input, kodachrome, controls).film_response.tone_response_strength,
        0.82F,
        1.0e-5F);
}

void test_color_negative_profiles_are_distinct() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto vision_250d = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "vision3_250d.yaml");
    const auto vision_500t = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "vision3_500t.yaml");
    const auto portra_400 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto portra_160 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_160.yaml");
    const auto portra_800 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_800.yaml");
    const auto ektar_100 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "ektar_100.yaml");
    const auto ultramax_400 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "ultramax_400.yaml");
    const auto gold_200 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "gold_200.yaml");
    const auto colorplus_200 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "colorplus_200.yaml");
    const auto fujicolor_c200 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "fujicolor_c200.yaml");
    const auto superia_400 = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "superia_400.yaml");
    const auto pro_400h = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "pro_400h.yaml");
    const auto eterna_250d = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "fuji_eterna_250d.yaml");

    const auto value = [](const dfee::FilmStockProfile& stock, const char* key) {
        return static_cast<float>(stock.numeric_values.at(key));
    };

    // VISION3 is a latitude-first motion-picture family, not an ISO-labelled
    // duplicate of Portra. Both stocks retain more highlight detail than the
    // portrait baseline, while their speed/balance roles remain distinct.
    assert(value(vision_250d, "tone_response.shoulder_strength") >
           value(portra_400, "tone_response.shoulder_strength"));
    assert(value(vision_500t, "tone_response.shoulder_strength") >
           value(portra_400, "tone_response.shoulder_strength"));
    assert(value(vision_250d, "grain.size") < value(vision_500t, "grain.size"));
    assert(value(vision_250d, "grain.strength") < value(vision_500t, "grain.strength"));
    assert(value(vision_250d, "halation.strength") <= 0.06F);
    assert(value(vision_500t, "halation.strength") <= 0.06F);

    // V4 curves retain VISION3's long motion-picture exposure scale. 250D is
    // the firmer medium-speed daylight stock, while the faster 500T leaves a
    // little more room at both ends for shadow recovery and practical lights.
    assert(value(vision_250d, "characteristic_curve.latitude_stops") >
           value(portra_400, "characteristic_curve.latitude_stops"));
    assert(value(vision_500t, "characteristic_curve.latitude_stops") >
           value(vision_250d, "characteristic_curve.latitude_stops"));
    assert(value(vision_250d, "characteristic_curve.gamma") >
           value(vision_500t, "characteristic_curve.gamma"));
    assert(value(vision_500t, "characteristic_curve.toe_onset") >
           value(vision_250d, "characteristic_curve.toe_onset"));
    assert(value(vision_500t, "characteristic_curve.shoulder_onset") >
           value(vision_250d, "characteristic_curve.shoulder_onset"));
    assert(value(vision_500t, "characteristic_curve.d_min") >
           value(vision_250d, "characteristic_curve.d_min"));

    // 500T's tungsten/low-light role carries a warmer midtone balance and a
    // longer shadow transition than the daylight-balanced 250D.
    assert(value(vision_500t, "tone_response.toe_length") >
           value(vision_250d, "tone_response.toe_length"));
    assert(vision_500t.numeric_arrays.at("color_response.midtone_bias_lab")[1] >
           vision_250d.numeric_arrays.at("color_response.midtone_bias_lab")[1]);
    assert(vision_500t.numeric_arrays.at("color_response.midtone_bias_lab")[2] >
           vision_250d.numeric_arrays.at("color_response.midtone_bias_lab")[2]);

    // Portra remains the natural-skin professional-negative family. Speed adds
    // usable grain/latitude, not a crude saturation escalation. Ektar is the
    // separate low-speed vivid/definition option, but its skin and orange
    // treatment remains protected by a stronger red-orange limiter.
    assert(value(portra_160, "grain.size") < value(portra_400, "grain.size"));
    assert(value(portra_400, "grain.size") < value(portra_800, "grain.size"));
    assert(value(portra_160, "grain.strength") < value(portra_400, "grain.strength"));
    // Grain strength has different scales for the legacy and correlated models.
    assert(portra_800.string_values.at("grain.default_model") == "correlated");
    require_close(value(portra_800, "grain.strength"), 0.20F, 1.0e-5F);
    require_close(value(portra_800, "hue_saturation_response.red_orange_midtone_compression"), 0.20F, 1.0e-5F);
    require_close(value(portra_800, "hue_saturation_response.yellow_green_muting"), 0.14F, 1.0e-5F);
    require_close(value(portra_800, "hue_saturation_response.highlight_desaturation"), 0.46F, 1.0e-5F);
    require_close(value(portra_800, "compression.crosstalk"), 0.18F, 1.0e-5F);
    require_close(value(portra_800, "crossover.highlight_cast_a"), 0.04F, 1.0e-5F);
    require_close(value(portra_800, "crossover.highlight_cast_b"), 0.06F, 1.0e-5F);
    require_close(value(portra_800, "halation.strength"), 0.55F, 1.0e-5F);
    require_close(value(portra_800, "halation.threshold"), 0.75F, 1.0e-5F);
    require_close(value(portra_800, "halation.scene_response"), 1.0F, 1.0e-5F);
    require_close(value(portra_800, "halation.exposure_gain"), 1.5F, 1.0e-5F);
    {
        dfee::SolverInput input;
        dfee::SolverControls controls;
        controls.subtractive_pipeline = true;
        controls.scene_analysis_v2 = true;
        controls.halation_strength = 0.0F;
        const auto plan = dfee::RenderPlanSolver{}.solve(input, portra_800, controls);
        require_close(plan.material_effects.halation_strength, 0.0F, 1.0e-6F);
    }
    assert(value(portra_800, "tone_response.toe_length") >
           value(portra_160, "tone_response.toe_length"));
    assert(value(ektar_100, "hue_saturation_response.saturation_boost") >
           value(portra_800, "hue_saturation_response.saturation_boost"));
    assert(value(ektar_100, "hue_saturation_response.red_orange_midtone_compression") >
           value(portra_800, "hue_saturation_response.red_orange_midtone_compression"));
    assert(value(ektar_100, "grain.size") < value(portra_160, "grain.size"));

    // UltraMax is a vivid, practical consumer 400-speed film. It remains
    // coarser and firmer through the midtones than Portra 400 without using a
    // large warm cast or a generic saturation jump to create its identity.
    assert(value(ultramax_400, "grain.size") > value(portra_400, "grain.size"));
    assert(value(ultramax_400, "grain.strength") > value(portra_400, "grain.strength"));
    assert(value(ultramax_400, "tone_response.midtone_contrast") >
           value(portra_400, "tone_response.midtone_contrast"));
    assert(value(ultramax_400, "hue_saturation_response.saturation_boost") >
           value(portra_400, "hue_saturation_response.saturation_boost"));
    assert(value(ultramax_400, "hue_saturation_response.saturation_boost") <
           value(ektar_100, "hue_saturation_response.saturation_boost"));

    // Gold is the lower-speed, fine-grain consumer negative with broad
    // latitude. It is slightly less vivid and materially finer than UltraMax,
    // but remains a separate warm-neutral consumer role rather than Portra.
    assert(value(gold_200, "grain.size") < value(ultramax_400, "grain.size"));
    assert(value(gold_200, "grain.strength") < value(ultramax_400, "grain.strength"));
    assert(value(gold_200, "tone_response.toe_length") >
           value(ultramax_400, "tone_response.toe_length"));
    assert(value(gold_200, "hue_saturation_response.saturation_boost") <
           value(ultramax_400, "hue_saturation_response.saturation_boost"));

    // V4 characteristic curves keep Gold's forgiving consumer-negative role
    // while Ektar is the cleaner, higher-definition vivid negative. These are
    // tonal relationships only; their separate colour profiles remain active.
    assert(value(gold_200, "characteristic_curve.gamma") >
           value(portra_400, "characteristic_curve.gamma"));
    assert(value(gold_200, "characteristic_curve.latitude_stops") <
           value(portra_400, "characteristic_curve.latitude_stops"));
    assert(value(gold_200, "characteristic_curve.toe_onset") >
           value(ultramax_400, "characteristic_curve.toe_onset"));
    assert(value(ektar_100, "characteristic_curve.gamma") >
           value(gold_200, "characteristic_curve.gamma"));
    assert(value(ektar_100, "characteristic_curve.latitude_stops") <
           value(gold_200, "characteristic_curve.latitude_stops"));
    // Kodak E-4046 puts Ektar's toe about 4 stops under grey, so its toe is no
    // longer than Gold's rather than shorter; the contrast comes from gamma.
    check(value(ektar_100, "characteristic_curve.toe_onset") <=
              value(gold_200, "characteristic_curve.toe_onset"),
          "Ektar toe no longer than Gold's");
    assert(value(ektar_100, "characteristic_curve.d_min") <
           value(gold_200, "characteristic_curve.d_min"));

    // ColorPlus is the softer, lower-fidelity consumer 200-speed option. It
    // keeps visibly more texture than Gold while avoiding Gold's stronger
    // colour energy and broad-latitude role.
    assert(value(colorplus_200, "grain.size") > value(gold_200, "grain.size"));
    assert(value(colorplus_200, "grain.strength") > value(gold_200, "grain.strength"));
    assert(value(colorplus_200, "tone_response.midtone_contrast") <
           value(gold_200, "tone_response.midtone_contrast"));
    assert(value(colorplus_200, "hue_saturation_response.saturation_boost") <
           value(gold_200, "hue_saturation_response.saturation_boost"));
    assert(value(colorplus_200, "characteristic_curve.gamma") <
           value(gold_200, "characteristic_curve.gamma"));
    assert(value(colorplus_200, "characteristic_curve.latitude_stops") <
           value(gold_200, "characteristic_curve.latitude_stops"));
    assert(value(colorplus_200, "characteristic_curve.toe_onset") <
           value(gold_200, "characteristic_curve.toe_onset"));
    assert(value(colorplus_200, "characteristic_curve.d_min") >
           value(gold_200, "characteristic_curve.d_min"));

    // Fuji's consumer pair is not a generic green grade. C200 is the finer,
    // natural-skin ISO-200 latitude option; Superia is the more vivid, broader
    // spectrum ISO-400 option. Pro 400H adds 4th-layer neutral/mixed-light
    // stability, while standard Eterna 250D remains a restrained, fine-grain
    // daylight camera negative rather than Eterna Vivid 250D.
    assert(value(fujicolor_c200, "grain.size") < value(superia_400, "grain.size"));
    assert(value(fujicolor_c200, "grain.strength") < value(superia_400, "grain.strength"));
    assert(value(fujicolor_c200, "tone_response.toe_length") >
           value(superia_400, "tone_response.toe_length"));
    assert(value(superia_400, "hue_saturation_response.saturation_boost") >
           value(fujicolor_c200, "hue_saturation_response.saturation_boost"));
    assert(value(pro_400h, "grain.size") < value(superia_400, "grain.size"));
    assert(value(pro_400h, "tone_response.midtone_contrast") <
           value(superia_400, "tone_response.midtone_contrast"));
    assert(value(pro_400h, "color_response.green_magenta_stabilization") >
           value(superia_400, "color_response.green_magenta_stabilization"));
    assert(value(eterna_250d, "grain.size") < value(pro_400h, "grain.size"));
    assert(value(eterna_250d, "hue_saturation_response.saturation_boost") <
           value(pro_400h, "hue_saturation_response.saturation_boost"));

    // V4 preserves the Fuji negative roles without treating fourth-layer
    // stability as a global green cast. Superia is firmer/vivid; C200 is the
    // clean ISO-200 consumer stock; Pro 400H and Eterna are the long-range
    // professional and cinema responses respectively.
    assert(value(superia_400, "characteristic_curve.gamma") >
           value(fujicolor_c200, "characteristic_curve.gamma"));
    assert(value(fujicolor_c200, "characteristic_curve.gamma") >
           value(pro_400h, "characteristic_curve.gamma"));
    assert(value(pro_400h, "characteristic_curve.latitude_stops") >
           value(fujicolor_c200, "characteristic_curve.latitude_stops"));
    assert(value(eterna_250d, "characteristic_curve.latitude_stops") >
           value(pro_400h, "characteristic_curve.latitude_stops"));
    assert(value(eterna_250d, "characteristic_curve.gamma") <
           value(pro_400h, "characteristic_curve.gamma"));
    assert(value(pro_400h, "characteristic_curve.d_min") >
           value(fujicolor_c200, "characteristic_curve.d_min"));
    assert(value(fujicolor_c200, "halation.threshold") >= 0.80F);
    assert(value(superia_400, "halation.threshold") >= 0.78F);
    assert(value(pro_400h, "halation.threshold") >= 0.80F);
    assert(value(eterna_250d, "halation.threshold") >= 0.80F);
}

void test_shadow_lift_floor_and_footprint() {
    // Neutral dark-to-mid gradient; Shadow Lift acts on the deep-shadow base-fog floor.
    dfee::Image rgb(5, 1, 3);
    const float vals[5] = {0.0F, 0.04F, 0.10F, 0.22F, 0.55F};
    for (int x = 0; x < 5; ++x) {
        rgb.at(x, 0, 0) = rgb.at(x, 0, 1) = rgb.at(x, 0, 2) = vals[x];
    }
    const dfee::FilmRenderer renderer;
    const auto tone = [&](const float floor, const float knee) {
        dfee::FilmResponsePlan r;
        r.toe_strength = 0.40F;
        r.toe_length = 0.30F;
        r.midtone_density = 1.0F;
        r.shoulder_strength = 0.60F;
        r.black_density_floor = floor;
        r.shadow_lift_knee = knee;
        r.channel_toe_mult = {1.0F, 1.0F, 1.0F};
        r.channel_shoulder_mult = {1.0F, 1.0F, 1.0F};
        r.channel_midtone_mult = {1.0F, 1.0F, 1.0F};
        return renderer.apply_film_tone_response(rgb, r);
    };
    const auto base = tone(0.01F, 0.25F);  // stock default (== pre-change constant knee)
    const auto lift = tone(0.07F, 0.45F);  // Shadow Lift +100 (solver maps to this)
    const auto deep = tone(0.00F, 0.17F);  // Shadow Lift -100
    const auto L = [](const dfee::Image& im, const int x) { return im.at(x, 0, 0); };

    // Positive lift raises the deepest-shadow floor.
    assert(L(lift, 0) > L(base, 0) + 0.02F);
    // Negative lift drives the floor toward true black, below the stock default.
    assert(L(deep, 0) < L(base, 0));
    // Wider footprint: positive lift still adds into the low shadows where the default knee
    // has already faded out.
    assert(L(lift, 2) > L(base, 2) + 0.01F);
    // The default knee equals the pre-change hardcoded constant -> Shadow Lift 0 is a no-op.
    const dfee::FilmResponsePlan defaults;
    assert(std::fabs(defaults.shadow_lift_knee - 0.25F) < 1.0e-6F);
    // Still monotonic and in range.
    assert(L(lift, 0) <= L(lift, 1) && L(lift, 3) <= 1.0F);
}

void test_color_response() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_400.yaml");

    dfee::Image rgb(3, 1, 3);
    rgb.pixels = {
        0.65F, 0.25F, 0.18F,
        0.60F, 0.50F, 0.18F,
        0.62F, 0.66F, 0.92F,
    };
    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    dfee::FilmResponsePlan response;
    response.chroma_boost = static_cast<float>(stock.numeric_values.at("hue_saturation_response.saturation_boost"));
    response.red_orange_compression = static_cast<float>(stock.numeric_values.at("hue_saturation_response.red_orange_midtone_compression"));
    response.blue_cyan_compression = static_cast<float>(stock.numeric_values.at("hue_saturation_response.cyan_blue_highlight_compression"));
    response.neon_compression = static_cast<float>(stock.numeric_values.at("hue_saturation_response.neon_compression"));
    response.highlight_desaturation = static_cast<float>(stock.numeric_values.at("hue_saturation_response.highlight_desaturation"));
    response.shadow_bias_lab = {
        static_cast<float>(stock.numeric_arrays.at("color_response.shadow_bias_lab")[0]),
        static_cast<float>(stock.numeric_arrays.at("color_response.shadow_bias_lab")[1]),
        static_cast<float>(stock.numeric_arrays.at("color_response.shadow_bias_lab")[2]),
    };
    response.midtone_bias_lab = {
        static_cast<float>(stock.numeric_arrays.at("color_response.midtone_bias_lab")[0]),
        static_cast<float>(stock.numeric_arrays.at("color_response.midtone_bias_lab")[1]),
        static_cast<float>(stock.numeric_arrays.at("color_response.midtone_bias_lab")[2]),
    };
    response.highlight_bias_lab = {
        static_cast<float>(stock.numeric_arrays.at("color_response.highlight_bias_lab")[0]),
        static_cast<float>(stock.numeric_arrays.at("color_response.highlight_bias_lab")[1]),
        static_cast<float>(stock.numeric_arrays.at("color_response.highlight_bias_lab")[2]),
    };
    response.film_color = 100.0F;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_color_response(rgb, zones, response);
    const auto src_oklab = dfee::rgb_to_oklab(rgb);
    const auto dst_oklab = dfee::rgb_to_oklab(adjusted);

    assert(dst_oklab.at(0, 0, 1) > src_oklab.at(0, 0, 1));
    assert(dst_oklab.at(0, 0, 2) > src_oklab.at(0, 0, 2));
    assert(std::fabs(dst_oklab.at(2, 0, 2) - src_oklab.at(2, 0, 2)) > 1.0e-4F);
}

void test_yellow_green_muting() {
    dfee::Image rgb(1, 1, 3);
    rgb.pixels = {0.25F, 0.72F, 0.08F};
    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    dfee::FilmResponsePlan baseline;
    baseline.film_color = 100.0F;
    dfee::FilmResponsePlan muted = baseline;
    muted.yellow_green_muting = 0.70F;

    const dfee::FilmRenderer renderer;
    const auto baseline_result = renderer.apply_color_response(rgb, zones, baseline);
    const auto muted_result = renderer.apply_color_response(rgb, zones, muted);
    const auto baseline_oklab = dfee::rgb_to_oklab(baseline_result);
    const auto muted_oklab = dfee::rgb_to_oklab(muted_result);
    const float baseline_chroma = std::hypot(baseline_oklab.at(0, 0, 1), baseline_oklab.at(0, 0, 2));
    const float muted_chroma = std::hypot(muted_oklab.at(0, 0, 1), muted_oklab.at(0, 0, 2));
    assert(muted_chroma < baseline_chroma);
}

void test_filmic_grain_profile_placement_and_texture_masking() {
    dfee::Image rgb(48, 16, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            const float value = x < 16 ? 0.10F : (x < 32 ? 0.38F : 0.72F);
            rgb.at(x, y, 0) = value;
            rgb.at(x, y, 1) = value;
            rgb.at(x, y, 2) = value;
        }
    }

    dfee::SpatialMasks masks;
    masks.grain_receptivity_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            masks.grain_receptivity_mask.at(x, y) = x < 16 ? 0.0F : 1.0F;
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.75F;
    effects.grain_size = 0.60F;
    effects.grain_chroma_strength = 0.0F;
    effects.grain_seed = 8080U;
    effects.grain_peak_zone = "midtones_heavy";
    effects.grain_texture_masking = 1.0F;

    const dfee::FilmRenderer renderer;
    const auto grained = renderer.apply_filmic_grain(rgb, masks, effects);

    const auto mean_delta = [&](const dfee::Image& adjusted, const int begin_x, const int end_x) {
        double total = 0.0;
        std::size_t count = 0U;
        for (int y = 0; y < rgb.height; ++y) {
            for (int x = begin_x; x < end_x; ++x) {
                total += std::fabs(adjusted.at(x, y, 0) - rgb.at(x, y, 0));
                ++count;
            }
        }
        return total / static_cast<double>(count);
    };

    // Anti-blotch invariant: grain is spatially UNIFORM and is NOT gated by the
    // receptivity mask (the x<16 region has receptivity 0 but still receives grain).
    // Uniformity across receptivity is verified in depth by test_filmic_grain_uniform_softlight.
    assert(mean_delta(grained, 0, 16) > 1.0e-3);
    // Tonal placement: the midtone band (0.38) is grainier than the highlight band (0.72).
    assert(mean_delta(grained, 16, 32) > mean_delta(grained, 32, 48));
}

void test_filmic_halation_profile_geometry_and_colour() {
    // Halation blur radii are resolution-scaled (relative to a 2048px reference), so the
    // glow only reaches a meaningful distance on a production-scale image. Use a bright
    // disc on a larger field and sample the glow ring just outside the disc edge.
    const int w = 160, h = 160;
    const int cx = 80, cy = 80, rad = 12;
    dfee::Image rgb(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int dx = x - cx, dy = y - cy;
            const bool inside = dx * dx + dy * dy <= rad * rad;
            rgb.at(x, y, 0) = inside ? 1.0F : 0.02F;
            rgb.at(x, y, 1) = inside ? 0.95F : 0.02F;
            rgb.at(x, y, 2) = inside ? 0.88F : 0.02F;
        }
    }

    dfee::LuminanceImage luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);
    dfee::SpatialMasks masks;
    masks.halation_source_mask = dfee::LuminanceImage(w, h);
    masks.halation_receiver_mask = dfee::LuminanceImage(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= rad * rad) {
                masks.halation_source_mask.at(x, y) = 1.0F;
            }
        }
    }
    for (float& value : masks.halation_receiver_mask.values) {
        value = 1.0F;
    }

    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.8F;
    effects.bloom_strength = 0.0F;
    effects.halation_trigger = "specular_only";
    effects.halation_radius_inner = 40.0F;
    effects.halation_radius_outer = 120.0F;
    effects.halation_warm_core = {1.0F, 0.45F, 0.10F};
    effects.halation_red_fringe = {1.0F, 0.05F, 0.00F};

    const dfee::FilmRenderer renderer;
    const auto warm = renderer.apply_filmic_halation_bloom(rgb, zones, masks, effects);
    effects.halation_warm_core = {0.0F, 0.0F, 1.0F};
    effects.halation_red_fringe = {0.0F, 0.0F, 1.0F};
    const auto blue = renderer.apply_filmic_halation_bloom(rgb, zones, masks, effects);

    // Average the glow over a thin ring just outside the disc (robust to blur profile).
    const auto ring_delta = [&](const dfee::Image& out, int ch) {
        double sum = 0.0;
        int count = 0;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int dx = x - cx, dy = y - cy;
                const int d2 = dx * dx + dy * dy;
                if (d2 > (rad + 1) * (rad + 1) && d2 <= (rad + 8) * (rad + 8)) {
                    sum += static_cast<double>(out.at(x, y, ch)) - rgb.at(x, y, ch);
                    ++count;
                }
            }
        }
        return static_cast<float>(sum / std::max(1, count));
    };
    const float warm_red_delta = ring_delta(warm, 0);
    const float warm_blue_delta = ring_delta(warm, 2);
    const float blue_red_delta = ring_delta(blue, 0);
    const float blue_blue_delta = ring_delta(blue, 2);
    assert(warm_red_delta > 1.0e-4F);            // glow actually reaches the ring
    assert(warm_red_delta > warm_blue_delta);    // warm core tints red > blue
    assert(blue_blue_delta > blue_red_delta);    // blue core tints blue > red
}

void test_luminance_chroma_coupling() {
    dfee::Image rgb(3, 1, 3);
    rgb.pixels = {
        0.12F, 0.07F, 0.03F,
        0.82F, 0.70F, 0.42F,
        0.92F, 0.78F, 0.70F,
    };

    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.film_color = 100.0F;
    response.chroma_coupling = {
        {"hi_rolloff_start", 0.75F},
        {"hi_rolloff_rate", 1.5F},
        {"hi_compression", 0.48F},
        {"sh_rolloff_start", 0.18F},
        {"sh_compression", 0.43F},
        {"hi_hue_conv_rad", 0.30F},
        {"hi_hue_conv_str", 0.20F},
    };

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_luminance_chroma_coupling(rgb, response);
    const auto src_lch = dfee::oklab_to_oklch(dfee::rgb_to_oklab(rgb));
    const auto dst_lch = dfee::oklab_to_oklch(dfee::rgb_to_oklab(adjusted));

    assert(dst_lch.at(0, 0, 1) < src_lch.at(0, 0, 1));
    assert(dst_lch.at(2, 0, 1) < src_lch.at(2, 0, 1));
    assert(std::fabs(dst_lch.at(2, 0, 2) - src_lch.at(2, 0, 2)) > 1.0e-4F);
}

void test_acutance_shaping() {
    dfee::Image rgb(8, 8, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            const float base = x < 4 ? 0.25F : 0.65F;
            const float lift = (x >= 2 && x < 6 && y >= 2 && y < 6) ? 0.03F : 0.0F;
            for (int channel = 0; channel < 3; ++channel) {
                rgb.at(x, y, channel) = base + lift;
            }
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.edge_softening = 0.12F;
    effects.sharpness = 0.55F;
    effects.sharpness_mask = 0.5F;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_acutance_shaping(rgb, effects);
    const auto src_l = dfee::rgb_to_oklab(rgb);
    const auto dst_l = dfee::rgb_to_oklab(adjusted);

    assert(std::fabs(dst_l.at(4, 4, 0) - src_l.at(4, 4, 0)) > 1.0e-4F);
    assert(std::fabs((dst_l.at(4, 4, 0) - dst_l.at(3, 4, 0)) - (src_l.at(4, 4, 0) - src_l.at(3, 4, 0))) > 1.0e-4F);
}

void test_clarity() {
    dfee::Image rgb(32, 32, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            float value = 0.45F;
            if (x >= 16) {
                value += 0.06F;
            }
            if (x >= 8 && x < 24 && y >= 8 && y < 24) {
                value += 0.03F;
            }
            for (int channel = 0; channel < 3; ++channel) {
                rgb.at(x, y, channel) = value;
            }
        }
    }

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_clarity(rgb, 40.0F);
    assert(channel_stddev_gamma(adjusted, 0) > channel_stddev_gamma(rgb, 0));
}

void test_texture() {
    dfee::Image rgb(32, 32, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            const float value = 0.45F + (((x + y) % 2) == 0 ? 0.0F : 0.04F);
            for (int channel = 0; channel < 3; ++channel) {
                rgb.at(x, y, channel) = value;
            }
        }
    }

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_texture(rgb, 45.0F);
    assert(channel_stddev_gamma(adjusted, 0) > channel_stddev_gamma(rgb, 0));
}

void test_dehaze() {
    dfee::Image rgb(32, 32, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            const float base = 0.15F + 0.55F * static_cast<float>(x) / 31.0F;
            const float value = base * (1.0F - 0.18F) + 0.18F * 0.9F;
            rgb.at(x, y, 0) = value;
            rgb.at(x, y, 1) = value;
            rgb.at(x, y, 2) = value;
        }
    }
    for (int y = 10; y < 22; ++y) {
        for (int x = 10; x < 22; ++x) {
            rgb.at(x, y, 0) *= 0.55F;
            rgb.at(x, y, 1) *= 0.60F;
            rgb.at(x, y, 2) *= 0.70F;
        }
    }

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_dehaze(rgb, 45.0F);
    assert(gamma_luminance_stddev(adjusted) > gamma_luminance_stddev(rgb));
}

void test_halation_bloom() {
    dfee::Image rgb(64, 64, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.08F;
            rgb.at(x, y, 1) = 0.08F;
            rgb.at(x, y, 2) = 0.08F;
        }
    }
    for (int y = 24; y < 40; ++y) {
        for (int x = 24; x < 40; ++x) {
            rgb.at(x, y, 0) = 0.92F;
            rgb.at(x, y, 1) = 0.88F;
            rgb.at(x, y, 2) = 0.82F;
        }
    }
    for (int y = 28; y < 36; ++y) {
        for (int x = 28; x < 36; ++x) {
            rgb.at(x, y, 0) = 1.0F;
            rgb.at(x, y, 1) = 0.98F;
            rgb.at(x, y, 2) = 0.92F;
        }
    }

    dfee::ZoneMasks zone_masks;
    for (auto& zone : zone_masks.zones) {
        zone = dfee::LuminanceImage(rgb.width, rgb.height);
    }
    dfee::SpatialMasks spatial_masks;
    spatial_masks.halation_source_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    spatial_masks.halation_receiver_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    const auto luminance = dfee::compute_luminance(rgb);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            if (x >= 30 && x < 34 && y >= 30 && y < 34) {
                spatial_masks.halation_source_mask.at(x, y) = 1.0F;
            }
            if (x >= 20 && x < 44 && y >= 20 && y < 44) {
                spatial_masks.halation_receiver_mask.at(x, y) = 1.0F - luminance.at(x, y);
            }
            zone_masks.zones[5].at(x, y) = dfee::clamp01((luminance.at(x, y) - 0.6F) / 0.4F);
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.35F;
    effects.bloom_strength = 0.22F;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_halation_bloom(rgb, zone_masks, spatial_masks, effects);

    double mean_abs_delta = 0.0;
    float max_abs_delta = 0.0F;
    for (std::size_t i = 0; i < rgb.value_count(); ++i) {
        const float delta = std::fabs(adjusted.pixels[i] - rgb.pixels[i]);
        mean_abs_delta += delta;
        max_abs_delta = std::max(max_abs_delta, delta);
    }
    mean_abs_delta /= static_cast<double>(rgb.value_count());

    assert(mean_abs_delta > 1.0e-5);
    assert(max_abs_delta > 1.0e-3F);
    assert(adjusted.at(30, 30, 0) >= adjusted.at(30, 30, 2));
}

void test_filmic_halation_bloom_compresses_and_diffuses_highlights() {
    dfee::Image rgb(96, 96, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.09F;
            rgb.at(x, y, 1) = 0.09F;
            rgb.at(x, y, 2) = 0.09F;
        }
    }
    for (int y = 40; y < 56; ++y) {
        for (int x = 40; x < 56; ++x) {
            rgb.at(x, y, 0) = 0.96F;
            rgb.at(x, y, 1) = 0.94F;
            rgb.at(x, y, 2) = 0.88F;
        }
    }

    dfee::ZoneMasks zone_masks;
    for (auto& zone : zone_masks.zones) {
        zone = dfee::LuminanceImage(rgb.width, rgb.height);
    }
    dfee::SpatialMasks spatial_masks;
    spatial_masks.halation_source_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    spatial_masks.halation_receiver_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    const auto luminance = dfee::compute_luminance(rgb);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            if (x >= 44 && x < 52 && y >= 44 && y < 52) {
                spatial_masks.halation_source_mask.at(x, y) = 1.0F;
            }
            if (x >= 32 && x < 64 && y >= 32 && y < 64) {
                spatial_masks.halation_receiver_mask.at(x, y) = 1.0F - luminance.at(x, y);
            }
            zone_masks.zones[5].at(x, y) = dfee::clamp01((luminance.at(x, y) - 0.58F) / 0.34F);
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.65F;
    effects.bloom_strength = 0.70F;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_filmic_halation_bloom(rgb, zone_masks, spatial_masks, effects);

    const auto luma = [](const dfee::Image& image, const int x, const int y) {
        return 0.2126F * image.at(x, y, 0) + 0.7152F * image.at(x, y, 1) + 0.0722F * image.at(x, y, 2);
    };

    // filmic halation/bloom is now an additive warm glow (it must be visible): the bright
    // source blooms rather than being darkened away, and stays within range (soft-clipped,
    // never blows past 1.0).
    assert(luma(adjusted, 48, 48) >= luma(rgb, 48, 48) - 0.02F);
    assert(adjusted.at(48, 48, 0) <= 1.0F && adjusted.at(48, 48, 1) <= 1.0F &&
           adjusted.at(48, 48, 2) <= 1.0F);
    // The dark ring beside the source picks up a warm halo (the halation signature).
    assert(luma(adjusted, 35, 48) > luma(rgb, 35, 48));
    assert(adjusted.at(35, 48, 0) > adjusted.at(35, 48, 1));
    assert(adjusted.at(35, 48, 1) > adjusted.at(35, 48, 2));
    assert(luma(adjusted, 8, 8) < luma(rgb, 8, 8) + 1.0e-4F);
}

void test_film_grain_determinism() {
    dfee::Image rgb(32, 32, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.20F + 0.40F * static_cast<float>(x) / 31.0F;
            rgb.at(x, y, 1) = 0.18F + 0.45F * static_cast<float>(y) / 31.0F;
            rgb.at(x, y, 2) = 0.16F + 0.35F * static_cast<float>(x + y) / 62.0F;
        }
    }

    dfee::SpatialMasks spatial_masks;
    spatial_masks.grain_receptivity_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            spatial_masks.grain_receptivity_mask.at(x, y) = 0.85F;
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.65F;
    effects.grain_size = 0.55F;
    effects.grain_roughness = 0.45F;
    effects.grain_chroma_strength = 0.12F;

    const dfee::FilmRenderer renderer;
    const auto first = renderer.apply_film_grain(rgb, spatial_masks, effects);
    const auto second = renderer.apply_film_grain(rgb, spatial_masks, effects);

    assert(first.pixels == second.pixels);

    double mean_abs_delta = 0.0;
    for (std::size_t i = 0; i < rgb.value_count(); ++i) {
        mean_abs_delta += std::fabs(first.pixels[i] - rgb.pixels[i]);
    }
    mean_abs_delta /= static_cast<double>(rgb.value_count());
    assert(mean_abs_delta > 1.0e-5);

    bool channel_difference_found = false;
    for (std::size_t i = 0; i < first.pixel_count(); ++i) {
        const float rg = std::fabs(first.pixels[i * 3 + 0] - first.pixels[i * 3 + 1]);
        const float gb = std::fabs(first.pixels[i * 3 + 1] - first.pixels[i * 3 + 2]);
        if (rg > 1.0e-5F || gb > 1.0e-5F) {
            channel_difference_found = true;
            break;
        }
    }
    assert(channel_difference_found);
}

void test_filmic_grain_density_response_and_stock_character() {
    dfee::Image rgb(48, 48, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            float value = 0.45F;
            if (x < 16) {
                value = 0.12F;
            } else if (x >= 32) {
                value = 0.88F;
            }
            rgb.at(x, y, 0) = value;
            rgb.at(x, y, 1) = value;
            rgb.at(x, y, 2) = value;
        }
    }

    dfee::SpatialMasks spatial_masks;
    spatial_masks.grain_receptivity_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            spatial_masks.grain_receptivity_mask.at(x, y) = 1.0F;
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.62F;
    effects.grain_size = 0.62F;
    effects.grain_roughness = 0.55F;
    effects.grain_chroma_strength = 0.12F;
    effects.grain_seed = 12345U;

    const dfee::FilmRenderer renderer;
    const auto first = renderer.apply_filmic_grain(rgb, spatial_masks, effects);
    const auto second = renderer.apply_filmic_grain(rgb, spatial_masks, effects);
    assert(first.pixels == second.pixels);

    const auto region_delta = [](const dfee::Image& source, const dfee::Image& adjusted, const int x0, const int x1) {
        double total = 0.0;
        std::size_t count = 0;
        for (int y = 0; y < source.height; ++y) {
            for (int x = x0; x < x1; ++x) {
                for (int c = 0; c < 3; ++c) {
                    total += std::fabs(adjusted.at(x, y, c) - source.at(x, y, c));
                    ++count;
                }
            }
        }
        return static_cast<float>(total / static_cast<double>(count));
    };

    const float shadow_delta = region_delta(rgb, first, 0, 16);
    const float mid_delta = region_delta(rgb, first, 16, 32);
    const float highlight_delta = region_delta(rgb, first, 32, 48);
    assert(mid_delta > highlight_delta * 1.7F);
    assert(shadow_delta > highlight_delta * 1.2F);

    dfee::MaterialEffectsPlan fine = effects;
    fine.grain_strength = 0.14F;
    fine.grain_size = 0.14F;
    fine.grain_roughness = 0.22F;
    fine.grain_chroma_strength = 0.01F;
    fine.grain_seed = 12345U;
    const auto fine_adjusted = renderer.apply_filmic_grain(rgb, spatial_masks, fine);
    assert(region_delta(rgb, first, 16, 32) > region_delta(rgb, fine_adjusted, 16, 32) * 2.0F);

    dfee::MaterialEffectsPlan mono = effects;
    mono.grain_chroma_strength = 0.0F;
    mono.grain_seed = 777U;
    const auto mono_adjusted = renderer.apply_filmic_grain(rgb, spatial_masks, mono);
    for (std::size_t i = 0; i < mono_adjusted.pixel_count(); ++i) {
        const float r_delta = mono_adjusted.pixels[i * 3 + 0] - rgb.pixels[i * 3 + 0];
        const float g_delta = mono_adjusted.pixels[i * 3 + 1] - rgb.pixels[i * 3 + 1];
        const float b_delta = mono_adjusted.pixels[i * 3 + 2] - rgb.pixels[i * 3 + 2];
        assert(std::fabs(r_delta - g_delta) < 3.0e-3F);
        assert(std::fabs(g_delta - b_delta) < 3.0e-3F);
    }
}

void test_filmic_grain_density_domain_preserves_flat_mean_and_endpoints() {
    constexpr int kWidth = 256;
    constexpr int kHeight = 128;
    dfee::Image rgb(kWidth, kHeight, 3);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const float value = x == 0 ? 0.0F : (x == kWidth - 1 ? 1.0F : 0.36F);
            rgb.at(x, y, 0) = value;
            rgb.at(x, y, 1) = value;
            rgb.at(x, y, 2) = value;
        }
    }

    dfee::SpatialMasks masks;
    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.85F;
    effects.grain_size = 0.55F;
    effects.grain_roughness = 0.40F;
    effects.grain_chroma_strength = 0.0F;
    effects.grain_seed = 918273U;

    const dfee::FilmRenderer renderer;
    const auto out = renderer.apply_filmic_grain(rgb, masks, effects);

    double mean = 0.0;
    double variance = 0.0;
    std::size_t count = 0;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 1; x < kWidth - 1; ++x) {
            const double value = out.at(x, y, 1);
            mean += value;
            ++count;
        }
    }
    mean /= static_cast<double>(count);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 1; x < kWidth - 1; ++x) {
            const double delta = out.at(x, y, 1) - mean;
            variance += delta * delta;
        }
    }
    variance /= static_cast<double>(count);

    if (std::fabs(mean - 0.36) > 0.0025) {
        throw std::runtime_error("density grain must preserve flat-patch mean exposure, got " + std::to_string(mean));
    }
    if (!(variance > 1.0e-6)) {
        throw std::runtime_error("density grain must create measurable flat-patch variance");
    }
    for (int y = 0; y < kHeight; ++y) {
        for (int c = 0; c < 3; ++c) {
            if (out.at(0, y, c) != 0.0F || out.at(kWidth - 1, y, c) != 1.0F) {
                throw std::runtime_error("density grain must leave true black and white endpoints unchanged");
            }
        }
    }
}

void test_filmic_grain_avoids_low_frequency_blotches() {
    dfee::Image rgb(96, 96, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.42F;
            rgb.at(x, y, 1) = 0.45F;
            rgb.at(x, y, 2) = 0.50F;
        }
    }

    dfee::SpatialMasks spatial_masks;
    spatial_masks.grain_receptivity_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            spatial_masks.grain_receptivity_mask.at(x, y) = 1.0F;
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = 0.70F;
    effects.grain_size = 0.65F;
    effects.grain_roughness = 0.58F;
    effects.grain_chroma_strength = 0.14F;
    effects.grain_clumpiness = 0.75F;
    effects.grain_micro_grit = 0.34F;
    effects.grain_layer_correlation = 0.55F;
    effects.grain_seed = 24680U;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_filmic_grain(rgb, spatial_masks, effects);

    double sum = 0.0;
    double sum_sq = 0.0;
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            const double delta =
                0.2126 * static_cast<double>(adjusted.at(x, y, 0) - rgb.at(x, y, 0)) +
                0.7152 * static_cast<double>(adjusted.at(x, y, 1) - rgb.at(x, y, 1)) +
                0.0722 * static_cast<double>(adjusted.at(x, y, 2) - rgb.at(x, y, 2));
            sum += delta;
            sum_sq += delta * delta;
        }
    }
    const double count = static_cast<double>(rgb.width * rgb.height);
    const double pixel_std = std::sqrt(std::max(0.0, sum_sq / count - (sum / count) * (sum / count)));

    constexpr int kBlock = 12;
    double block_sum = 0.0;
    double block_sum_sq = 0.0;
    int block_count = 0;
    for (int by = 0; by < rgb.height; by += kBlock) {
        for (int bx = 0; bx < rgb.width; bx += kBlock) {
            double block_delta = 0.0;
            int samples = 0;
            for (int y = by; y < std::min(by + kBlock, rgb.height); ++y) {
                for (int x = bx; x < std::min(bx + kBlock, rgb.width); ++x) {
                    block_delta +=
                        0.2126 * static_cast<double>(adjusted.at(x, y, 0) - rgb.at(x, y, 0)) +
                        0.7152 * static_cast<double>(adjusted.at(x, y, 1) - rgb.at(x, y, 1)) +
                        0.0722 * static_cast<double>(adjusted.at(x, y, 2) - rgb.at(x, y, 2));
                    ++samples;
                }
            }
            const double block_mean = block_delta / static_cast<double>(samples);
            block_sum += block_mean;
            block_sum_sq += block_mean * block_mean;
            ++block_count;
        }
    }
    const double block_mean = block_sum / static_cast<double>(block_count);
    const double block_std = std::sqrt(std::max(0.0, block_sum_sq / static_cast<double>(block_count) - block_mean * block_mean));

    assert(pixel_std > 1.0e-4);
    assert(block_std < pixel_std * 0.22);
}

void test_filmic_grain_roughness_does_not_become_pixel_noise() {
    dfee::Image rgb(160, 120, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.34F;
            rgb.at(x, y, 1) = 0.38F;
            rgb.at(x, y, 2) = 0.42F;
        }
    }

    dfee::SpatialMasks spatial_masks;
    spatial_masks.grain_receptivity_mask = dfee::LuminanceImage(rgb.width, rgb.height);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            spatial_masks.grain_receptivity_mask.at(x, y) = 1.0F;
        }
    }

    dfee::MaterialEffectsPlan smooth;
    smooth.grain_strength = 0.68F;
    smooth.grain_size = 0.95F;
    smooth.grain_roughness = 0.0F;
    smooth.grain_chroma_strength = 0.08F;
    smooth.grain_clumpiness = 0.45F;
    smooth.grain_micro_grit = 0.02F;
    smooth.grain_layer_correlation = 0.72F;
    smooth.grain_seed = 112233U;

    dfee::MaterialEffectsPlan rough = smooth;
    rough.grain_roughness = 1.0F;

    const dfee::FilmRenderer renderer;
    const auto smooth_adjusted = renderer.apply_filmic_grain(rgb, spatial_masks, smooth);
    const auto rough_adjusted = renderer.apply_filmic_grain(rgb, spatial_masks, rough);

    const auto neighbor_energy = [](const dfee::Image& source, const dfee::Image& adjusted) {
        double total = 0.0;
        std::size_t count = 0;
        for (int y = 0; y < source.height; ++y) {
            double previous_delta = 0.0;
            for (int x = 0; x < source.width; ++x) {
                const double delta =
                    0.2126 * static_cast<double>(adjusted.at(x, y, 0) - source.at(x, y, 0)) +
                    0.7152 * static_cast<double>(adjusted.at(x, y, 1) - source.at(x, y, 1)) +
                    0.0722 * static_cast<double>(adjusted.at(x, y, 2) - source.at(x, y, 2));
                if (x > 0) {
                    total += std::fabs(delta - previous_delta);
                    ++count;
                }
                previous_delta = delta;
            }
        }
        return total / static_cast<double>(count);
    };

    const double smooth_neighbor_energy = neighbor_energy(rgb, smooth_adjusted);
    const double rough_neighbor_energy = neighbor_energy(rgb, rough_adjusted);
    assert(smooth_neighbor_energy > 1.0e-5);
    assert(rough_neighbor_energy < smooth_neighbor_energy * 1.45);
}

void test_filmic_high_speed_grain_remains_bounded() {
    constexpr int kWidth = 256;
    constexpr int kHeight = 192;
    dfee::Image rgb(kWidth, kHeight, 3);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            rgb.at(x, y, 0) = rgb.at(x, y, 1) = rgb.at(x, y, 2) = 0.42F;
        }
    }

    dfee::SpatialMasks masks;
    masks.grain_receptivity_mask = dfee::LuminanceImage(kWidth, kHeight);
    dfee::MaterialEffectsPlan delta_3200;
    delta_3200.grain_strength = 0.54F;
    delta_3200.grain_size = 0.64F;
    delta_3200.grain_roughness = 0.38F;
    delta_3200.grain_chroma_strength = 0.0F;
    delta_3200.grain_target_pgi = 56.0F;
    delta_3200.grain_peak_zone = "midtones_heavy";
    delta_3200.grain_shadow_response = 0.84F;
    delta_3200.grain_midtone_response = 1.05F;
    delta_3200.grain_highlight_response = 0.28F;
    delta_3200.grain_underexposure_coarsening = 0.32F;
    delta_3200.grain_overexposure_smoothing = 0.20F;
    delta_3200.grain_seed = 3200U;

    dfee::MaterialEffectsPlan overloaded = delta_3200;
    overloaded.grain_strength = 2.0F;
    overloaded.grain_target_pgi = 100.0F;

    const dfee::FilmRenderer renderer;
    const auto baseline = renderer.apply_filmic_grain(rgb, masks, delta_3200);
    const auto stress = renderer.apply_filmic_grain(rgb, masks, overloaded);
    const auto standard_deviation = [](const dfee::Image& image) {
        double sum = 0.0;
        double sum_sq = 0.0;
        for (const float value : image.pixels) {
            sum += value;
            sum_sq += static_cast<double>(value) * value;
        }
        const double count = static_cast<double>(image.value_count());
        return std::sqrt(std::max(0.0, sum_sq / count - (sum / count) * (sum / count)));
    };
    const double baseline_std = standard_deviation(baseline);
    const double stress_std = standard_deviation(stress);
    assert(baseline_std > 1.0e-3);
    assert(stress_std < baseline_std * 1.20);
}

void test_print_per_channel_curve() {
    dfee::Image img(3, 1, 3);
    const auto set_gray = [&](int x, float v) { img.at(x, 0, 0) = v; img.at(x, 0, 1) = v; img.at(x, 0, 2) = v; };
    set_gray(0, 0.10F); set_gray(1, 0.50F); set_gray(2, 0.90F);

    // Neutral print plan: every other stage off, so only the per-channel curve acts.
    const auto neutral_pf = [] {
        dfee::PrintFinishPlan pf;
        pf.strength = 1.0F;
        pf.shadow_lift = 0.0F;
        pf.contrast_boost = 1.0F;
        pf.highlight_rolloff = 1.0F;   // nothing above 1.0 -> no rolloff
        pf.toe_depth = 0.0F;
        pf.saturation_scale = 1.0F;
        return pf;
    };
    const dfee::FilmRenderer renderer;

    // Identity (print_toe == print_shoulder == 0): a neutral ramp stays neutral.
    {
        auto pf = neutral_pf();
        const auto out = renderer.apply_print_finish(img, pf);
        for (int x = 0; x < 3; ++x) {
            assert(std::fabs(out.at(x, 0, 0) - out.at(x, 0, 2)) < 2.0e-3F);
        }
    }
    // A per-channel curve puts colour into the tone scale: a neutral input becomes
    // non-neutral (R != B) where the blue channel's curve differs.
    {
        auto pf = neutral_pf();
        pf.print_toe = 0.4F;
        pf.print_shoulder = 0.5F;
        pf.channel_shoulder_mult = {1.0F, 1.0F, 1.6F}; // blue differs
        const auto out = renderer.apply_print_finish(img, pf);
        assert(std::fabs(out.at(1, 0, 0) - out.at(1, 0, 2)) > 1.0e-2F); // mid gains colour
        assert(std::fabs(out.at(2, 0, 0) - out.at(2, 0, 2)) > 5.0e-3F); // highlight too
    }
}

void test_print_v2_material_response() {
    dfee::Image ramp(257, 1, 3);
    for (int x = 0; x < ramp.width; ++x) {
        const float value = static_cast<float>(x) / static_cast<float>(ramp.width - 1);
        ramp.at(x, 0, 0) = value;
        ramp.at(x, 0, 1) = value;
        ramp.at(x, 0, 2) = value;
    }

    dfee::PrintFinishPlan pf;
    pf.use_print_v2 = true;
    pf.strength = 1.0F;
    pf.characteristic_curve = {
        .gamma = 1.04F,
        .latitude_stops = 6.2F,
        .toe_onset = 1.9F,
        .toe_hardness = 0.9F,
        .shoulder_onset = 1.7F,
        .shoulder_hardness = 1.0F,
        .d_min = 0.012F,
        .d_max = 0.985F,
    };
    pf.chroma_scale = 1.0F;
    pf.shadow_chroma_scale = 1.0F;
    pf.highlight_chroma_scale = 1.0F;
    const dfee::FilmRenderer renderer;

    // Zero strength is exact identity, which makes print strength safe for recipes
    // and allows users to audition a stock without changing source placement.
    auto disabled = pf;
    disabled.strength = 0.0F;
    const auto identity = renderer.apply_print_finish(ramp, disabled);
    assert(identity.pixels == ramp.pixels);

    const auto printed = renderer.apply_print_finish(ramp, pf);
    float previous = -1.0F;
    for (int x = 0; x < ramp.width; ++x) {
        const float r = printed.at(x, 0, 0);
        const float g = printed.at(x, 0, 1);
        const float b = printed.at(x, 0, 2);
        assert(r >= previous - 1.0e-5F);
        assert(r >= 0.0F && r <= 1.0F);
        assert(std::fabs(r - g) < 1.0e-5F);
        assert(std::fabs(r - b) < 1.0e-5F);
        previous = r;
    }
    // The material curve leaves useful separation close to both endpoints rather
    // than flattening the toe or shoulder into a hard global clip.
    assert(printed.at(4, 0, 0) > printed.at(0, 0, 0));
    assert(printed.at(252, 0, 0) < printed.at(256, 0, 0));

    // A material that matches the neutral print aim must not re-develop a
    // display-referred source. It is an exact tone delta before the colour step.
    auto neutral_aim = pf;
    neutral_aim.characteristic_curve = {
        .gamma = 1.0F,
        .latitude_stops = 6.4F,
        .toe_onset = 2.0F,
        .toe_hardness = 0.85F,
        .shoulder_onset = 1.8F,
        .shoulder_hardness = 0.95F,
        .d_min = 0.0F,
        .d_max = 1.0F,
    };
    const auto neutral_output = renderer.apply_print_finish(ramp, neutral_aim);
    for (std::size_t i = 0; i < ramp.value_count(); ++i) {
        assert(std::fabs(neutral_output.pixels[i] - ramp.pixels[i]) < 2.0e-4F);
    }

    auto open_paper = pf;
    open_paper.print_black_point = 100.0F;
    const auto opened = renderer.apply_print_finish(ramp, open_paper);
    // Paper black changes a visible lower-tone sample, not merely histogram bins
    // at the mathematical zero endpoint.
    assert(opened.at(16, 0, 0) > printed.at(16, 0, 0) + 2.0e-3F);

    auto timed = pf;
    timed.print_c = 100.0F;
    timed.print_m = -100.0F;
    timed.print_y = 100.0F;
    const auto timing_extreme = renderer.apply_print_finish(ramp, timed);
    for (float value : timing_extreme.pixels) {
        assert(std::isfinite(value));
        assert(value >= 0.0F && value <= 1.0F);
    }
}

void test_print_v2_profile_roles() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto camera_stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto print_2383 = dfee::load_print_stock_profile(
        repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    const auto print_2393 = dfee::load_print_stock_profile(
        repo_root / "profiles" / "print_stocks" / "kodak_2393.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.3F;
    input.tonal_distribution.shadow_depth = 0.08F;
    const dfee::RenderPlanSolver solver;
    const auto plan_2383 = solver.solve(input, camera_stock, {}, &print_2383);
    const auto plan_2393 = solver.solve(input, camera_stock, {}, &print_2393);
    assert(plan_2383.print_finish.has_value());
    assert(plan_2393.print_finish.has_value());
    check(plan_2383.print_finish->use_print_density, "2383 uses the density print model");
    check(plan_2393.print_finish->use_print_v2, "2393 stays on print_v2");
}

void test_print_finish() {
    dfee::Image rgb(8, 8, 3);
    for (int y = 0; y < rgb.height; ++y) {
        for (int x = 0; x < rgb.width; ++x) {
            rgb.at(x, y, 0) = 0.12F + 0.08F * static_cast<float>(x) / 7.0F;
            rgb.at(x, y, 1) = 0.10F + 0.55F * static_cast<float>(y) / 7.0F;
            rgb.at(x, y, 2) = 0.18F + 0.70F * static_cast<float>(x + y) / 14.0F;
        }
    }
    rgb.at(7, 7, 0) = 0.92F;
    rgb.at(7, 7, 1) = 0.88F;
    rgb.at(7, 7, 2) = 0.84F;

    dfee::PrintFinishPlan pf;
    pf.strength = 0.9F;
    pf.print_c = 2.0F;
    pf.print_m = -1.0F;
    pf.print_y = 3.0F;
    pf.print_contrast = 10.0F;
    pf.print_black_point = -2.0F;
    pf.shadow_lift = 0.03F;
    pf.contrast_boost = 1.15F;
    pf.highlight_rolloff = 0.78F;
    pf.highlight_rolloff_rate = 2.0F;
    pf.shadow_bias_lab = {0.0F, 0.8F, 1.2F};
    pf.midtone_bias_lab = {0.0F, 0.3F, 0.2F};
    pf.highlight_bias_lab = {0.0F, -0.4F, -0.6F};
    pf.red_boost = 0.2F;
    pf.blue_suppression = 0.1F;
    pf.green_shift = 0.05F;
    pf.saturation_scale = 1.08F;
    pf.grain_strength = 0.10F;
    pf.grain_size = 0.35F;

    const dfee::FilmRenderer renderer;
    const auto adjusted = renderer.apply_print_finish(rgb, pf);

    const float src_shadow = 0.2126F * rgb.at(0, 0, 0) + 0.7152F * rgb.at(0, 0, 1) + 0.0722F * rgb.at(0, 0, 2);
    const float dst_shadow = 0.2126F * adjusted.at(0, 0, 0) + 0.7152F * adjusted.at(0, 0, 1) + 0.0722F * adjusted.at(0, 0, 2);
    assert(dst_shadow > src_shadow);

    const auto src_oklab = dfee::rgb_to_oklab(rgb);
    const auto dst_oklab = dfee::rgb_to_oklab(adjusted);
    assert(std::fabs(dst_oklab.at(2, 2, 1) - src_oklab.at(2, 2, 1)) > 1.0e-4F);
    const float src_mid_spread = std::max({rgb.at(4, 4, 0), rgb.at(4, 4, 1), rgb.at(4, 4, 2)}) -
        std::min({rgb.at(4, 4, 0), rgb.at(4, 4, 1), rgb.at(4, 4, 2)});
    const float dst_mid_spread = std::max({adjusted.at(4, 4, 0), adjusted.at(4, 4, 1), adjusted.at(4, 4, 2)}) -
        std::min({adjusted.at(4, 4, 0), adjusted.at(4, 4, 1), adjusted.at(4, 4, 2)});
    assert(dst_mid_spread < src_mid_spread);

    double mean_abs_delta = 0.0;
    for (std::size_t i = 0; i < rgb.value_count(); ++i) {
        mean_abs_delta += std::fabs(adjusted.pixels[i] - rgb.pixels[i]);
        assert(adjusted.pixels[i] >= 0.0F && adjusted.pixels[i] <= 1.0F);
    }
    mean_abs_delta /= static_cast<double>(rgb.value_count());
    assert(mean_abs_delta > 1.0e-4);
}

void test_profile_loading() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "astia_100.yaml");
    const auto print = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    assert(!stock.stock_id.empty());
    assert(!stock.stock_name.empty());
    assert(!print.print_stock_id.empty());
    assert(!print.print_stock_name.empty());

    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.30F;
    input.tonal_distribution.shadow_depth = 0.08F;
    input.tonal_distribution.luma_p95 = 0.72F;
    input.raw_iso = 400;
    const dfee::RenderPlanSolver solver;
    const auto stocks = dfee::list_film_stock_profiles(repo_root / "profiles" / "stocks");
    assert(stocks.size() >= 25U);
    for (const auto& active_stock : stocks) {
        const auto plan = solver.solve(input, active_stock);
        assert(std::isfinite(plan.film_response.yellow_green_muting));
        assert(std::isfinite(plan.material_effects.grain_texture_masking));
        assert(plan.material_effects.grain_peak_zone == active_stock.string_values.at("grain.peak_zone"));
        assert(plan.material_effects.halation_trigger == active_stock.string_values.at("halation.trigger"));
        assert(std::fabs(plan.material_effects.halation_radius_inner - active_stock.numeric_values.at("halation.radius_inner")) < 1.0e-5F);
        assert(std::fabs(plan.material_effects.halation_radius_outer - active_stock.numeric_values.at("halation.radius_outer")) < 1.0e-5F);
        assert(std::fabs(plan.film_response.yellow_green_muting - active_stock.numeric_values.at("hue_saturation_response.yellow_green_muting")) < 1.0e-5F);
        // Panchromatic weights are a B&W concept; only B&W stocks specify them. When a
        // stock omits them the plan keeps its defaults, so only assert the match if present.
        if (active_stock.numeric_values.count("color_response.pan_weight_r") != 0U) {
            assert(std::fabs(plan.film_response.pan_weight_r - active_stock.numeric_values.at("color_response.pan_weight_r")) < 1.0e-5F);
            assert(std::fabs(plan.film_response.pan_weight_g - active_stock.numeric_values.at("color_response.pan_weight_g")) < 1.0e-5F);
            assert(std::fabs(plan.film_response.pan_weight_b - active_stock.numeric_values.at("color_response.pan_weight_b")) < 1.0e-5F);
        }
    }

    dfee::EngineSession session(repo_root);
    const auto listing = session.list_profiles();
    assert(!listing.stocks.empty());
    assert(!listing.print_stocks.empty());
    assert(listing.engine.engine_version == dfee::kEngineVersion);
    assert(!listing.engine.timings.empty());
    assert(listing.engine.metadata_json.find("list_profiles_total") != std::string::npos);
    // The desktop needs each stock's design light for "Film sees: Shooting light".
    const auto design_light = [&](const std::string& id) {
        for (const auto& s : listing.stocks) if (s.stock_id == id) return s.design_illuminant_k;
        return -1.0F;
    };
    check(design_light("cinestill_800t") == 3200.0F, "800T lists its tungsten design light");
    check(design_light("portra_400") == 5500.0F, "a stock without one lists daylight");

    const auto invalid_stock_path = repo_root / "profiles" / "stocks" / "native_invalid_stock.yaml";
    const auto invalid_print_path = repo_root / "profiles" / "print_stocks" / "native_invalid_print.yaml";
    struct CleanupGuard {
        std::filesystem::path stock_path;
        std::filesystem::path print_path;
        ~CleanupGuard() {
            std::filesystem::remove(stock_path);
            std::filesystem::remove(print_path);
        }
    } cleanup_guard{invalid_stock_path, invalid_print_path};

    {
        std::ofstream out(invalid_stock_path, std::ios::binary);
        out << "stock_id: native_invalid_stock\n";
        out << "stock_name: Native Invalid Stock\n";
        out << "stock_type: invalid_kind\n";
        out << "adaptation: 1\n";
    }
    {
        std::ofstream out(invalid_print_path, std::ios::binary);
        out << "print_stock_id: native_invalid_print\n";
        out << "print_stock_name: Native Invalid Print\n";
        out << "tone: [1, 2, 3]\n";
    }

    bool invalid_stock_threw = false;
    try {
        (void)dfee::load_film_stock_profile(invalid_stock_path);
    } catch (const std::exception&) {
        invalid_stock_threw = true;
    }
    assert(invalid_stock_threw);

    bool invalid_print_threw = false;
    try {
        (void)dfee::load_print_stock_profile(invalid_print_path);
    } catch (const std::exception&) {
        invalid_print_threw = true;
    }
    assert(invalid_print_threw);

    const auto listed_stocks = dfee::list_film_stock_profiles(repo_root / "profiles" / "stocks");
    for (const auto& listed_stock : listed_stocks) {
        assert(listed_stock.stock_id != "native_invalid_stock");
    }
    const auto listed_print_stocks = dfee::list_print_stock_profiles(repo_root / "profiles" / "print_stocks");
    for (const auto& listed_print : listed_print_stocks) {
        assert(listed_print.print_stock_id != "native_invalid_print");
    }

    const auto selected = session.select_file({.filename = "DSC00246.ARW"});
    assert(selected.ok);
    assert(!selected.engine.timings.empty());
    assert(selected.engine.metadata_json.find("select_file_total") != std::string::npos);
    const auto initial_cache = session.cache_state();
    assert(initial_cache.ok);
    assert(initial_cache.cache.selected_filename == "DSC00246.ARW");
    // select_file eagerly warms the draft decode, preview and raw-preview JPEG caches
    // (session-owned decode caches); only the full-resolution decode stays lazy.
    assert(initial_cache.cache.draft_decode_cached);
    assert(initial_cache.cache.preview_cached);
    assert(initial_cache.cache.raw_preview_jpeg_cached);
    assert(!initial_cache.cache.full_decode_cached);

    const auto metadata = session.read_raw_metadata({.filename = "DSC00246.ARW"});
#if DFEE_HAS_LIBRAW
    assert(metadata.ok);
    assert(metadata.metadata.image_width > 0);
    assert(metadata.metadata.raw_width > 0);
    assert(!metadata.metadata.metadata_json.empty());

    const auto draft_decode = session.decode_raw({.filename = "DSC00246.ARW", .draft_mode = true});
    assert(draft_decode.ok);
    assert(draft_decode.metadata.image_width == metadata.metadata.image_width);
    assert(draft_decode.metadata.image_height == metadata.metadata.image_height);
    const auto draft_cache = session.cache_state();
    assert(draft_cache.cache.draft_decode_cached);
    assert(draft_cache.cache.preview_cached);
    // raw-preview JPEG was already warmed by select_file above.
    assert(draft_cache.cache.raw_preview_jpeg_cached);
    assert(draft_cache.cache.draft_width == draft_decode.summary.image_width);
    assert(draft_cache.cache.draft_height == draft_decode.summary.image_height);
    assert(draft_cache.cache.preview_width <= draft_cache.cache.draft_width);
    assert(draft_cache.cache.preview_height <= draft_cache.cache.draft_height);

    const auto cached_draft = session.decode_raw({.filename = "DSC00246.ARW", .draft_mode = true});
    assert(cached_draft.ok);
    assert(cached_draft.status == "cached");

    const auto full_decode = session.decode_raw({.filename = "DSC00246.ARW", .draft_mode = false});
    assert(full_decode.ok);
    const auto raw_preview = session.raw_preview({.filename = "DSC00246.ARW", .max_edge = 1024});
    assert(raw_preview.ok);
    assert(raw_preview.content_type == "image/jpeg");
    assert(!raw_preview.jpeg_bytes.empty());
    const auto full_cache = session.cache_state();
    assert(full_cache.cache.raw_preview_jpeg_cached);
    assert(full_cache.cache.raw_preview_jpeg_bytes == raw_preview.jpeg_bytes.size());
    assert(full_cache.cache.full_decode_cached);
    assert(full_cache.cache.full_width == full_decode.summary.image_width);
    assert(full_cache.cache.full_height == full_decode.summary.image_height);

    const auto cached_raw_preview = session.raw_preview({.filename = "DSC00246.ARW", .max_edge = 1024});
    assert(cached_raw_preview.ok);
    assert(cached_raw_preview.status == "cached");
    assert(cached_raw_preview.jpeg_bytes == raw_preview.jpeg_bytes);
#else
    assert(!metadata.ok);
    assert(metadata.error.code == "LIBRAW_UNAVAILABLE");
    const auto failed_decode = session.decode_raw({.filename = "DSC00246.ARW", .draft_mode = true});
    assert(!failed_decode.ok);
    assert(failed_decode.error.code == "LIBRAW_UNAVAILABLE");
#endif
}

void test_color_character_request_fields_default_to_neutral_zero() {
    dfee::NativePreviewRenderRequest request;
    require_close(request.highlight_color_hold, 0.0F, 1.0e-6F);
    require_close(request.shadow_color_retention, 0.0F, 1.0e-6F);
    require_close(request.palette_range, 0.0F, 1.0e-6F);
    require_close(request.emulsion_color_density, 0.0F, 1.0e-6F);

    dfee::SolverControls controls;
    controls.highlight_color_hold = request.highlight_color_hold;
    controls.shadow_color_retention = request.shadow_color_retention;
    controls.palette_range = request.palette_range;
    controls.emulsion_color_density = request.emulsion_color_density;
    require_close(controls.highlight_color_hold, 0.0F, 1.0e-6F);
}

void test_loader_accepts_optional_color_character_group() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const std::filesystem::path stocks_dir = repo_root / "profiles" / "stocks";
    const std::filesystem::path temp_path = stocks_dir / "native_cc_test_stock.yaml";
    struct CleanupGuard {
        std::filesystem::path path;
        ~CleanupGuard() { std::filesystem::remove(path); }
    } cleanup_guard{temp_path};

    {
        std::ofstream out(temp_path, std::ios::binary);
        // Base content mirrors astia_100.yaml so all required sections are present
        out << "stock_id: native_cc_test_stock\n";
        out << "stock_name: Native CC Test Stock\n";
        out << "stock_type: color_negative\n";
        out << "adaptation:\n";
        out << "  base_iso: 400\n";
        out << "  default_strength: 0.85\n";
        out << "  camera_cast_compensation_sensitivity: 0.5\n";
        out << "  highlight_stress_sensitivity: 0.6\n";
        out << "  shadow_noise_sensitivity: 0.4\n";
        out << "tone_response:\n";
        out << "  toe_strength: 0.40\n";
        out << "  toe_length: 0.28\n";
        out << "  midtone_contrast: 1.0\n";
        out << "  shoulder_strength: 0.60\n";
        out << "  highlight_rolloff_start: 0.72\n";
        out << "  black_density_floor: 0.01\n";
        out << "  channel_toe_mult: [1.0, 1.0, 1.0]\n";
        out << "  channel_shoulder_mult: [1.0, 1.0, 1.0]\n";
        out << "  channel_midtone_mult: [1.0, 1.0, 1.0]\n";
        out << "color_response:\n";
        out << "  shadow_bias_lab: [0.0, 0.0, 0.0]\n";
        out << "  midtone_bias_lab: [0.0, 0.0, 0.0]\n";
        out << "  highlight_bias_lab: [0.0, 0.0, 0.0]\n";
        out << "  blue_cast_suppression: 0.1\n";
        out << "  green_magenta_stabilization: 0.1\n";
        out << "  pan_weight_r: 0.299\n";
        out << "  pan_weight_g: 0.587\n";
        out << "  pan_weight_b: 0.114\n";
        out << "hue_saturation_response:\n";
        out << "  saturation_boost: 1.0\n";
        out << "  red_orange_midtone_compression: 0.2\n";
        out << "  yellow_green_muting: 0.1\n";
        out << "  cyan_blue_highlight_compression: 0.2\n";
        out << "  neon_compression: 0.5\n";
        out << "  highlight_desaturation: 0.4\n";
        out << "grain:\n";
        out << "  size: 0.40\n";
        out << "  strength: 0.40\n";
        out << "  roughness: 0.35\n";
        out << "  chroma_strength: 0.1\n";
        out << "  peak_zone: midtones_heavy\n";
        out << "  texture_masking: 0.7\n";
        out << "  family: modern_color_negative\n";
        out << "  target_pgi_35mm_4x6: 55\n";
        out << "  clumpiness: 0.5\n";
        out << "  micro_grit: 0.3\n";
        out << "  layer_correlation: 0.6\n";
        out << "  shadow_response: 1.0\n";
        out << "  midtone_response: 1.0\n";
        out << "  highlight_response: 0.3\n";
        out << "  underexposure_coarsening: 0.4\n";
        out << "  overexposure_smoothing: 0.2\n";
        out << "halation:\n";
        out << "  trigger: specular_only\n";
        out << "  strength: 0.1\n";
        out << "  radius_inner: 4\n";
        out << "  radius_outer: 12\n";
        out << "  warm_core: [1.0, 0.5, 0.2]\n";
        out << "  red_fringe: [1.0, 0.1, 0.0]\n";
        out << "chroma_coupling:\n";
        out << "  hi_rolloff_start: 0.75\n";
        out << "  hi_rolloff_rate: 1.5\n";
        out << "  hi_compression: 0.5\n";
        out << "  sh_rolloff_start: 0.18\n";
        out << "  sh_compression: 0.4\n";
        out << "  hi_hue_conv_rad: 0.2\n";
        out << "  hi_hue_conv_str: 0.1\n";
        out << "dye_contamination:\n";
        out << "  r_to_g: 0.0\n";
        out << "  g_to_r: 0.0\n";
        out << "  b_to_g: 0.0\n";
        out << "  b_to_r: 0.0\n";
        out << "  r_to_b: 0.0\n";
        out << "  g_to_b: 0.0\n";
        // Append the new optional color_character group with variable-length anchors
        out << "color_character:\n";
        out << "  highlight_hold_sensitivity: 0.6\n";
        out << "  shadow_retention_sensitivity: 0.5\n";
        out << "  emulsion_density_sensitivity: 0.4\n";
        out << "  palette:\n";
        out << "    range_sensitivity: 0.7\n";
        out << "    anchors: [30, 90, 150, 210, 270, 330]\n";
        out << "    anchor_weights: [1.0, 0.8, 0.6, 0.6, 0.8, 1.0]\n";
    }

    // Must not throw — let any exception propagate to main()'s catch so the test fails correctly
    const dfee::FilmStockProfile profile = dfee::load_film_stock_profile(temp_path);

    // Verify numeric leaves are present
    if (!profile.numeric_values.contains("color_character.highlight_hold_sensitivity")) {
        throw std::runtime_error("color_character.highlight_hold_sensitivity not found in profile");
    }
    if (!profile.numeric_values.contains("color_character.shadow_retention_sensitivity")) {
        throw std::runtime_error("color_character.shadow_retention_sensitivity not found in profile");
    }
    if (!profile.numeric_values.contains("color_character.emulsion_density_sensitivity")) {
        throw std::runtime_error("color_character.emulsion_density_sensitivity not found in profile");
    }
    if (!profile.numeric_values.contains("color_character.palette.range_sensitivity")) {
        throw std::runtime_error("color_character.palette.range_sensitivity not found in profile");
    }

    // Verify variable-length arrays
    if (!profile.numeric_arrays.contains("color_character.palette.anchors")) {
        throw std::runtime_error("color_character.palette.anchors not found in profile");
    }
    if (profile.numeric_arrays.at("color_character.palette.anchors").size() != 6U) {
        throw std::runtime_error("color_character.palette.anchors does not have 6 elements");
    }
    if (!profile.numeric_arrays.contains("color_character.palette.anchor_weights")) {
        throw std::runtime_error("color_character.palette.anchor_weights not found in profile");
    }
    if (profile.numeric_arrays.at("color_character.palette.anchor_weights").size() != 6U) {
        throw std::runtime_error("color_character.palette.anchor_weights does not have 6 elements");
    }
}

#if DFEE_HAS_OPENCV
// Input classification drives the film path: display-referred inputs (TIFF, RAWs from
// the native Adobe-parity developer) take the rendered-image path; the legacy LibRaw
// decode stays scene-linear.
void test_input_kind_classification() {
    // Throws rather than asserts so the checks also run in Release builds.
    const auto expect = [](const bool ok, const char* what) {
        if (!ok) {
            throw std::runtime_error(std::string("input kind: expected ") + what);
        }
    };
    dfee::NativeRawMetadata legacy;
    expect(legacy.input_kind == "raw", "legacy.input_kind == \"raw\"");
    expect(!dfee::is_rendered_input(legacy), "!dfee::is_rendered_input(legacy)");
    dfee::NativeRawMetadata tiff;
    tiff.input_kind = "rendered";
    expect(dfee::is_rendered_input(tiff), "dfee::is_rendered_input(tiff)");
    dfee::NativeRawMetadata developed;
    developed.input_kind = "developed_raw";
    developed.developer_profile = "Nikon Z 7 Adobe Standard v2 + Adobe Color";
    expect(dfee::is_rendered_input(developed), "dfee::is_rendered_input(developed)");
    const std::string json = dfee::serialize_native_raw_metadata_json(developed);
    expect(json.find("\"input_kind\":\"developed_raw\"") != std::string::npos, "json.find(\"\\\"input_kind\\\":\\\"developed_raw\\\"\") != std::string::npos");
    expect(json.find("\"developer_profile\":\"Nikon Z 7 Adobe Standard v2 + Adobe Color\"") != std::string::npos, "json.find(\"\\\"developer_profile\\\":\\\"Nikon Z 7 Adobe Standard v2 + Adobe Color\\\"\") != std::string::npos");

    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const std::filesystem::path raw_dir = repo_root / "raw_files";
    std::filesystem::create_directories(raw_dir);
    const auto tif_path = raw_dir / "native_core_test_input_kind.tif";
    {
        cv::Mat img(4, 4, CV_16UC3, cv::Scalar(20000, 30000, 40000));
        expect(cv::imwrite(tif_path.string(), img), "cv::imwrite(tif_path.string(), img)");
        const auto decoded = dfee::decode_raw_image_from_file({.filename = tif_path.string(), .draft_mode = false});
        std::filesystem::remove(tif_path);
        expect(decoded.ok, "decoded.ok");
        expect(decoded.decoded.metadata.input_kind == "rendered", "decoded.decoded.metadata.input_kind == \"rendered\"");
        expect(dfee::is_rendered_input(decoded.decoded.metadata), "dfee::is_rendered_input(decoded.decoded.metadata)");
    }

#if DFEE_HAS_LIBRAW && DFEE_HAS_OPENCV
    // A real RAW is needed for the developer itself; none is committed, so point
    // DFEE_TEST_RAW at one (any supported camera) to exercise it.
    const char* test_raw = std::getenv("DFEE_TEST_RAW");
    if (test_raw == nullptr || !std::filesystem::is_regular_file(test_raw)) {
        std::cout << "  [skip] developed-RAW decode: set DFEE_TEST_RAW to a RAW file\n";
        return;
    }
    const auto developed_decode = dfee::decode_raw_image_from_file({
        .filename = test_raw,
        .draft_mode = true,
        .raw_profiles_dir = (repo_root / "profiles" / "raw").string(),
    });
    expect(developed_decode.ok, "developed_decode.ok");
    expect(developed_decode.decoded.metadata.input_kind == "developed_raw", "developed_decode.decoded.metadata.input_kind == \"developed_raw\"");
    expect(!developed_decode.decoded.metadata.developer_profile.empty(), "!developed_decode.decoded.metadata.developer_profile.empty()");
    expect(!developed_decode.decoded.metadata.camera_make.empty(), "!developed_decode.decoded.metadata.camera_make.empty()");
    // Draft decodes are capped like a rendered TIFF draft.
    expect(std::max(developed_decode.decoded.rgb_linear.width, developed_decode.decoded.rgb_linear.height) <= 2048, "std::max(developed_decode.decoded.rgb_linear.width, developed_decode.decoded.rgb_linear.height) <= 2048");
    // Display-referred and in range: a developed frame is neither black nor blown.
    double sum = 0.0;
    for (const float v : developed_decode.decoded.rgb_linear.pixels) {
        expect(v >= 0.0F && v <= 1.0F, "v >= 0.0F && v <= 1.0F");
        sum += v;
    }
    const double mean = sum / static_cast<double>(developed_decode.decoded.rgb_linear.pixels.size());
    expect(mean > 0.005 && mean < 0.9, "mean > 0.005 && mean < 0.9");

    // The embedded preview (library thumbnails, the canvas while a photo opens) is
    // upright like the developed frame: a portrait shot is not shown sideways.
    const auto thumb = dfee::extract_thumbnail_jpeg(test_raw, 512);
    expect(thumb.ok, "thumb.ok");
    const bool developed_landscape =
        developed_decode.decoded.rgb_linear.width > developed_decode.decoded.rgb_linear.height;
    expect((thumb.width > thumb.height) == developed_landscape,
           "embedded preview orientation matches the developed frame");

    // Cancelling an open (the user moved on to another photo). A pre-cancelled decode
    // and a decode cancelled from another thread both stop with status "cancelled";
    // the same token, reset, then gives a complete decode identical to an uncancelled one.
    {
        dfee::CancelToken token;
        dfee::NativeRawDecodeRequest request{
            .filename = test_raw,
            .draft_mode = true,
            .raw_profiles_dir = (repo_root / "profiles" / "raw").string(),
        };
        request.cancel = &token;
        token.cancel();
        const auto pre = dfee::decode_raw_image_from_file(request);
        expect(!pre.ok && pre.status == "cancelled", "a pre-cancelled decode reports cancelled");

        token.reset();
        const auto full_start = std::chrono::steady_clock::now();
        const auto full = dfee::decode_raw_image_from_file(request);
        const double full_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - full_start).count();
        expect(full.ok, "a reset token decodes completely");
        expect(full.decoded.rgb_linear.pixels == developed_decode.decoded.rgb_linear.pixels,
               "a decode after a cancel is identical to an uncancelled decode");

        token.reset();
        const auto mid_start = std::chrono::steady_clock::now();
        std::thread canceller([&token] {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            token.cancel();
        });
        const auto mid = dfee::decode_raw_image_from_file(request);
        canceller.join();
        const double mid_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - mid_start).count();
        std::cout << "  cancel: full decode " << static_cast<int>(full_ms) << " ms, cancelled at 150 ms -> returned after "
                  << static_cast<int>(mid_ms) << " ms\n";
        expect(!mid.ok && mid.status == "cancelled", "a decode cancelled from another thread reports cancelled");
        expect(mid_ms < 0.75 * full_ms, "a cancelled decode returns well before a full decode would");

        // The session: a cancelled select leaves it able to open the photo again.
        dfee::EngineSession session(repo_root);
        std::thread session_canceller([&session] {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            session.cancel_pending_open();
        });
        const auto cancelled_select = session.select_file({.filename = test_raw});
        session_canceller.join();
        expect(!cancelled_select.ok && cancelled_select.status == "cancelled", "a cancelled select reports cancelled");
        const auto reselected = session.select_file({.filename = test_raw});
        expect(reselected.ok, "after a cancelled select the session opens the photo");

        // Exactness fingerprint for open-path speed work: the developed draft decode
        // (pixels, luminance, clip masks, summary) and a Portra 400 preview rendered from
        // it, which covers the analysis. Compare the printed values before and after a
        // change to the decode, developer or analysis; they must not move.
        std::uint64_t decode_hash = 1469598103934665603ULL;
        const auto mix_bytes = [](std::uint64_t& hash, const void* data, std::size_t size) {
            const auto* bytes = static_cast<const unsigned char*>(data);
            for (std::size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 1099511628211ULL;
        };
        const auto& d = developed_decode.decoded;
        mix_bytes(decode_hash, d.rgb_linear.pixels.data(), d.rgb_linear.pixels.size() * sizeof(float));
        mix_bytes(decode_hash, d.luminance.values.data(), d.luminance.values.size() * sizeof(float));
        mix_bytes(decode_hash, d.clipping_masks.red.data(), d.clipping_masks.red.size());
        mix_bytes(decode_hash, d.clipping_masks.green.data(), d.clipping_masks.green.size());
        mix_bytes(decode_hash, d.clipping_masks.blue.data(), d.clipping_masks.blue.size());
        mix_bytes(decode_hash, d.summary.summary_json.data(), d.summary.summary_json.size());
        dfee::NativePreviewRenderRequest render_request;
        render_request.filename = test_raw;
        render_request.stock = "portra_400";
        const auto preview = session.render_preview(render_request);
        expect(preview.ok, "fingerprint preview renders");
        std::uint64_t preview_hash = 1469598103934665603ULL;
        mix_bytes(preview_hash, preview.jpeg_bytes.data(), preview.jpeg_bytes.size());
        std::cout << "  open fingerprint: decode=0x" << std::hex << decode_hash << " preview=0x" << preview_hash
                  << std::dec << '\n';
        // The draft skips demosaicing (half-size); the export's full decode does not.
        // Opt-in because it takes several seconds per camera.
        if (std::getenv("DFEE_TEST_RAW_FULL")) {
            const auto full = dfee::decode_raw_image_from_file({
                .filename = test_raw,
                .draft_mode = false,
                .raw_profiles_dir = (repo_root / "profiles" / "raw").string(),
            });
            expect(full.ok, "full.ok");
            std::uint64_t full_hash = 1469598103934665603ULL;
            mix_bytes(full_hash, full.decoded.rgb_linear.pixels.data(),
                      full.decoded.rgb_linear.pixels.size() * sizeof(float));
            std::cout << "  full decode fingerprint: 0x" << std::hex << full_hash << std::dec << '\n';
        }
    }

    const auto legacy_decode = dfee::decode_raw_image_from_file({
        .filename = test_raw,
        .draft_mode = true,
        .raw_developer = "legacy",
    });
    expect(legacy_decode.ok, "legacy_decode.ok");
    expect(legacy_decode.decoded.metadata.input_kind == "raw", "legacy_decode.decoded.metadata.input_kind == \"raw\"");
    expect(!dfee::is_rendered_input(legacy_decode.decoded.metadata), "!dfee::is_rendered_input(legacy_decode.decoded.metadata)");
    std::cout << "  developed RAW: " << developed_decode.decoded.metadata.developer_profile << "\n";
#endif
}

// Pins the open path's derived data, recorded from the serial implementation, so
// speed work on it (parallel loops) must stay bit-identical:
//  - analysis of a synthetic 1024 x 683 photo (tonal, zone masks, colour);
//  - a synthetic 16-bit TIFF decode (pixels, luminance, clip masks, summary).
// Recorded with this MSVC build; another toolchain may need its own values.
void test_open_path_fingerprints() {
    const auto check = [](const bool ok, const std::string& what) {
        if (!ok) throw std::runtime_error("open path fingerprint: " + what);
    };
    const auto mix = [](std::uint64_t& hash, const void* data, std::size_t size) {
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 1099511628211ULL;
    };
    std::uint32_t lcg = 12345U;
    const auto next = [&lcg] { lcg = lcg * 1664525U + 1013904223U; return static_cast<float>(lcg >> 8) / 16777216.0F; };

    dfee::Image rgb(1024, 683, 3);
    for (int y = 0; y < rgb.height; ++y)
        for (int x = 0; x < rgb.width; ++x) {
            const float exposure = std::exp2(-9.0F + 10.0F * static_cast<float>(x) / rgb.width);
            const float hue = static_cast<float>(y) / rgb.height * 6.2831853F;
            for (int c = 0; c < 3; ++c) {
                const float tint = 0.5F + 0.45F * std::cos(hue + 2.0943951F * static_cast<float>(c));
                rgb.at(x, y, c) = std::min(1.0F, exposure * tint * (0.8F + 0.4F * next()));
            }
        }
    const auto luminance = dfee::compute_luminance(rgb);
    dfee::ImageStateAnalyzer analyzer;
    const auto tonal = analyzer.analyze_tonal(luminance, {{"R", 0.002F}, {"G", 0.0F}, {"B", 0.0F}});
    const auto zones = analyzer.generate_zone_masks(luminance, tonal.midtone_anchor);
    const auto colour = analyzer.analyze_color(rgb, zones);
    std::uint64_t analysis = 1469598103934665603ULL;
    for (const float v : {tonal.luma_p01, tonal.luma_p05, tonal.luma_p25, tonal.luma_p50, tonal.luma_p75,
                          tonal.luma_p95, tonal.luma_p98, tonal.luma_p99, tonal.luma_p995, tonal.midtone_anchor})
        mix(analysis, &v, sizeof v);
    mix(analysis, zones.exposure_ev.values.data(), zones.exposure_ev.values.size() * sizeof(float));
    for (const auto& zone : zones.zones) mix(analysis, zone.values.data(), zone.values.size() * sizeof(float));
    for (const float v : {colour.sat_shadow_mean, colour.sat_mid_mean, colour.sat_highlight_mean, colour.sat_p95,
                          colour.neon_risk, colour.hue_entropy, colour.red_orange_density, colour.green_yellow_density,
                          colour.warm_cool_ratio, colour.cyan_blue_ratio, colour.mean_chroma,
                          colour.relative_chroma_mean, colour.relative_chroma_p95, colour.neutral_ratio,
                          colour.unreliable_hue_ratio, colour.nonpositive_lightness_ratio, colour.high_chroma_ratio})
        mix(analysis, &v, sizeof v);
    for (const auto& bin : colour.dominant_hue_bins) mix(analysis, bin.data(), bin.size());
    mix(analysis, colour.reliable_hue_distribution.data(), colour.reliable_hue_distribution.size() * sizeof(float));
    mix(analysis, colour.exposure_hue_chroma.data(), colour.exposure_hue_chroma.size() * sizeof(float));

    std::uint64_t tiff = 1469598103934665603ULL;
#if DFEE_HAS_OPENCV
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto fixture = repo_root / "raw_files" / "native_core_test_open_fingerprint.tif";
    cv::Mat image(400, 600, CV_16UC3);
    for (int y = 0; y < image.rows; ++y)
        for (int x = 0; x < image.cols; ++x)
            for (int c = 0; c < 3; ++c)
                image.at<cv::Vec3w>(y, x)[c] = static_cast<std::uint16_t>(std::min(65535.0F,
                    70000.0F * static_cast<float>(x + y * (c + 1) % 97) / 700.0F * next()));
    check(cv::imwrite(fixture.string(), image), "write TIFF fixture");
    const auto decoded = dfee::decode_raw_image_from_file({.filename = fixture.string(), .draft_mode = true});
    std::filesystem::remove(fixture);
    check(decoded.ok, "TIFF fixture decodes");
    const auto& d = decoded.decoded;
    mix(tiff, d.rgb_linear.pixels.data(), d.rgb_linear.pixels.size() * sizeof(float));
    mix(tiff, d.luminance.values.data(), d.luminance.values.size() * sizeof(float));
    mix(tiff, d.clipping_masks.red.data(), d.clipping_masks.red.size());
    mix(tiff, d.clipping_masks.green.data(), d.clipping_masks.green.size());
    mix(tiff, d.clipping_masks.blue.data(), d.clipping_masks.blue.size());
    mix(tiff, d.summary.summary_json.data(), d.summary.summary_json.size());
#endif
    std::cout << "open path fingerprints: analysis=0x" << std::hex << analysis << " tiff=0x" << tiff << std::dec << '\n';
    check(analysis == 0x740f31d39d2e9eeaULL, "analysis changed");
    check(tiff == 0x93dc4575b63bf469ULL, "TIFF decode changed");
}

#if DFEE_HAS_OPENCV
// Exactness guard for export speed work: a 1.5 MP synthetic TIFF exported as 16-bit TIFF
// through the desktop's pipeline (filmic_v5, scene analysis v2, Auto scan, Portra 400),
// once with defaults and once with the post-film edits on. Large enough (> 1 M pixels)
// to take the full-size code paths. Pinned from the code before the speed work.
void test_export_fingerprints() {
    const auto check = [](const bool ok, const std::string& what) {
        if (!ok) throw std::runtime_error("export fingerprint: " + what);
    };
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto raw_dir = repo_root / "raw_files";
    const std::string name = "native_core_test_export_fp.tif";
    cv::Mat image(1000, 1500, CV_16UC3);
    for (int y = 0; y < image.rows; ++y)
        for (int x = 0; x < image.cols; ++x) {
            const double exposure = std::exp2(-8.0 + 9.0 * x / image.cols);
            const double hue = 6.2831853 * y / image.rows;
            for (int c = 0; c < 3; ++c) {
                const double tint = 0.55 + 0.45 * std::cos(hue + 2.0943951 * c);
                const double grey = (y / 40) % 3 == 0 ? 1.0 : 0.0;   // neutral bands for Auto scan
                const double v = exposure * (grey * 0.5 + (1.0 - grey) * tint);
                image.at<cv::Vec3w>(y, x)[2 - c] = static_cast<std::uint16_t>(std::clamp(v, 0.0, 1.0) * 65535.0);
            }
        }
    check(cv::imwrite((raw_dir / name).string(), image), "write fixture");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::filesystem::remove(path); }
    } cleanup{raw_dir / name};

    const auto export_hash = [&](const bool edits) {
        dfee::EngineSession session(repo_root);
        dfee::NativeExportRequest request;
        request.filename = name;
        request.stock = "portra_400";
        request.effect_pipeline_version = "filmic_v5";
        request.scene_analysis_version = 2;
        request.scan_auto = true;
        request.export_format = "tiff";
        if (edits) {
            request.curves = "[[0,0],[0.25,0.2],[0.75,0.82],[1,1]]";
            request.saturation = 10.0F;
            request.vibrance = 12.0F;
            request.hsl_orange_h = 8.0F;
            request.hsl_blue_s = -20.0F;
            request.hsl_green_l = 10.0F;
            request.cg_shadow_hue = 220.0F;
            request.cg_shadow_sat = 20.0F;
            request.cg_highlight_hue = 45.0F;
            request.cg_highlight_sat = 15.0F;
            request.clarity = 20.0F;
            request.texture = 15.0F;
            request.dehaze = 10.0F;
            request.sharpness = 30.0F;
            request.scan_punch = 20.0F;
            request.scan_palette = 30.0F;
            request.scan_fade = 10.0F;
        }
        const auto clock = std::chrono::steady_clock::now();
        const auto result = session.export_image(request);
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock).count();
        check(result.ok, "export " + result.error.code + " " + result.error.detail);
        const cv::Mat written = cv::imread(result.output_path.string(), cv::IMREAD_UNCHANGED);
        std::filesystem::remove(result.output_path);
        check(!written.empty() && written.depth() == CV_16U, "read export");
        std::uint64_t hash = 1469598103934665603ULL;
        for (int y = 0; y < written.rows; ++y) {
            const auto* row = written.ptr<unsigned char>(y);
            for (std::size_t i = 0; i < written.cols * written.elemSize(); ++i) hash = (hash ^ row[i]) * 1099511628211ULL;
        }
        std::cout << "export fingerprint " << (edits ? "edits" : "defaults") << ": 0x" << std::hex << hash << std::dec
                  << " ms=" << static_cast<int>(ms) << '\n';
        return hash;
    };
    const auto defaults = export_hash(false);
    const auto edited = export_hash(true);
    check(defaults == 0x4325bea39179ba7cULL, "default export changed");
    check(edited == 0xfd17728a8f52cd3eULL, "edited export changed");
}

// Fix 6b: the next photo is decoded and analysed ahead of time, then opened from that
// work. The prefetched open must render exactly what a fresh open renders.
void test_prefetch_next_photo() {
    const auto check = [](const bool ok, const std::string& what) {
        if (!ok) throw std::runtime_error("prefetch: " + what);
    };
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto raw_dir = repo_root / "raw_files";
    const std::string name_a = "native_core_test_prefetch_a.tif";
    const std::string name_b = "native_core_test_prefetch_b.tif";
    const auto write_fixture = [&](const std::string& name, const int seed) {
        cv::Mat image(400, 600, CV_16UC3);
        for (int y = 0; y < image.rows; ++y)
            for (int x = 0; x < image.cols; ++x)
                for (int c = 0; c < 3; ++c)
                    image.at<cv::Vec3w>(y, x)[c] = static_cast<std::uint16_t>(
                        (x * (37 + seed) + y * (c + 3) * (11 + seed)) % 60000 + 2000);
        check(cv::imwrite((raw_dir / name).string(), image), "write " + name);
    };
    struct Cleanup {
        std::filesystem::path a, b;
        ~Cleanup() { std::filesystem::remove(a); std::filesystem::remove(b); }
    } cleanup{raw_dir / name_a, raw_dir / name_b};
    write_fixture(name_a, 0);
    write_fixture(name_b, 5);

    const auto render_hash = [](dfee::EngineSession& session, const std::string& name) {
        dfee::NativePreviewRenderRequest request;
        request.filename = name;
        request.stock = "portra_400";
        const auto preview = session.render_preview(request);
        if (!preview.ok) throw std::runtime_error("prefetch: render " + name);
        std::uint64_t hash = 1469598103934665603ULL;
        for (const auto byte : preview.jpeg_bytes) hash = (hash ^ byte) * 1099511628211ULL;
        return hash;
    };
    std::uint64_t reference = 0;
    {
        dfee::EngineSession fresh(repo_root);
        check(fresh.select_file({.filename = name_b}).ok, "fresh open of B");
        reference = render_hash(fresh, name_b);
    }

    {
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A");
        const auto current = session.prefetch_file({.filename = name_a});
        check(current.status == "current", "prefetching the open photo does nothing, got " + current.status);
        session.allow_prefetch();
        const auto ahead = session.prefetch_file({.filename = name_b});
        check(ahead.ok && ahead.status == "prefetched", "prefetch B, got " + ahead.status);
        check(session.cache_state().cache.prefetched_filename == name_b, "B is held as the prefetched photo");
        check(session.cache_state().cache.prefetched_bytes > 0, "prefetched bytes are counted");
        check(session.cache_state().cache.selected_filename == name_a, "A stays the open photo");
        const auto opened = session.select_file({.filename = name_b});
        check(opened.ok && opened.from_prefetch, "opening B uses the prefetched work");
        check(session.cache_state().cache.prefetched_filename.empty(), "the prefetched slot is consumed");
        check(render_hash(session, name_b) == reference, "prefetched open renders exactly like a fresh open");
    }

    {
        // The heavy half runs on its own thread, with a core budget, while the session
        // keeps rendering the open photo; neither disturbs the other.
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A (threaded)");
        const auto a_alone = render_hash(session, name_a);
        session.allow_prefetch();
        std::shared_ptr<dfee::EngineSession::PrefetchBuild> built;
        std::thread builder([&] {
            const dfee::ScopedThreadBudget budget(2);
            built = session.build_prefetch({.filename = name_b});
        });
        std::vector<std::uint64_t> during;
        for (int i = 0; i < 4; ++i) during.push_back(render_hash(session, name_a));
        builder.join();
        check(built != nullptr, "build returns a result");
        check(dfee::EngineSession::prefetch_build_status(*built) == "built",
              "threaded build, got " + dfee::EngineSession::prefetch_build_status(*built));
        for (const auto hash : during) check(hash == a_alone, "renders during the build are unchanged");
        check(session.cache_state().cache.prefetched_filename.empty(), "a build alone stores nothing");
        const auto installed = session.install_prefetch(built);
        check(installed.ok && installed.status == "prefetched", "install, got " + installed.status);
        const auto opened = session.select_file({.filename = name_b});
        check(opened.ok && opened.from_prefetch, "threaded prefetch is used by the open");
        check(render_hash(session, name_b) == reference, "threaded prefetch renders exactly like a fresh open");
    }

    {
        // The user opened the photo before its build was installed: keep nothing.
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A (late install)");
        session.allow_prefetch();
        auto built = session.build_prefetch({.filename = name_b});
        check(session.select_file({.filename = name_b}).ok, "open B directly");
        const auto late = session.install_prefetch(built);
        check(late.status == "current", "late install of the open photo, got " + late.status);
        check(session.cache_state().cache.prefetched_filename.empty(), "late install keeps nothing");
    }

    {
        // A cancel requested before the worker reaches the prefetch still stops it.
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A (cancel)");
        session.allow_prefetch();
        session.cancel_prefetch();
        const auto cancelled = session.prefetch_file({.filename = name_b});
        check(!cancelled.ok && cancelled.status == "cancelled", "cancelled prefetch, got " + cancelled.status);
        check(session.cache_state().cache.prefetched_filename.empty(), "a cancelled prefetch keeps nothing");
        check(session.cache_state().cache.selected_filename == name_a, "cancel leaves A open");
    }

    {
        // A file changed after its prefetch is decoded again, never shown stale.
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A (stale)");
        session.allow_prefetch();
        check(session.prefetch_file({.filename = name_b}).ok, "prefetch B (stale)");
        write_fixture(name_b, 9);
        std::filesystem::last_write_time(raw_dir / name_b,
            std::filesystem::last_write_time(raw_dir / name_b) + std::chrono::seconds(5));
        const auto opened = session.select_file({.filename = name_b});
        check(opened.ok && !opened.from_prefetch, "a changed file is not opened from its prefetch");
        dfee::EngineSession fresh(repo_root);
        check(fresh.select_file({.filename = name_b}).ok, "fresh open of changed B");
        check(render_hash(session, name_b) == render_hash(fresh, name_b), "changed B renders like a fresh open");
        write_fixture(name_b, 5);
    }

    {
#if defined(_WIN32)
        _putenv_s("DFEE_RESEARCH_PREFETCH_NEXT", "0");
#else
        setenv("DFEE_RESEARCH_PREFETCH_NEXT", "0", 1);
#endif
        dfee::EngineSession session(repo_root);
        check(session.select_file({.filename = name_a}).ok, "open A (disabled)");
        session.allow_prefetch();
        const auto disabled = session.prefetch_file({.filename = name_b});
#if defined(_WIN32)
        _putenv_s("DFEE_RESEARCH_PREFETCH_NEXT", "");
#else
        unsetenv("DFEE_RESEARCH_PREFETCH_NEXT");
#endif
        check(disabled.status == "disabled", "kill switch disables prefetch, got " + disabled.status);
    }
}
#endif

// Prefetch runs beside the render thread with a small core budget. The budget must
// apply to loops started from that thread only, whatever the OpenMP runtime does with
// omp_set_num_threads, and must not shrink loops started from other threads.
void test_parallel_thread_budget() {
    const auto check = [](const bool ok, const std::string& what) {
        if (!ok) throw std::runtime_error("thread budget: " + what);
    };
    const auto team_size = [] {
        std::mutex lock;
        std::set<std::thread::id> ids;
        dfee::parallel_for_index(4096, [&](std::ptrdiff_t) {
            volatile double sink = 0;
            for (int k = 0; k < 2000; ++k) sink = sink + k;
            std::lock_guard<std::mutex> guard(lock);
            ids.insert(std::this_thread::get_id());
        });
        return static_cast<int>(ids.size());
    };
    const int full = team_size();
    int budgeted = 0;
    int budgeted_rows = 0;
    std::thread prefetch([&] {
        const dfee::ScopedThreadBudget budget(2);
        budgeted = team_size();
        std::mutex lock;
        std::set<std::thread::id> ids;
        dfee::parallel_for_rows(512, [&](int) {
            volatile double sink = 0;
            for (int k = 0; k < 20000; ++k) sink = sink + k;
            std::lock_guard<std::mutex> guard(lock);
            ids.insert(std::this_thread::get_id());
        });
        budgeted_rows = static_cast<int>(ids.size());
    });
    prefetch.join();
    const int after = team_size();
    std::cout << "thread budget: full=" << full << " budgeted=" << budgeted << "/" << budgeted_rows
              << " after=" << after << '\n';
    check(budgeted >= 1 && budgeted <= 2 && budgeted_rows <= 2, "a budget of 2 caps loops on its thread");
    check(after == full, "other threads keep their full team");
}

void test_cancel_token() {
    const auto check = [](const bool ok, const char* what) {
        if (!ok) throw std::runtime_error(std::string("cancel token: ") + what);
    };
    dfee::CancelToken token;
    check(!token.cancelled(), "starts clear");
    int calls = 0;
    {
        const auto attached = token.attach([&calls] { ++calls; });
        check(calls == 0, "attaching does not cancel");
        token.cancel();
        check(token.cancelled() && calls == 1, "cancel reaches the attached canceller");
    }
    token.cancel();
    check(calls == 1, "a detached canceller is never called");
    {
        // A cancel that lands before the library call starts still reaches it.
        const auto attached = token.attach([&calls] { ++calls; });
        check(calls == 2, "attaching to a cancelled token cancels at once");
    }
    token.reset();
    check(!token.cancelled(), "reset clears the token");
    std::thread other([&token] { token.cancel(); });
    other.join();
    check(token.cancelled(), "cancel works from another thread");
}

void test_tiff_ingestion() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const std::filesystem::path raw_dir = repo_root / "raw_files";
    std::filesystem::create_directories(raw_dir);

    const auto srgb16_path = raw_dir / "native_core_test_srgb16.tif";
    const auto gray8_path = raw_dir / "native_core_test_gray8.tif";
    const auto bgra8_path = raw_dir / "native_core_test_bgra8.tif";
    const auto corrupt_path = raw_dir / "native_core_test_corrupt.tif";
    const auto memory_budget_path = raw_dir / "native_core_test_memory_budget.tif";

    const auto cleanup = [&]() {
        std::filesystem::remove(srgb16_path);
        std::filesystem::remove(gray8_path);
        std::filesystem::remove(bgra8_path);
        std::filesystem::remove(corrupt_path);
        std::filesystem::remove(memory_budget_path);
    };
    struct CleanupGuard {
        decltype(cleanup)& cleanup_fn;
        ~CleanupGuard() { cleanup_fn(); }
    } cleanup_guard{cleanup};

    // 1) 16-bit sRGB-encoded mid-gray (0.5 code) -> linear ~= 0.214 after EOTF.
    {
        const std::uint16_t code = 32768;  // ~0.5 in 16-bit
        cv::Mat img(4, 4, CV_16UC3, cv::Scalar(code, code, code));
        assert(cv::imwrite(srgb16_path.string(), img));

        const auto decoded = dfee::decode_raw_image_from_file({
            .filename = srgb16_path.string(),
            .draft_mode = false,
            .color_space = "srgb",
        });
        assert(decoded.ok);
        assert(decoded.decoded.rgb_linear.width == 4);
        assert(decoded.decoded.rgb_linear.height == 4);
        require_close(decoded.decoded.rgb_linear.pixels[0], 0.214F, 0.01F);
        require_close(decoded.decoded.rgb_linear.pixels[1], 0.214F, 0.01F);
        require_close(decoded.decoded.rgb_linear.pixels[2], 0.214F, 0.01F);
        assert(decoded.decoded.metadata.camera_model == "TIFF");
        assert(decoded.decoded.metadata.image_width == 4);
    }

    // 2) 8-bit single-channel grayscale -> replicated to RGB, decodes without error.
    {
        cv::Mat gray(3, 5, CV_8UC1, cv::Scalar(128));
        assert(cv::imwrite(gray8_path.string(), gray));
        const auto decoded = dfee::decode_raw_image_from_file({
            .filename = gray8_path.string(),
            .draft_mode = false,
        });
        assert(decoded.ok);
        assert(decoded.decoded.rgb_linear.channels == 3);
        // Neutral gray stays neutral (all channels equal).
        require_close(decoded.decoded.rgb_linear.pixels[0], decoded.decoded.rgb_linear.pixels[1], 1e-4F);
        require_close(decoded.decoded.rgb_linear.pixels[1], decoded.decoded.rgb_linear.pixels[2], 1e-4F);
    }

    // 3) 8-bit 4-channel BGRA -> alpha dropped, decodes without error.
    {
        cv::Mat bgra(6, 6, CV_8UC4, cv::Scalar(40, 80, 160, 255));
        assert(cv::imwrite(bgra8_path.string(), bgra));
        const auto decoded = dfee::decode_raw_image_from_file({
            .filename = bgra8_path.string(),
            .draft_mode = false,
        });
        assert(decoded.ok);
        assert(decoded.decoded.rgb_linear.channels == 3);
    }

    // 4) Corrupt / non-image .tif -> clean error, no crash.
    {
        std::ofstream out(corrupt_path, std::ios::binary);
        out << "this is not a tiff\n";
        out.close();
        const auto decoded = dfee::decode_raw_image_from_file({
            .filename = corrupt_path.string(),
            .draft_mode = false,
        });
        assert(!decoded.ok);
        assert(decoded.error.code == "TIFF_DECODE_FAILED");
    }

    // Export must refuse an unsafe job before entering the full-resolution
    // renderer. The tiny forced budget makes this deterministic on every CI
    // machine while exercising the same preflight used for Windows headroom.
    {
        cv::Mat large_enough(512, 512, CV_16UC3, cv::Scalar(32768, 32768, 32768));
        assert(cv::imwrite(memory_budget_path.string(), large_enough));
#if defined(_WIN32)
        assert(_putenv_s("DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB", "1") == 0);
#else
        assert(setenv("DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB", "1", 1) == 0);
#endif
        dfee::EngineSession session(repo_root);
        dfee::NativeExportRequest request;
        request.filename = memory_budget_path.string();
        request.stock = "none";
        request.export_format = "tiff";
        const auto result = session.export_image(request);
#if defined(_WIN32)
        assert(_putenv_s("DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB", "") == 0);
#else
        unsetenv("DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB");
#endif
        assert(!result.ok);
        assert(result.error.code == "EXPORT_MEMORY_BUDGET_EXCEEDED");
        assert(!std::filesystem::exists(memory_budget_path.parent_path() /
                                        "native_core_test_memory_budget_none_dfee.tif"));
    }
}
#endif  // DFEE_HAS_OPENCV

void test_raw_failure_paths() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const std::filesystem::path raw_dir = repo_root / "raw_files";
    dfee::EngineSession session(repo_root);

    const auto unsupported_path = raw_dir / "native_core_test_unsupported.arw";
    const auto corrupt_path = raw_dir / "native_core_test_corrupt.arw";
    const auto cleanup = [&]() {
        std::filesystem::remove(unsupported_path);
        std::filesystem::remove(corrupt_path);
    };
    struct CleanupGuard {
        decltype(cleanup)& cleanup_fn;
        ~CleanupGuard() { cleanup_fn(); }
    } cleanup_guard{cleanup};

    {
        std::ofstream out(unsupported_path, std::ios::binary);
        out << "not a real raw file\n";
    }

    const auto source_raw = raw_dir / "DSC00246.ARW";
    {
        std::ifstream in(source_raw, std::ios::binary);
        std::ofstream out(corrupt_path, std::ios::binary);
        std::string buffer(4096, '\0');
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        out.write(buffer.data(), in.gcount());
    }

#if DFEE_HAS_LIBRAW
    const auto unsupported_metadata = session.read_raw_metadata({.filename = unsupported_path.filename().string()});
    assert(!unsupported_metadata.ok);
    assert(unsupported_metadata.error.code == "LIBRAW_UNSUPPORTED_RAW" || unsupported_metadata.error.code == "LIBRAW_OPEN_FAILED");

    const auto unsupported_decode = session.decode_raw({.filename = unsupported_path.filename().string(), .draft_mode = true});
    assert(!unsupported_decode.ok);
    assert(unsupported_decode.error.code == "LIBRAW_UNSUPPORTED_RAW" || unsupported_decode.error.code == "LIBRAW_OPEN_FAILED");

    const auto corrupt_decode = session.decode_raw({.filename = corrupt_path.filename().string(), .draft_mode = true});
    assert(!corrupt_decode.ok);
    assert(corrupt_decode.error.code == "LIBRAW_CORRUPT_RAW" || corrupt_decode.error.code == "LIBRAW_OPEN_FAILED");

    const auto corrupt_preview = session.raw_preview({.filename = corrupt_path.filename().string(), .max_edge = 1024});
    assert(!corrupt_preview.ok);
    assert(corrupt_preview.error.code == "RAW_PREVIEW_NOT_CACHED");
#else
    const auto unsupported_decode = session.decode_raw({.filename = unsupported_path.filename().string(), .draft_mode = true});
    assert(!unsupported_decode.ok);
    assert(unsupported_decode.error.code == "LIBRAW_UNAVAILABLE");
#endif

}

void test_highlight_color_hold_increases_only_highlight_chroma() {
    // Three pixels: bright chromatic (highlight zone), deep shadow chromatic, and midtone chromatic
    dfee::Image rgb(3, 1, 3);
    rgb.pixels = {
        // pixel 0 — bright highlight: high luminance, clearly chromatic
        0.95F, 0.70F, 0.55F,
        // pixel 1 — deep shadow: very low luminance, chromatic — well below highlight zones
        0.18F, 0.10F, 0.06F,
        // pixel 2 — midtone: moderate luminance, chromatic — zone-5 mask bleed is ~3.9e-4 (measurable but small)
        0.42F, 0.28F, 0.18F,
    };

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    // Build a response plan with meaningful highlight desaturation and hi_comp
    // so that the control has something to modulate
    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.film_color = 100.0F;
    response.highlight_desaturation = 0.6F;
    response.chroma_coupling = {
        {"hi_rolloff_start", 0.70F},
        {"hi_rolloff_rate", 2.0F},
        {"hi_compression", 0.55F},
        {"sh_rolloff_start", 0.18F},
        {"sh_compression", 0.40F},
        {"hi_hue_conv_rad", 0.28F},
        {"hi_hue_conv_str", 0.18F},
    };
    // highlight_color_hold = 0 → baseline (no effect)
    response.highlight_color_hold = 0.0F;
    response.highlight_hold_sensitivity = 1.0F;

    const dfee::FilmRenderer renderer;
    const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, response);

    // Now apply with hold = +100
    response.highlight_color_hold = 100.0F;
    const auto held = renderer.apply_color_response_and_coupling(rgb, zones, response);

    // Measure OKLab chroma (c = sqrt(a^2 + b^2)) for each pixel
    const auto to_chroma = [](const dfee::Image& img, int x) -> float {
        const auto oklab = dfee::rgb_to_oklab(img);
        const float a = oklab.at(x, 0, 1);
        const float b = oklab.at(x, 0, 2);
        return std::sqrt(a * a + b * b);
    };

    const float baseline_hi_chroma     = to_chroma(baseline, 0);
    const float held_hi_chroma         = to_chroma(held,     0);
    const float baseline_shadow_chroma = to_chroma(baseline, 1);
    const float held_shadow_chroma     = to_chroma(held,     1);
    const float baseline_mid_chroma    = to_chroma(baseline, 2);
    const float held_mid_chroma        = to_chroma(held,     2);

    // Hold=+100 must preserve MORE chroma in highlights than hold=0
    if (!(held_hi_chroma > baseline_hi_chroma)) {
        throw std::runtime_error(
            "highlight_color_hold=+100 did not increase highlight chroma: "
            "held=" + std::to_string(held_hi_chroma) +
            " baseline=" + std::to_string(baseline_hi_chroma));
    }

    // Deep-shadow pixel must be byte-unchanged (no zone-5 mask weight at this luminance)
    if (std::fabs(held_shadow_chroma - baseline_shadow_chroma) >= 1.0e-4F) {
        throw std::runtime_error(
            "highlight_color_hold=+100 affected deep-shadow chroma unexpectedly: "
            "delta=" + std::to_string(std::fabs(held_shadow_chroma - baseline_shadow_chroma)));
    }

    // Midtone locality: the highlight chroma gain must dwarf any midtone leakage by 10x.
    // A true zone-5 midtone has ~3.9e-4 mask bleed, so we use a ratio bound rather than
    // an absolute tolerance. This proves highlight-locality without over-tight thresholds.
    const float hi_delta  = held_hi_chroma - baseline_hi_chroma;
    const float mid_delta = std::fabs(held_mid_chroma - baseline_mid_chroma);
    if (!(hi_delta > mid_delta * 10.0F)) {
        throw std::runtime_error(
            "highlight_color_hold locality failed: highlight delta=" + std::to_string(hi_delta) +
            " must be >10x midtone delta=" + std::to_string(mid_delta));
    }
}

void test_shadow_color_retention_increases_shadow_chroma_without_lifting_blacks() {
    // Two pixels: deep shadow chromatic, bright highlight chromatic.
    // Pixel 0: OKLab l ≈ 0.150 (below sh_rolloff_start=0.18) — sh_mask is active.
    //   Computed: l_xyz ≈ 0.0044, cbrt ≈ 0.164 → OKLab l ≈ 0.150 → t_sh ≈ 0.167, sh_mask ≈ 0.068.
    //   This pixel is in the shadow zone so shadow chroma rolloff applies; retention will reduce it.
    // Pixel 1: OKLab l >> sh_start — sh_mask ≈ 0, so shadow retention has no effect.
    dfee::Image rgb(2, 1, 3);
    rgb.pixels = {
        // pixel 0 — deep shadow chromatic: OKLab l ≈ 0.150 < sh_start=0.18
        0.008F, 0.002F, 0.001F,
        // pixel 1 — bright highlight chromatic: OKLab l >> sh_start
        0.92F, 0.70F, 0.50F,
    };

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.film_color = 100.0F;
    response.chroma_coupling = {
        {"hi_rolloff_start", 0.75F},
        {"hi_rolloff_rate", 1.8F},
        {"hi_compression", 0.50F},
        {"sh_rolloff_start", 0.18F},
        {"sh_compression", 0.45F},
        {"hi_hue_conv_rad", 0.28F},
        {"hi_hue_conv_str", 0.18F},
    };

    // baseline: shadow_color_retention = 0 → identity
    response.shadow_color_retention = 0.0F;
    response.shadow_retention_sensitivity = 1.0F;

    const dfee::FilmRenderer renderer;
    const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, response);

    // held: shadow_color_retention = +100 → should preserve MORE chroma in shadows
    response.shadow_color_retention = 100.0F;
    const auto retained = renderer.apply_color_response_and_coupling(rgb, zones, response);

    const auto to_chroma = [](const dfee::Image& img, int x) -> float {
        const auto oklab = dfee::rgb_to_oklab(img);
        const float a = oklab.at(x, 0, 1);
        const float b = oklab.at(x, 0, 2);
        return std::sqrt(a * a + b * b);
    };

    const auto to_lightness = [](const dfee::Image& img, int x) -> float {
        const auto oklab = dfee::rgb_to_oklab(img);
        return oklab.at(x, 0, 0);
    };

    const float baseline_shadow_chroma  = to_chroma(baseline, 0);
    const float retained_shadow_chroma  = to_chroma(retained, 0);
    const float baseline_hi_chroma      = to_chroma(baseline, 1);
    const float retained_hi_chroma      = to_chroma(retained, 1);

    const float baseline_shadow_L       = to_lightness(baseline, 0);
    const float retained_shadow_L       = to_lightness(retained, 0);

    // retention=+100 must yield higher shadow chroma than retention=0
    if (!(retained_shadow_chroma > baseline_shadow_chroma)) {
        throw std::runtime_error(
            "shadow_color_retention=+100 did not increase shadow chroma: "
            "retained=" + std::to_string(retained_shadow_chroma) +
            " baseline=" + std::to_string(baseline_shadow_chroma));
    }

    // Lightness of the shadow pixel must NOT change (no black lift)
    if (std::fabs(retained_shadow_L - baseline_shadow_L) >= 1.0e-5F) {
        throw std::runtime_error(
            "shadow_color_retention=+100 changed shadow lightness (black lift!): "
            "delta=" + std::to_string(std::fabs(retained_shadow_L - baseline_shadow_L)));
    }

    // Highlight chroma must be unchanged (sh_mask is ~0 in bright highlights)
    // Use a 10x ratio bound: shadow chroma gain must dwarf any highlight leakage
    const float shadow_delta    = retained_shadow_chroma - baseline_shadow_chroma;
    const float hi_delta        = std::fabs(retained_hi_chroma - baseline_hi_chroma);
    if (!(shadow_delta > hi_delta * 10.0F)) {
        throw std::runtime_error(
            "shadow_color_retention locality failed: shadow delta=" + std::to_string(shadow_delta) +
            " must be >10x highlight delta=" + std::to_string(hi_delta));
    }
}

// ---------------------------------------------------------------------------
// Task 5: Palette Separation tests
// ---------------------------------------------------------------------------

// Helper: build a minimal ZoneMasks for a 1×N image (all midtone weight)
static dfee::ZoneMasks make_flat_zone_masks(const dfee::Image& rgb) {
    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    return analyzer.generate_zone_masks(luminance, 0.18F);
}

// Helper: read OKLCh hue from pixel x of a 1-row image
static float read_hue(const dfee::Image& img, int x) {
    const auto oklab = dfee::rgb_to_oklab(img);
    const float a = oklab.at(x, 0, 1);
    const float b = oklab.at(x, 0, 2);
    float h = std::atan2(b, a);
    if (h < 0.0F) {
        h += 2.0F * std::numbers::pi_v<float>;
    }
    return h;
}

// Helper: read OKLCh chroma from pixel x of a 1-row image
static float read_chroma(const dfee::Image& img, int x) {
    const auto oklab = dfee::rgb_to_oklab(img);
    const float a = oklab.at(x, 0, 1);
    const float b = oklab.at(x, 0, 2);
    return std::sqrt(a * a + b * b);
}

// Helper: read OKLab L (lightness) from pixel x of a 1-row image
static float read_lightness(const dfee::Image& img, int x) {
    const auto oklab = dfee::rgb_to_oklab(img);
    return oklab.at(x, 0, 0);
}

// Helper: signed shortest-arc delta from h toward anchor a (radians)
static float hue_delta(float h, float a) {
    constexpr float kPi = std::numbers::pi_v<float>;
    float d = std::fmod((a - h) + kPi, 2.0F * kPi) - kPi;
    return d;
}


// ---------------------------------------------------------------------------
// Task 6: Emulsion Color Density + Solver family defaults
// ---------------------------------------------------------------------------

void test_emulsion_color_density_increases_mid_saturation_chroma() {
    // A mid-saturation pixel at moderate luminance.
    // With emulsion_color_density=+100 and sensitivity=1, chroma_boost is multiplied by
    // (1 + kEmulsionDensityGain * 1.0), raising output chroma vs density=0.
    // chroma_boost is set to 1.0 (neutral) to isolate the density effect from base saturation.
    dfee::Image rgb(1, 1, 3);
    rgb.pixels = {0.50F, 0.30F, 0.20F};  // mid-saturation, mid-luminance

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    // Baseline: density = 0 (no effect)
    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.film_color = 100.0F;
    response.chroma_boost = 1.0F;  // neutral — isolates density effect
    response.emulsion_color_density = 0.0F;
    response.emulsion_density_sensitivity = 1.0F;

    const dfee::FilmRenderer renderer;
    const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, response);

    // Active: density = +100
    response.emulsion_color_density = 100.0F;
    const auto active = renderer.apply_color_response_and_coupling(rgb, zones, response);

    const auto to_chroma = [](const dfee::Image& img, int x) -> float {
        const auto oklab = dfee::rgb_to_oklab(img);
        const float a = oklab.at(x, 0, 1);
        const float b = oklab.at(x, 0, 2);
        return std::sqrt(a * a + b * b);
    };

    const float baseline_chroma = to_chroma(baseline, 0);
    const float active_chroma   = to_chroma(active,   0);

    if (!(active_chroma > baseline_chroma)) {
        throw std::runtime_error(
            "emulsion_color_density=+100 (sensitivity=1) did not increase mid-saturation chroma: "
            "active=" + std::to_string(active_chroma) +
            " baseline=" + std::to_string(baseline_chroma));
    }
}

void test_solver_color_character_family_defaults() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;

    // Case 1: color_negative stock (portra_400) — no color_character YAML block.
    // Solver must apply family defaults → all four sensitivities must be non-zero.
    const auto color_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 11.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.25F;
    input.tonal_distribution.shadow_depth = 0.05F;
    input.tonal_distribution.luma_p95 = 0.78F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 400;

    dfee::SolverControls controls;
    const dfee::RenderPlanSolver solver;
    const auto color_plan = solver.solve(input, color_stock, controls);

    if (!(color_plan.film_response.highlight_hold_sensitivity > 0.0F)) {
        throw std::runtime_error(
            "portra_400: highlight_hold_sensitivity must be > 0, got " +
            std::to_string(color_plan.film_response.highlight_hold_sensitivity));
    }
    if (!(color_plan.film_response.shadow_retention_sensitivity > 0.0F)) {
        throw std::runtime_error(
            "portra_400: shadow_retention_sensitivity must be > 0, got " +
            std::to_string(color_plan.film_response.shadow_retention_sensitivity));
    }
    if (!(color_plan.film_response.emulsion_density_sensitivity > 0.0F)) {
        throw std::runtime_error(
            "portra_400: emulsion_density_sensitivity must be > 0, got " +
            std::to_string(color_plan.film_response.emulsion_density_sensitivity));
    }
    if (!(color_plan.film_response.palette_range_sensitivity > 0.0F)) {
        throw std::runtime_error(
            "portra_400: palette_range_sensitivity must be > 0, got " +
            std::to_string(color_plan.film_response.palette_range_sensitivity));
    }

    // Case 2: monochrome stock (tri_x_400) — all four sensitivities must be 0.
    const auto mono_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "tri_x_400.yaml");
    const auto mono_plan = solver.solve(input, mono_stock, controls);

    if (std::fabs(mono_plan.film_response.highlight_hold_sensitivity) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: highlight_hold_sensitivity must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.highlight_hold_sensitivity));
    }
    if (std::fabs(mono_plan.film_response.shadow_retention_sensitivity) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: shadow_retention_sensitivity must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.shadow_retention_sensitivity));
    }
    if (std::fabs(mono_plan.film_response.emulsion_density_sensitivity) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: emulsion_density_sensitivity must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.emulsion_density_sensitivity));
    }
    if (std::fabs(mono_plan.film_response.palette_range_sensitivity) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: palette_range_sensitivity must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.palette_range_sensitivity));
    }
}

void test_solver_density_defaults() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;

    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 11.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.25F;
    input.tonal_distribution.shadow_depth = 0.05F;
    input.tonal_distribution.luma_p95 = 0.78F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 400;

    dfee::SolverControls controls;  // defaults: film_color_density == 100
    const dfee::RenderPlanSolver solver;

    // Color negative: control defaults to 100, family density strength non-zero.
    const auto color_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto color_plan = solver.solve(input, color_stock, controls);
    if (std::fabs(color_plan.film_response.film_color_density - 100.0F) > 1.0e-4F) {
        throw std::runtime_error(
            "portra_400: film_color_density control default must be 100, got " +
            std::to_string(color_plan.film_response.film_color_density));
    }
    if (!(color_plan.film_response.density_strength > 0.0F)) {
        throw std::runtime_error(
            "portra_400: density_strength must be > 0, got " +
            std::to_string(color_plan.film_response.density_strength));
    }

    // Monochrome: density strength must be 0.
    const auto mono_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "tri_x_400.yaml");
    const auto mono_plan = solver.solve(input, mono_stock, controls);
    if (std::fabs(mono_plan.film_response.density_strength) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: density_strength must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.density_strength));
    }
}

void test_color_compression_compresses_high_chroma_preserves_neutral() {
    const auto oklch_to_rgb_arr = [](float l, float c, float h) -> std::array<float, 3> {
        const float a = c * std::cos(h);
        const float b = c * std::sin(h);
        const dfee::Image tmp = dfee::oklab_to_rgb([&]() {
            dfee::Image lab(1, 1, 3);
            lab.at(0, 0, 0) = l; lab.at(0, 0, 1) = a; lab.at(0, 0, 2) = b;
            return lab;
        }());
        return {tmp.at(0, 0, 0), tmp.at(0, 0, 1), tmp.at(0, 0, 2)};
    };
    dfee::Image rgb(3, 1, 3);
    const auto p0 = oklch_to_rgb_arr(0.60F, 0.22F, 0.5F); // high chroma
    const auto p1 = oklch_to_rgb_arr(0.60F, 0.08F, 0.5F); // mid/low chroma (below threshold)
    const auto p2 = oklch_to_rgb_arr(0.60F, 0.00F, 0.0F); // neutral
    for (int k = 0; k < 3; ++k) { rgb.at(0, 0, k) = p0[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(1, 0, k) = p1[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(2, 0, k) = p2[static_cast<std::size_t>(k)]; }

    const auto lch_of = [](const dfee::Image& img) {
        return dfee::oklab_to_oklch(dfee::rgb_to_oklab(img));
    };
    const auto base = lch_of(rgb);

    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.compression_strength = 0.6F;
    response.compression_threshold = 0.45F;
    response.compression_crosstalk = 0.0F; // isolate the shoulder
    const dfee::FilmRenderer renderer;

    response.film_color_compression = 0.0F;
    const auto out0 = renderer.apply_color_compression(rgb, response);
    for (std::size_t i = 0; i < rgb.pixels.size(); ++i) {
        if (out0.pixels[i] != rgb.pixels[i]) {
            throw std::runtime_error("film_color_compression=0 must be a byte-identical no-op");
        }
    }

    response.film_color_compression = 100.0F;
    const auto out100 = renderer.apply_color_compression(rgb, response);
    const auto lch100 = lch_of(out100);
    // high-chroma pixel is compressed (chroma decreases)
    if (!(lch100.at(0, 0, 1) < base.at(0, 0, 1) - 1.0e-3F)) {
        throw std::runtime_error("high-chroma pixel must be compressed by the shoulder");
    }
    // mid/low-chroma pixel below threshold ~unchanged
    if (std::fabs(lch100.at(1, 0, 1) - base.at(1, 0, 1)) > 2.0e-3F) {
        throw std::runtime_error("below-threshold chroma must be ~unchanged");
    }
    // neutral pixel unchanged
    for (int k = 0; k < 3; ++k) {
        if (std::fabs(out100.at(2, 0, k) - rgb.at(2, 0, k)) > 1.0e-4F) {
            throw std::runtime_error("neutral pixel must be unchanged by compression");
        }
    }
    // hue of high-chroma pixel unchanged (crosstalk off)
    if (std::fabs(lch100.at(0, 0, 2) - base.at(0, 0, 2)) > 3.0e-3F) {
        throw std::runtime_error("shoulder must not shift hue");
    }
    // 200 compresses more than 100
    response.film_color_compression = 200.0F;
    const auto lch200 = lch_of(renderer.apply_color_compression(rgb, response));
    if (!(lch200.at(0, 0, 1) < lch100.at(0, 0, 1) - 1.0e-3F)) {
        throw std::runtime_error("film_color_compression=200 must compress more than 100");
    }
}

void test_color_compression_leans_neighbours_preserves_neutral() {
    const auto oklch_to_rgb_arr = [](float l, float c, float h) -> std::array<float, 3> {
        const float a = c * std::cos(h);
        const float b = c * std::sin(h);
        const dfee::Image tmp = dfee::oklab_to_rgb([&]() {
            dfee::Image lab(1, 1, 3);
            lab.at(0, 0, 0) = l; lab.at(0, 0, 1) = a; lab.at(0, 0, 2) = b;
            return lab;
        }());
        return {tmp.at(0, 0, 0), tmp.at(0, 0, 1), tmp.at(0, 0, 2)};
    };
    dfee::Image rgb(3, 1, 3);
    const auto pr = oklch_to_rgb_arr(0.55F, 0.14F, 0.5F);  // saturated red-ish
    const auto pb = oklch_to_rgb_arr(0.55F, 0.14F, 4.0F);  // saturated blue-ish
    const auto pn = oklch_to_rgb_arr(0.55F, 0.005F, 0.5F); // near-neutral
    for (int k = 0; k < 3; ++k) { rgb.at(0, 0, k) = pr[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(1, 0, k) = pb[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(2, 0, k) = pn[static_cast<std::size_t>(k)]; }

    const auto lch_of = [](const dfee::Image& img) {
        return dfee::oklab_to_oklch(dfee::rgb_to_oklab(img));
    };
    const auto base = lch_of(rgb);

    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.compression_strength = 0.0F;   // isolate crosstalk
    response.compression_crosstalk = 1.0F;
    response.film_color_compression = 100.0F;
    const dfee::FilmRenderer renderer;

    // crosstalk = 0 -> hue unchanged
    response.compression_crosstalk = 0.0F;
    const auto lch_off = lch_of(renderer.apply_color_compression(rgb, response));
    if (std::fabs(lch_off.at(0, 0, 2) - base.at(0, 0, 2)) > 1.0e-4F) {
        throw std::runtime_error("crosstalk=0 must not shift hue");
    }

    response.compression_crosstalk = 1.0F;
    const auto lch1 = lch_of(renderer.apply_color_compression(rgb, response));
    // red leans toward orange => hue increases (toward yellow), bounded
    const float dr = lch1.at(0, 0, 2) - base.at(0, 0, 2);
    if (!(dr > 1.0e-3F) || dr > 0.30F) {
        throw std::runtime_error("red must lean a small bounded amount toward orange, got dh=" + std::to_string(dr));
    }
    // blue leans toward cyan => hue decreases, bounded
    const float db = lch1.at(1, 0, 2) - base.at(1, 0, 2);
    if (!(db < -1.0e-3F) || db < -0.30F) {
        throw std::runtime_error("blue must lean a small bounded amount toward cyan, got dh=" + std::to_string(db));
    }
    // near-neutral hue unchanged (chroma gate)
    if (std::fabs(lch1.at(2, 0, 2) - base.at(2, 0, 2)) > 5.0e-3F) {
        throw std::runtime_error("near-neutral pixel hue must be preserved by the chroma gate");
    }
}

void test_solver_compression_defaults() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 11.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.25F;
    input.tonal_distribution.shadow_depth = 0.05F;
    input.tonal_distribution.luma_p95 = 0.78F;
    input.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
    input.raw_iso = 400;

    dfee::SolverControls controls;  // film_color_compression default 100
    const dfee::RenderPlanSolver solver;

    const auto color_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto color_plan = solver.solve(input, color_stock, controls);
    if (std::fabs(color_plan.film_response.film_color_compression - 100.0F) > 1.0e-4F) {
        throw std::runtime_error(
            "portra_400: film_color_compression default must be 100, got " +
            std::to_string(color_plan.film_response.film_color_compression));
    }
    if (!(color_plan.film_response.compression_strength > 0.0F)) {
        throw std::runtime_error(
            "portra_400: compression_strength must be > 0, got " +
            std::to_string(color_plan.film_response.compression_strength));
    }

    // Color Compression is folded into the Color Density control: the plan's compression
    // control follows film_color_density, and the separate film_color_compression is ignored.
    dfee::SolverControls merged = controls;
    merged.film_color_density = 150.0F;
    merged.film_color_compression = 0.0F; // must have no effect now
    const auto merged_plan = solver.solve(input, color_stock, merged);
    if (std::fabs(merged_plan.film_response.film_color_compression - 150.0F) > 1.0e-4F) {
        throw std::runtime_error(
            "compression control must follow film_color_density (merged), got " +
            std::to_string(merged_plan.film_response.film_color_compression));
    }

    const auto mono_stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "tri_x_400.yaml");
    const auto mono_plan = solver.solve(input, mono_stock, controls);
    if (std::fabs(mono_plan.film_response.compression_strength) > 1.0e-6F) {
        throw std::runtime_error(
            "tri_x_400: compression_strength must be 0 for monochrome, got " +
            std::to_string(mono_plan.film_response.compression_strength));
    }
}

void test_filmic_grain_uniform_softlight() {
    const int w = 96, h = 90;
    dfee::Image img(w, h, 3);
    // three horizontal bands: near-black, mid-gray, near-white (linear)
    for (int y = 0; y < h; ++y) {
        const float v = (y < 30) ? 0.02F : (y < 60 ? 0.22F : 0.90F);
        for (int x = 0; x < w; ++x) {
            img.at(x, y, 0) = v; img.at(x, y, 1) = v; img.at(x, y, 2) = v;
        }
    }
    // deliberately non-uniform receptivity mask: left half 0, right half 1.
    dfee::SpatialMasks masks;
    masks.grain_receptivity_mask = dfee::LuminanceImage(w, h);
    masks.halation_source_mask = dfee::LuminanceImage(w, h);
    masks.halation_receiver_mask = dfee::LuminanceImage(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            masks.grain_receptivity_mask.values[static_cast<std::size_t>(y) * w + x] = (x < w / 2) ? 0.0F : 1.0F;
        }
    }
    dfee::MaterialEffectsPlan fx;
    fx.grain_strength = 1.0F;
    fx.grain_size = 0.5F;
    fx.grain_roughness = 0.3F;
    fx.grain_chroma_strength = 0.0F; // mono
    fx.grain_seed = 12345U;
    fx.grain_target_pgi = 37.0F;
    fx.grain_shadow_response = 0.72F;
    fx.grain_midtone_response = 1.0F;
    fx.grain_highlight_response = 0.28F;
    fx.grain_peak_zone = "lower_mid_to_mid";

    const dfee::FilmRenderer renderer;
    const auto out = renderer.apply_filmic_grain(img, masks, fx);

    auto variance = [&](const dfee::Image& im, int x0, int x1, int y0, int y1) {
        double mean = 0.0; int n = 0;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { mean += im.at(x, y, 0); ++n; }
        mean /= std::max(1, n);
        double var = 0.0;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) { const double d = im.at(x, y, 0) - mean; var += d * d; }
        return var / std::max(1, n);
    };
    const double var_mid_left = variance(out, 0, w / 2, 30, 60);
    const double var_mid_right = variance(out, w / 2, w, 30, 60);
    const double var_black = variance(out, 0, w, 0, 30);
    const double var_white = variance(out, 0, w, 60, 90);

    // (a) visible
    if (!(var_mid_right > 1.0e-5)) {
        throw std::runtime_error("filmic grain must be visible on mid-gray, var=" + std::to_string(var_mid_right));
    }
    // (b) spatially uniform: grain must NOT be gated by the receptivity mask (anti-blotch)
    const double denom = std::max(var_mid_left, var_mid_right);
    if (std::fabs(var_mid_left - var_mid_right) / std::max(denom, 1e-12) > 0.25) {
        throw std::runtime_error("grain must be spatially uniform (ignore receptivity): left=" +
            std::to_string(var_mid_left) + " right=" + std::to_string(var_mid_right));
    }
    // (c) soft-light taper: grain weaker in extremes than mid
    if (!(var_mid_right > var_black * 1.5) || !(var_mid_right > var_white * 1.5)) {
        throw std::runtime_error("grain must taper in shadows/highlights vs mid");
    }
    // (d) determinism
    const auto out2 = renderer.apply_filmic_grain(img, masks, fx);
    for (std::size_t i = 0; i < out.pixels.size(); ++i) {
        if (out.pixels[i] != out2.pixels[i]) {
            throw std::runtime_error("filmic grain must be deterministic for a fixed seed");
        }
    }
}

void test_halation_threshold_and_strength() {
    const int w = 160, h = 160;
    const int cx = 80, cy = 80, rad = 16;
    dfee::Image img(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int dx = x - cx, dy = y - cy;
            const float v = (dx * dx + dy * dy <= rad * rad) ? 0.70F : 0.25F; // moderately-bright disc
            img.at(x, y, 0) = v; img.at(x, y, 1) = v; img.at(x, y, 2) = v;
        }
    }
    const auto zones = make_flat_zone_masks(img);
    dfee::SpatialMasks masks;
    masks.grain_receptivity_mask = dfee::LuminanceImage(w, h);
    masks.halation_source_mask = dfee::LuminanceImage(w, h);
    masks.halation_receiver_mask = dfee::LuminanceImage(w, h);
    for (auto& v : masks.halation_receiver_mask.values) { v = 1.0F; } // deposit glow everywhere

    dfee::MaterialEffectsPlan fx;
    fx.bloom_strength = 0.0F;
    fx.halation_subtractive = true;
    fx.halation_radius_inner = 40.0F;
    fx.halation_radius_outer = 120.0F;
    fx.halation_warm_core = {1.0F, 0.30F, 0.10F};
    fx.halation_red_fringe = {1.0F, 0.20F, 0.05F};

    const dfee::FilmRenderer renderer;
    auto ring_added = [&](const dfee::Image& out, int ch) {
        double s = 0.0;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const int dx = x - cx, dy = y - cy;
                const int d2 = dx * dx + dy * dy;
                if (d2 > (rad + 1) * (rad + 1) && d2 <= (rad + 12) * (rad + 12)) {
                    s += static_cast<double>(out.at(x, y, ch)) - img.at(x, y, ch);
                }
            }
        }
        return s;
    };

    // strength 0 -> no-op (function early-returns); strength 0.6 -> visible red glow ring
    fx.halation_strength = 0.0F; fx.halation_threshold = 0.5F;
    const auto out_off = renderer.apply_filmic_halation_bloom(img, zones, masks, fx);
    fx.halation_strength = 0.6F;
    const auto out_on = renderer.apply_filmic_halation_bloom(img, zones, masks, fx);
    const double red_on = ring_added(out_on, 0);
    const double red_off = ring_added(out_off, 0);
    const double blue_on = ring_added(out_on, 2);
    if (!(red_on > red_off + 1.0e-3)) {
        throw std::runtime_error("halation strength must add glow: red_on=" + std::to_string(red_on));
    }
    // (b) lower threshold -> more of the source blooms -> more glow
    fx.halation_threshold = 0.68F; // disc 0.70 barely over -> weak
    const double red_high_thresh = ring_added(renderer.apply_filmic_halation_bloom(img, zones, masks, fx), 0);
    if (!(red_on > red_high_thresh + 1.0e-3)) {
        throw std::runtime_error("lower halation threshold must bloom more: low=" +
            std::to_string(red_on) + " high=" + std::to_string(red_high_thresh));
    }
    // (c) glow is red-orange (added red clearly exceeds added blue)
    if (!(red_on > blue_on * 1.5)) {
        throw std::runtime_error("halation glow must be red-orange: red=" + std::to_string(red_on) + " blue=" + std::to_string(blue_on));
    }
}

void test_color_grading_zones() {
    dfee::Image img(3, 1, 3);
    const auto set_gray = [&](int x, float v) { img.at(x, 0, 0) = v; img.at(x, 0, 1) = v; img.at(x, 0, 2) = v; };
    // Linear values chosen so their OKLab lightness lands in the shadow / mid / highlight zones.
    set_gray(0, 0.02F); set_gray(1, 0.13F); set_gray(2, 0.50F);
    const auto lab = [](const dfee::Image& im, int x, int ch) {
        return dfee::rgb_to_oklab(im).at(x, 0, ch);
    };

    // Neutral params = byte no-op.
    {
        dfee::Image a = img;
        dfee::apply_color_grading(a, dfee::ColorGradeParams{});
        for (std::size_t i = 0; i < img.pixel_count() * 3U; ++i) {
            assert(a.pixels[i] == img.pixels[i]);
        }
    }
    // Shadow teal push (hue 225 -> a-,b-): shadow gains blue/teal, highlight ~unchanged.
    {
        dfee::Image a = img;
        dfee::ColorGradeParams p; p.shadow_hue = 225.0F; p.shadow_sat = 100.0F;
        dfee::apply_color_grading(a, p);
        assert(lab(a, 0, 2) < lab(img, 0, 2) - 1.0e-3F);            // shadow b decreased
        assert(std::fabs(lab(a, 2, 2) - lab(img, 2, 2)) < 5.0e-3F); // highlight ~unchanged
    }
    // Crossbalance +: shadows teal (b down), highlights warm (b up).
    {
        dfee::Image a = img;
        dfee::ColorGradeParams p; p.crossbalance = 100.0F;
        dfee::apply_color_grading(a, p);
        assert(lab(a, 0, 2) < lab(img, 0, 2) - 1.0e-3F);
        assert(lab(a, 2, 2) > lab(img, 2, 2) + 1.0e-3F);
    }
    // Colour push is luminance-preserving: a hue push barely changes OKLab L of the mid.
    {
        dfee::Image a = img;
        dfee::ColorGradeParams p; p.midtone_hue = 30.0F; p.midtone_sat = 100.0F;
        dfee::apply_color_grading(a, p);
        assert(std::fabs(lab(a, 1, 0) - lab(img, 1, 0)) < 1.0e-2F);
    }
}

void test_crossbalance_stock_and_exposure() {
    dfee::Image img(1, 1, 3);
    img.at(0, 0, 0) = 0.03F; img.at(0, 0, 1) = 0.03F; img.at(0, 0, 2) = 0.03F; // shadow, neutral (in-gamut headroom)
    const auto a_of = [](const dfee::Image& im) { return dfee::rgb_to_oklab(im).at(0, 0, 1); };
    const float a0 = a_of(img);

    dfee::ColorGradeParams base;
    base.crossbalance = 100.0F;
    base.cross_shadow_a = -0.25F;     // stock casts shadows green (a-)
    base.cross_highlight_a = 0.6F;
    base.cross_exposure_sensitivity = 0.8F;

    dfee::Image normal = img; { auto p = base; p.scene_exposure_key = 0.0F; dfee::apply_color_grading(normal, p); }
    dfee::Image under = img;  { auto p = base; p.scene_exposure_key = -1.0F; dfee::apply_color_grading(under, p); }

    const float shift_normal = a0 - a_of(normal); // green cast => a decreases => positive shift
    const float shift_under = a0 - a_of(under);
    assert(shift_normal > 1.0e-4F);          // the stock's shadow cast is applied
    assert(shift_under > shift_normal * 1.4F); // underexposure intensifies the shadow crossover
}

// Tonal cast (the Crossover control) is the film's own trait: it is applied in the film
// stage by apply_stock_tonal_cast, so Auto scan sees it. Grading no longer applies it.
void test_stock_tonal_cast_is_a_film_stage() {
    dfee::Image img(2, 1, 3);
    for (int c = 0; c < 3; ++c) { img.at(0, 0, c) = 0.03F; img.at(1, 0, c) = 0.50F; }
    const auto a_at = [](const dfee::Image& im, int x) { return dfee::rgb_to_oklab(im).at(x, 0, 1); };
    dfee::ColorGradeParams p;
    p.cross_shadow_a = -0.25F;
    p.cross_highlight_a = 0.6F;
    p.crossover_strength = 1.0F;

    dfee::Image graded = img;
    dfee::apply_color_grading(graded, p);
    for (std::size_t i = 0; i < img.pixels.size(); ++i)
        check(graded.pixels[i] == img.pixels[i], "grading no longer applies the stock tonal cast");

    dfee::Image cast = img;
    dfee::apply_stock_tonal_cast(cast, p);
    check(a_at(cast, 0) < a_at(img, 0) - 1.0e-4F, "tonal cast tints the shadows");
    check(a_at(cast, 1) > a_at(img, 1) + 1.0e-4F, "tonal cast tints the highlights");

    dfee::Image off = img;
    auto p0 = p; p0.crossover_strength = 0.0F;
    dfee::apply_stock_tonal_cast(off, p0);
    check(off.pixels == img.pixels, "tonal cast 0 is a no-op");

    dfee::Image under = img;
    auto pu = p; pu.cross_exposure_sensitivity = 0.8F; pu.scene_exposure_key = -1.0F;
    dfee::apply_stock_tonal_cast(under, pu);
    check(a_at(img, 0) - a_at(under, 0) > (a_at(img, 0) - a_at(cast, 0)) * 1.4F,
          "underexposure intensifies the shadow cast");
    std::printf("test_stock_tonal_cast_is_a_film_stage passed\n");
}

void test_hue_saturation_targets_hue_bounded() {
    dfee::Image img(4, 1, 3);
    // red, green, blue, neutral gray
    img.at(0, 0, 0) = 0.55F; img.at(0, 0, 1) = 0.06F; img.at(0, 0, 2) = 0.06F;
    img.at(1, 0, 0) = 0.06F; img.at(1, 0, 1) = 0.40F; img.at(1, 0, 2) = 0.06F;
    img.at(2, 0, 0) = 0.06F; img.at(2, 0, 1) = 0.06F; img.at(2, 0, 2) = 0.40F;
    img.at(3, 0, 0) = 0.30F; img.at(3, 0, 1) = 0.30F; img.at(3, 0, 2) = 0.30F;

    const auto chroma = [](const dfee::Image& im, int x) {
        const auto lab = dfee::rgb_to_oklab(im);
        return std::hypot(lab.at(x, 0, 1), lab.at(x, 0, 2));
    };
    const float cr0 = chroma(img, 0), cg0 = chroma(img, 1), cb0 = chroma(img, 2), cn0 = chroma(img, 3);

    dfee::FilmResponsePlan resp;
    const dfee::FilmRenderer renderer;

    // Boost reds only: red chroma rises; green/blue/neutral essentially unchanged.
    resp.hue_chroma_gain = {{"red", 0.25F}};
    const auto boosted = renderer.apply_hue_saturation(img, resp);
    assert(chroma(boosted, 0) > cr0 * 1.15F);
    assert(std::fabs(chroma(boosted, 1) - cg0) < cg0 * 0.05F);
    assert(std::fabs(chroma(boosted, 2) - cb0) < cb0 * 0.05F);
    assert(std::fabs(chroma(boosted, 3) - cn0) < 1.0e-4F); // neutrals untouched

    // An absurd gain is clamped so it can never go garish (<= ~+35% chroma).
    resp.hue_chroma_gain = {{"red", 10.0F}};
    assert(chroma(renderer.apply_hue_saturation(img, resp), 0) <= cr0 * 1.36F);

    // Empty map = byte-identical no-op.
    resp.hue_chroma_gain.clear();
    const auto noop = renderer.apply_hue_saturation(img, resp);
    for (std::size_t i = 0; i < img.pixel_count() * 3U; ++i) {
        assert(noop.pixels[i] == img.pixels[i]);
    }
}

void test_scene_referred_tone_zones() {
    // Neutral grays across the tonal range: shadow, mid, highlight, near-white.
    dfee::Image img(4, 1, 3);
    const auto set_px = [&](int x, float v) { img.at(x, 0, 0) = v; img.at(x, 0, 1) = v; img.at(x, 0, 2) = v; };
    set_px(0, 0.05F); set_px(1, 0.18F); set_px(2, 0.60F); set_px(3, 0.90F);

    // Shadows +100 lifts the shadow but leaves the highlight essentially untouched.
    {
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 0, 100, 0, 0, 0);
        assert(a.at(0, 0, 1) > img.at(0, 0, 1) * 1.4F);
        assert(std::fabs(a.at(2, 0, 1) - img.at(2, 0, 1)) < img.at(2, 0, 1) * 0.03F);
    }
    // Highlights +100 lifts the highlight but leaves the shadow essentially untouched.
    {
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 100, 0, 0, 0, 0);
        assert(a.at(2, 0, 1) > img.at(2, 0, 1) * 1.2F);
        assert(std::fabs(a.at(0, 0, 1) - img.at(0, 0, 1)) < img.at(0, 0, 1) * 0.05F);
    }
    // Whites (endpoint) moves the near-white far more than the mid.
    {
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 0, 0, 100, 0, 0);
        const float d_white = a.at(3, 0, 1) / img.at(3, 0, 1);
        const float d_mid = a.at(1, 0, 1) / img.at(1, 0, 1);
        assert(d_white > 1.3F && d_mid < 1.1F && d_white > d_mid);
    }
    // Blacks (endpoint) lifts the shadow far more than the highlight.
    {
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 0, 0, 0, 100, 0);
        const float lift_shadow = a.at(0, 0, 1) - img.at(0, 0, 1);
        const float lift_high = a.at(2, 0, 1) - img.at(2, 0, 1);
        assert(lift_shadow > 0.01F && lift_shadow > lift_high * 5.0F);
    }
}

void test_scene_referred_tone_chroma_symmetry_noop() {
    // No-op when every control is zero (byte-identical passthrough).
    {
        dfee::Image img(3, 1, 3);
        for (int x = 0; x < 3; ++x) { img.at(x, 0, 0) = 0.2F + 0.1F * x; img.at(x, 0, 1) = 0.15F; img.at(x, 0, 2) = 0.05F; }
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 0, 0, 0, 0, 0);
        for (std::size_t i = 0; i < img.pixel_count() * 3U; ++i) {
            assert(a.pixels[i] == img.pixels[i]);
        }
    }
    // Chroma preserved: a uniform region dodge keeps channel ratios (hue + saturation).
    {
        dfee::Image img(1, 1, 3);
        img.at(0, 0, 0) = 0.35F; img.at(0, 0, 1) = 0.12F; img.at(0, 0, 2) = 0.04F;
        dfee::Image a = img;
        dfee::apply_scene_referred_tone(a, 0, 0, 100, 0, 0, 0); // shadows dodge on a mid pixel
        assert(a.at(0, 0, 1) > img.at(0, 0, 1)); // actually changed
        const float rg_in = img.at(0, 0, 0) / img.at(0, 0, 1), rg_out = a.at(0, 0, 0) / a.at(0, 0, 1);
        const float bg_in = img.at(0, 0, 2) / img.at(0, 0, 1), bg_out = a.at(0, 0, 2) / a.at(0, 0, 1);
        assert(std::fabs(rg_in - rg_out) < 1.0e-4F && std::fabs(bg_in - bg_out) < 1.0e-4F);
    }
    // Symmetric EV response: +N and -N are opposite in log2 gain.
    {
        dfee::Image img(1, 1, 3);
        img.at(0, 0, 0) = 0.05F; img.at(0, 0, 1) = 0.05F; img.at(0, 0, 2) = 0.05F;
        dfee::Image up = img, dn = img;
        dfee::apply_scene_referred_tone(up, 0, 0, 60, 0, 0, 0);
        dfee::apply_scene_referred_tone(dn, 0, 0, -60, 0, 0, 0);
        const float lu = std::log2(up.at(0, 0, 1) / img.at(0, 0, 1));
        const float ld = std::log2(dn.at(0, 0, 1) / img.at(0, 0, 1));
        assert(std::fabs(lu + ld) < 1.0e-3F);
    }
}

void test_highlight_rolloff_compresses_highlights() {
    const int w = 64;
    dfee::Image ramp(w, 1, 3);
    for (int x = 0; x < w; ++x) {
        const float v = static_cast<float>(x) / static_cast<float>(w - 1);
        ramp.at(x, 0, 0) = v; ramp.at(x, 0, 1) = v; ramp.at(x, 0, 2) = v;
    }

    dfee::FilmResponsePlan plan;
    plan.toe_strength = 0.30F;
    plan.shoulder_strength = 0.50F;
    plan.midtone_density = 1.0F;          // neutral midtone gamma
    plan.highlight_rolloff_knee = 0.70F;
    const dfee::FilmRenderer renderer;

    plan.highlight_rolloff_amount = 0.0F; // off
    const auto off = renderer.apply_film_tone_response(ramp, plan);
    plan.highlight_rolloff_amount = 0.8F; // on
    const auto on = renderer.apply_film_tone_response(ramp, plan);

    const int bright = w - 2; // ~0.98 -> maps above the knee
    const int mid = w / 5;    // ~0.20 -> maps below the knee
    // Highlights are compressed downward; shadows/mids are untouched.
    if (!(on.at(bright, 0, 1) < off.at(bright, 0, 1) - 1.0e-4F)) {
        throw std::runtime_error("highlight rolloff must compress bright values: on=" +
            std::to_string(on.at(bright, 0, 1)) + " off=" + std::to_string(off.at(bright, 0, 1)));
    }
    if (!(std::fabs(on.at(mid, 0, 1) - off.at(mid, 0, 1)) < 1.0e-5F)) {
        throw std::runtime_error("highlight rolloff must leave mid/shadow tones unchanged");
    }
    // Tone curve stays monotonic across the ramp with rolloff engaged.
    for (int x = 1; x < w; ++x) {
        assert(on.at(x, 0, 1) >= on.at(x - 1, 0, 1) - 1.0e-5F);
    }
    // amount 0 with a knee set is a no-op (filmic_v2/parity safety).
    plan.highlight_rolloff_amount = 0.0F;
    const auto off2 = renderer.apply_film_tone_response(ramp, plan);
    assert(off2.at(bright, 0, 1) == off.at(bright, 0, 1));
}

void test_solver_auto_exposure_protects_highlights() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const dfee::RenderPlanSolver solver;

    auto make_input = [](float midtone, float p99) {
        dfee::SolverInput in;
        in.tonal_distribution.tonal_skew = "normal";
        in.tonal_distribution.dynamic_range_stops = 8.0F;
        in.tonal_distribution.midtone_anchor = midtone;
        in.tonal_distribution.highlight_headroom = 0.05F;
        in.tonal_distribution.luma_p95 = std::max(0.0F, p99 - 0.03F);
        in.tonal_distribution.luma_p98 = std::max(0.0F, p99 - 0.01F);
        in.tonal_distribution.luma_p99 = p99;
        in.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
        in.raw_iso = 400;
        return in;
    };

    dfee::SolverControls base;
    base.exposure_intent = "Auto";
    base.adaptive = false;
    dfee::SolverControls v3 = base; v3.subtractive_pipeline = true;
    dfee::SolverControls v2 = base; v2.subtractive_pipeline = false;

    // High-key scene (dark mids wanting a big push, but diffuse highlights already at
    // the shoulder knee) -> filmic_v3 scene placement refuses to push (highlights would
    // clip); parity/filmic_v2 still meters mids to grey and blows them.
    const auto bright = make_input(0.07F, 0.92F);
    const float e_v3 = solver.solve(bright, stock, v3).pre_film_normalization.exposure_compensation_stops;
    const float e_v2 = solver.solve(bright, stock, v2).pre_film_normalization.exposure_compensation_stops;
    if (!(e_v2 > 0.2F)) {
        throw std::runtime_error("v2 auto exposure should push a dark-mid scene up: " + std::to_string(e_v2));
    }
    if (!(e_v3 < e_v2 - 0.1F && e_v3 <= 0.10F)) {
        throw std::runtime_error("v3 must not push when diffuse highlights are at the knee: v3=" +
            std::to_string(e_v3) + " v2=" + std::to_string(e_v2));
    }

    // Dim scene with real highlight headroom -> v3 lifts, placing the diffuse
    // highlight near the negative shoulder target (~0.74), not to a grey midtone.
    const auto dim = make_input(0.14F, 0.30F);
    const float d_v3 = solver.solve(dim, stock, v3).pre_film_normalization.exposure_compensation_stops;
    if (!(d_v3 > 0.05F)) {
        throw std::runtime_error("v3 should brighten a dim scene with headroom: " + std::to_string(d_v3));
    }
    const float placed_hl = (0.30F - 0.03F) * std::pow(2.0F, d_v3);  // diffuse_hl(=p95) after lift
    if (placed_hl > 0.80F) {
        throw std::runtime_error("v3 lift must not drive the diffuse highlight past the shoulder: " +
            std::to_string(placed_hl));
    }

    // Channel-aware guard: the same dim-luma scene but with a clipping red channel
    // (a saturated red highlight the luma anchor misses). The up-push must be
    // cancelled so we don't clip the red channel (which the film would then bleach).
    auto dim_clip = make_input(0.14F, 0.30F);
    dim_clip.clipping_ratios["r"] = 0.08F;
    const float c_v3 = solver.solve(dim_clip, stock, v3).pre_film_normalization.exposure_compensation_stops;
    if (!(c_v3 < d_v3 - 0.1F)) {
        throw std::runtime_error("a clipping channel must cancel the up-push: clipped=" +
            std::to_string(c_v3) + " unclipped=" + std::to_string(d_v3));
    }

    // Over-bright scene (diffuse highlights well past target) -> gentle pull-down,
    // not a hard slam (negative film has wide over-exposure latitude).
    const auto over = make_input(0.40F, 0.95F);
    const float o_v3 = solver.solve(over, stock, v3).pre_film_normalization.exposure_compensation_stops;
    if (!(o_v3 < 0.0F && o_v3 > -1.2F)) {
        throw std::runtime_error("v3 should gently pull down an over-bright scene: " + std::to_string(o_v3));
    }

    // Reversal protects highlights harder than negative on the same scene (lower target).
    const auto reversal = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "astia_100.yaml");
    const auto dim2 = make_input(0.14F, 0.30F);
    const float neg_lift = solver.solve(dim2, stock, v3).pre_film_normalization.exposure_compensation_stops;
    const float rev_lift = solver.solve(dim2, reversal, v3).pre_film_normalization.exposure_compensation_stops;
    if (!(rev_lift <= neg_lift + 1.0e-3F)) {
        throw std::runtime_error("reversal should not lift more than negative: rev=" +
            std::to_string(rev_lift) + " neg=" + std::to_string(neg_lift));
    }
}

void test_solver_tone_steering() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const dfee::RenderPlanSolver solver;

    auto make_input = [](float dr) {
        dfee::SolverInput in;
        in.tonal_distribution.tonal_skew = "normal";
        in.tonal_distribution.dynamic_range_stops = dr;
        in.tonal_distribution.midtone_anchor = 0.18F;
        in.tonal_distribution.highlight_headroom = 0.25F;
        in.tonal_distribution.shadow_depth = 0.05F;
        in.tonal_distribution.luma_p95 = 0.72F;
        in.camera_input_bias = dfee::CameraBiasAnalysis{.neutral_confidence = 0.9F};
        in.raw_iso = 400;
        return in;
    };
    const auto input_normal = make_input(8.0F);   // normal DR
    const auto input_flat = make_input(13.0F);    // flat / high-DR / log-like

    dfee::SolverControls sub;  // filmic_v3, adaptive, controls neutral
    sub.subtractive_pipeline = true;
    sub.adaptive = true;
    sub.film_contrast = 100.0F;
    sub.highlight_rolloff = 100.0F;

    const auto plan_normal = solver.solve(input_normal, stock, sub);
    const auto plan_flat = solver.solve(input_flat, stock, sub);

    // Normal DR -> adaptive factor ~1.0; flat -> factor > 1 (more filmic contrast).
    if (std::fabs(plan_normal.film_response.tone_adaptive_factor - 1.0F) > 0.02F) {
        throw std::runtime_error("normal-DR tone_adaptive_factor must be ~1.0, got " +
            std::to_string(plan_normal.film_response.tone_adaptive_factor));
    }
    if (!(plan_flat.film_response.tone_adaptive_factor > 1.05F)) {
        throw std::runtime_error("flat/high-DR tone_adaptive_factor must be > 1, got " +
            std::to_string(plan_flat.film_response.tone_adaptive_factor));
    }
    // Flat scene resolves higher midtone contrast than normal (adaptive strengthens it).
    if (!(plan_flat.film_response.midtone_density > plan_normal.film_response.midtone_density + 1.0e-4F)) {
        throw std::runtime_error("flat scene must resolve higher midtone_density under adaptive tone");
    }

    // parity/filmic_v2 (subtractive_pipeline=false): no steering even on a flat scene.
    dfee::SolverControls parity = sub;
    parity.subtractive_pipeline = false;
    const auto plan_flat_parity = solver.solve(input_flat, stock, parity);
    if (std::fabs(plan_flat_parity.film_response.tone_adaptive_factor - 1.0F) > 1.0e-6F) {
        throw std::runtime_error("parity tone_adaptive_factor must be exactly 1.0");
    }
    if (std::fabs(plan_flat_parity.film_response.midtone_density - plan_normal.film_response.midtone_density) > 1.0e-5F) {
        throw std::runtime_error("parity midtone_density must equal the unmodulated stock value");
    }

    // filmic_v3 with adaptive off + controls neutral: tone == stock (no steering).
    dfee::SolverControls noadapt = sub;
    noadapt.adaptive = false;
    const auto plan_flat_noadapt = solver.solve(input_flat, stock, noadapt);
    if (std::fabs(plan_flat_noadapt.film_response.tone_adaptive_factor - 1.0F) > 1.0e-6F) {
        throw std::runtime_error("adaptive-off tone_adaptive_factor must be 1.0");
    }
    if (std::fabs(plan_flat_noadapt.film_response.midtone_density - plan_flat_parity.film_response.midtone_density) > 1.0e-5F) {
        throw std::runtime_error("adaptive-off + neutral controls must equal stock midtone_density");
    }
}

void test_profile_strength_scales_authored_reversal_tone() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(
        repo_root / "profiles" / "stocks" / "kodachrome_64.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.tonal_skew = "normal";
    input.tonal_distribution.dynamic_range_stops = 8.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.25F;
    input.tonal_distribution.luma_p95 = 0.72F;

    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.adaptive = false;
    const dfee::RenderPlanSolver solver;
    const auto baseline = solver.solve(input, stock, controls);
    controls.profile_strength = 60.0F;
    const auto softer = solver.solve(input, stock, controls);
    controls.profile_strength = 140.0F;
    const auto stronger = solver.solve(input, stock, controls);

    require_close(baseline.film_response.tone_response_strength, 0.82F, 1.0e-5F);
    assert(softer.film_response.tone_response_strength < baseline.film_response.tone_response_strength);
    assert(stronger.film_response.tone_response_strength > baseline.film_response.tone_response_strength);
    assert(softer.film_response.midtone_density < baseline.film_response.midtone_density);
    assert(stronger.film_response.shoulder_strength > baseline.film_response.shoulder_strength);

    controls.subtractive_pipeline = false;
    controls.profile_strength = 140.0F;
    const auto legacy = solver.solve(input, stock, controls);
    require_close(legacy.film_response.tone_response_strength, 1.0F, 1.0e-5F);
    require_close(legacy.film_response.profile_strength, 140.0F, 1.0e-5F);
}

void test_subtractive_density_darkens_saturated_preserves_hue_and_neutrals() {
    const auto oklch_to_rgb_arr = [](float l, float c, float h) -> std::array<float, 3> {
        const float a = c * std::cos(h);
        const float b = c * std::sin(h);
        const dfee::Image tmp = dfee::oklab_to_rgb([&]() {
            dfee::Image lab(1, 1, 3);
            lab.at(0, 0, 0) = l; lab.at(0, 0, 1) = a; lab.at(0, 0, 2) = b;
            return lab;
        }());
        return {tmp.at(0, 0, 0), tmp.at(0, 0, 1), tmp.at(0, 0, 2)};
    };

    // pixel 0: saturated (bright), pixel 1: saturated deep-shadow (below limiter),
    // pixel 2: neutral gray.
    dfee::Image rgb(3, 1, 3);
    const auto p0 = oklch_to_rgb_arr(0.60F, 0.20F, 0.5F);
    const auto p1 = oklch_to_rgb_arr(0.08F, 0.05F, 0.5F); // in-gamut dark pixel below the limiter
    const auto p2 = oklch_to_rgb_arr(0.60F, 0.00F, 0.0F);
    for (int k = 0; k < 3; ++k) { rgb.at(0, 0, k) = p0[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(1, 0, k) = p1[static_cast<std::size_t>(k)]; }
    for (int k = 0; k < 3; ++k) { rgb.at(2, 0, k) = p2[static_cast<std::size_t>(k)]; }

    const auto lch_of = [](const dfee::Image& img) {
        return dfee::oklab_to_oklch(dfee::rgb_to_oklab(img));
    };
    const auto base = lch_of(rgb);

    dfee::FilmResponsePlan response;
    response.stock_type = "color_negative";
    response.density_strength = 0.6F;
    response.density_low_luma_limit = 0.10F;

    const dfee::FilmRenderer renderer;

    // density = 0 -> byte-identical no-op
    response.film_color_density = 0.0F;
    const auto out0 = renderer.apply_subtractive_density(rgb, response);
    for (std::size_t i = 0; i < rgb.pixels.size(); ++i) {
        if (out0.pixels[i] != rgb.pixels[i]) {
            throw std::runtime_error("film_color_density=0 must be a byte-identical no-op");
        }
    }

    // density = 100 (stock default effect)
    response.film_color_density = 100.0F;
    const auto out100 = renderer.apply_subtractive_density(rgb, response);
    const auto lch100 = lch_of(out100);

    // saturated pixel 0 must darken; hue and chroma preserved
    if (!(lch100.at(0, 0, 0) < base.at(0, 0, 0) - 1.0e-3F)) {
        throw std::runtime_error("saturated pixel L must decrease under density");
    }
    // Chroma is preserved in OKLCh intent; sRGB round-trip may clamp slightly at
    // the darker luminance, so require density does not *desaturate* (chroma
    // stays within 12% of baseline) rather than exact equality.
    if (!(lch100.at(0, 0, 1) > base.at(0, 0, 1) * 0.88F) ||
        !(lch100.at(0, 0, 1) < base.at(0, 0, 1) * 1.12F)) {
        throw std::runtime_error("density must not desaturate the saturated pixel");
    }
    if (std::fabs(lch100.at(0, 0, 2) - base.at(0, 0, 2)) > 3.0e-3F) {
        throw std::runtime_error("density must preserve hue of the saturated pixel");
    }
    // deep-shadow pixel 1 protected by the limiter (L ~ unchanged)
    if (std::fabs(lch100.at(1, 0, 0) - base.at(1, 0, 0)) > 5.0e-4F) {
        throw std::runtime_error("low-luma limiter must protect deep-shadow L");
    }
    // neutral pixel 2 unchanged
    for (int k = 0; k < 3; ++k) {
        if (std::fabs(out100.at(2, 0, k) - rgb.at(2, 0, k)) > 1.0e-4F) {
            throw std::runtime_error("neutral pixel must be unchanged by density");
        }
    }

    // density = 200 darkens the saturated pixel more than 100
    response.film_color_density = 200.0F;
    const auto out200 = renderer.apply_subtractive_density(rgb, response);
    const auto lch200 = lch_of(out200);
    if (!(lch200.at(0, 0, 0) < lch100.at(0, 0, 0) - 1.0e-3F)) {
        throw std::runtime_error("film_color_density=200 must darken more than 100");
    }
}

// ---------------------------------------------------------------------------
// Task 8: M7-003F — Synthetic zone/hue fixture (multi-control integration)
// ---------------------------------------------------------------------------

void test_color_character_synthetic_zone_hue_fixture() {
    // 12-pixel 1-row image:
    //   pixel 0         — neutral gray (palette separation neutrality)
    //   pixels 1–4     — hue wheel at midtone luminance (saturated R, G, B, cyan-ish)
    //   pixels 5–6     — shadow-zone chromatic pixels (OKLab L ≈ 0.15)
    //   pixels 7–8     — midtone chromatic pixels (moderate luminance)
    //   pixels 9–10    — highlight-zone chromatic pixels (high luminance)
    //   pixels 11      — extra chromatic pixel (mid-high luminance)
    //
    // pixel 5/6 are set so OKLab L < sh_rolloff_start=0.18 (shadow zone active).
    // pixel 9/10 are set so OKLab L >> hi_rolloff_start=0.70 (highlight zone active).

    dfee::Image rgb(12, 1, 3);
    rgb.pixels = {
        // pixel 0 — neutral gray
        0.45F, 0.45F, 0.45F,
        // pixel 1 — saturated red at midtone
        0.70F, 0.30F, 0.25F,
        // pixel 2 — saturated green at midtone
        0.25F, 0.70F, 0.30F,
        // pixel 3 — saturated blue at midtone
        0.25F, 0.30F, 0.70F,
        // pixel 4 — saturated cyan-ish at midtone
        0.25F, 0.65F, 0.65F,
        // pixel 5 — shadow chromatic (very low luminance — below sh_rolloff_start)
        0.008F, 0.004F, 0.002F,
        // pixel 6 — shadow chromatic (very low luminance — below sh_rolloff_start)
        0.006F, 0.002F, 0.004F,
        // pixel 7 — midtone chromatic
        0.42F, 0.28F, 0.18F,
        // pixel 8 — midtone chromatic
        0.38F, 0.22F, 0.35F,
        // pixel 9 — highlight chromatic (high luminance — above hi_rolloff_start=0.70)
        0.95F, 0.72F, 0.55F,
        // pixel 10 — highlight chromatic (high luminance)
        0.92F, 0.80F, 0.60F,
        // pixel 11 — mid-high chromatic
        0.60F, 0.45F, 0.30F,
    };

    const auto luminance = dfee::compute_luminance(rgb);
    const dfee::ImageStateAnalyzer analyzer;
    const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);

    // Build a reusable response plan with all color character sensitivities active
    dfee::FilmResponsePlan base_response;
    base_response.stock_type = "color_negative";
    base_response.film_color = 100.0F;
    base_response.highlight_desaturation = 0.6F;
    base_response.highlight_hold_sensitivity = 1.0F;
    base_response.shadow_retention_sensitivity = 1.0F;
    base_response.emulsion_density_sensitivity = 1.0F;
    base_response.palette_range_sensitivity = 1.0F;
    base_response.chroma_coupling = {
        {"hi_rolloff_start", 0.70F},
        {"hi_rolloff_rate", 2.0F},
        {"hi_compression", 0.55F},
        {"sh_rolloff_start", 0.18F},
        {"sh_compression", 0.45F},
        {"hi_hue_conv_rad", 0.28F},
        {"hi_hue_conv_str", 0.18F},
    };
    base_response.chroma_boost = 1.0F;

    const dfee::FilmRenderer renderer;

    // -----------------------------------------------------------------------
    // (a) Highlight Color Hold: HCH=+100 must increase highlight chroma more
    //     than shadow chroma (locality: highlight gain > 10x shadow leakage)
    // -----------------------------------------------------------------------
    {
        dfee::FilmResponsePlan resp = base_response;
        resp.highlight_color_hold = 0.0F;
        const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        resp.highlight_color_hold = 100.0F;
        const auto held = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        const float hi_chroma_base  = read_chroma(baseline, 9);
        const float hi_chroma_held  = read_chroma(held,     9);
        const float sh_chroma_base  = read_chroma(baseline, 5);
        const float sh_chroma_held  = read_chroma(held,     5);

        const float hi_delta = hi_chroma_held - hi_chroma_base;
        const float sh_delta = std::fabs(sh_chroma_held - sh_chroma_base);

        if (!(hi_delta > 0.0F)) {
            throw std::runtime_error(
                "synthetic fixture (a): HCH=+100 did not increase highlight chroma: "
                "held=" + std::to_string(hi_chroma_held) +
                " baseline=" + std::to_string(hi_chroma_base));
        }
        if (!(hi_delta > sh_delta * 10.0F)) {
            throw std::runtime_error(
                "synthetic fixture (a): HCH locality failed: hi_delta=" +
                std::to_string(hi_delta) + " must be >10x sh_delta=" + std::to_string(sh_delta));
        }
    }

    // -----------------------------------------------------------------------
    // (b) Shadow Color Retention: SCR=+100 must increase shadow chroma more
    //     than highlight chroma (locality: shadow gain > 10x highlight leakage)
    // -----------------------------------------------------------------------
    {
        dfee::FilmResponsePlan resp = base_response;
        resp.shadow_color_retention = 0.0F;
        const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        resp.shadow_color_retention = 100.0F;
        const auto retained = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        const float sh_chroma_base = read_chroma(baseline, 5);
        const float sh_chroma_ret  = read_chroma(retained, 5);
        const float hi_chroma_base = read_chroma(baseline, 9);
        const float hi_chroma_ret  = read_chroma(retained, 9);

        const float sh_delta = sh_chroma_ret - sh_chroma_base;
        const float hi_delta = std::fabs(hi_chroma_ret - hi_chroma_base);

        if (!(sh_delta > 0.0F)) {
            throw std::runtime_error(
                "synthetic fixture (b): SCR=+100 did not increase shadow chroma: "
                "retained=" + std::to_string(sh_chroma_ret) +
                " baseline=" + std::to_string(sh_chroma_base));
        }
        if (!(sh_delta > hi_delta * 10.0F)) {
            throw std::runtime_error(
                "synthetic fixture (b): SCR locality failed: sh_delta=" +
                std::to_string(sh_delta) + " must be >10x hi_delta=" + std::to_string(hi_delta));
        }

        // No black lift: shadow pixel lightness must not change
        const float baseline_shadow_L = read_lightness(baseline, 5);
        const float active_shadow_L   = read_lightness(retained, 5);
        if (std::fabs(active_shadow_L - baseline_shadow_L) >= 1.0e-5F) {
            throw std::runtime_error(
                "synthetic fixture (b): SCR=+100 changed shadow lightness (black lift!): "
                "active_L=" + std::to_string(active_shadow_L) +
                " baseline_L=" + std::to_string(baseline_shadow_L));
        }
    }

    // -----------------------------------------------------------------------
    // (c) Palette Separation: neutral gray pixel (pixel 0) must be unchanged
    //     (chroma == 0, so hue shift gain is 0)
    // -----------------------------------------------------------------------
    {
        dfee::FilmResponsePlan resp = base_response;
        resp.palette_range = 0.0F;
        const auto baseline = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        resp.palette_range = 100.0F;
        const auto separated = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        const float dr = std::fabs(separated.at(0, 0, 0) - baseline.at(0, 0, 0));
        const float dg = std::fabs(separated.at(0, 0, 1) - baseline.at(0, 0, 1));
        const float db = std::fabs(separated.at(0, 0, 2) - baseline.at(0, 0, 2));

        if (dr > 1.0e-5F || dg > 1.0e-5F || db > 1.0e-5F) {
            throw std::runtime_error(
                "synthetic fixture (c): palette_range=+100 changed neutral gray pixel: "
                "dR=" + std::to_string(dr) + " dG=" + std::to_string(dg) +
                " dB=" + std::to_string(db));
        }
    }

    // -----------------------------------------------------------------------
    // (d) Determinism: same render with all four controls at 50.0 → byte-identical
    // -----------------------------------------------------------------------
    {
        dfee::FilmResponsePlan resp = base_response;
        resp.highlight_color_hold      = 50.0F;
        resp.shadow_color_retention    = 50.0F;
        resp.palette_range        = 50.0F;
        resp.emulsion_color_density    = 50.0F;

        const auto first  = renderer.apply_color_response_and_coupling(rgb, zones, resp);
        const auto second = renderer.apply_color_response_and_coupling(rgb, zones, resp);

        if (first.pixels.size() != second.pixels.size()) {
            throw std::runtime_error(
                "synthetic fixture (d): determinism check — output size mismatch");
        }
        for (std::size_t i = 0; i < first.pixels.size(); ++i) {
            if (first.pixels[i] != second.pixels[i]) {
                throw std::runtime_error(
                    "synthetic fixture (d): determinism check failed at pixel element " +
                    std::to_string(i) +
                    ": first=" + std::to_string(first.pixels[i]) +
                    " second=" + std::to_string(second.pixels[i]));
            }
        }
    }
}

void test_filmic_v3_version_is_supported_and_subtractive() {
    if (dfee::EngineSession::is_effect_pipeline_supported("filmic_v3") != true) {
        throw std::runtime_error("filmic_v3 must be a supported effect_pipeline_version");
    }
    if (dfee::EngineSession::is_effect_pipeline_supported("filmic_v2") != true) {
        throw std::runtime_error("filmic_v2 must remain supported");
    }
    if (dfee::EngineSession::is_effect_pipeline_supported("parity_v1") != true) {
        throw std::runtime_error("parity_v1 must remain supported");
    }
    if (dfee::EngineSession::is_effect_pipeline_supported("bogus_v9") != false) {
        throw std::runtime_error("unknown effect_pipeline_version must be rejected");
    }
}

static void test_characteristic_curve() {
    using dfee::CharacteristicCurve;
    CharacteristicCurve c; // gamma 1.0, latitude 8, onsets 2, d_min 0, d_max 1
    constexpr float kMidOut = 0.4586f;         // pow(0.18, 1/2.2)
    // (a) mid-grey (logE 0) maps to the mid output reference.
    assert(std::abs(dfee::curve_eval(c, 0.0f) - kMidOut) < 0.02f);
    // (b) monotonic increasing across the whole log-E range.
    float prev = -1.0f;
    for (int i = -60; i <= 60; ++i) { float y = dfee::curve_eval(c, i * 0.1f); assert(y >= prev - 1e-6f); prev = y; }
    const auto profile = dfee::load_film_stock_profile(
        std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks" / "kodachrome_64.yaml");
    const auto parameter = [&](const char* key) { return static_cast<float>(profile.numeric_values.at(key)); };
    CharacteristicCurve k64{parameter("characteristic_curve.gamma"), parameter("characteristic_curve.latitude_stops"),
        parameter("characteristic_curve.toe_onset"), parameter("characteristic_curve.toe_hardness"),
        parameter("characteristic_curve.shoulder_onset"), parameter("characteristic_curve.shoulder_hardness"),
        parameter("characteristic_curve.d_min"), parameter("characteristic_curve.d_max")};
    prev = -1.0f;
    for (int i = -8000; i <= 8000; ++i) {
        const float y = dfee::curve_eval(k64, i * 0.001f);
        if (y < prev - 1e-6f) throw std::runtime_error("K64 characteristic curve decreases at shoulder");
        prev = y;
    }
    // (c) default latitude is eight stops, so the mid slope is gamma / 8 per stop.
    float slope = (dfee::curve_eval(c, 0.5f) - dfee::curve_eval(c, -0.5f)) / 1.0f;
    assert(std::abs(slope - 0.125f) < 0.02f);
    // Authored latitude is live: a wider negative-film latitude has a gentler mid slope.
    CharacteristicCurve wide = c; wide.latitude_stops = 12.0f;
    const float wide_slope = (dfee::curve_eval(wide, 0.5f) - dfee::curve_eval(wide, -0.5f)) / 1.0f;
    assert(wide_slope < slope * 0.8f);
    // (d) higher gamma => steeper mid slope.
    CharacteristicCurve hi = c; hi.gamma = 2.0f;
    float slope_hi = (dfee::curve_eval(hi, 0.5f) - dfee::curve_eval(hi, -0.5f)) / 1.0f;
    assert(slope_hi > slope * 1.5f);
    // (e) toe/shoulder compress: slope beyond the onsets is < straight-line slope.
    float toe_slope = dfee::curve_eval(c, -3.5f) - dfee::curve_eval(c, -4.5f);
    assert(toe_slope < slope);
    // (f) endpoints approach d_min/d_max and stay in range.
    assert(dfee::curve_eval(c, -40.0f) >= 0.0f && dfee::curve_eval(c, -40.0f) < 0.05f);
    assert(dfee::curve_eval(c, 40.0f) <= 1.0f && dfee::curve_eval(c, 40.0f) > 0.95f);
    // scene_logE: value == anchor => 0; one stop brighter => +1; exposure shift adds.
    assert(std::abs(dfee::scene_logE(0.18f, 0.18f, 0.0f) - 0.0f) < 1e-4f);
    assert(std::abs(dfee::scene_logE(0.36f, 0.18f, 0.0f) - 1.0f) < 1e-4f);
    assert(std::abs(dfee::scene_logE(0.18f, 0.18f, 1.5f) - 1.5f) < 1e-4f);
    std::printf("test_characteristic_curve passed\n");
}

static dfee::CharacteristicCurve portra_like_curve() {
    dfee::CharacteristicCurve c;
    c.gamma = 1.13f; c.latitude_stops = 10.0f; c.toe_onset = 3.8f; c.toe_hardness = 0.6f;
    c.shoulder_onset = 4.6f; c.shoulder_hardness = 0.55f; c.d_min = 0.05f; c.d_max = 0.98f;
    return c;
}

static void test_crossover_ratio_identity() {
    const auto c = portra_like_curve();
    for (const float logE : {-10.0f, -3.0f, 0.0f, 3.0f, 10.0f}) {
        const auto r = dfee::crossover_channel_ratio(c, {1.0f, 1.0f, 1.0f}, logE);
        check(r[0] == 1.0f && r[1] == 1.0f && r[2] == 1.0f, "identity gamma_mult gives exact {1,1,1}");
    }
    const auto mid = dfee::crossover_channel_ratio(c, {1.05f, 1.0f, 0.95f}, 0.0f);
    for (const float v : mid) check(std::fabs(v - 1.0f) < 1e-3f, "mid-grey pivot gives ratio ~1");
    std::printf("test_crossover_ratio_identity passed\n");
}

static void test_crossover_ratio_luminance_preserving() {
    const auto c = portra_like_curve();
    for (float logE = -12.0f; logE <= 12.0f; logE += 0.5f) {
        const auto r = dfee::crossover_channel_ratio(c, {1.05f, 1.0f, 0.95f}, logE);
        const float y = 0.2126f * r[0] + 0.7152f * r[1] + 0.0722f * r[2];
        check(std::fabs(y - 1.0f) < 1e-5f, "ratio luminance stays 1 at logE " + std::to_string(logE));
    }
    std::printf("test_crossover_ratio_luminance_preserving passed\n");
}

static void test_crossover_ratio_direction_and_bounds() {
    const auto c = portra_like_curve();
    const auto hi = dfee::crossover_channel_ratio(c, {1.05f, 1.0f, 0.95f}, 3.0f);
    check(hi[0] > 1.0f && hi[2] < 1.0f, "red gamma > 1 warms highlights");
    const auto lo = dfee::crossover_channel_ratio(c, {1.05f, 1.0f, 0.95f}, -3.0f);
    check(lo[0] < 1.0f && lo[2] > 1.0f, "red gamma > 1 cools shadows");
    for (const float logE : {-16.0f, -12.0f, 12.0f}) {
        const auto r = dfee::crossover_channel_ratio(c, {1.3f, 1.0f, 0.7f}, logE);
        for (const float v : r) check(std::isfinite(v) && v >= 0.5f && v <= 2.0f, "ratio finite and within [0.5,2]");
    }
    std::printf("test_crossover_ratio_direction_and_bounds passed\n");
}

static void test_curve_render_applies_crossover_ratio() {
    // A neutral pixel above mid grey must pick up the authored divergence (warm), and
    // keep identical channels when gamma_mult is {1,1,1}.
    dfee::Image px(1, 1, 3);
    px.pixels[0] = px.pixels[1] = px.pixels[2] = 0.18f * 8.0f;   // +3 stops
    dfee::FilmRenderer renderer;
    dfee::FilmResponsePlan plan;
    plan.use_characteristic_curve = true;
    plan.characteristic_curve = portra_like_curve();
    const dfee::Image neutral = renderer.apply_film_tone_response(px, plan);
    check(neutral.pixels[0] == neutral.pixels[1] && neutral.pixels[1] == neutral.pixels[2], "identity keeps neutral");
    plan.curve_gamma_mult = {1.05f, 1.0f, 0.95f};
    const dfee::Image warm = renderer.apply_film_tone_response(px, plan);
    check(warm.pixels[0] > warm.pixels[1] && warm.pixels[2] < warm.pixels[1], "divergence warms a bright neutral");
    std::printf("test_curve_render_applies_crossover_ratio passed\n");
}

static void test_crossover_scales_curve_gamma_mult() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    stock.numeric_values["characteristic_curve.gamma"] = 1.1;
    stock.numeric_arrays["characteristic_curve.channel_gamma_mult"] = {1.04, 1.0, 0.96};
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    const dfee::RenderPlanSolver solver;
    const auto at = [&](float crossover) {
        auto c = controls;
        c.crossover = crossover;
        return solver.solve(input, stock, c).film_response.curve_gamma_mult;
    };
    const auto x100 = at(100.0F);
    check(std::fabs(x100[0] - 1.04F) < 1e-6F && x100[1] == 1.0F && std::fabs(x100[2] - 0.96F) < 1e-6F,
          "crossover 100 keeps authored divergence");
    const auto x0 = at(0.0F);
    check(x0[0] == 1.0F && x0[1] == 1.0F && x0[2] == 1.0F, "crossover 0 unifies channels exactly");
    const auto x200 = at(200.0F);
    check(std::fabs(x200[0] - 1.08F) < 1e-6F && std::fabs(x200[2] - 0.92F) < 1e-6F,
          "crossover 200 doubles divergence");
    std::printf("test_crossover_scales_curve_gamma_mult passed\n");
}

static void test_light_character_cast_identity() {
    const auto same = dfee::light_character_cast(5500.0F, 0.0F, 5500.0F, 100.0F);
    check(same[0] == 0.0F && same[1] == 0.0F, "matching light gives no cast");
    const auto off = dfee::light_character_cast(2900.0F, 0.0F, 5500.0F, 0.0F);
    check(off[0] == 0.0F && off[1] == 0.0F, "strength 0 gives no cast");
    std::printf("test_light_character_cast_identity passed\n");
}

static void test_light_character_cast_tungsten_on_daylight() {
    const float expected_b = 0.0003F * (1.0e6F / 2900.0F - 1.0e6F / 5500.0F);
    const auto full = dfee::light_character_cast(2900.0F, 0.0F, 5500.0F, 100.0F);
    check(full[1] > 0.0F && std::fabs(full[1] - expected_b) < 1e-5F, "tungsten on daylight film warms by kLightB*dmired");
    const auto half = dfee::light_character_cast(2900.0F, 0.0F, 5500.0F, 50.0F);
    check(std::fabs(half[1] - expected_b * 0.5F) < 1e-5F, "strength scales the cast linearly");
    std::printf("test_light_character_cast_tungsten_on_daylight passed\n");
}

static void test_light_character_cast_daylight_on_tungsten_stock() {
    const auto cast = dfee::light_character_cast(5500.0F, 0.0F, 3200.0F, 100.0F);
    check(cast[1] < 0.0F, "daylight on a tungsten-balanced stock goes cool");
    std::printf("test_light_character_cast_daylight_on_tungsten_stock passed\n");
}

static void test_light_character_cast_rejects_garbage() {
    for (const float cct : {0.0F, 50000.0F, std::numeric_limits<float>::quiet_NaN()}) {
        const auto cast = dfee::light_character_cast(cct, 0.0F, 5500.0F, 100.0F);
        check(cast[0] == 0.0F && cast[1] == 0.0F, "unknown or implausible light gives no cast");
    }
    std::printf("test_light_character_cast_rejects_garbage passed\n");
}

// "Film sees: Shooting light" sets Temperature / Tint to the full light cast, in slider units.
static void test_shooting_light_white_balance() {
    const auto tungsten = dfee::shooting_light_white_balance(2900.0F, 20.0F, 5500.0F);
    check(tungsten.has_value(), "a recorded tungsten light is known");
    const auto cast = dfee::light_character_cast(2900.0F, 20.0F, 5500.0F, 100.0F);
    check(std::fabs(tungsten->temp - cast[1] / dfee::kWhiteBalanceOklabPerUnit) < 1e-3F &&
              tungsten->temp > 55.0F && tungsten->temp < 65.0F,
          "tungsten on daylight film is about Temperature +61");
    check(std::fabs(tungsten->tint - cast[0] / dfee::kWhiteBalanceOklabPerUnit) < 1e-3F, "tint follows the light");
    const auto same = dfee::shooting_light_white_balance(5500.0F, 0.0F, 5500.0F);
    check(same.has_value() && same->temp == 0.0F && same->tint == 0.0F, "matching light keeps white balance at 0");
    const auto deep = dfee::shooting_light_white_balance(2000.0F, 0.0F, 5500.0F);
    check(deep.has_value() && deep->temp == 100.0F, "beyond the slider's range clamps to +100");
    check(!dfee::shooting_light_white_balance(0.0F, 0.0F, 5500.0F).has_value(), "unknown light has no value");
    std::printf("test_shooting_light_white_balance passed\n");
}

// DNG tint is the white-balance setting for the light: green light (fluorescent, mercury)
// records a positive tint because the setting adds magenta. The film keeps the light's
// own colour, so a positive tint must push the film green (OKLab a < 0).
static void test_light_character_green_light_goes_green() {
    const auto fluorescent = dfee::light_character_cast(3800.0F, 21.0F, 5500.0F, 100.0F);
    check(fluorescent[0] < 0.0F, "green light (positive DNG tint) gives a green cast");
    const auto magenta = dfee::light_character_cast(5500.0F, -15.0F, 5500.0F, 100.0F);
    check(magenta[0] > 0.0F, "magenta light (negative DNG tint) gives a magenta cast");
    // Same weight per unit of chromaticity as the warm/cool axis: DNG tint is 3000x the uv
    // offset from the Planckian locus, which runs ~0.00035 uv per mired near daylight, so
    // 10 tint units ~ 9.5 mired ~ 0.0028 OKLab. Fluorescent (+21) is about Tint -7.
    check(fluorescent[0] < -0.0055F && fluorescent[0] > -0.0065F,
          "fluorescent tint is weighted like the warm/cool axis per unit of chromaticity");
    std::printf("test_light_character_green_light_goes_green passed\n");
}

// A fourth colour layer (Fuji's cyan-sensitive layer) suppresses the green spike of
// fluorescent and mercury light: the stock keeps only (1 - rejection) of a green cast.
static void test_light_character_fourth_layer_rejects_green() {
    const auto plain = dfee::light_character_cast(3800.0F, 21.0F, 5500.0F, 100.0F);
    const auto fourth = dfee::light_character_cast(3800.0F, 21.0F, 5500.0F, 100.0F, 0.7F);
    check(std::fabs(fourth[0] - 0.3F * plain[0]) < 1e-6F, "rejection 0.7 keeps 30% of the green cast");
    check(fourth[1] == plain[1], "rejection leaves the warm/cool axis alone");
    const auto magenta = dfee::light_character_cast(5500.0F, -15.0F, 5500.0F, 100.0F);
    const auto magenta_fourth = dfee::light_character_cast(5500.0F, -15.0F, 5500.0F, 100.0F, 0.7F);
    check(magenta_fourth[0] == magenta[0], "rejection only applies to green light");
    const auto wb = dfee::shooting_light_white_balance(3800.0F, 21.0F, 5500.0F);
    const auto wb_fourth = dfee::shooting_light_white_balance(3800.0F, 21.0F, 5500.0F, 0.7F);
    check(wb && wb_fourth && wb->tint < 0.0F && std::fabs(wb_fourth->tint - 0.3F * wb->tint) < 1e-3F,
          "Shooting light tint follows the fourth layer");
    std::printf("test_light_character_fourth_layer_rejects_green passed\n");
}

static void test_profile_green_light_rejection() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto natura = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "natura_1600.yaml");
    const auto it = natura.numeric_values.find("adaptation.green_light_rejection");
    check(it != natura.numeric_values.end() && it->second > 0.5 && it->second < 1.0,
          "Natura 1600 declares its fourth-layer green-light rejection");
    // Reala's filter table (AF3-967E) asks for less green correction than Natura's.
    const auto reala = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "reala_100.yaml");
    check(reala.numeric_values.at("adaptation.green_light_rejection") > it->second,
          "Reala 100 rejects more of a green light's cast than Natura 1600");
    std::ifstream in(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    std::string yaml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string anchor = "  base_iso: 160";
    yaml.replace(yaml.find(anchor), anchor.size(), anchor + "\n  green_light_rejection: 1.5");
    const auto path = std::filesystem::temp_directory_path() / "dfee_green_light_rejection_bad.yaml";
    std::ofstream(path) << yaml;
    bool rejected = false;
    try { (void)dfee::load_film_stock_profile(path); } catch (const std::exception&) { rejected = true; }
    check(rejected, "green_light_rejection outside 0-1 is rejected");
    std::printf("test_profile_green_light_rejection passed\n");
}

static void test_profile_design_illuminant_range() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    std::ifstream in(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto write_with = [&](const std::string& value) {
        std::string yaml = text;
        const std::string anchor = "  base_iso: 160";
        yaml.replace(yaml.find(anchor), anchor.size(), anchor + "\n  design_illuminant_k: " + value);
        const auto path = std::filesystem::temp_directory_path() / ("dfee_design_illuminant_" + value + ".yaml");
        std::ofstream(path) << yaml;
        return path;
    };
    bool rejected = false;
    try { (void)dfee::load_film_stock_profile(write_with("1500")); } catch (const std::exception&) { rejected = true; }
    check(rejected, "design_illuminant_k 1500 is rejected");
    const auto ok = dfee::load_film_stock_profile(write_with("5500"));
    check(ok.numeric_values.at("adaptation.design_illuminant_k") == 5500.0, "design_illuminant_k 5500 loads");
    std::printf("test_profile_design_illuminant_range passed\n");
}

static void test_solver_light_cast_requires_developed_raw() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.provenance.input_kind = "developed_raw";
    input.provenance.scene_cct_k = 2900.0F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    const dfee::RenderPlanSolver solver;
    controls.light_character = 100.0F;
    check(solver.solve(input, stock, controls).film_response.light_cast_ab[1] > 0.0F, "developed RAW under tungsten warms");
    controls.light_character = 0.0F;
    const auto zero = solver.solve(input, stock, controls).film_response.light_cast_ab;
    check(zero[0] == 0.0F && zero[1] == 0.0F, "light character 0 is identity");
    controls.light_character = 100.0F;
    input.provenance.input_kind = "rendered";
    const auto tiff = solver.solve(input, stock, controls).film_response.light_cast_ab;
    check(tiff[0] == 0.0F && tiff[1] == 0.0F, "rendered (TIFF) input gets no light cast");
    std::printf("test_solver_light_cast_requires_developed_raw passed\n");
}

// Auto scan neutralizes casts, but not the white balance the user chose: Temperature and
// Tint reach Develop & Scan as a kept cast, like the shooting light.
static void test_solver_auto_scan_keeps_white_balance() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.provenance.input_kind = "rendered";
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    controls.white_balance_temp = 50.0F;
    controls.white_balance_tint = -25.0F;
    const auto kept = dfee::RenderPlanSolver().solve(input, stock, controls).develop_scan.light_cast_ab;
    check(std::fabs(kept[1] - 50.0F * 0.0008F) < 1e-6F, "Temperature is a kept cast");
    check(std::fabs(kept[0] + 25.0F * 0.0008F) < 1e-6F, "Tint is a kept cast");
    std::printf("test_solver_auto_scan_keeps_white_balance passed\n");
}

static dfee::SolverControls develop_scan_controls() {
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    return controls;
}

static void test_solver_v5_has_no_stock_bloom() {
    // filmic_v5 replaces the post-tone stock bloom with the exposure-space film spill.
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto portra = dfee::load_film_stock_profile(stocks / "portra_400.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    const dfee::RenderPlanSolver solver;
    auto controls = develop_scan_controls();
    controls.negative_stage = false;
    check(solver.solve(input, portra, controls).material_effects.bloom_strength > 0.0F, "v4 keeps the stock bloom");
    controls.negative_stage = true;
    check(solver.solve(input, portra, controls).material_effects.bloom_strength == 0.0F, "v5 has no stock bloom");
}

static void test_solver_develop_scan_plan() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto portra = dfee::load_film_stock_profile(stocks / "portra_160.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    const dfee::RenderPlanSolver solver;
    auto controls = develop_scan_controls();
    check(dfee::develop_scan_is_identity(solver.solve(input, portra, controls).develop_scan), "default scan controls are identity");
    controls.scan_punch = 50.0F;
    controls.scan_fade = 30.0F;
    controls.scan_fade_color = "warm";
    controls.scan_balance_warmth = -40.0F;
    controls.scan_black = 25.0F;
    controls.scan_white = -150.0F;
    const auto plan = solver.solve(input, portra, controls).develop_scan;
    check(std::abs(plan.punch - 0.5F) < 1e-6F && std::abs(plan.fade - 0.3F) < 1e-6F, "sliders are normalised");
    check(std::abs(plan.balance_warmth + 0.4F) < 1e-6F, "balance warmth is normalised");
    check(std::abs(plan.black - 0.25F) < 1e-6F && plan.white == -1.0F, "Black point / White point are normalised and clamped");
    check(std::abs(plan.fade_tint_ab[0] - 0.010F) < 1e-7F && std::abs(plan.fade_tint_ab[1] - 0.030F) < 1e-7F, "warm fade tint");
    check(!plan.monochrome, "Portra is colour");
    controls.scan_punch = 250.0F;
    controls.scan_color = std::numeric_limits<float>::quiet_NaN();
    const auto clamped = solver.solve(input, portra, controls).develop_scan;
    check(clamped.punch == 1.0F && clamped.color == 0.0F, "out-of-range clamps and NaN is neutral");
    controls.scan_fade_color = "sepia";
    bool threw = false;
    try { (void)solver.solve(input, portra, controls); } catch (const std::invalid_argument&) { threw = true; }
    check(threw, "unknown fade colour is rejected");
    controls.scan_fade_color = "stock";
    const auto mono = solver.solve(input, dfee::load_film_stock_profile(stocks / "delta_100.yaml"), controls).develop_scan;
    check(mono.monochrome && mono.fade_tint_ab[0] == 0.0F && mono.fade_tint_ab[1] == 0.0F, "monochrome stock: neutral and no colour");
    std::printf("test_solver_develop_scan_plan passed\n");
}

static void test_profile_fade_base_validation() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    std::ifstream in(repo_root / "profiles" / "stocks" / "portra_160.yaml");
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    int n = 0;
    const auto write_with = [&](const std::string& value) {
        const auto path = std::filesystem::temp_directory_path() / ("dfee_fade_base_" + std::to_string(n++) + ".yaml");
        std::ofstream(path) << text << "\nscan:\n  fade_base_oklab: " << value << "\n";
        return path;
    };
    const auto ok = dfee::load_film_stock_profile(write_with("[0.01, 0.02]"));
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    auto controls = develop_scan_controls();
    controls.scan_fade = 50.0F;
    const auto tint = dfee::RenderPlanSolver().solve(input, ok, controls).develop_scan.fade_tint_ab;
    check(std::abs(tint[0] - 0.01F) < 1e-6F && std::abs(tint[1] - 0.02F) < 1e-6F, "stock fade base reaches the plan");
    for (const std::string bad : {"[0.2, 0.0]", "[0.01, 0.02, 0.0]"}) {
        bool rejected = false;
        try { (void)dfee::load_film_stock_profile(write_with(bad)); } catch (const std::exception&) { rejected = true; }
        check(rejected, "fade_base_oklab " + bad + " is rejected");
    }
    std::printf("test_profile_fade_base_validation passed\n");
}

#if DFEE_HAS_OPENCV
// Every V2 colour stock carries an authored per-family character, and the traits each
// was authored for keep their direction (docs/film-look-development/v2-stock-color-profiles.md).
static void test_v2_stock_authored_character() {
    const auto stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto character = [&](const char* id) {
        const auto p = dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml"));
        const auto it = p.string_values.find("authored_character.default_edit_json");
        check(it != p.string_values.end() && !it->second.empty(), std::string(id) + ": has an authored character");
        const auto profile = dfee::character_profile_from_edit_json(it->second);
        check(!profile.identity(), std::string(id) + ": authored character is not identity");
        return profile;
    };
    for (const char* id : {"portra_160", "portra_400", "portra_800", "gold_200", "superia_400", "ektar_100",
                           "kodachrome_64", "cinestill_800t", "ultramax_400", "vision3_250d"})
        (void)character(id);
    // Hue nodes every 30 degrees of OKLab hue: red 1, yellow 3, green 5, cyan 7, blue 9, magenta 11.
    constexpr int kMid = 1, kHigh = 2, kRed = 1, kYellow = 3, kGreen = 5, kCyan = 7, kBlue = 9, kMagenta = 11;
    const auto ektar = character("ektar_100");
    check(ektar.zones[kMid].hue_chroma_gain[kRed] > 1.0, "Ektar: richer reds");
    check(ektar.zones[kMid].hue_lightness_ev[kBlue] < 0.0, "Ektar: deeper blues");
    const auto k64 = character("kodachrome_64");
    check(k64.zones[kMid].hue_shift_degrees[kRed] < 0.0, "Kodachrome: reds lean crimson");
    check(k64.zones[kMid].hue_chroma_gain[kGreen] < 1.0, "Kodachrome: muted greens");
    const auto superia = character("superia_400");
    check(superia.zones[kMid].hue_shift_degrees[kGreen] > 0.0, "Superia: cooler greens");
    check(superia.zones[kMid].hue_chroma_gain[kMagenta] > 1.0, "Superia: brighter magentas");
    const auto gold = character("gold_200");
    check(gold.zones[kMid].hue_chroma_gain[kYellow] > 1.0, "Gold: richer yellows");
    const auto p400 = character("portra_400");
    check(p400.zones[kMid].hue_chroma_gain[kGreen] < 1.0, "Portra 400: muted greens");
    check(p400.zones[kHigh].hue_chroma_gain[kBlue] > p400.zones[kMid].hue_chroma_gain[kBlue],
          "Portra 400: blues hold as they brighten");
    // Portra 400's warm highlight cast stays below Gold's, so bright skies keep their blue.
    const auto cast_b = [&](const char* id) {
        return dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml"))
            .numeric_values.at("crossover.highlight_cast_b");
    };
    check(cast_b("portra_400") < cast_b("gold_200"), "Portra 400 highlight cast below Gold's");
    // Portra 400 V2 (portra-400-character-guide.md): unmuted yellows, cyan-leaning blues.
    check(p400.zones[kMid].hue_chroma_gain[kYellow] >= 1.0, "Portra 400: yellows not muted");
    check(p400.zones[kMid].hue_shift_degrees[kBlue] < 0.0, "Portra 400: blues lean cyan");
    // UltraMax 400 and Vision3 250D (ultramax-400-character-guide.md, vision3-250d-character-guide.md).
    const auto ultramax = character("ultramax_400");
    check(ultramax.zones[kMid].hue_chroma_gain[kRed] > 1.0, "UltraMax: strong reds");
    check(ultramax.zones[kMid].hue_lightness_ev[kBlue] < 0.0, "UltraMax: deep blue skies");
    check(ultramax.zones[kHigh].hue_chroma_gain[kBlue] > ultramax.zones[kMid].hue_chroma_gain[kBlue],
          "UltraMax: blues hold as they brighten");
    check(cast_b("ultramax_400") <= cast_b("gold_200"), "UltraMax highlight cast not above Gold's");
    const auto v250d = character("vision3_250d");
    check(v250d.zones[kMid].hue_chroma_gain[kGreen] < 1.0, "Vision3 250D: quiet greens");
    check(v250d.zones[kMid].hue_chroma_gain[kMagenta] < 1.0, "Vision3 250D: muted magentas");
    check(v250d.zones[kHigh].hue_chroma_gain[kCyan] > v250d.zones[kMid].hue_chroma_gain[kCyan],
          "Vision3 250D: cyan skies keep colour into the highlights");
    check(cast_b("vision3_250d") < cast_b("portra_160"), "Vision3 250D highlight cast below Portra 160's");
    const auto number = [&](const char* id, const char* key) {
        return dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml")).numeric_values.at(key);
    };
    const auto grain_model = [&](const char* id) {
        const auto p = dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml"));
        const auto it = p.string_values.find("grain.default_model");
        return it == p.string_values.end() ? std::string() : it->second;
    };
    check(grain_model("ultramax_400") == "correlated" && grain_model("vision3_250d") == "correlated",
          "UltraMax and 250D use the correlated grain model");
    check(number("vision3_250d", "grain.strength") < number("portra_160", "grain.strength"),
          "Vision3 250D grain finer than Portra 160's");
    // Portra 400: clean whites (highlight cast no pinker than Portra 160's) and Kodak's
    // Print Grain Index 37 (E-4050), between Portra 160's 29 and Portra 800's 45.
    check(number("portra_400", "crossover.highlight_cast_a") <= number("portra_160", "crossover.highlight_cast_a"),
          "Portra 400 whites no pinker than Portra 160's");
    // Portra 400's airy skies (2026-12-06 lighting-set review): pale and bright blues keep
    // their colour instead of turning cream, so the highlight-zone chroma reducers and the
    // warm highlight cast sit below the other Portras'.
    for (const char* key : {"hue_saturation_response.cyan_blue_highlight_compression",
                            "chroma_coupling.hi_compression", "crossover.highlight_cast_b"}) {
        check(number("portra_400", key) < number("portra_160", key) &&
                  number("portra_400", key) < number("portra_800", key),
              std::string("Portra 400 skies keep their blue: ") + key + " below Portra 160's and 800's");
    }
    check(grain_model("portra_400") == "correlated", "Portra 400 uses the correlated grain model");
    check(number("portra_400", "grain.target_pgi_35mm_4x6") == 37.0, "Portra 400 Print Grain Index 37");
    check(number("portra_160", "grain.strength") < number("portra_400", "grain.strength") &&
              number("portra_400", "grain.strength") < number("portra_800", "grain.strength"),
          "Portra 400 grain between Portra 160's and Portra 800's");
    // Portra 400 halation: the scene-referred red fringe around point lights, weaker and
    // later-onset than Portra 800's (same antihalation design, slower emulsion).
    check(number("portra_400", "halation.scene_response") == 1.0, "Portra 400 uses scene-referred halation");
    check(number("portra_400", "halation.strength") < number("portra_800", "halation.strength") &&
              number("portra_400", "halation.threshold") > number("portra_800", "halation.threshold"),
          "Portra 400 halation weaker and later than Portra 800's");
    for (const char* id : {"portra_160", "portra_400", "portra_800", "gold_200", "superia_400", "ektar_100", "ultramax_400"}) {
        check(number("vision3_250d", "halation.strength") < number(id, "halation.strength"),
              std::string("Vision3 250D (rem-jet) halation below ") + id);
        check(number("vision3_250d", "characteristic_curve.gamma") < number(id, "characteristic_curve.gamma"),
              std::string("Vision3 250D lower contrast than ") + id);
    }
    // ColorPlus 200 (colorplus-200-character-guide.md): close to Gold, with denser reds,
    // muted cyans, yellow-leaning greens and a slightly coarser grain.
    const auto colorplus = character("colorplus_200");
    check(colorplus.zones[kMid].hue_lightness_ev[kRed] < 0.0, "ColorPlus: dense reds");
    check(colorplus.zones[kMid].hue_chroma_gain[kCyan] < 1.0, "ColorPlus: muted cyans");
    check(colorplus.zones[kMid].hue_shift_degrees[kGreen] < 0.0, "ColorPlus: yellow-leaning greens");
    check(colorplus.zones[kHigh].hue_chroma_gain[kBlue] > colorplus.zones[kMid].hue_chroma_gain[kBlue],
          "ColorPlus: blues hold as they brighten");
    check(cast_b("colorplus_200") < cast_b("gold_200"), "ColorPlus highlight cast below Gold's");
    check(grain_model("colorplus_200") == "correlated", "ColorPlus uses the correlated grain model");
    check(number("colorplus_200", "grain.granularity") > number("gold_200", "grain.granularity"),
          "ColorPlus grain coarser than Gold's");
    // Ektar 100 (ektar-100-character-guide.md): crimson-leaning reds, quieter greens, and the
    // deepest blues, which keep their colour into the highlights; the finest grain.
    check(ektar.zones[kMid].hue_shift_degrees[kRed] < 0.0, "Ektar: reds lean crimson");
    check(ektar.zones[kMid].hue_chroma_gain[kGreen] < 1.0, "Ektar: quieter greens");
    check(ektar.zones[kHigh].hue_chroma_gain[kBlue] > ektar.zones[kMid].hue_chroma_gain[kBlue],
          "Ektar: blues hold as they brighten");
    check(cast_b("ektar_100") < cast_b("gold_200"), "Ektar highlight cast below Gold's");
    check(grain_model("ektar_100") == "correlated", "Ektar uses the correlated grain model");
    // Kodak E-4046: toe about 4 stops under grey, straight about 6.8 stops over.
    check(number("ektar_100", "negative.toe_start") < -3.5 && number("ektar_100", "negative.shoulder_start") > 6.0,
          "Ektar negative curve follows the E-4046 latitude");
    // Fuji Pro 400H (pro-400h-character-guide.md): mint greens, green-leaning cyans, lighter
    // pink reds, warm colours calmer in shadow and clear in highlights, neutral whites.
    constexpr int kShadow = 0, kOrange = 2;
    const auto h400 = character("pro_400h");
    check(h400.zones[kMid].hue_chroma_gain[kGreen] > 1.0, "Pro 400H: mint greens");
    check(h400.zones[kMid].hue_shift_degrees[kCyan] < 0.0, "Pro 400H: cyans lean green");
    check(h400.zones[kMid].hue_lightness_ev[kRed] > 0.0, "Pro 400H: lighter, pinker reds");
    check(h400.zones[kShadow].hue_chroma_gain[kOrange] < h400.zones[kMid].hue_chroma_gain[kOrange],
          "Pro 400H: calmer warm colours in shadow");
    check(h400.zones[kHigh].hue_chroma_gain[kRed] > h400.zones[kMid].hue_chroma_gain[kRed],
          "Pro 400H: clearer colours in the highlights");
    check(cast_b("pro_400h") < cast_b("portra_400"), "Pro 400H highlights cooler than Portra 400's");
    check(grain_model("pro_400h") == "correlated", "Pro 400H uses the correlated grain model");
    check(number("pro_400h", "grain.granularity") >= number("portra_400", "grain.granularity") &&
              number("pro_400h", "grain.granularity") < number("portra_800", "grain.granularity"),
          "Pro 400H grain (RMS 4) just coarser than Portra 400's");
    check(number("pro_400h", "halation.scene_response") == 1.0, "Pro 400H uses scene-referred halation");
    // Fujifilm AF3-176E: the toe starts about 3 stops under grey, shorter than Ektar's.
    check(number("pro_400h", "negative.toe_start") > number("ektar_100", "negative.toe_start"),
          "Pro 400H toe shorter than Ektar's");
    // Fujicolor Natura 1600 (natura-1600-character-guide.md): teal-leaning greens, green-leaning
    // cyans, magentas toward red, natural (not crimson) skin, calm blues, green shadows with
    // neutral highlights, coarse colour grain, a short toe and a long straight line.
    const auto natura = character("natura_1600");
    check(natura.zones[kMid].hue_shift_degrees[kGreen] > 0.0, "Natura: greens lean teal");
    check(natura.zones[kMid].hue_shift_degrees[kCyan] < 0.0, "Natura: cyans lean green");
    check(natura.zones[kMid].hue_shift_degrees[kMagenta] > 0.0, "Natura: magentas lean red");
    // Its reds lean crimson, but an orange offset keeps the skin sector within 2 degrees of
    // Portra 800's (review renders: face hue between Portra 800's and Portra 400's).
    check(natura.zones[kMid].hue_shift_degrees[kOrange] >
              character("portra_800").zones[kMid].hue_shift_degrees[kOrange] - 2.0,
          "Natura: skin is not pulled toward magenta");
    check(natura.zones[kMid].hue_chroma_gain[kBlue] < 1.0, "Natura: calm blues");
    check(number("natura_1600", "crossover.shadow_cast_a") < 0.0 &&
              number("natura_1600", "crossover.shadow_cast_a") < number("portra_800", "crossover.shadow_cast_a"),
          "Natura: green shadows");
    check(cast_b("natura_1600") < cast_b("portra_400"), "Natura highlights more neutral than Portra 400's");
    check(grain_model("natura_1600") == "correlated", "Natura uses the correlated grain model");
    check(number("natura_1600", "grain.granularity") > number("portra_800", "grain.granularity") &&
              number("natura_1600", "grain.granularity") > number("superia_400", "grain.granularity"),
          "Natura grain (RMS 7) coarser than Portra 800's and Superia 400's");
    // Fujifilm 013AR313B: the toe starts about 1.5 stops under grey; straight past +7 stops.
    check(number("natura_1600", "negative.toe_start") > number("pro_400h", "negative.toe_start") &&
              number("natura_1600", "negative.shoulder_start") >= 7.0,
          "Natura: short toe, long straight line");
    // Fujicolor Superia Reala 100 (reala-100-character-guide.md): crimson-leaning reds,
    // rich greens, violet-leaning blues, reds that mute when overexposed, neutral highlights,
    // the finest grain of the Fuji negatives, a toe ~3 stops under grey and a long line.
    const auto reala = character("reala_100");
    check(reala.zones[kMid].hue_shift_degrees[kRed] < 0.0, "Reala: reds lean crimson");
    check(reala.zones[kMid].hue_chroma_gain[kGreen] > 1.0, "Reala: rich greens");
    check(reala.zones[kMid].hue_shift_degrees[kBlue] > 0.0, "Reala: blues lean violet");
    check(reala.zones[kHigh].hue_chroma_gain[kRed] < reala.zones[kMid].hue_chroma_gain[kRed],
          "Reala: reds mute when overexposed");
    check(cast_b("reala_100") < cast_b("portra_400"), "Reala highlights more neutral than Portra 400's");
    check(grain_model("reala_100") == "correlated", "Reala uses the correlated grain model");
    check(number("reala_100", "grain.granularity") <= number("pro_400h", "grain.granularity") &&
              number("reala_100", "grain.size") < number("pro_400h", "grain.size"),
          "Reala grain (RMS 4) no coarser than Pro 400H's, with a smaller grain");
    // Fujifilm AF3-967E: the toe starts about 3 stops under grey; straight to +4.5 stops.
    check(number("reala_100", "negative.toe_start") < -2.5 && number("reala_100", "negative.toe_start") > -3.5 &&
              number("reala_100", "negative.shoulder_start") >= 5.0,
          "Reala: toe 3 stops under grey, long straight line");
    // Vision3 500T (vision3-500t-character-guide.md): the ECN-2 scan of CineStill 800T's
    // emulsion. Quieter reds than 800T, teal-leaning greens, cyan and blue that keep their
    // colour as they brighten, dark blues; near-neutral greys (parallel dye curves).
    const auto v500t = character("vision3_500t");
    check(v500t.zones[kMid].hue_chroma_gain[kRed] < 1.0, "Vision3 500T: quiet reds");
    check(v500t.zones[kMid].hue_shift_degrees[kGreen] > 0.0, "Vision3 500T: teal-leaning greens");
    check(v500t.zones[kMid].hue_lightness_ev[kBlue] < 0.0, "Vision3 500T: dark blues");
    check(v500t.zones[kHigh].hue_chroma_gain[kCyan] > v500t.zones[kMid].hue_chroma_gain[kCyan],
          "Vision3 500T: cyan keeps colour into the highlights");
    check(cast_b("vision3_500t") < cast_b("portra_160"), "Vision3 500T highlight cast below Portra 160's");
    check(std::abs(number("vision3_500t", "crossover.shadow_cast_b")) <= 0.08,
          "Vision3 500T shadows near neutral, not a teal grade");
    check(number("vision3_500t", "hue_chroma_gain.red") < number("cinestill_800t", "hue_chroma_gain.red"),
          "Vision3 500T reds quieter than 800T's");
    check(grain_model("vision3_500t") == "correlated", "Vision3 500T uses the correlated grain model");
    check(number("vision3_250d", "grain.strength") < number("vision3_500t", "grain.strength") &&
              number("vision3_500t", "grain.strength") < number("cinestill_800t", "grain.strength"),
          "Vision3 500T grain between 250D's and 800T's");
    // Kodak H-1-5219: an anti-halation undercoat replaces rem-jet; red halos all but absent.
    check(number("vision3_500t", "halation.scene_response") == 1.0, "Vision3 500T uses scene-referred halation");
    check(number("vision3_500t", "halation.strength") <= number("vision3_250d", "halation.strength") &&
              number("vision3_500t", "halation.strength") < number("cinestill_800t", "halation.strength") / 8.0,
          "Vision3 500T halation near zero, far below 800T's");
    // H-1-5219 curves: the toe ends near 4 stops under grey; straight to about +7.
    check(number("vision3_500t", "negative.toe_start") <= -3.8 &&
              number("vision3_500t", "negative.shoulder_start") >= 6.5,
          "Vision3 500T negative curve follows the H-1-5219 latitude");
    // Fuji Eterna 250D (fuji-eterna-250d-character-guide.md): pastel cinema negative with
    // fresh teal-leaning greens, crimson reds, livelier magentas, deeper yellows; the
    // flattest V2 negative, with the higher toe of Fujifilm's 8563 curves.
    const auto eterna = character("fuji_eterna_250d");
    check(eterna.zones[kMid].hue_chroma_gain[kGreen] > 1.0, "Eterna: fresh greens");
    check(eterna.zones[kMid].hue_shift_degrees[kGreen] > 0.0, "Eterna: teal-leaning greens");
    check(eterna.zones[kMid].hue_shift_degrees[kRed] < 0.0, "Eterna: crimson-leaning reds");
    check(eterna.zones[kMid].hue_chroma_gain[kMagenta] > 1.0, "Eterna: livelier magentas");
    check(eterna.zones[kMid].hue_lightness_ev[kYellow] < 0.0, "Eterna: deeper yellows");
    check(grain_model("fuji_eterna_250d") == "correlated", "Eterna uses the correlated grain model");
    check(number("vision3_250d", "grain.strength") < number("fuji_eterna_250d", "grain.strength") &&
              number("fuji_eterna_250d", "grain.strength") < number("vision3_500t", "grain.strength"),
          "Eterna grain between Vision3 250D's and 500T's");
    check(number("fuji_eterna_250d", "halation.scene_response") == 1.0 &&
              number("fuji_eterna_250d", "halation.strength") <= number("vision3_250d", "halation.strength"),
          "Eterna (rem-jet) halation near zero");
    check(number("fuji_eterna_250d", "characteristic_curve.gamma") < number("vision3_250d", "characteristic_curve.gamma"),
          "Eterna the flattest V2 negative");
    // Fujifilm manual, 8563 curves: the straight line starts about 2 stops under grey.
    check(number("fuji_eterna_250d", "negative.toe_start") > number("vision3_500t", "negative.toe_start"),
          "Eterna toe higher than Vision3's");
    // CineStill 400D (cinestill-400d-character-guide.md): soft cinema colour from Lomography
    // gallery statistics against Portra 400 and Vision3 250D; no rem-jet, no data sheet.
    const auto cs400d = character("cinestill_400d");
    check(cs400d.zones[kMid].hue_lightness_ev[kRed] < 0.0, "400D: deeper reds");
    check(cs400d.zones[kMid].hue_shift_degrees[kRed] < 0.0, "400D: reds not orange-leaning");
    check(cs400d.zones[kMid].hue_chroma_gain[kGreen] > 1.0, "400D: richer greens");
    check(cs400d.zones[kMid].hue_chroma_gain[kYellow] > 1.0, "400D: richer yellows");
    check(cs400d.zones[kMid].hue_shift_degrees[kBlue] > 0.0, "400D: blues lean slightly violet");
    check(cs400d.zones[kShadow].hue_chroma_gain[kRed] < cs400d.zones[kMid].hue_chroma_gain[kRed],
          "400D: warm colours quieter in the shadows");
    check(std::abs(number("cinestill_400d", "crossover.highlight_cast_a")) <= 0.02 &&
              number("cinestill_400d", "crossover.highlight_cast_b") <= 0.04,
          "400D: no peach highlights (gallery highlights near neutral)");
    check(std::abs(number("cinestill_400d", "crossover.shadow_cast_b")) <= 0.03, "400D: no cool shadow cast");
    check(grain_model("cinestill_400d") == "correlated", "400D uses the correlated grain model");
    check(number("portra_400", "grain.strength") <= number("cinestill_400d", "grain.strength") &&
              number("cinestill_400d", "grain.strength") < number("portra_800", "grain.strength"),
          "400D grain at or just above Portra 400's");
    check(number("cinestill_400d", "halation.scene_response") == 1.0 &&
              number("cinestill_400d", "halation.strength") > number("portra_400", "halation.strength") &&
              number("cinestill_400d", "halation.threshold") > number("cinestill_800t", "halation.threshold"),
          "400D (no rem-jet): more glow than Portra 400, onset only at overexposed highlights");
    check(number("cinestill_400d", "characteristic_curve.gamma") < number("portra_400", "characteristic_curve.gamma"),
          "400D softer than Portra 400");
    std::printf("test_v2_stock_authored_character passed\n");
}
#endif

static void test_v2_stock_crossover_direction() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto curve_of = [](const dfee::FilmStockProfile& p) {
        dfee::CharacteristicCurve c;
        const auto v = [&](const char* k, float d) {
            const auto it = p.numeric_values.find(k);
            return it == p.numeric_values.end() ? d : static_cast<float>(it->second);
        };
        c.gamma = v("characteristic_curve.gamma", 1.0f);
        c.latitude_stops = v("characteristic_curve.latitude_stops", 8.0f);
        c.toe_onset = v("characteristic_curve.toe_onset", 2.0f);
        c.toe_hardness = v("characteristic_curve.toe_hardness", 1.0f);
        c.shoulder_onset = v("characteristic_curve.shoulder_onset", 2.0f);
        c.shoulder_hardness = v("characteristic_curve.shoulder_hardness", 1.0f);
        c.d_min = v("characteristic_curve.d_min", 0.0f);
        c.d_max = v("characteristic_curve.d_max", 1.0f);
        return c;
    };
    for (const char* id : {"portra_160", "portra_400", "portra_800", "gold_200", "superia_400", "cinestill_800t",
                           "kodachrome_64", "ultramax_400", "colorplus_200", "ektar_100", "pro_400h"}) {
        const auto p = dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml"));
        const auto& m = p.numeric_arrays.at("characteristic_curve.channel_gamma_mult");
        const std::array<float, 3> mult{static_cast<float>(m[0]), static_cast<float>(m[1]), static_cast<float>(m[2])};
        const auto hi = dfee::crossover_channel_ratio(curve_of(p), mult, 3.0f);
        const auto lo = dfee::crossover_channel_ratio(curve_of(p), mult, -3.0f);
        if (std::string(id) == "superia_400") {
            check(lo[1] > 1.0f, std::string(id) + ": green-leaning shadows");
        } else if (std::string(id) == "colorplus_200") {
            // Dehancer's bracketed rolls: overexposed ColorPlus drifts green where Gold drifts warm.
            check(hi[1] > hi[0] && hi[1] > hi[2], std::string(id) + ": green-leaning highlights");
            check(lo[2] > 1.0f, std::string(id) + ": cool shadows");
        } else {
            check(hi[0] > 1.0f, std::string(id) + ": warm highlights");
            check(lo[2] > 1.0f, std::string(id) + ": cool shadows");
        }
    }
    // Vision3 250D's three dye curves run parallel (Kodak H-1-5207): no curve crossover.
    const auto v250d_profile = dfee::load_film_stock_profile(stocks / "vision3_250d.yaml");
    const auto& v250d_mult = v250d_profile.numeric_arrays.at("characteristic_curve.channel_gamma_mult");
    check(v250d_mult[0] == 1.0 && v250d_mult[1] == 1.0 && v250d_mult[2] == 1.0, "Vision3 250D: parallel dye curves");
    // So do Vision3 500T's (Kodak H-1-5219); the old teal-orange curve split is gone.
    const auto v500t_profile = dfee::load_film_stock_profile(stocks / "vision3_500t.yaml");
    const auto& v500t_mult = v500t_profile.numeric_arrays.at("characteristic_curve.channel_gamma_mult");
    check(v500t_mult[0] == 1.0 && v500t_mult[1] == 1.0 && v500t_mult[2] == 1.0, "Vision3 500T: parallel dye curves");
    const auto& v500t_shoulder = v500t_profile.numeric_arrays.at("tone_response.channel_shoulder_mult");
    check(v500t_shoulder[2] < 1.1, "Vision3 500T: no blue-shoulder orange highlights");
    // Fuji Eterna 250D's red record is flatter than green and blue in Fujifilm's 8563 curves:
    // faintly warm shadows and faintly cyan-mint highlights, the reverse of the usual split.
    {
        const auto p = dfee::load_film_stock_profile(stocks / "fuji_eterna_250d.yaml");
        const auto& m = p.numeric_arrays.at("characteristic_curve.channel_gamma_mult");
        const std::array<float, 3> mult{static_cast<float>(m[0]), static_cast<float>(m[1]), static_cast<float>(m[2])};
        const auto hi = dfee::crossover_channel_ratio(curve_of(p), mult, 3.0f);
        const auto lo = dfee::crossover_channel_ratio(curve_of(p), mult, -3.0f);
        check(hi[0] < 1.0f, "Eterna: cyan-leaning highlights (flatter red record)");
        check(lo[0] > 1.0f, "Eterna: warmer shadows (flatter red record)");
    }
    const auto illuminant = [&](const char* id) {
        const auto p = dfee::load_film_stock_profile(stocks / (std::string(id) + ".yaml"));
        const auto it = p.numeric_values.find("adaptation.design_illuminant_k");
        return it == p.numeric_values.end() ? 5500.0 : it->second;
    };
    check(illuminant("cinestill_800t") == 3200.0, "CineStill 800T is tungsten-balanced");
    check(illuminant("vision3_500t") == 3200.0, "Vision3 500T is tungsten-balanced");
    check(illuminant("portra_160") == 5500.0, "Portra 160 is daylight-balanced");
    std::printf("test_v2_stock_crossover_direction passed\n");
}

static void test_pipeline_gate() {
    assert(dfee::is_characteristic_curve_pipeline("filmic_v4"));
    assert(!dfee::is_characteristic_curve_pipeline("filmic_v3"));
    assert(dfee::is_subtractive_effect_pipeline("filmic_v4"));   // v4 still runs subtractive stages
    assert(dfee::is_subtractive_effect_pipeline("filmic_v3"));
    assert(!dfee::validate_effect_pipeline_version("filmic_v4").has_value()); // accepted
    std::printf("test_pipeline_gate passed\n");
}

// Negative-scan phase 2, Task 1: filmic_v5 is a characteristic-curve pipeline.
static void test_filmic_v5_is_accepted() {
    check(!dfee::validate_effect_pipeline_version("filmic_v5").has_value(), "filmic_v5 is accepted");
    check(dfee::EngineSession::is_effect_pipeline_supported("filmic_v5"), "filmic_v5 is supported");
    check(dfee::is_characteristic_curve_pipeline("filmic_v5"), "filmic_v5 uses the characteristic curve");
    check(dfee::is_subtractive_effect_pipeline("filmic_v5"), "filmic_v5 runs the subtractive stages");
#if DFEE_HAS_OPENCV
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto fixture = repo_root / "raw_files" / "native_core_test_filmic_v5.tif";
    cv::Mat ramp(48, 96, CV_16UC3);
    for (int y = 0; y < ramp.rows; ++y)
        for (int x = 0; x < ramp.cols; ++x) {
            const auto v = static_cast<std::uint16_t>(65535.0 * x / (ramp.cols - 1));
            ramp.at<cv::Vec3w>(y, x) = cv::Vec3w(static_cast<std::uint16_t>(v / 2), v, static_cast<std::uint16_t>(v * 0.8));
        }
    check(cv::imwrite(fixture.string(), ramp), "write filmic_v5 fixture");
    struct Cleanup { std::filesystem::path p; ~Cleanup() { std::filesystem::remove(p); } } cleanup{fixture};
    dfee::EngineSession session(repo_root);
    const auto render = [&](const char* version) {
        dfee::NativePreviewRenderRequest r;
        r.filename = fixture.string();
        r.stock = "portra_400";
        r.effect_pipeline_version = version;
        r.grain = "Off";
        r.halation = "Off";
        const auto out = session.render_preview(r);
        check(out.ok, std::string("render ") + version + ": " + out.error.detail);
        return out.jpeg_bytes;
    };
    // At film EV 0 the negative is a straight line except deep in its toe, which the stock
    // curve already renders near black: filmic_v5 stays within a few code values of v4.
    const auto decode = [](const std::vector<std::uint8_t>& bytes) { return cv::imdecode(bytes, cv::IMREAD_COLOR); };
    const cv::Mat v4 = decode(render("filmic_v4"));
    const cv::Mat v5 = decode(render("filmic_v5"));
    cv::Mat diff;
    cv::absdiff(v4, v5, diff);
    double max_diff = 0.0;
    cv::minMaxLoc(diff.reshape(1), nullptr, &max_diff);
    const double mean_diff = cv::mean(diff.reshape(1))[0];
    std::printf("  filmic_v5 vs v4 at EV 0: max %.0f, mean %.3f code values\n", max_diff, mean_diff);
    check(max_diff <= 6.0 && mean_diff <= 0.5, "filmic_v5 renders like filmic_v4 at film EV 0");
#endif
    std::printf("test_filmic_v5_is_accepted passed\n");
}

// Negative-scan phase 2, Task 2: the negative curve and the scan's re-centring.
static void test_negative_curve_and_recentre() {
    const dfee::NegativeCurve n = dfee::negative_curve_from_latitude(10.0F);
    check(n.toe_start == -4.0F && n.toe_span == 2.0F && n.shoulder_start == 6.0F && n.shoulder_span == 3.0F,
          "latitude 10 gives the Portra-like negative");
    const auto slide = dfee::negative_curve_from_latitude(5.0F);
    check(slide.toe_start == -2.0F && slide.shoulder_start == 3.0F, "latitude 5 gives a short slide-like curve");
    for (float x : {-3.0F, 0.0F, 5.0F})
        check(std::abs(dfee::negative_logE(n, x) - x) < 1e-6F, "the straight line is identity");
    const float floor = dfee::negative_floor(n);
    check(floor == -6.0F, "the floor sits one toe span below the toe");
    float prev = -1e9F;
    for (float x = -16.0F; x <= 12.0F; x += 0.01F) {
        const float y = dfee::negative_logE(n, x);
        check(y > prev, "the negative curve rises strictly");
        prev = y;
    }
    const float deep = dfee::negative_logE(n, -16.0F);
    check(deep > floor && deep - floor < 0.01F, "deep shadows settle on the floor");
    check(dfee::negative_logE(n, 12.0F) <= 9.0F, "the shoulder holds highlights below its ceiling");
    // The scan's display exposure: a shift by the film exposure, plus how much more (or less)
    // the negative's toe and shoulder compress at the actual exposure than at normal exposure.
    for (float x = -16.0F; x <= 12.0F; x += 0.25F)
        check(dfee::scan_display_logE(n, x, 0.0F) == x, "normal exposure is exactly the stock curve's own exposure");
    for (float ref : {-2.0F, 2.0F})
        check(std::abs(dfee::scan_display_logE(n, ref, ref)) < 1e-6F, "mid-grey returns to mid-grey");
    check(dfee::scan_display_logE(n, 3.0F, -2.0F) == 5.0F,
          "an underexposed frame's highlights take the plain shift, as at normal exposure");
    for (float ref : {-3.0F, -1.0F, 1.0F, 3.0F}) {
        float prev = -1e9F;
        for (float x = -16.0F; x <= 12.0F; x += 0.01F) {
            const float y = dfee::scan_display_logE(n, x, ref);
            check(y > prev, "the scan keeps the tone order");
            prev = y;
        }
    }
    const auto slope = [&](float x, float ref) {
        return (dfee::scan_display_logE(n, x + 0.05F, ref) - dfee::scan_display_logE(n, x - 0.05F, ref)) / 0.1F;
    };
    check(slope(-5.0F, -2.0F) < 0.95F * slope(-3.0F, 0.0F), "underexposed shadows lose contrast on the toe");
    check(slope(7.0F, 2.0F) < 0.95F * slope(5.0F, 0.0F), "overexposed highlights compress on the shoulder");
    check(dfee::scan_display_logE(n, -16.0F, -3.0F) < -9.0F, "the deepest shadows still head to black");
    std::printf("test_negative_curve_and_recentre passed\n");
}

// Negative-scan phase 2: filmic_v5's display curve never overshoots its white ceiling.
static void test_monotone_shoulder() {
    dfee::CharacteristicCurve c;   // Portra 800's curve: the straight line passes d_max before the shoulder
    c.gamma = 1.20F; c.latitude_stops = 9.0F; c.toe_onset = 3.6F; c.toe_hardness = 0.7F;
    c.shoulder_onset = 4.0F; c.shoulder_hardness = 0.55F; c.d_min = 0.05F; c.d_max = 0.98F;
    float v4_peak = 0.0F;
    for (float x = 0.0F; x <= 8.0F; x += 0.01F) v4_peak = std::max(v4_peak, dfee::curve_eval(c, x));
    check(v4_peak > 0.98F, "the filmic_v4 curve overshoots d_max (the flaw being fixed)");
    c.monotone_shoulder = true;
    float prev = -1.0F;
    for (float x = -16.0F; x <= 12.0F; x += 0.01F) {
        const float y = dfee::curve_eval(c, x);
        check(y >= prev - 1e-6F && y <= c.d_max + 1e-6F, "the shoulder rolls into d_max without overshoot");
        prev = y;
    }
    check(std::abs(dfee::curve_eval(c, 0.0F) - 0.4586F) < 1e-4F, "mid-grey is unchanged");
    std::printf("test_monotone_shoulder passed\n");
}

// Negative-scan phase 2, Task 3: film exposure latitude through the solver and renderer.
// Film EV is applied before the film as a gain, so a pixel at film EV e is input * 2^e.
static dfee::FilmResponsePlan negative_stage_plan(const char* stock_id, bool negative_stage, bool auto_scan, float ev) {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / (std::string(stock_id) + ".yaml"));
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.negative_stage = negative_stage;
    controls.scene_analysis_v2 = true;
    controls.scan_auto = auto_scan;
    controls.film_exposure_ev = ev;
    auto plan = dfee::RenderPlanSolver().solve(input, stock, controls).film_response;
    plan.tone_response_strength = 1.0F;
    return plan;
}

// OKLab L of a neutral linear value after the film tone stage.
static float film_tone_L(const dfee::FilmResponsePlan& plan, float scene_linear, float ev) {
    dfee::Image px(1, 1, 3);
    px.pixels[0] = px.pixels[1] = px.pixels[2] = scene_linear * std::exp2(ev);
    const auto out = dfee::FilmRenderer().apply_film_tone_response(px, plan);
    const float y = 0.2126F * out.pixels[0] + 0.7152F * out.pixels[1] + 0.0722F * out.pixels[2];
    return std::cbrt(std::max(y, 0.0F));
}

static void test_negative_stage_latitude() {
    const auto v5 = [](float ev) { return negative_stage_plan("portra_400", true, true, ev); };
    check(v5(2.0F).use_negative_stage && !negative_stage_plan("portra_400", false, true, 2.0F).use_negative_stage,
          "only filmic_v5 plans carry the negative stage");
    check(v5(2.0F).recentre_ref_ev == 2.0F && v5(-5.0F).recentre_ref_ev == -3.0F,
          "Auto scan re-centres by the film exposure, clamped to 3 stops");
    const float slide = negative_stage_plan("velvia_50", true, true, -3.0F).recentre_ref_ev;
    check(std::abs(slide - (-0.3F * 5.4F)) < 1e-5F, "a slide's short latitude limits how far the scan lifts it");
    const float mid0 = film_tone_L(v5(0.0F), 0.18F, 0.0F);
    for (float ev : {-2.0F, 2.0F})
        check(std::abs(film_tone_L(v5(ev), 0.18F, ev) - mid0) < 0.03F,
              "mid-grey stays put at film EV " + std::to_string(ev) + " (" + std::to_string(film_tone_L(v5(ev), 0.18F, ev)) +
                  " vs " + std::to_string(mid0) + ")");
    const float black0 = film_tone_L(v5(0.0F), 1e-4F, 0.0F);
    check(film_tone_L(v5(-1.0F), 1e-4F, -1.0F) <= black0 + 0.01F, "a slight underexposure keeps black black (no milk)");
    check(film_tone_L(v5(2.0F), 1.44F, 2.0F) < 0.98F, "overexposure holds the scene's +3 EV highlight");
    const auto v4 = negative_stage_plan("portra_400", false, true, 2.0F);
    check(film_tone_L(v4, 0.18F, 2.0F) > film_tone_L(negative_stage_plan("portra_400", false, true, 0.0F), 0.18F, 0.0F) + 0.08F,
          "filmic_v4 really does brighten with film exposure");
    std::printf("test_negative_stage_latitude passed\n");
}

static void test_negative_stage_fixed_scan() {
    const auto fixed = [](float ev) { return negative_stage_plan("portra_400", true, false, ev); };
    check(fixed(2.0F).recentre_ref_ev == 0.0F, "Fixed scan does not re-centre");
    check(film_tone_L(fixed(2.0F), 0.18F, 2.0F) > film_tone_L(fixed(0.0F), 0.18F, 0.0F) + 0.08F,
          "with Auto scan off, exposure shows as brightness");
    std::printf("test_negative_stage_fixed_scan passed\n");
}

static void test_negative_stage_ramps_monotonic() {
    // The V2 stocks (catalog "upgraded"); older profiles are not held to this yet.
    for (const char* stock : {"portra_160", "portra_400", "portra_800", "gold_200", "ultramax_400", "vision3_250d",
                              "cinestill_800t", "superia_400", "kodachrome_64"})
        for (float ev : {-3.0F, 3.0F})
            for (float strength : {1.0F, 0.5F}) {
                auto plan = negative_stage_plan(stock, true, true, ev);
                plan.tone_response_strength = strength;
                float prev = -1.0F;
                for (float lg = -14.0F; lg <= 6.0F; lg += 0.05F) {
                    const float L = film_tone_L(plan, 0.18F * std::exp2(lg), ev);
                    // 0.002 L allows the crossover's per-channel limits, which wobble luminance
                    // by about 0.001 at white on slide stocks; far below a visible step.
                    check(L >= prev - 2e-3F, std::string("ramp never falls: ") + stock + " ev " + std::to_string(ev) +
                                                 " strength " + std::to_string(strength) + " at " + std::to_string(lg) +
                                                 " stops (" + std::to_string(prev) + " -> " + std::to_string(L) + ")");
                    prev = L;
                }
            }
    std::printf("test_negative_stage_ramps_monotonic passed\n");
}

static void test_negative_stage_blend_recentres() {
    // Developed RAWs and TIFFs blend the stock curve in at tone strength < 1 (RAWs render at
    // about 0.44). The scan must re-centre the blended image as a whole, and normal exposure
    // must stay exactly filmic_v4, blacks included.
    for (float strength : {0.44F, 0.5F}) {
        const auto at = [&](bool negative_stage, float ev, float scene) {
            auto plan = negative_stage_plan("portra_400", negative_stage, true, ev);
            plan.tone_response_strength = strength;
            return film_tone_L(plan, scene, ev);
        };
        for (float ev : {-2.0F, 2.0F})
            check(std::abs(at(true, ev, 0.18F) - at(true, 0.0F, 0.18F)) < 0.03F,
                  "a blended render's mid-grey stays put at film EV " + std::to_string(ev) + " (" +
                      std::to_string(at(true, ev, 0.18F)) + " vs " + std::to_string(at(true, 0.0F, 0.18F)) + ")");
        for (float scene : {2e-4F, 0.003F, 0.18F, 2.0F})
            check(at(true, 0.0F, scene) == at(false, 0.0F, scene), "normal exposure renders exactly as filmic_v4");
    }
    std::printf("test_negative_stage_blend_recentres passed\n");
}

static void test_negative_stage_colour_follows_scan() {
    // Auto scan prints an underexposed negative back to normal brightness, so the colour
    // stages must read that printed placement. Reading the raw -3 EV instead treats the
    // whole frame as shadow: highlight and blue compression switch off and colour goes vivid.
    const float px[4][3] = {{0.55F, 0.30F, 0.20F}, {0.20F, 0.40F, 0.75F}, {0.15F, 0.30F, 0.10F}, {0.80F, 0.78F, 0.74F}};
    dfee::Image rgb(4, 1, 3);
    for (int i = 0; i < 4; ++i)
        for (int c = 0; c < 3; ++c) rgb.pixels[i * 3 + c] = px[i][c];
    const auto zones = dfee::ImageStateAnalyzer().generate_zone_masks(dfee::compute_luminance(rgb), 0.18F);
    const auto chroma = [](const dfee::Image& img, int x) {
        const auto lab = dfee::rgb_to_oklab(img);
        return std::hypot(lab.at(x, 0, 1), lab.at(x, 0, 2));
    };
    const dfee::FilmRenderer renderer;
    for (const char* stock : {"portra_400", "gold_200", "ultramax_400"}) {
        const auto colour = [&](bool negative_stage, float ev) {
            return renderer.apply_color_response_and_coupling(rgb, zones, negative_stage_plan(stock, negative_stage, true, ev));
        };
        // As far under as the scan can print back for this stock's latitude (-3 for Portra 400).
        const float ev = negative_stage_plan(stock, true, true, -3.0F).recentre_ref_ev;
        check(ev <= -2.0F, std::string(stock) + ": the scan prints back at least two stops");
        const auto normal = colour(true, 0.0F), under = colour(true, ev);
        for (int x = 0; x < 4; ++x)
            check(std::abs(chroma(under, x) - chroma(normal, x)) < 0.002F,
                  std::string(stock) + ": an Auto-scanned underexposed frame keeps normal colour, patch " + std::to_string(x) +
                      " (" + std::to_string(chroma(under, x)) + " vs " + std::to_string(chroma(normal, x)) + ")");
        // filmic_v4 has no scan stage: its colour still follows the raw exposure, unchanged.
        const auto v4_normal = colour(false, 0.0F), v4_under = colour(false, -3.0F);
        float v4_shift = 0.0F;
        for (int x = 0; x < 4; ++x) v4_shift = std::max(v4_shift, std::abs(chroma(v4_under, x) - chroma(v4_normal, x)));
        check(v4_shift > 0.002F, std::string(stock) + ": filmic_v4 colour still reads raw exposure");
    }
    std::printf("test_negative_stage_colour_follows_scan passed\n");
}

static void test_negative_stage_toe_drains_colour() {
    // A colour difference is a log-exposure difference between the dye layers, and the
    // negative scales it by its slope. In the toe the layers converge on the base, so a thin
    // negative printed back up has muddy, desaturated shadows. A slight underexposure that
    // stays on the straight line keeps its colour, and normal exposure stays filmic_v4.
    const auto relative_chroma = [](bool negative_stage, float ev, float scene, float strength) {
        auto plan = negative_stage_plan("portra_400", negative_stage, true, ev);
        plan.tone_response_strength = strength;
        plan.curve_gamma_mult = {1.0F, 1.0F, 1.0F};   // isolate the coupling from the stock's crossover
        dfee::Image px(1, 1, 3);
        const float k = scene * std::exp2(ev);
        px.pixels[0] = 1.6F * k; px.pixels[1] = 0.85F * k; px.pixels[2] = 0.55F * k;   // warm, like skin
        const auto lab = dfee::rgb_to_oklab(dfee::FilmRenderer().apply_film_tone_response(px, plan));
        return std::hypot(lab.at(0, 0, 1), lab.at(0, 0, 2)) / std::max(lab.at(0, 0, 0), 1e-4F);
    };
    for (float strength : {1.0F, 0.44F}) {
        const auto s = std::to_string(strength);
        const float deep = 0.18F / 32.0F;   // five stops under mid-grey
        const float deep_normal = relative_chroma(true, 0.0F, deep, strength);
        const float deep_under = relative_chroma(true, -3.0F, deep, strength);
        check(deep_under < 0.75F * deep_normal, "-3 EV drains colour from the shadows in the toe (strength " + s + ": " +
                                                     std::to_string(deep_under) + " vs " + std::to_string(deep_normal) + ")");
        const float low = 0.18F / 4.0F;     // two stops under mid-grey
        check(std::abs(relative_chroma(true, -1.0F, low, strength) / relative_chroma(true, 0.0F, low, strength) - 1.0F) < 0.02F,
              "a slight underexposure on the straight line keeps its colour (strength " + s + ")");
        check(std::abs(relative_chroma(true, -3.0F, 0.18F, strength) / relative_chroma(true, 0.0F, 0.18F, strength) - 1.0F) < 0.03F,
              "-3 EV keeps mid-grey's colour on the straight line (strength " + s + ": " + std::to_string(relative_chroma(true, -3.0F, 0.18F, strength)) + " vs " + std::to_string(relative_chroma(true, 0.0F, 0.18F, strength)) + ")");
        for (float scene : {deep, low, 0.18F, 1.0F})
            check(relative_chroma(true, 0.0F, scene, strength) == relative_chroma(false, 0.0F, scene, strength),
                  "normal exposure colour renders exactly as filmic_v4 (strength " + s + ")");
    }
    std::printf("test_negative_stage_toe_drains_colour passed\n");
}

static void test_negative_stage_thin_negative_floor() {
    // Printing a thin negative back up lifts its bare base with it: a heavy underexposure's
    // blacks become a murky dark grey. Only the toe lifts; mids and highlights keep their
    // contrast, so the frame is not fogged, and normal exposure keeps its print black (the
    // stock's maximum density, not zero). Lifts are measured from that black.
    for (float strength : {0.44F, 1.0F}) {
        const auto L = [&](float ev, float scene) {
            auto plan = negative_stage_plan("portra_400", true, true, ev);
            plan.tone_response_strength = strength;
            return film_tone_L(plan, scene, ev);
        };
        const auto s = " (strength " + std::to_string(strength) + ")";
        const float black = 1e-6F;
        const float b0 = L(0.0F, black), b1 = L(-1.0F, black), b2 = L(-2.0F, black), b3 = L(-3.0F, black);
        check(b1 <= b0 + 0.01F, "-1 EV keeps the print's normal black" + s + ": " + std::to_string(b0) + ", " + std::to_string(b1) + ", " + std::to_string(b2) + ", " + std::to_string(b3));
        check(b2 - b0 > 0.03F && b2 - b0 < 0.08F, "-2 EV lifts black to a very dark grey" + s + ": " + std::to_string(b2));
        check(b3 - b0 > 0.08F && b3 - b0 < 0.14F, "-3 EV lifts black to a murky dark grey" + s + ": " + std::to_string(b3));
        for (float scene : {0.18F, 0.72F})
            check(std::abs(L(-3.0F, scene) - L(0.0F, scene)) < 0.03F,
                  "-3 EV leaves the mids and highlights' tone alone (no fog)" + s + ": scene " + std::to_string(scene));
        float prev = -1.0F;   // the lifted toe still rises in order
        for (float scene = 1e-6F; scene < 4.0F; scene *= 1.25F) {
            const float v = L(-3.0F, scene);
            check(v >= prev - 1e-4F, "the lifted toe stays monotonic" + s);
            prev = v;
        }
    }
    std::printf("test_negative_stage_thin_negative_floor passed\n");
}

static void test_negative_stage_halation_follows_scan() {
    // Halation is a fixed fraction of the light on the film, and the scan prints it back
    // down with the image. Under filmic_v5 with Auto scan an overexposed mid-grey wall must
    // not turn into a light source; a lamp emits as it does at normal exposure. filmic_v4
    // (no scan stage) keeps thresholding the raw exposure.
    dfee::MaterialEffectsPlan fx;
    fx.halation_strength = 1.0F;
    fx.halation_scene_response = true;
    fx.halation_threshold = 0.58F;
    fx.halation_exposure_gain = 1.0F;
    fx.halation_reference_v2 = true;   // no local-contrast gate: a bright wall can emit
    const auto glow = [&](bool negative_stage, float ev) {
        const auto plan = negative_stage_plan("portra_400", negative_stage, true, ev);
        dfee::Image rgb(8, 8, 3);   // a mid-grey wall with one lamp, exposed by the film EV
        for (auto& v : rgb.pixels) v = 0.18F * std::exp2(ev);
        for (int c = 0; c < 3; ++c) rgb.pixels[(4 * 8 + 4) * 3 + c] = 4.0F * std::exp2(ev);
        const auto src = dfee::FilmRenderer().build_filmic_halation_source(rgb, -dfee::scan_recentre_ev(plan), fx);
        return std::pair<float, float>{src.glow[0], src.glow[4 * 8 + 4]};
    };
    const auto [wall0, lamp0] = glow(true, 0.0F);
    const auto [wall3, lamp3] = glow(true, 3.0F);
    check(lamp0 > 0.0F && wall0 == 0.0F, "at normal exposure only the lamp emits a halo");
    check(wall3 == 0.0F, "an overexposed, re-scanned mid-grey wall does not glow (" + std::to_string(wall3) + ")");
    check(std::abs(lamp3 - lamp0) < 1e-4F, "the lamp's halo is printed down with the image");
    // The early (V2) path adds the halo into the negative, which the scan then prints back
    // down with the image: it goes in at the real exposure, 8x at +3 and 1/8 at -3.
    dfee::FilmicHalationSource measured;
    measured.glow = {0.0F, 0.5F};
    const auto in_negative = [&](bool negative_stage, float ev) {
        return dfee::exposed_halation_source(measured, negative_stage_plan("portra_400", negative_stage, true, ev)).glow[1];
    };
    check(std::abs(in_negative(true, 3.0F) - 4.0F) < 1e-5F && std::abs(in_negative(true, -3.0F) - 0.0625F) < 1e-6F,
          "the early halo enters the negative at the real exposure");
    check(in_negative(true, 0.0F) == 0.5F && in_negative(false, 3.0F) == 0.5F, "EV 0 and filmic_v4 are untouched");
    check(glow(false, 3.0F).first > 0.0F, "filmic_v4 still thresholds the raw exposure (" + std::to_string(glow(false, 3.0F).first) + ", lamp " + std::to_string(glow(false, 3.0F).second) + ", v5 lamp " + std::to_string(lamp3) + ")");
    std::printf("test_negative_stage_halation_follows_scan passed\n");
}

// Grain rebuild: solver plan for a stock with grain controls set by `edit`.
static dfee::RenderPlan grain_plan(const char* stock_id, bool negative_stage,
                                   const std::function<void(dfee::SolverControls&)>& edit = {}) {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / (std::string(stock_id) + ".yaml"));
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.negative_stage = negative_stage;
    controls.scene_analysis_v2 = true;
    controls.scan_auto = true;
    if (edit) edit(controls);
    return dfee::RenderPlanSolver().solve(input, stock, controls);
}

static float stock_numeric(const char* stock_id, const char* key, float fallback) {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / (std::string(stock_id) + ".yaml"));
    const auto it = stock.numeric_values.find(key);
    return it == stock.numeric_values.end() ? fallback : static_cast<float>(it->second);
}

static void test_grain_relative_controls() {
    const float s0 = stock_numeric("portra_400", "grain.strength", 0.0F);
    const float z0 = stock_numeric("portra_400", "grain.size", 0.0F);
    const float r0 = stock_numeric("portra_400", "grain.roughness", 0.5F);
    const auto fx = [](const std::function<void(dfee::SolverControls&)>& edit) {
        return grain_plan("portra_400", true, edit).material_effects;
    };
    check(fx([](auto& c) { c.grain_amount_rel = 100.0F; }).grain_strength == s0, "100 is the film's own amount");
    check(std::abs(fx([](auto& c) { c.grain_amount_rel = 200.0F; }).grain_strength - 2.0F * s0) < 1e-6F, "200 doubles it");
    check(fx([](auto& c) { c.grain_amount_rel = 0.0F; }).grain_strength == 0.0F, "0 is off");
    check(std::abs(fx([](auto& c) { c.grain_size_rel = 200.0F; }).grain_size - 2.0F * z0) < 1e-5F &&
              std::abs(fx([](auto& c) { c.grain_size_rel = 0.0F; }).grain_size - 0.5F * z0) < 1e-5F,
          "size spans half to double");
    check(fx([](auto& c) { c.grain_character = 50.0F; }).grain_roughness == r0 &&
              fx([](auto& c) { c.grain_character = 0.0F; }).grain_roughness == 0.0F &&
              fx([](auto& c) { c.grain_character = 100.0F; }).grain_roughness == 1.0F,
          "character centres on the film");
    check(fx([](auto& c) { c.grain_strength = 0.6F; }).grain_strength == 0.6F, "old saved edits render as before");
    check(std::abs(fx([](auto& c) { c.grain_strength = 0.6F; }).grain_amount_mult - 0.6F / s0) < 1e-4F, "migration ratio");
    check(fx([](auto& c) { c.grain_strength = 0.6F; c.grain_amount_rel = 100.0F; }).grain_strength == s0,
          "relative wins over legacy");
    check(fx({}).grain_amount_mult == 1.0F && fx({}).grain_strength == s0, "no edit is the film's own grain");
    std::printf("test_grain_relative_controls passed\n");
}

static void test_grain_negative_plan() {
    const auto v5 = grain_plan("portra_400", true).material_effects;
    const auto v4 = grain_plan("portra_400", false).material_effects;
    check(v5.grain_on_negative && !v4.grain_on_negative, "only v5 puts grain on the negative");
    check(v5.grain_correlated, "v5 uses the correlated model");
    check(v5.grain_granularity > 0.0F, "granularity resolved (derived until calibrated)");
    const auto doubled = grain_plan("portra_400", true, [](auto& c) { c.grain_amount_rel = 200.0F; }).material_effects;
    check(std::abs(doubled.grain_granularity - 2.0F * v5.grain_granularity) < 1e-6F, "Amount scales G linearly");
    check(grain_plan("portra_400", true, [](auto& c) { c.grain_amount_rel = 0.0F; }).material_effects.grain_granularity == 0.0F,
          "Amount 0 is no grain");
    check(!v4.grain_correlated, "v4 keeps the stock's legacy model when grain_model is empty");
    // Spec migration: an old absolute amount converts by ratio, clamped to 200 (2x the film).
    const float g160 = grain_plan("portra_160", true).material_effects.grain_granularity;
    const auto legacy_heavy = grain_plan("portra_160", true, [](auto& c) { c.grain_strength = 1.0F; }).material_effects;
    check(std::abs(legacy_heavy.grain_granularity - 2.0F * g160) < 1e-6F,
          "an old heavy grain edit is clamped to 2x the film on the negative (" +
              std::to_string(legacy_heavy.grain_granularity / g160) + "x)");
    check(legacy_heavy.grain_strength == 1.0F, "the legacy display strength itself is unchanged (v4)");
    std::printf("test_grain_negative_plan passed\n");
}

// Lag (in samples) at which the normalised autocorrelation of a sequence falls below 0.5.
static float correlation_length(const std::vector<float>& v) {
    const double n = static_cast<double>(v.size());
    double mean = 0.0;
    for (float x : v) mean += x;
    mean /= n;
    double var = 0.0;
    for (float x : v) var += (x - mean) * (x - mean);
    for (std::size_t lag = 1; lag < v.size() / 2; ++lag) {
        double acc = 0.0;
        for (std::size_t i = 0; i + lag < v.size(); ++i) acc += (v[i] - mean) * (v[i + lag] - mean);
        const double r = (acc / static_cast<double>(v.size() - lag)) / (var / n);
        if (r < 0.5) {
            // Interpolate between lag-1 and lag for a sub-sample length.
            double prev = 1.0;
            if (lag > 1) {
                double acc_prev = 0.0;
                for (std::size_t i = 0; i + lag - 1 < v.size(); ++i) acc_prev += (v[i] - mean) * (v[i + lag - 1] - mean);
                prev = (acc_prev / static_cast<double>(v.size() - lag + 1)) / (var / n);
            }
            return static_cast<float>(static_cast<double>(lag - 1) + (prev - 0.5) / std::max(prev - r, 1e-9));
        }
    }
    return static_cast<float>(v.size() / 2);
}

static void test_grain_coarse_plane() {
    auto fx = grain_plan("portra_400", true).material_effects;
    const dfee::FilmRenderer renderer;
    const auto field = renderer.prepare_filmic_grain_field(2048, 1365, {dfee::GrainIdentityPolicy::Legacy, 7, 0}, fx);
    double sum = 0.0, sum2 = 0.0;
    int count = 0;
    for (int y = 0; y < 1360; y += 4)
        for (int x = 0; x < 2048; x += 4) {
            const float v = field.sample_coarse(static_cast<float>(x) + 1.5F, static_cast<float>(y) + 1.5F);
            sum += v;
            sum2 += static_cast<double>(v) * v;
            ++count;
        }
    const double sd = std::sqrt(sum2 / count - (sum / count) * (sum / count));
    check(std::abs(sd - 1.0) < 0.05, "coarse plane unit variance (" + std::to_string(sd) + ")");
    std::vector<float> coarse_row, fine_row;
    for (int x = 0; x < 512; ++x) {
        coarse_row.push_back(field.sample_coarse(static_cast<float>(x), 600.0F));
        fine_row.push_back(field.sample(x, 600)[1]);
    }
    const float lc = correlation_length(coarse_row), lf = correlation_length(fine_row);
    check(lc > 2.5F * lf, "coarse clumps are larger (" + std::to_string(lc) + " vs " + std::to_string(lf) + ")");
    const auto with_coarse = field.info().unique_storage_bytes;
    fx.grain_on_negative = false;
    const auto fine_only = renderer.prepare_filmic_grain_field(2048, 1365, {dfee::GrainIdentityPolicy::Legacy, 7, 0}, fx);
    check(with_coarse <= fine_only.info().unique_storage_bytes * 17 / 16 + 64, "coarse plane costs at most 1/16");
    check(fine_only.sample_coarse(10.0F, 10.0F) == 0.0F, "v4 fields have no coarse plane");
    const auto view = renderer.project_filmic_grain_field(field, 1024, 683);
    check(view.sample_coarse(100.0F, 100.0F) != 0.0F, "projection keeps the coarse plane");
    std::printf("test_grain_coarse_plane passed\n");
}

// filmic_v5 negative grain on a flat 512x512 patch at scene value `scene` (before film EV).
struct BandGrain {
    float L = 0.0F;          // mean OKLab L with grain off
    float l_std = 0.0F;      // OKLab L std of grain (on - off)
    float mean_shift = 0.0F; // mean L change with grain on
    float ab_std = 0.0F;     // std of the a/b grain magnitude
    std::vector<float> row;  // L grain along row 256
};

static BandGrain band_grain(const char* stock_id, float ev, float scene, float tone_k, bool auto_scan) {
    auto plan = negative_stage_plan(stock_id, true, auto_scan, ev);
    plan.tone_response_strength = tone_k;
    const auto fx = grain_plan(stock_id, true, [&](auto& c) {
        c.scan_auto = auto_scan;
        c.film_exposure_ev = ev;
    }).material_effects;
    const dfee::FilmRenderer renderer;
    const auto field = renderer.prepare_filmic_grain_field(512, 512, {dfee::GrainIdentityPolicy::Legacy, 11, 0}, fx);
    dfee::Image img(512, 512, 3);
    std::fill(img.pixels.begin(), img.pixels.end(), scene * std::exp2(ev));
    const auto off = dfee::rgb_to_oklab(renderer.apply_film_tone_response(img, plan));
    const auto on = dfee::rgb_to_oklab(renderer.apply_film_tone_response(img, plan, dfee::NegativeGrain{&field, 0, 0, &fx}));
    BandGrain out;
    const std::size_t n = img.pixel_count();
    double sl = 0, sl2 = 0, so = 0, sab = 0, sab2 = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double d = on.pixels[i * 3] - off.pixels[i * 3];
        const double ab = std::hypot(on.pixels[i * 3 + 1] - off.pixels[i * 3 + 1], on.pixels[i * 3 + 2] - off.pixels[i * 3 + 2]);
        sl += d; sl2 += d * d; so += off.pixels[i * 3]; sab += ab; sab2 += ab * ab;
        if (i / 512 == 256) out.row.push_back(static_cast<float>(d));
    }
    out.L = static_cast<float>(so / n);
    out.mean_shift = static_cast<float>(sl / n);
    out.l_std = static_cast<float>(std::sqrt(std::max(0.0, sl2 / n - (sl / n) * (sl / n))));
    out.ab_std = static_cast<float>(std::sqrt(std::max(0.0, sab2 / n - (sab / n) * (sab / n))));
    return out;
}

// 15 bands from deep shadow to highlight (scene log exposure -9..+5 stops around mid-grey).
static std::vector<BandGrain> grain_sweep(const char* stock_id, float ev, float tone_k, bool auto_scan) {
    std::vector<BandGrain> bands;
    for (int i = 0; i <= 14; ++i)
        bands.push_back(band_grain(stock_id, ev, 0.18F * std::exp2(-9.0F + static_cast<float>(i)), tone_k, auto_scan));
    return bands;
}

// Grain std at output tone L, linearly interpolated over the sweep (sorted by L).
static float grain_at_L(const std::vector<BandGrain>& bands, float L) {
    for (std::size_t i = 1; i < bands.size(); ++i)
        if (bands[i - 1].L <= L && L <= bands[i].L) {
            const float t = (L - bands[i - 1].L) / std::max(bands[i].L - bands[i - 1].L, 1e-6F);
            return bands[i - 1].l_std + t * (bands[i].l_std - bands[i - 1].l_std);
        }
    return 0.0F;
}

static float mean_grain_in(const std::vector<BandGrain>& bands, float lo, float hi) {
    float sum = 0.0F;
    int k = 0;
    for (float L = lo; L <= hi + 1e-6F; L += 0.05F) { sum += grain_at_L(bands, L); ++k; }
    return sum / static_cast<float>(std::max(k, 1));
}

static std::string sweep_text(const std::vector<BandGrain>& bands) {
    std::string t;
    for (const auto& b : bands) t += " L" + std::to_string(b.L).substr(0, 4) + ":" + std::to_string(b.l_std).substr(0, 6);
    return t;
}

constexpr float kRawToneK = 0.44F;   // the desktop RAW tone strength

static void test_negative_grain_tones() {
    const auto bands = grain_sweep("portra_400", 0.0F, kRawToneK, true);
    float peak = 0.0F;
    for (const auto& b : bands) if (b.L >= 0.3F && b.L <= 0.85F) peak = std::max(peak, b.l_std);
    check(peak > 0.0F, "negative grain is visible");
    check(grain_at_L(bands, 0.20F) >= 0.25F * peak && grain_at_L(bands, 0.30F) >= 0.45F * peak,
          "shadows keep grain:" + sweep_text(bands));
    for (std::size_t i = 1; i < bands.size() && bands[i].L <= 1.0F; ++i)   // display range (spec wedge: L 0.08-0.96)
        check(bands[i - 1].l_std - bands[i].l_std <= 0.40F * peak && bands[i].l_std - bands[i - 1].l_std <= 0.40F * peak,
              "no hard cut-off:" + sweep_text(bands));
    const auto black = band_grain("portra_400", 0.0F, 1e-5F, kRawToneK, true);
    check(std::abs(black.mean_shift) < 0.005F && black.ab_std <= 0.004F,
          "near black stays black (shift " + std::to_string(black.mean_shift) + ", ab " + std::to_string(black.ab_std) + ")");
    std::printf("test_negative_grain_tones passed\n");
}

static void test_negative_grain_exposure() {
    const auto ev0 = grain_sweep("portra_400", 0.0F, kRawToneK, true);
    const auto under = grain_sweep("portra_400", -2.0F, kRawToneK, true);
    const auto over = grain_sweep("portra_400", 2.0F, kRawToneK, true);
    const float sh0 = mean_grain_in(ev0, 0.2F, 0.4F), sh_under = mean_grain_in(under, 0.2F, 0.4F);
    check(sh_under >= 1.5F * sh0, "underexposure: grainier shadows (" + std::to_string(sh_under) + " vs " + std::to_string(sh0) + ")" +
          "\n  EV-2:" + sweep_text(under) + "\n  EV 0:" + sweep_text(ev0));
    const auto closest = [](const std::vector<BandGrain>& bands, float L) {
        return *std::min_element(bands.begin(), bands.end(), [L](const auto& a, const auto& b) {
            return std::abs(a.L - L) < std::abs(b.L - L);
        });
    };
    const float lc_under = correlation_length(closest(under, 0.3F).row), lc0 = correlation_length(closest(ev0, 0.3F).row);
    check(lc_under > lc0, "underexposure: coarser (" + std::to_string(lc_under) + " vs " + std::to_string(lc0) + ")");
    const float mh0 = mean_grain_in(ev0, 0.5F, 0.85F), mh_over = mean_grain_in(over, 0.5F, 0.85F);
    check(mh_over <= 0.8F * mh0, "overexposure: finer (" + std::to_string(mh_over) + " vs " + std::to_string(mh0) + ")" +
          "\n  EV+2:" + sweep_text(over));
    for (const auto& [ev, auto_scan] : {std::pair{-3.0F, false}, std::pair{3.0F, true}, std::pair{-3.0F, true}})
        for (const auto& b : grain_sweep("portra_400", ev, kRawToneK, auto_scan))
            check(std::isfinite(b.l_std) && std::isfinite(b.mean_shift), "clamp extremes finite");
    std::printf("test_negative_grain_exposure passed\n");
}

static void test_negative_grain_invariants() {
    const float g44 = band_grain("portra_400", 0.0F, 0.18F, 0.44F, true).l_std;
    const float g100 = band_grain("portra_400", 0.0F, 0.18F, 1.0F, true).l_std;
    check(std::abs(g44 / g100 - 1.0F) < 0.10F,
          "tone blend does not dilute grain (" + std::to_string(g44) + " vs " + std::to_string(g100) + ")");

    const dfee::FilmRenderer renderer;
    {   // A monochrome stock gets neutral grain.
        const auto plan = negative_stage_plan("delta_400", true, true, 0.0F);
        const auto fx = grain_plan("delta_400", true).material_effects;
        const auto field = renderer.prepare_filmic_grain_field(128, 128, {dfee::GrainIdentityPolicy::Legacy, 3, 0}, fx);
        dfee::Image img(128, 128, 3);
        std::fill(img.pixels.begin(), img.pixels.end(), 0.18F);
        const auto out = renderer.apply_film_tone_response(img, plan, dfee::NegativeGrain{&field, 0, 0, &fx});
        bool neutral = true, varies = false;
        for (std::size_t i = 0; i < img.pixel_count(); ++i) {
            neutral = neutral && out.pixels[i * 3] == out.pixels[i * 3 + 1] && out.pixels[i * 3 + 1] == out.pixels[i * 3 + 2];
            varies = varies || out.pixels[i * 3 + 1] != out.pixels[1];
        }
        check(neutral && varies, "monochrome grain is neutral");
    }
    {   // No field, or a filmic_v4 plan: unchanged.
        const auto fx = grain_plan("portra_400", true).material_effects;
        const auto field = renderer.prepare_filmic_grain_field(64, 64, {dfee::GrainIdentityPolicy::Legacy, 5, 0}, fx);
        dfee::Image img(64, 64, 3);
        for (std::size_t i = 0; i < img.pixels.size(); ++i) img.pixels[i] = 0.002F + 0.9F * static_cast<float>(i % 193) / 193.0F;
        const auto v5 = negative_stage_plan("portra_400", true, true, -1.0F);
        check(renderer.apply_film_tone_response(img, v5).pixels ==
                  renderer.apply_film_tone_response(img, v5, dfee::NegativeGrain{}).pixels,
              "no field = unchanged");
        const auto v4 = negative_stage_plan("portra_400", false, true, -1.0F);
        check(renderer.apply_film_tone_response(img, v4).pixels ==
                  renderer.apply_film_tone_response(img, v4, dfee::NegativeGrain{&field, 0, 0, &fx}).pixels,
              "v4 ignores negative grain");
    }
    std::printf("test_negative_grain_invariants passed\n");
}

static void test_negative_grain_origin() {
    const dfee::FilmRenderer renderer;
    const auto plan = negative_stage_plan("portra_400", true, true, -1.0F);
    const auto fx = grain_plan("portra_400", true, [](auto& c) { c.film_exposure_ev = -1.0F; }).material_effects;
    const auto field = renderer.prepare_filmic_grain_field(1024, 768, {dfee::GrainIdentityPolicy::Legacy, 9, 0}, fx);
    dfee::Image full(1024, 768, 3);
    for (int y = 0; y < 768; ++y)
        for (int x = 0; x < 1024; ++x)
            for (int c = 0; c < 3; ++c)
                full.pixels[(static_cast<std::size_t>(y) * 1024 + x) * 3 + c] = 0.01F + 0.5F * static_cast<float>(x + y + 40 * c) / 1900.0F;
    const auto full_out = renderer.apply_film_tone_response(full, plan, dfee::NegativeGrain{&field, 0, 0, &fx});
    dfee::Image crop(256, 256, 3);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            for (int c = 0; c < 3; ++c)
                crop.pixels[(static_cast<std::size_t>(y) * 256 + x) * 3 + c] = full.pixels[(static_cast<std::size_t>(y + 200) * 1024 + x + 300) * 3 + c];
    const auto crop_out = renderer.apply_film_tone_response(crop, plan, dfee::NegativeGrain{&field, 300, 200, &fx});
    float worst = 0.0F;
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            for (int c = 0; c < 3; ++c)
                worst = std::max(worst, std::abs(crop_out.pixels[(static_cast<std::size_t>(y) * 256 + x) * 3 + c] -
                                                 full_out.pixels[(static_cast<std::size_t>(y + 200) * 1024 + x + 300) * 3 + c]));
    check(worst < 1e-6F, "a region's grain lines up with the full frame (" + std::to_string(worst) + ")");
    std::printf("test_negative_grain_origin passed\n");
}

static void test_grain_granularity_order() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    for (const char* id : {"portra_160", "portra_400", "portra_800", "gold_200", "ultramax_400", "vision3_250d",
                           "cinestill_800t", "superia_400", "kodachrome_64", "ektar_100", "pro_400h", "vision3_500t",
                           "fuji_eterna_250d", "cinestill_400d"}) {
        const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / (std::string(id) + ".yaml"));
        check(stock.numeric_values.count("grain.granularity") == 1, std::string(id) + " has a calibrated granularity");
        const auto source = stock.string_values.find("grain.granularity_source");
        check(source != stock.string_values.end() && !source->second.empty(), std::string(id) + " records its granularity source");
    }
    const auto g = [](const char* id) { return grain_plan(id, true).material_effects.grain_granularity; };
    check(g("vision3_250d") < g("portra_160") && g("portra_160") < g("portra_400") && g("portra_400") < g("portra_800") &&
              g("portra_800") < g("cinestill_800t"),
          "granularity keeps the datasheet ordering");
    // Kodak H-1-5219: about twice 250D's rms; finer than 800T's C-41 rendering of it.
    check(g("vision3_250d") < g("vision3_500t") && g("vision3_500t") < g("cinestill_800t"),
          "Vision3 500T granularity between 250D's and 800T's");
    check(g("vision3_250d") < g("fuji_eterna_250d") && g("fuji_eterna_250d") < g("vision3_500t"),
          "Eterna 250D granularity between Vision3 250D's and 500T's");
    // Reviews: CineStill 400D's grain is at or just above Portra 400's, finer than Portra 800's.
    check(g("portra_400") < g("cinestill_400d") && g("cinestill_400d") < g("portra_800"),
          "CineStill 400D granularity between Portra 400's and 800's");
    // Kodak E-4046: Ektar 100 is the finest-grained colour negative (Print Grain Index under 25).
    check(g("ektar_100") < g("vision3_250d"), "Ektar 100 grain finer than Vision3 250D's");
    std::printf("test_grain_granularity_order passed\n");
}

static void test_curve_render() {
    const int N = 64;
    dfee::Image ramp(N, 1, 3);
    for (int i = 0; i < N; ++i) { float v = static_cast<float>(i) / (N - 1); for (int c = 0; c < 3; ++c) ramp.pixels[i*3+c] = v; }
    dfee::FilmRenderer renderer;
    dfee::FilmResponsePlan plan;                       // defaults
    plan.use_characteristic_curve = true;
    plan.scene_midtone_anchor = 0.18f; plan.scene_exposure_shift = 0.0f;
    plan.characteristic_curve.gamma = 1.0f;
    dfee::Image out1 = renderer.apply_film_tone_response(ramp, plan);
    // monotonic
    for (int i = 1; i < N; ++i) assert(out1.pixels[i*3] >= out1.pixels[(i-1)*3] - 1e-5f);
    // higher gamma => larger output spread between the 25th and 75th input samples
    dfee::FilmResponsePlan plan2 = plan; plan2.characteristic_curve.gamma = 2.2f;
    dfee::Image out2 = renderer.apply_film_tone_response(ramp, plan2);
    float spread1 = out1.pixels[48*3] - out1.pixels[16*3];
    float spread2 = out2.pixels[48*3] - out2.pixels[16*3];
    assert(spread2 > spread1);

    // A long, gentle negative-film toe must retain gradation below the authored onset.
    // This catches the former percentile/smoothstep renderer path, which ignored these
    // parameters and could clamp a sizeable dark band to the black floor.
    dfee::FilmResponsePlan portra = plan;
    portra.characteristic_curve.gamma = 1.15f;
    portra.characteristic_curve.latitude_stops = 10.0f;
    portra.characteristic_curve.toe_onset = 3.8f;
    portra.characteristic_curve.toe_hardness = 0.6f;
    portra.characteristic_curve.d_min = 0.05f;
    dfee::Image shadows(5, 1, 3);
    const std::array<float, 5> shadow_inputs{0.0002f, 0.0005f, 0.0015f, 0.004f, 0.012f};
    for (std::size_t i = 0; i < shadow_inputs.size(); ++i) {
        shadows.pixels[i * 3] = shadows.pixels[i * 3 + 1] = shadows.pixels[i * 3 + 2] = shadow_inputs[i];
    }
    const dfee::Image shadow_out = renderer.apply_film_tone_response(shadows, portra);
    for (std::size_t i = 1; i < shadow_inputs.size(); ++i) {
        assert(shadow_out.pixels[i * 3] > shadow_out.pixels[(i - 1) * 3]);
    }

    // Rendered-input attenuation must also apply to v4. Lightroom TIFFs already
    // contain a development curve, so Preserve Rendered Tone blends the stock curve
    // back toward the incoming pixels rather than double-developing shadow detail.
    dfee::FilmResponsePlan rendered_input = portra;
    rendered_input.tone_response_strength = 0.40f;
    const dfee::Image softened = renderer.apply_film_tone_response(shadows, rendered_input);
    constexpr std::size_t kTestPixel = 3U * 3U;
    const float input = shadow_inputs[3];
    assert(std::abs(softened.pixels[kTestPixel] - input) <
           std::abs(shadow_out.pixels[kTestPixel] - input));

    // Zero rendered-input strength is an exact identity, not merely a numerically
    // close linear-light blend. This makes the stock tone a controllable perceptual
    // delta over an already-developed TIFF.
    rendered_input.tone_response_strength = 0.0f;
    const dfee::Image identity = renderer.apply_film_tone_response(shadows, rendered_input);
    assert(identity.pixels == shadows.pixels);
    std::printf("test_curve_render passed\n");
}

void test_halation_preserves_small_emitters_after_proxy_reduction() {
    // A 4 px practical light in a 2400 px-wide image would average far below the
    // source threshold with INTER_AREA before emitter extraction. Halation needs to
    // remain visible around these point-like sources on production-sized RAWs.
    constexpr int w = 2400;
    constexpr int h = 1600;
    constexpr int cx = w / 2;
    constexpr int cy = h / 2;
    dfee::Image image(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool practical = std::abs(x - cx) <= 1 && std::abs(y - cy) <= 1;
            const float value = practical ? 1.0F : 0.05F;
            image.at(x, y, 0) = value;
            image.at(x, y, 1) = value;
            image.at(x, y, 2) = value;
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.30F;
    effects.halation_threshold = 0.76F;
    effects.halation_radius_inner = 5.0F;
    effects.halation_radius_outer = 24.0F;
    effects.halation_warm_core = {1.0F, 0.22F, 0.035F};
    effects.halation_red_fringe = {1.0F, 0.03F, 0.0F};

    const dfee::FilmRenderer renderer;
    const auto output = renderer.apply_filmic_halation_bloom(
        image, make_flat_zone_masks(image), dfee::SpatialMasks{}, effects);
    const float red_delta = output.at(cx + 18, cy, 0) - image.at(cx + 18, cy, 0);
    const float blue_delta = output.at(cx + 18, cy, 2) - image.at(cx + 18, cy, 2);
    if (!(red_delta > 0.0004F && red_delta > blue_delta * 2.0F)) {
        throw std::runtime_error(
            "proxy-reduced practical light must retain a visible red halation ring: red=" +
            std::to_string(red_delta) + " blue=" + std::to_string(blue_delta));
    }
}

// The export must halate the way the 2048 px preview does. A pushed dusk sky is noisy
// at full resolution: single pixels cross the halation threshold that the preview,
// which sees the same light averaged, never reaches. City lights a few pixels wide are
// the same lights in both. The halo energy, seen at preview size, must not depend on
// resolution (a night skyline exported at 32 MP grew red halos and a pink sky).
void test_halation_matches_preview_at_export_resolution() {
    constexpr int w = 4096;
    constexpr int h = 2732;
    dfee::Image full(w, h, 3);
    cv::Mat noise(h, w, CV_32F);
    cv::RNG rng(7);
    rng.fill(noise, cv::RNG::NORMAL, 0.0, 1.0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool light = (x % 48) < 3 && (y % 40) < 3 && y > h / 3;
            const float sky = y < h / 3 ? std::max(0.0F, 0.42F * (1.0F + 0.35F * noise.at<float>(y, x))) : 0.03F;
            const float value = light ? 1.2F : sky;
            full.at(x, y, 0) = value;
            full.at(x, y, 1) = 0.8F * value;
            full.at(x, y, 2) = 0.5F * value;
        }
    }
    const auto shrink = [](const dfee::Image& image, int tw, int th) {
        const cv::Mat src(image.height, image.width, CV_32FC3, const_cast<float*>(image.pixels.data()));
        cv::Mat dst;
        cv::resize(src, dst, cv::Size(tw, th), 0, 0, cv::INTER_AREA);
        dfee::Image out(tw, th, 3);
        std::memcpy(out.pixels.data(), dst.ptr<float>(), out.pixels.size() * sizeof(float));
        return out;
    };
    constexpr int pw = 2048;
    constexpr int ph = 1366;
    const dfee::Image preview = shrink(full, pw, ph);

    dfee::MaterialEffectsPlan effects;   // Portra 800's halation block
    effects.halation_strength = 0.55F;
    effects.halation_threshold = 0.75F;
    effects.halation_scene_response = true;
    effects.halation_exposure_gain = 1.5F;
    effects.halation_core_weight = 0.70F;
    effects.halation_fringe_weight = 1.40F;
    effects.halation_radius_inner = 8.0F;
    effects.halation_radius_outer = 28.0F;
    effects.halation_warm_core = {1.0F, 0.18F, 0.03F};
    effects.halation_red_fringe = {1.0F, 0.03F, 0.0F};

    const dfee::FilmRenderer renderer;
    const auto render = [&](const dfee::Image& in) {
        const auto source = renderer.build_filmic_halation_source(in, 0.0F, effects);
        return renderer.apply_filmic_halation_bloom(in, source, make_flat_zone_masks(in), dfee::SpatialMasks{}, effects);
    };
    const dfee::Image export_seen = shrink(render(full), pw, ph);
    const dfee::Image preview_out = render(preview);
    double halo_export = 0.0;
    double halo_preview = 0.0;
    for (int y = 0; y < ph; ++y) {
        for (int x = 0; x < pw; ++x) {
            halo_export += export_seen.at(x, y, 0) - preview.at(x, y, 0);
            halo_preview += preview_out.at(x, y, 0) - preview.at(x, y, 0);
        }
    }
    const double ratio = halo_export / std::max(1e-9, halo_preview);
    if (!(halo_preview > 1.0 && ratio > 0.8 && ratio < 1.25)) {
        throw std::runtime_error("export halation must match the preview's: export/preview halo energy=" +
            std::to_string(ratio) + " preview halo=" + std::to_string(halo_preview));
    }
}

void test_halation_uses_precurve_exposure_source() {
    constexpr int w = 160;
    constexpr int h = 160;
    constexpr int cx = 80;
    constexpr int cy = 80;
    constexpr int radius = 12;
    dfee::Image scene_exposure(w, h, 3);
    dfee::Image post_curve(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int dx = x - cx;
            const int dy = y - cy;
            const bool practical = dx * dx + dy * dy <= radius * radius;
            const float scene_value = practical ? 1.0F : 0.08F;
            const float display_value = practical ? 0.58F : 0.08F;
            for (int channel = 0; channel < 3; ++channel) {
                scene_exposure.at(x, y, channel) = scene_value;
                post_curve.at(x, y, channel) = display_value;
            }
        }
    }

    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.40F;
    effects.halation_threshold = 0.68F;
    effects.halation_radius_inner = 5.0F;
    effects.halation_radius_outer = 24.0F;
    effects.halation_warm_core = {1.0F, 0.22F, 0.035F};
    effects.halation_red_fringe = {1.0F, 0.03F, 0.0F};

    const dfee::FilmRenderer renderer;
    const auto source = renderer.build_filmic_halation_source(scene_exposure, 0.0F, effects);
    const auto output = renderer.apply_filmic_halation_bloom(
        post_curve, source, make_flat_zone_masks(post_curve), dfee::SpatialMasks{}, effects);
    const float red_delta = output.at(cx + radius + 3, cy, 0) - post_curve.at(cx + radius + 3, cy, 0);
    const float blue_delta = output.at(cx + radius + 3, cy, 2) - post_curve.at(cx + radius + 3, cy, 2);
    if (!(red_delta > 0.002F && red_delta > blue_delta * 2.0F)) {
        throw std::runtime_error(
            "halation must use the pre-curve exposure source, not shouldered output: red=" +
            std::to_string(red_delta) + " blue=" + std::to_string(blue_delta));
    }
}

static void test_curve_mapping() {
    dfee::CharacteristicCurve base; base.gamma = 1.0f; base.shoulder_onset = 2.0f; base.toe_onset = 2.0f; base.d_min = 0.0f;
    // Film Contrast +100 raises gamma; -100 lowers it.
    assert(dfee::map_characteristic_curve(base, 200.f, 100.f, 0.f).gamma > 1.0f);
    assert(dfee::map_characteristic_curve(base, 0.f,   100.f, 0.f).gamma < 1.0f);
    // Highlight Rolloff up lowers the white ceiling d_max (recovers/rolls highlights).
    assert(dfee::map_characteristic_curve(base, 100.f, 200.f, 0.f).d_max < base.d_max);
    // Shadow Lift up raises d_min (lifted toe).
    assert(dfee::map_characteristic_curve(base, 100.f, 100.f, 100.f).d_min > base.d_min);
    // Exposure shift: negatives get a gentle expose-to-right bias at EV 0; reversal neutral.
    assert(std::abs(dfee::map_exposure_shift(0.f, false) - 0.20f) < 0.05f);
    assert(std::abs(dfee::map_exposure_shift(0.f, true)  - 0.0f)  < 1e-4f);
    assert(std::abs(dfee::map_exposure_shift(1.f, true)  - 1.0f)  < 1e-4f);
    std::printf("test_curve_mapping passed\n");
}


// Push/Pull (develop_push): development time changes character, never midtone brightness.
static void test_development_push_curve() {
    dfee::CharacteristicCurve base;
    base.gamma = 1.6f; base.latitude_stops = 10.f; base.toe_onset = 2.5f; base.toe_hardness = 1.0f;
    base.shoulder_onset = 2.5f; base.shoulder_hardness = 1.0f; base.d_min = 0.03f; base.d_max = 0.98f;
    const auto none = dfee::development_push(0.0f);
    check(none.gamma_mult == 1.0f && none.grain_strength_mult == 1.0f && none.crossover_mult == 1.0f &&
          none.highlight_b_bias == 0.0f, "push 0 is identity");
    const auto push = dfee::development_push(1.0f);
    const auto pull = dfee::development_push(-1.0f);
    check(std::abs(push.gamma_mult - 1.12f) < 1e-4f, "push +1 raises gamma 12%");
    check(std::abs(pull.gamma_mult - 0.90f) < 1e-4f, "pull -1 lowers gamma 10%");
    check(std::abs(push.grain_strength_mult - 1.25f) < 1e-4f, "push +1 grain +25%");
    check(std::abs(pull.grain_strength_mult - 0.88f) < 1e-4f, "pull -1 grain finer");
    check(pull.grain_size_mult < 1.0f && push.grain_size_mult > 1.0f, "grain size follows push");
    check(push.crossover_mult > 1.0f && pull.crossover_mult < 1.0f, "crossover follows push");
    check(push.highlight_b_bias > 0.0f && pull.highlight_b_bias == 0.0f, "only push yellows highlights");
    check(dfee::development_push(5.0f).gamma_mult == dfee::development_push(2.0f).gamma_mult, "push clamps to 2 stops");
    for (float p : {-2.0f, -1.0f, 0.0f, 1.0f, 2.0f}) {
        const auto c = dfee::apply_development_push(base, dfee::development_push(p));
        check(std::abs(dfee::curve_eval(c, 0.0f) - dfee::curve_eval(base, 0.0f)) < 1e-3f, "push keeps mid-grey");
    }
    const auto cp = dfee::apply_development_push(base, push), cl = dfee::apply_development_push(base, pull);
    const auto slope = [](const dfee::CharacteristicCurve& c) { return dfee::curve_eval(c, 0.5f) - dfee::curve_eval(c, -0.5f); };
    check(slope(cp) > slope(base) && slope(cl) < slope(base), "push steepens, pull softens");
    check(dfee::curve_eval(cp, -4.0f) < dfee::curve_eval(base, -4.0f), "push deepens shadows");
    check(cp.shoulder_hardness > base.shoulder_hardness && cl.shoulder_hardness < base.shoulder_hardness, "shoulder follows push");
    std::printf("test_development_push_curve passed\n");
}

static void test_development_push_solver() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "portra_400.yaml");
    const auto mono = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "tri_x_400.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.dynamic_range_stops = 9.0F;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.tonal_distribution.highlight_headroom = 0.3F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    const dfee::RenderPlanSolver solver;
    const auto normal = solver.solve(input, stock, controls, nullptr);
    controls.develop_push = 1.0F;
    const auto pushed = solver.solve(input, stock, controls, nullptr);
    controls.develop_push = -1.0F;
    const auto pulled = solver.solve(input, stock, controls, nullptr);
    check(pushed.film_response.characteristic_curve.gamma > normal.film_response.characteristic_curve.gamma, "solver: push gamma");
    check(pulled.film_response.characteristic_curve.gamma < normal.film_response.characteristic_curve.gamma, "solver: pull gamma");
    check(pushed.material_effects.grain_strength > normal.material_effects.grain_strength, "solver: push grain");
    check(pulled.material_effects.grain_strength < normal.material_effects.grain_strength, "solver: pull grain");
    check(pushed.material_effects.grain_custom_strength == normal.material_effects.grain_custom_strength,
          "solver: resolved Auto grain is reported before push");
    check(std::abs(pushed.film_response.crossover_highlight_cast[1]) > std::abs(normal.film_response.crossover_highlight_cast[1]),
          "solver: push widens tonal cast");
    check(pushed.film_response.density_strength > normal.film_response.density_strength, "solver: push denser color");
    check(pushed.film_response.highlight_bias_lab[2] > normal.film_response.highlight_bias_lab[2], "solver: push yellows highlights");
    dfee::SolverControls mc = controls;
    mc.develop_push = 0.0F;
    const auto m0 = solver.solve(input, mono, mc, nullptr);
    mc.develop_push = 2.0F;
    const auto m2 = solver.solve(input, mono, mc, nullptr);
    check(m2.film_response.characteristic_curve.gamma > m0.film_response.characteristic_curve.gamma, "mono: push gamma");
    check(m2.film_response.highlight_bias_lab == m0.film_response.highlight_bias_lab &&
          m2.film_response.density_strength == m0.film_response.density_strength &&
          m2.film_response.crossover_highlight_cast == m0.film_response.crossover_highlight_cast, "mono: push adds no color");
    std::printf("test_development_push_solver passed\n");
}

}  // namespace

// Kodak 2383 per-layer density tables, digitised from Kodak H-1-2383t (2022).
void test_print_2383_density_tables() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto print = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    const auto& arrays = print.numeric_arrays;
    for (const char* key : {"density.log_h", "density.red", "density.green", "density.blue", "density.lad", "density.crosstalk"}) {
        check(arrays.count(key) == 1, std::string("2383 density tables present: ") + key);
    }
    const auto& log_h = arrays.at("density.log_h");
    check(log_h.size() >= 20, "2383 log_h has at least 20 samples");
    for (std::size_t i = 1; i < log_h.size(); ++i) check(log_h[i] > log_h[i - 1], "2383 log_h strictly increasing");
    for (const char* key : {"density.red", "density.green", "density.blue"}) {
        const auto& row = arrays.at(key);
        check(row.size() == log_h.size(), std::string("2383 row matches log_h length: ") + key);
        for (std::size_t i = 1; i < row.size(); ++i) check(row[i] >= row[i - 1], std::string("2383 row non-decreasing: ") + key);
        check(row.back() > 3.0, std::string("2383 row reaches a print D-max above 3: ") + key);
        check(row.front() < 0.15, std::string("2383 row starts at a clear-base D-min: ") + key);
    }
    const auto& lad = arrays.at("density.lad");
    check(lad.size() == 3 && std::abs(lad[0] - 1.09) < 1e-6 && std::abs(lad[1] - 1.06) < 1e-6 && std::abs(lad[2] - 1.03) < 1e-6,
          "2383 LAD is Status A 1.09/1.06/1.03");
    const auto& xt = arrays.at("density.crosstalk");
    check(xt.size() == 9, "2383 crosstalk is 3x3");
    for (int i = 0; i < 3; ++i) check(xt[i * 4] >= 0.8 && xt[i * 4] <= 1.2, "2383 crosstalk diagonal near one");
}

// ---- Density print model (print_density_v1) ----
#ifndef PRINT_V2_RAMP_HASH
#define PRINT_V2_RAMP_HASH 18250116235066877716ULL  // captured from print_v2 before the density stage was added
#endif
namespace print_test {
dfee::PrintDensityTables tables_2383() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    return dfee::load_print_density_tables(
        dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml"));
}
dfee::NegativeInversion negative_250d_like(float tone_strength) {
    dfee::NegativeInversion inv;
    inv.curve = dfee::CharacteristicCurve{1.08F, 11.4F, 3.2F, 0.65F, 2.6F, 0.8F, 0.02F, 0.98F};
    inv.tone_strength = tone_strength;
    return inv;
}
// The film stage's luminance mapping: out = in + k*(curve - in) in perceptual tone.
float film_output_luma(const dfee::NegativeInversion& inv, float stops) {
    const float luma_in = inv.scene_midtone_anchor * std::exp2(stops - inv.scene_exposure_shift);
    const float in_tone = std::pow(luma_in, 1.0F / 2.2F);
    const float curve = dfee::curve_eval(inv.curve, stops);
    return std::pow(std::max(0.0F, in_tone + inv.tone_strength * (curve - in_tone)), 2.2F);
}
float luminance(const std::array<float, 3>& v) { return 0.2126F * v[0] + 0.7152F * v[1] + 0.0722F * v[2]; }
}  // namespace print_test

void test_print_density_interpolation() {
    const auto t = print_test::tables_2383();
    for (int c = 0; c < 3; ++c) {
        for (std::size_t i = 0; i < t.log_h.size(); ++i) {
            check(std::abs(dfee::print_density_at(t, c, t.log_h[i]) - t.density[c][i]) < 1e-4F, "print density equals table at knots");
        }
        float previous = -1.0F;
        for (float e = t.log_h.front(); e <= t.log_h.back(); e += 0.01F) {
            const float d = dfee::print_density_at(t, c, e);
            check(d >= previous - 1e-6F, "print density monotone between knots");
            previous = d;
            if (d > t.density[c].front() + 0.02F && d < t.density[c].back() - 0.02F) {
                check(std::abs(dfee::print_log_h_for_density(t, c, d) - e) < 1e-3F, "print density inverse recovers log H");
            }
        }
    }
}

void test_print_inversion_roundtrip() {
    const auto inv = print_test::negative_250d_like(1.0F);
    for (float s = -4.0F; s <= 4.0F; s += 0.5F) {
        check(std::abs(dfee::invert_film_tone(inv, print_test::film_output_luma(inv, s)) - s) < 0.02F,
              "film tone inversion recovers exposure (full curve)");
    }
}

void test_print_inversion_partial_tone() {
    const auto inv = print_test::negative_250d_like(0.6F);
    for (float s = -4.0F; s <= 4.0F; s += 0.5F) {
        check(std::abs(dfee::invert_film_tone(inv, print_test::film_output_luma(inv, s)) - s) < 0.02F,
              "film tone inversion recovers exposure (developed TIFF blend)");
    }
}

void test_print_mid_grey_hits_lad() {
    const auto t = print_test::tables_2383();
    const auto d = dfee::print_status_a(t, dfee::PrintSettings{}, {0.0F, 0.0F, 0.0F});
    for (int c = 0; c < 3; ++c) check(std::abs(d[c] - t.lad[c]) < 0.01F, "mid-grey negative prints at LAD");
}

void test_print_points_scale() {
    const auto t = print_test::tables_2383();
    const auto base = dfee::print_log_h(t, dfee::PrintSettings{}, {0.0F, 0.0F, 0.0F});
    dfee::PrintSettings denser;
    denser.density_points = 12.0F;
    const auto up = dfee::print_log_h(t, denser, {0.0F, 0.0F, 0.0F});
    for (int c = 0; c < 3; ++c) check(std::abs((up[c] - base[c]) - 0.30F) < 1e-4F, "12 printer points is one stop of print exposure");
    dfee::PrintSettings magenta;
    magenta.light_m = 6.0F;
    const auto m = dfee::print_log_h(t, magenta, {0.0F, 0.0F, 0.0F});
    check(m[1] - base[1] > 0.14F && std::abs(m[0] - base[0]) < 1e-6F && std::abs(m[2] - base[2]) < 1e-6F,
          "a magenta light raises green exposure only");
    const auto d0 = dfee::print_status_a(t, dfee::PrintSettings{}, {0.0F, 0.0F, 0.0F});
    const auto dm = dfee::print_status_a(t, magenta, {0.0F, 0.0F, 0.0F});
    check(dm[1] - d0[1] > dm[0] - d0[0] && dm[1] - d0[1] > dm[2] - d0[2], "a magenta light adds most density to green");
}

void test_print_projection_grey() {
    const auto t = print_test::tables_2383();
    const auto grey = dfee::project_print(t, {t.lad[0], t.lad[1], t.lad[2]});
    check(std::abs(print_test::luminance(grey) - 0.18F) < 0.01F, "LAD projects to display mid-grey");
    check(std::abs(grey[0] - grey[1]) < 0.01F && std::abs(grey[2] - grey[1]) < 0.01F, "LAD projects neutral");
    float previous = 1e9F;
    for (float d = 0.0F; d <= 4.2F; d += 0.05F) {
        const float y = print_test::luminance(dfee::project_print(t, {d, d, d}));
        check(y <= previous, "projection is monotone in density");
        previous = y;
    }
}

// 2383 is built for a dark cinema (system contrast ~1.5); a desktop is viewed dim/lit
// (~1.1-1.25). The projection eases contrast on both sides of mid-grey for that, keeping
// mid-grey, the clear base white and the print's D-max black where they were.
void test_print_projection_dim_surround() {
    const auto t = print_test::tables_2383();
    const float p = std::log(0.18F) / std::log(0.1F);
    const auto dark = [&](float above_lad) {   // the plain dark-surround power, neutral
        return 0.18F * std::pow(10.0F, -above_lad * p);
    };
    const auto shown = [&](float above_lad) {
        return print_test::luminance(dfee::project_print(t, {t.lad[0] + above_lad, t.lad[1] + above_lad, t.lad[2] + above_lad}));
    };
    check(shown(-0.5F) < 0.95F * dark(-0.5F), "upper mids ease toward the base white too (got " +
          std::to_string(shown(-0.5F)) + ", dark " + std::to_string(dark(-0.5F)) + ")");
    const float base = t.density[1].front() - t.lad[1];
    check(std::abs(shown(base) - dark(base)) < 0.02F * dark(base), "the clear base stays white");
    check(shown(0.6F) > 1.2F * dark(0.6F), "lower mids open up for a dim viewing room (got " +
          std::to_string(shown(0.6F)) + ", dark " + std::to_string(dark(0.6F)) + ")");
    const float d_max = t.density[1].back() - t.lad[1];
    check(std::abs(shown(d_max) - dark(d_max)) < 0.05F * dark(d_max), "the print's D-max black stays where it was");
}

void test_print_density_extremes() {
    const auto t = print_test::tables_2383();
    const auto inv = print_test::negative_250d_like(1.0F);
    const dfee::PrintSettings settings;
    const auto black = dfee::print_pixel(t, inv, settings, 0.0F, 0.0F, 0.0F);
    const std::array<std::array<float, 3>, 5> inputs{{{0.0F, 0.0F, 0.0F}, {1e-8F, 1e-8F, 1e-8F}, {0.0F, 0.5F, 0.0F},
                                                     {0.18F, 0.18F, 0.18F}, {64.0F, 64.0F, 64.0F}}};
    for (const auto& in : inputs) {
        const auto out = dfee::print_pixel(t, inv, settings, in[0], in[1], in[2]);
        for (const float v : out) check(std::isfinite(v) && v >= 0.0F, "print output finite and non-negative");
        check(print_test::luminance(out) >= print_test::luminance(black) - 1e-7F, "black stays the darkest print output");
    }
    check(print_test::luminance(black) < 0.01F, "a black frame prints near the print's D-max");
}

namespace print_test {
dfee::Image ramp_image(int w, int h) {
    dfee::Image img(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t b = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)) * 3U;
            const float v = std::pow(static_cast<float>(x + 1) / static_cast<float>(w), 2.2F);
            img.pixels[b + 0] = v * (0.7F + 0.3F * static_cast<float>(y) / static_cast<float>(h));
            img.pixels[b + 1] = v;
            img.pixels[b + 2] = v * (1.0F - 0.3F * static_cast<float>(y) / static_cast<float>(h));
        }
    }
    return img;
}
std::uint64_t image_hash(const dfee::Image& img) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const float v : img.pixels) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        hash = (hash ^ bits) * 1099511628211ULL;
    }
    return hash;
}
dfee::PrintFinishPlan print_v2_plan() {
    dfee::PrintFinishPlan plan;
    plan.use_print_v2 = true;
    plan.strength = 0.8F;
    plan.print_c = 10.0F;
    plan.print_contrast = 20.0F;
    plan.characteristic_curve = dfee::CharacteristicCurve{1.05F, 6.4F, 1.9F, 0.86F, 1.75F, 0.96F, 0.01F, 0.985F};
    plan.chroma_scale = 1.03F;
    plan.highlight_bias_lab = {0.0F, 0.2F, 0.9F};
    return plan;
}
dfee::PrintFinishPlan density_plan(bool auto_timing) {
    dfee::PrintFinishPlan plan;
    plan.use_print_density = true;
    plan.density_tables = tables_2383();
    plan.negative = negative_250d_like(1.0F);
    plan.auto_timing = auto_timing;
    return plan;
}
// A frame rendered through the 250D-like film curve, exposure shifted by ev stops.
dfee::Image film_frame(float ev) {
    const auto inv = negative_250d_like(1.0F);
    dfee::Image img(32, 32, 3);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const std::size_t b = (static_cast<std::size_t>(y) * 32U + static_cast<std::size_t>(x)) * 3U;
            const float stops = -3.0F + 6.0F * static_cast<float>(x) / 31.0F + ev;
            const float l = film_output_luma(inv, stops);
            img.pixels[b + 0] = l * 1.05F;
            img.pixels[b + 1] = l;
            img.pixels[b + 2] = l * 0.92F;
        }
    }
    return img;
}
}  // namespace print_test

void test_print_v2_unchanged() {
    const dfee::FilmRenderer renderer;
    const auto out = renderer.apply_print_finish(print_test::ramp_image(16, 16), print_test::print_v2_plan());
    const auto hash = print_test::image_hash(out);
    check(hash == PRINT_V2_RAMP_HASH, "print_v2 output is unchanged");
}

void test_print_density_identity_at_zero_strength() {
    const dfee::FilmRenderer renderer;
    auto plan = print_test::density_plan(true);
    plan.strength = 0.0F;
    const auto in = print_test::ramp_image(16, 16);
    const auto out = renderer.apply_print_finish(in, plan);
    check(out.pixels == in.pixels, "print strength 0 is exact identity");
}

// ---- Black-and-white negative density ----
namespace bw_test {
constexpr float kBaseFog = 0.25F;
// Straight line of `slope` with a soft toe (softplus) starting near log H -2.6.
float synthetic_row(float slope, float log_h) {
    constexpr float kWidth = 0.15F;
    return kBaseFog + slope * kWidth * std::log1p(std::exp((log_h + 2.6F) / kWidth));
}
std::vector<float> synthetic_log_h() {
    std::vector<float> log_h;
    for (int i = 0; i <= 30; ++i) log_h.push_back(-3.0F + 0.1F * static_cast<float>(i));
    return log_h;
}
// Two development times, 6 and 10 min, slopes 0.50 and 0.70; +2 at 14 min (beyond the last
// row) and -2 at 4 min (below the first).
dfee::BwNegativeTables synthetic_tables() {
    const auto log_h = synthetic_log_h();
    std::vector<std::vector<float>> density(2);
    for (const float e : log_h) {
        density[0].push_back(synthetic_row(0.50F, e));
        density[1].push_back(synthetic_row(0.70F, e));
    }
    return dfee::build_bw_negative_tables(log_h, {6.0F, 10.0F}, density, kBaseFog, 6.0F, {4.0F, 5.0F, 6.0F, 8.0F, 14.0F}, 400.0F);
}
dfee::FilmStockProfile synthetic_profile() {
    dfee::FilmStockProfile p;
    const auto log_h = synthetic_log_h();
    std::vector<double> flat;
    for (const float slope : {0.50F, 0.70F})
        for (const float e : log_h) flat.push_back(synthetic_row(slope, e));
    p.numeric_arrays["bw_negative_density.log_h"] = std::vector<double>(log_h.begin(), log_h.end());
    p.numeric_arrays["bw_negative_density.development_minutes"] = {6.0, 10.0};
    p.numeric_arrays["bw_negative_density.density"] = flat;
    p.numeric_arrays["bw_negative_density.push_minutes"] = {4.0, 5.0, 6.0, 8.0, 14.0};
    p.numeric_values["bw_negative_density.base_fog"] = kBaseFog;
    p.numeric_values["bw_negative_density.normal_minutes"] = 6.0;
    p.numeric_values["bw_negative_density.speed_iso"] = 400.0;
    return p;
}
template <typename F>
void expect_bw_error(F f, const std::string& what) {
    bool threw = false;
    try {
        f();
    } catch (const std::runtime_error& e) {
        threw = std::string(e.what()).find("bw_negative_density") != std::string::npos;
    }
    check(threw, what + " throws a runtime_error naming bw_negative_density");
}
}  // namespace bw_test

void test_bw_tables_round_trip() {
    const auto t = bw_test::synthetic_tables();
    for (std::size_t r = 0; r < t.minutes.size(); ++r)
        for (std::size_t i = 0; i < t.log_h.size(); ++i)
            check(std::abs(dfee::bw_density_at(t, t.minutes[r], t.log_h[i]) - t.density[r][i]) < 1e-4F,
                  "bw density at a published time equals the row at the table points");
    const auto loaded = dfee::load_bw_negative_tables(bw_test::synthetic_profile());
    check(loaded.has_value() && loaded->minutes.size() == 2 && loaded->density[1].size() == t.log_h.size(),
          "bw loader splits the flat density into one row per time");
    check(std::abs(loaded->density[1][7] - t.density[1][7]) < 1e-6F && loaded->push_minutes[4] == 14.0F &&
              loaded->speed_iso == 400.0F && loaded->normal_minutes == 6.0F && loaded->base_fog == bw_test::kBaseFog,
          "bw loader reads every field");
    check(std::abs(dfee::bw_grey_log_h(t) - (std::log10(0.8F / 400.0F) + 1.0F)) < 1e-5F,
          "bw grey sits 1.0 log H above the ISO 6 speed point");
    for (int s = -2; s <= 2; ++s)
        check(dfee::bw_development_minutes(t, static_cast<float>(s)) == t.push_minutes[static_cast<std::size_t>(s + 2)],
              "bw development time at whole stops is the push table");
    check(std::abs(dfee::bw_development_minutes(t, 1.5F) - 11.0F) < 1e-5F, "bw development time is linear between stops");
}

void test_bw_interpolation_between_times() {
    const auto t = bw_test::synthetic_tables();
    for (std::size_t i = 0; i < t.log_h.size(); ++i) {
        const float d = dfee::bw_density_at(t, 8.0F, t.log_h[i]);
        check(d >= t.density[0][i] - 1e-6F && d <= t.density[1][i] + 1e-6F, "bw density at the mid time lies between the rows");
    }
    const float ci0 = dfee::bw_contrast_index(t, 6.0F);
    const float ci1 = dfee::bw_contrast_index(t, 10.0F);
    const float mid = dfee::bw_contrast_index(t, 8.0F);
    check(ci0 > 0.4F && ci0 < 0.5F && ci1 > 0.55F && ci1 < 0.7F, "bw contrast index follows the straight-line slope");
    check(mid > ci0 && mid < ci1, "bw contrast index at the mid time lies strictly between the rows");
}

void test_bw_extrapolation_capped_monotone() {
    const auto t = bw_test::synthetic_tables();
    const float ci_first = dfee::bw_contrast_index(t, t.minutes.front());
    const float ci_last = dfee::bw_contrast_index(t, t.minutes.back());
    for (const float minutes : {dfee::bw_development_minutes(t, 2.0F), 30.0F}) {
        check(minutes > t.minutes.back(), "+2 lies beyond the last row");
        float previous = -1.0F;
        for (int i = 0; i <= 400; ++i) {
            const float e = -3.5F + 0.01F * static_cast<float>(i);
            const float d = dfee::bw_density_at(t, minutes, e);
            check(std::isfinite(d) && d >= previous, "bw extrapolated density is non-decreasing in log H");
            check(d >= t.base_fog, "bw extrapolated density stays at or above base + fog");
            previous = d;
        }
        const float ci = dfee::bw_contrast_index(t, minutes);
        // The cap is 1.25x the normal (6-min, first-row) CI; this family's last row is already past
        // it, so a push holds the last row's contrast and never falls below it.
        check(ci >= 0.999F * ci_last && ci <= 1.001F * std::max(ci_last, 1.25F * ci_first),
              "bw push contrast does not fall below the last row, capped at 1.25x normal");
    }
    for (const float minutes : {dfee::bw_development_minutes(t, -2.0F), 1.0F}) {
        check(minutes < t.minutes.front(), "-2 lies below the first row");
        float previous = -1.0F;
        for (int i = 0; i <= 400; ++i) {
            const float e = -3.5F + 0.01F * static_cast<float>(i);
            const float d = dfee::bw_density_at(t, minutes, e);
            check(std::isfinite(d) && d >= previous, "bw pulled density is non-decreasing in log H");
            check(d >= t.base_fog, "bw pulled density stays at or above base + fog");
            previous = d;
        }
        check(dfee::bw_density_at(t, minutes, -3.5F) <= t.density[0].front() + 1e-6F, "bw pull does not lift the unexposed film's density");
        const float ci = dfee::bw_contrast_index(t, minutes);
        check(ci < ci_first && ci >= 0.75F * ci_first, "bw pull contrast falls, capped at 0.75x the first row");
    }
    const float g = dfee::bw_grey_log_h(t);
    check(std::abs(dfee::bw_density_at(t, 14.0F, g) - dfee::bw_density_at(t, 10.0F, g)) < 1e-3F,
          "bw extrapolation pivots about the grey exposure");
}

// Beyond the published range the target contrast index follows a least-squares CI-vs-time trend
// over every row, anchored at the nearest row, and is capped against the NORMAL development's
// CI: [0.75, 1.25] x CI(normal_minutes), never past the nearest row in the wrong direction.
void test_bw_extrapolation_trend_and_normal_cap() {
    const auto log_h = bw_test::synthetic_log_h();
    const std::vector<float> minutes = {6.0F, 9.0F, 12.0F};
    std::vector<std::vector<float>> density(3);
    const float slopes[3] = {0.50F, 0.66F, 0.68F};
    for (std::size_t r = 0; r < 3; ++r)
        for (const float e : log_h) density[r].push_back(bw_test::synthetic_row(slopes[r], e));
    // Normal at 7 min (a blend of the 6- and 9-min rows): the first row is flatter than normal.
    const auto t = dfee::build_bw_negative_tables(log_h, minutes, density, bw_test::kBaseFog, 7.0F,
                                                  {4.0F, 5.0F, 7.0F, 9.0F, 14.0F}, 400.0F);
    const float ci_normal = dfee::bw_contrast_index(t, 7.0F);
    std::vector<float> ci(3);
    for (std::size_t r = 0; r < 3; ++r) ci[r] = dfee::bw_contrast_index(t, minutes[r]);
    check(ci[0] < ci_normal && ci[0] > 0.75F * ci_normal, "the fixture's first row is flatter than normal, inside the cap");
    float m_mean = 0.0F;
    float c_mean = 0.0F;
    for (std::size_t r = 0; r < 3; ++r) {
        m_mean += minutes[r] / 3.0F;
        c_mean += ci[r] / 3.0F;
    }
    float sxy = 0.0F;
    float sxx = 0.0F;
    for (std::size_t r = 0; r < 3; ++r) {
        sxy += (minutes[r] - m_mean) * (ci[r] - c_mean);
        sxx += (minutes[r] - m_mean) * (minutes[r] - m_mean);
    }
    const float per_minute = sxy / sxx;
    const auto expected = [&](float m) {
        if (m < minutes.front()) {
            const float trend = ci[0] + per_minute * (m - minutes.front());
            return std::min(ci[0], std::max(trend, 0.75F * ci_normal));
        }
        const float trend = ci[2] + per_minute * (m - minutes.back());
        return std::max(ci[2], std::min(trend, 1.25F * ci_normal));
    };
    for (const float m : {4.0F, 5.0F, 1.0F, 14.0F, 30.0F}) {
        const float realised = dfee::bw_contrast_index(t, m);
        const float target = expected(m);
        check(std::abs(realised - target) <= 0.02F * target,
              "bw extrapolated contrast hits the all-row trend target (" + std::to_string(m) + " min: " +
                  std::to_string(realised) + " vs " + std::to_string(target) + ")");
        check(realised >= 0.75F * ci_normal * 0.98F && realised <= 1.25F * ci_normal * 1.02F,
              "bw extrapolated contrast stays within [0.75, 1.25] x CI(normal)");
        float previous = -1.0F;
        for (int i = 0; i <= 400; ++i) {
            const float d = dfee::bw_density_at(t, m, -3.5F + 0.01F * static_cast<float>(i));
            check(std::isfinite(d) && d >= previous && d >= t.base_fog, "bw extrapolation stays monotone and above base + fog");
            previous = d;
        }
    }
    check(std::abs(dfee::bw_contrast_index(t, 5.999F) - ci[0]) < 0.005F * ci[0] &&
              std::abs(dfee::bw_contrast_index(t, 12.001F) - ci[2]) < 0.005F * ci[2],
          "bw extrapolation is continuous at the published ends");
}

void test_bw_tables_reject_malformed() {
    const auto log_h = bw_test::synthetic_log_h();
    const std::vector<float> row(log_h.size(), 0.5F);
    bw_test::expect_bw_error([&] {
        (void)dfee::build_bw_negative_tables(log_h, {6.0F, 10.0F}, {row, std::vector<float>(log_h.size() - 1, 0.5F)}, 0.25F, 6.0F,
                                             {4.0F, 5.0F, 6.0F, 8.0F, 14.0F}, 400.0F);
    }, "row length mismatch");
    bw_test::expect_bw_error([&] {
        (void)dfee::build_bw_negative_tables(log_h, {10.0F, 6.0F}, {row, row}, 0.25F, 6.0F, {4.0F, 5.0F, 6.0F, 8.0F, 14.0F}, 400.0F);
    }, "non-increasing minutes");
    bw_test::expect_bw_error([&] {
        (void)dfee::build_bw_negative_tables(log_h, {6.0F, 6.0F}, {row, row}, 0.25F, 6.0F, {4.0F, 5.0F, 6.0F, 8.0F, 14.0F}, 400.0F);
    }, "repeated minutes");
    auto p = bw_test::synthetic_profile();
    p.numeric_arrays["bw_negative_density.push_minutes"] = {5.0, 6.0, 8.0, 14.0};
    bw_test::expect_bw_error([&] { (void)dfee::load_bw_negative_tables(p); }, "push_minutes of size 4");
    p = bw_test::synthetic_profile();
    p.numeric_arrays["bw_negative_density.density"].pop_back();
    bw_test::expect_bw_error([&] { (void)dfee::load_bw_negative_tables(p); }, "flat density of the wrong length");
    p = bw_test::synthetic_profile();
    p.numeric_values.erase("bw_negative_density.speed_iso");
    bw_test::expect_bw_error([&] { (void)dfee::load_bw_negative_tables(p); }, "missing speed_iso");
    p = bw_test::synthetic_profile();
    p.numeric_arrays.erase("bw_negative_density.log_h");
    bw_test::expect_bw_error([&] { (void)dfee::load_bw_negative_tables(p); }, "a block without log_h");
}

void test_bw_weights_sum_to_one() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    for (const char* name : {"tri_x_400", "tmax_100", "hp5_plus"}) {
        const auto profile = dfee::load_film_stock_profile(stocks / (std::string(name) + ".yaml"));
        if (!dfee::load_bw_negative_tables(profile)) {
            std::cout << "  note: " << name << " has no bw_negative_density block yet; grey-weight check skipped\n";
            continue;
        }
        double sum = 0.0;
        for (const char* key : {"color_response.pan_weight_r", "color_response.pan_weight_g", "color_response.pan_weight_b"}) {
            const auto it = profile.numeric_values.find(key);
            check(it != profile.numeric_values.end(), std::string(name) + ": has " + key);
            sum += it->second;
        }
        check(std::abs(sum - 1.0) < 1e-4, std::string(name) + ": grey weights sum to 1");
    }
}

void test_bw_untouched_stocks_have_no_block() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    for (const char* name : {"tmax_400", "delta_100", "delta_400", "delta_3200", "fp4_plus_125", "pan_f_plus_50",
                             "neopan_acros_100", "eastman_double_x"}) {
        check(!dfee::load_bw_negative_tables(dfee::load_film_stock_profile(stocks / (std::string(name) + ".yaml"))).has_value(),
              std::string(name) + ": no bw_negative_density block");
    }
}

// ---- Reversal density (slides) ----
namespace reversal_test {
// Synthetic slide: D-max about 3.75, clear film about 0.15, the same curve in all three layers.
dfee::ReversalDensityTables synthetic_tables() {
    std::vector<float> log_h;
    std::array<std::vector<float>, 3> density;
    for (float e = -3.0F; e <= 1.0001F; e += 0.25F) {
        log_h.push_back(e);
        const float d = 0.15F + 3.6F / (1.0F + std::exp(4.0F * (e + 1.0F)));
        for (auto& row : density) row.push_back(d);
    }
    return dfee::build_reversal_density_tables(log_h, density, {1.15F, 1.15F, 1.15F}, {1, 0, 0, 0, 1, 0, 0, 0, 1});
}
}  // namespace reversal_test

void test_reversal_density_tables() {
    const auto t = reversal_test::synthetic_tables();
    const dfee::ReversalSettings flat{};
    const auto grey = dfee::reversal_pixel(t, flat, 0.18F, 0.18F, 0.18F);
    for (int c = 0; c < 3; ++c) check(std::abs(grey[c] - 0.18F) < 0.01F, "slide prints mid-grey at display mid-grey");
    float previous = -1.0F;
    for (int i = 0; i < 64; ++i) {
        const float v = 0.001F * std::pow(10.0F, 4.0F * static_cast<float>(i) / 63.0F);
        const float out = dfee::reversal_pixel(t, flat, v, v, v)[1];
        check(std::isfinite(out) && out > previous, "slide output rises with exposure");
        previous = out;
    }
    check(dfee::reversal_pixel(t, flat, 1e-6F, 1e-6F, 1e-6F)[1] < 0.01F, "deep shadow reaches D-max black");
    const float clear = dfee::reversal_pixel(t, flat, 1e4F, 1e4F, 1e4F)[1];
    check(std::abs(dfee::reversal_pixel(t, flat, 100.0F, 100.0F, 100.0F)[1] - clear) < 0.03F, "highlights reach clear film");
    dfee::ReversalSettings hard;
    hard.contrast = 1.0F;
    check(dfee::reversal_pixel(t, hard, 0.36F, 0.36F, 0.36F)[1] > dfee::reversal_pixel(t, flat, 0.36F, 0.36F, 0.36F)[1] &&
              dfee::reversal_pixel(t, hard, 0.09F, 0.09F, 0.09F)[1] < dfee::reversal_pixel(t, flat, 0.09F, 0.09F, 0.09F)[1],
          "contrast steepens the slide about grey");
    dfee::ReversalSettings rolled;
    rolled.highlight_rolloff = 1.0F;
    check(dfee::reversal_pixel(t, rolled, 1.44F, 1.44F, 1.44F)[1] < dfee::reversal_pixel(t, flat, 1.44F, 1.44F, 1.44F)[1],
          "highlight rolloff compresses highlights");
    check(std::abs(dfee::reversal_pixel(t, rolled, 0.18F, 0.18F, 0.18F)[1] - grey[1]) < 1e-4F, "rolloff leaves grey");
}

namespace reversal_test {
// Ektachrome 100 with the synthetic slide tables as its reversal_density.* block.
dfee::FilmStockProfile fixture_stock(bool with_tables) {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    auto stock = dfee::load_film_stock_profile(stocks / "ektachrome_100.yaml");
    for (auto it = stock.numeric_arrays.begin(); it != stock.numeric_arrays.end();) {
        it = it->first.rfind("reversal_density.", 0) == 0 ? stock.numeric_arrays.erase(it) : std::next(it);
    }
    if (!with_tables) return stock;
    std::vector<double> log_h, d;
    for (double e = -3.0; e <= 1.0001; e += 0.25) {
        log_h.push_back(e);
        d.push_back(0.15 + 3.6 / (1.0 + std::exp(4.0 * (e + 1.0))));
    }
    stock.numeric_arrays["reversal_density.log_h"] = log_h;
    stock.numeric_arrays["reversal_density.red"] = d;
    stock.numeric_arrays["reversal_density.green"] = d;
    stock.numeric_arrays["reversal_density.blue"] = d;
    stock.numeric_arrays["reversal_density.aim"] = {1.15, 1.15, 1.15};
    stock.numeric_arrays["reversal_density.crosstalk"] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    return stock;
}
dfee::SolverControls v5_controls(float film_exposure_ev) {
    dfee::SolverControls c;
    c.subtractive_pipeline = true;
    c.characteristic_pipeline = true;
    c.scene_analysis_v2 = true;
    c.negative_stage = true;
    c.scan_auto = true;
    c.film_exposure_ev = film_exposure_ev;
    return c;
}
dfee::RenderPlan solve(const dfee::FilmStockProfile& stock, float film_exposure_ev, const char* kind = "developed_raw") {
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    input.provenance.input_kind = kind;
    return dfee::RenderPlanSolver().solve(input, stock, v5_controls(film_exposure_ev));
}
// Neutral ramp: 0.001 .. 10, log spaced, one pixel per sample.
dfee::Image ramp(int n, float scale = 1.0F) {
    dfee::Image img(n, 1, 3);
    for (int i = 0; i < n; ++i) {
        const float v = scale * 0.001F * std::pow(10.0F, 4.0F * static_cast<float>(i) / static_cast<float>(n - 1));
        for (int c = 0; c < 3; ++c) img.pixels[static_cast<std::size_t>(i) * 3U + static_cast<std::size_t>(c)] = v;
    }
    return img;
}
float tone_out(const dfee::RenderPlan& plan, float v) {
    dfee::Image img(1, 1, 3);
    img.pixels = {v, v, v};
    return dfee::FilmRenderer().apply_film_tone_response(img, plan.film_response).pixels[1];
}
}  // namespace reversal_test

void test_reversal_plan_rules() {
    const auto with = reversal_test::solve(reversal_test::fixture_stock(true), 1.0F);
    check(with.film_response.use_reversal_stage && with.film_response.reversal_tables != nullptr, "slide with tables uses the reversal stage");
    check(!with.film_response.use_negative_stage && with.film_response.recentre_ref_ev == 0.0F, "a slide is not printed back");
    check(with.develop_scan.keep_color, "Auto scan keeps a slide's colour");
    check(!with.material_effects.grain_on_negative, "slide grain is not the negative's");
    const auto without = reversal_test::solve(reversal_test::fixture_stock(false), 1.0F);
    check(!without.film_response.use_reversal_stage && without.film_response.use_negative_stage, "slide without tables keeps today's path");
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto portra = reversal_test::solve(dfee::load_film_stock_profile(stocks / "portra_400.yaml"), 1.0F);
    check(!portra.film_response.use_reversal_stage && !portra.develop_scan.keep_color, "a negative is unchanged");
}

void test_reversal_stage_exposure_is_real() {
    const auto stock = reversal_test::fixture_stock(true);
    const float normal = reversal_test::tone_out(reversal_test::solve(stock, 0.0F), 0.18F);
    const float plus_one = reversal_test::tone_out(reversal_test::solve(stock, 1.0F), 0.36F);
    check(plus_one - normal > 0.05F, "a stop over makes a thin, brighter slide");
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto portra = dfee::load_film_stock_profile(stocks / "portra_400.yaml");
    const float p0 = reversal_test::tone_out(reversal_test::solve(portra, 0.0F), 0.18F);
    const float p1 = reversal_test::tone_out(reversal_test::solve(portra, 1.0F), 0.36F);
    check(std::abs(p1 - p0) < 0.02F, "a negative a stop over is printed back");
}

void test_reversal_auto_scan_keeps_color() {
    dfee::Image warm(32, 32, 3);
    for (std::size_t i = 0; i < warm.pixel_count(); ++i) {
        const float k = 0.6F + 0.8F * static_cast<float>(i % 32U) / 31.0F;
        warm.pixels[i * 3 + 0] = 0.20F * k;
        warm.pixels[i * 3 + 1] = 0.18F * k;
        warm.pixels[i * 3 + 2] = 0.15F * k;
    }
    dfee::DevelopScanParams p;
    p.auto_scan = true;
    const auto neg = dfee::estimate_scan_baseline(warm, p);
    check(std::abs(neg.balance_a) + std::abs(neg.balance_b) > 1e-3F, "a negative's cast is balanced out");
    p.keep_color = true;
    const auto slide = dfee::estimate_scan_baseline(warm, p, std::array<float, 2>{0.01F, 0.01F});
    check(slide.balance_a == 0.0F && slide.balance_b == 0.0F, "a slide's colour is kept");
    check(slide.black_l == neg.black_l && slide.white_l == neg.white_l, "a slide still gets levels");
}

void test_reversal_extremes() {
    const auto stock = reversal_test::fixture_stock(true);
    for (const float ev : {-3.0F, 3.0F}) {
        const auto plan = reversal_test::solve(stock, ev);
        const auto out = dfee::FilmRenderer().apply_film_tone_response(reversal_test::ramp(256, std::exp2(ev)), plan.film_response);
        float previous = -1.0F;
        for (int i = 0; i < 256; ++i) {
            const float v = out.pixels[static_cast<std::size_t>(i) * 3U + 1U];
            check(std::isfinite(v) && v >= 0.0F && v >= previous - 1e-5F, "slide ramp is finite and monotone at +-3 EV");
            previous = v;
        }
    }
}

void test_reversal_rendered_input_blend() {
    const auto stock = reversal_test::fixture_stock(true);
    auto plan = reversal_test::solve(stock, 0.0F);
    const float input = 0.30F;
    plan.film_response.tone_response_strength = 1.0F;
    const float full = reversal_test::tone_out(plan, input);
    plan.film_response.tone_response_strength = 0.5F;
    const float half = reversal_test::tone_out(plan, input);
    check((half - input) * (full - input) > 0.0F && std::abs(half - input) < std::abs(full - input),
          "a rendered input is blended toward the slide, not double-mapped");
    plan.film_response.tone_response_strength = 0.0F;
    check(reversal_test::tone_out(plan, input) == input, "zero strength is identity");
}

void test_reversal_stock_tables_load() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    int loaded = 0;
    for (const char* name : {"kodachrome_64", "kodachrome_25", "ektachrome_100", "provia_100f", "velvia_50", "velvia_100", "astia_100"}) {
        const auto tables = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / (std::string(name) + ".yaml")));
        if (!tables) continue;
        ++loaded;
        const auto& m = tables->mirrored;
        for (std::size_t c = 0; c < 3; ++c) {
            check(m.density[c].back() >= 3.0F && m.density[c].front() <= 0.3F, std::string(name) + ": D-max >= 3.0 and clear film <= 0.3");
            for (std::size_t i = 1; i < m.density[c].size(); ++i)
                check(m.density[c][i] >= m.density[c][i - 1], std::string(name) + ": slide density falls with exposure");
        }
    }
    check(dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "kodachrome_64.yaml")).has_value(),
          "Kodachrome 64 carries data-sheet tables");
    const auto v100 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "velvia_100.yaml"));
    check(v100.has_value(), "Velvia 100 carries data-sheet tables");
    if (v100) {
        const auto& d = v100->mirrored.density;   // back() is the dense (unexposed) end
        check(d[1].back() > d[2].back() && d[2].back() > d[0].back(), "Velvia 100 D-max order G > B > R (AF3-202E)");
        check(std::abs(d[1].back() - 3.8F) < 0.15F && std::abs(d[0].back() - 3.35F) < 0.15F, "Velvia 100 D-max matches the sheet");
    }
    const auto p100 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "provia_100f.yaml"));
    check(p100.has_value(), "Provia 100F carries data-sheet tables");
    if (p100) {
        const auto& d = p100->mirrored.density;   // back() is the dense (unexposed) end
        check(d[1].back() > d[2].back() && d[2].back() > d[0].back(), "Provia 100F D-max order G > B > R (163AR0129B)");
        check(std::abs(d[1].back() - 3.42F) < 0.1F && std::abs(d[0].back() - 3.28F) < 0.1F, "Provia 100F D-max matches the sheet");
    }
    const auto a100 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "astia_100.yaml"));
    check(a100.has_value(), "Astia 100F carries data-sheet tables");
    if (a100) {
        const auto& d = a100->mirrored.density;   // back() is the dense (unexposed) end
        check(d[2].back() > d[1].back() && d[1].back() > d[0].back(), "Astia 100F D-max order B > G > R (AF3-149E)");
        check(std::abs(d[2].back() - 3.5F) < 0.1F && std::abs(d[0].back() - 3.3F) < 0.1F, "Astia 100F D-max matches the sheet");
    }
    const auto v50 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "velvia_50.yaml"));
    check(v50.has_value(), "Velvia 50 carries data-sheet tables");
    if (v50) {
        const auto& d = v50->mirrored.density;   // back() is the dense (unexposed) end
        check(d[1].back() > d[2].back() && d[2].back() > d[0].back(), "Velvia 50 D-max order G > B > R (RVP 50 bulletin)");
        check(std::abs(d[1].back() - 3.8F) < 0.1F && std::abs(d[0].back() - 3.34F) < 0.1F, "Velvia 50 D-max matches the sheet");
    }
    const auto k25 = dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / "kodachrome_25.yaml"));
    check(k25.has_value(), "Kodachrome 25 carries data-sheet tables");
    if (k25) {
        const auto& d = k25->mirrored.density;   // back() is the dense (unexposed) end
        check(d[0].back() > d[1].back() && d[1].back() > d[2].back(), "Kodachrome 25 D-max order R > G > B (E-55)");
        check(std::abs(d[0].back() - 3.74F) < 0.1F && std::abs(d[2].back() - 3.31F) < 0.1F, "Kodachrome 25 D-max matches the sheet");
    }
    std::printf("test_reversal_stock_tables_load passed (%d stocks)\n", loaded);
}

void test_reversal_clear_film_is_white() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    for (const char* name : {"kodachrome_64", "ektachrome_100", "velvia_100", "provia_100f", "astia_100", "velvia_50", "kodachrome_25"}) {
        const auto t =*dfee::load_reversal_density_tables(dfee::load_film_stock_profile(stocks / (std::string(name) + ".yaml")));
        const auto white = dfee::reversal_pixel(t, {}, 1e4F, 1e4F, 1e4F);
        const auto grey = dfee::reversal_pixel(t, {}, 0.18F, 0.18F, 0.18F);
        const float wmax = std::max({white[0], white[1], white[2]}), wmin = std::min({white[0], white[1], white[2]});
        check(wmin > 0.9F * wmax, std::string(name) + ": clear film projects to neutral white");
        for (int c = 0; c < 3; ++c) check(std::abs(grey[c] - 0.18F) < 0.01F, std::string(name) + ": mid-grey projects neutral");
    }
}

void test_reversal_raw_highlights_end_at_clear_film() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto stock = dfee::load_film_stock_profile(stocks / "kodachrome_64.yaml");
    const auto t = *dfee::load_reversal_density_tables(stock);
    const float clear = dfee::reversal_pixel(t, {}, 1e4F, 1e4F, 1e4F)[1];
    const auto plan = reversal_test::solve(stock, 3.0F);
    check(reversal_test::tone_out(plan, 8.0F) <= clear * 1.02F, "a RAW slide's highlights end at clear film");
}

void test_reversal_tiff_exposure_headroom() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto stock = dfee::load_film_stock_profile(stocks / "kodachrome_64.yaml");
    const auto t = *dfee::load_reversal_density_tables(stock);
    const float clear = dfee::reversal_pixel(t, {}, 1e4F, 1e4F, 1e4F)[1];
    auto plan = reversal_test::solve(stock, 2.0F, "rendered");
    plan.film_response.tone_response_strength = 0.3F;
    plan.film_response.preserve_film_exposure_headroom = true;
    plan.film_response.material_exposure_ev = 2.0F;
    check(reversal_test::tone_out(plan, 4.0F) <= clear * 1.05F, "a TIFF slide pushed over thins to clear film, not past it");
    plan.film_response.preserve_film_exposure_headroom = false;
    check(reversal_test::tone_out(plan, 0.18F) > 0.0F, "headroom off still renders");
}

// Byte-identity golden for the stocks the black-and-white negative stage must not touch. The
// expected hashes were captured from the code before the stage existed (6c9bfdf0); they are
// not a rebaseline.
void test_bw_stage_leaves_other_stocks() {
    constexpr int kW = 64, kH = 16;
    dfee::Image ramp(kW, kH, 3);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const float v = 0.18F * std::exp2(-8.0F + 11.0F * static_cast<float>(x) / static_cast<float>(kW - 1)) *
                            (1.0F + 0.02F * static_cast<float>(y));
            ramp.at(x, y, 0) = v * 1.10F;
            ramp.at(x, y, 1) = v;
            ramp.at(x, y, 2) = v * 0.85F;
        }
    }
    dfee::ZoneMasks zone_masks;
    for (auto& zone : zone_masks.zones) zone = dfee::LuminanceImage(kW, kH);
    zone_masks.exposure_ev = dfee::LuminanceImage(kW, kH);
    dfee::SpatialMasks spatial_masks;
    spatial_masks.grain_receptivity_mask = dfee::LuminanceImage(kW, kH);
    spatial_masks.halation_source_mask = dfee::LuminanceImage(kW, kH);
    spatial_masks.halation_receiver_mask = dfee::LuminanceImage(kW, kH);
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const std::array<std::pair<const char*, std::uint64_t>, 11> expected{{
        {"tmax_400", 1944728871977996643ULL},
        {"delta_100", 6649554397868618674ULL},
        {"delta_400", 848793634870764150ULL},
        {"delta_3200", 9033340689732346851ULL},
        {"fp4_plus_125", 4858539306513030595ULL},
        {"pan_f_plus_50", 9646574362295706508ULL},
        {"neopan_acros_100", 10645509563001886853ULL},
        {"eastman_double_x", 9703054462148889595ULL},
        {"portra_400", 13629108838490842522ULL},
        {"provia_100f", 13759133876656243810ULL},
        {"kodachrome_25", 17698245229692521315ULL},
    }};
    std::vector<std::uint64_t> got;
    for (const auto& [name, hash] : expected) {
        const auto plan = reversal_test::solve(dfee::load_film_stock_profile(stocks / (std::string(name) + ".yaml")), 0.0F);
        got.push_back(print_test::image_hash(dfee::FilmRenderer().render(ramp, zone_masks, spatial_masks, plan)));
        if (got.back() != hash) std::cout << "  bw byte-identity: " << name << " hash " << got.back() << "ULL\n";
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        check(got[i] == expected[i].second,
              std::string(expected[i].first) + ": filmic_v5 render is byte-identical to before the black-and-white stage");
    }
}

namespace bw_test {
dfee::BwDevelopedCurve develop(float push, float recentre_ev = 0.0F) {
    dfee::BwScanSettings s;
    s.push_stops = push;
    s.recentre_ev = recentre_ev;
    return dfee::bw_develop(synthetic_tables(), s);
}
// d log10(display) / d log10(H) at `rel` (scene / mid-grey), central difference.
float scan_slope(const dfee::BwDevelopedCurve& c, float rel) {
    constexpr float kStep = 0.05F;   // log10 H
    const float hi = dfee::bw_scan_pixel(c, rel * std::pow(10.0F, kStep));
    const float lo = dfee::bw_scan_pixel(c, rel * std::pow(10.0F, -kStep));
    return (std::log10(hi) - std::log10(lo)) / (2.0F * kStep);
}
// Developed density at `ev` stops from the grey exposure.
float density_at_ev(const dfee::BwDevelopedCurve& c, float ev) {
    return dfee::bw_curve_density(c, c.grey_log_h + std::log10(2.0F) * ev);
}
// A plan that runs only the black-and-white stage, at full strength.
dfee::FilmResponsePlan stage_plan(const dfee::BwDevelopedCurve& c) {
    dfee::FilmResponsePlan plan;
    plan.use_bw_negative_stage = true;
    plan.bw_curve = std::make_shared<const dfee::BwDevelopedCurve>(c);
    plan.tone_response_strength = 1.0F;
    plan.scene_midtone_anchor = 0.18F;
    plan.scene_exposure_shift = 0.0F;
    return plan;
}
float stage_out(const dfee::FilmResponsePlan& plan, float v) {
    dfee::Image img(1, 1, 3);
    img.pixels = {v, v, v};
    const auto out = dfee::FilmRenderer().apply_film_tone_response(img, plan);
    check(out.pixels[0] == out.pixels[1] && out.pixels[1] == out.pixels[2], "the black-and-white stage writes grey");
    return out.pixels[0];
}
// Tri-X 400's profile with the synthetic family as its bw_negative_density block.
dfee::FilmStockProfile tri_x_fixture() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    auto stock = dfee::load_film_stock_profile(stocks / "tri_x_400.yaml");
    const auto strip = [](auto& map) {
        for (auto it = map.begin(); it != map.end();)
            it = it->first.rfind("bw_negative_density.", 0) == 0 ? map.erase(it) : std::next(it);
    };
    strip(stock.numeric_arrays);
    strip(stock.numeric_values);
    strip(stock.string_values);
    const auto block = synthetic_profile();
    for (const auto& [k, v] : block.numeric_arrays) stock.numeric_arrays[k] = v;
    for (const auto& [k, v] : block.numeric_values) stock.numeric_values[k] = v;
    return stock;
}
}  // namespace bw_test

namespace bw_test {
// A straight-line negative of contrast index kBwReferenceCI, one development time, scanned with
// Film contrast neutral (grade multiplier 1).
dfee::BwDevelopedCurve reference_curve() {
    std::vector<float> log_h;
    std::vector<float> row;
    for (int i = 0; i <= 50; ++i) {
        log_h.push_back(-4.0F + 0.1F * static_cast<float>(i));
        row.push_back(kBaseFog + dfee::kBwReferenceCI * (log_h.back() + 4.0F));
    }
    const auto t = dfee::build_bw_negative_tables(log_h, {6.0F}, {row}, kBaseFog, 6.0F,
                                                  {6.0F, 6.0F, 6.0F, 6.0F, 6.0F}, 400.0F);
    return dfee::bw_develop(t, dfee::BwScanSettings{});
}
}  // namespace bw_test

void test_bw_scan_reference_slope() {
    const auto c = bw_test::reference_curve();
    check(std::abs(c.grade - dfee::kBwScanGrade) < 1e-6F, "neutral Film contrast uses the shared scan grade");
    const float slope = bw_test::scan_slope(c, 1.0F);
    check(std::abs(slope - dfee::kBwReferencePrintGradient) < 1e-3F,
          "a reference-contrast negative prints the reference mid-scale gradient");
    check(std::abs(dfee::bw_scan_pixel(c, 1.0F) - 0.18F) < 1e-5F, "mid-grey prints at display mid-grey");
}

// Stages after the film (halation and bloom sources, colour placement, the print-back readout)
// see the black-and-white stage's Auto scan exactly as they saw the generic negative stage's.
void test_bw_auto_scan_visible_to_other_stages() {
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    // Tri-X 400 with its bw_negative_density.* keys erased runs the generic negative stage.
    auto old_stock = dfee::load_film_stock_profile(stocks / "tri_x_400.yaml");
    const auto strip = [](auto& map) {
        for (auto it = map.begin(); it != map.end();)
            it = it->first.rfind("bw_negative_density.", 0) == 0 ? map.erase(it) : std::next(it);
    };
    strip(old_stock.numeric_arrays);
    strip(old_stock.numeric_values);
    strip(old_stock.string_values);
    for (const float ev : {2.0F, -1.5F}) {
        const auto bw = reversal_test::solve(bw_test::tri_x_fixture(), ev).film_response;
        const auto old = reversal_test::solve(old_stock, ev).film_response;
        check(bw.use_bw_negative_stage && old.use_negative_stage, "the comparison is black-and-white stage against negative stage");
        check(dfee::scan_recentre_ev(old) != 0.0F, "Auto scan prints the negative back");
        check(dfee::scan_recentre_ev(bw) == dfee::scan_recentre_ev(old), "the stage reports the same print-back to later stages");
        check(bw.recentre_ref_ev == old.recentre_ref_ev, "print_back_ev reads the same value");
        check(dfee::colour_stage_exposure_ev(bw) == dfee::colour_stage_exposure_ev(old), "colour placement is unchanged");
        dfee::FilmicHalationSource source;
        source.glow = {0.25F, 1.0F};
        check(dfee::exposed_halation_source(source, bw).glow == dfee::exposed_halation_source(source, old).glow,
              "the halation source is printed back as before");
    }
}

void test_bw_paper_highlight_toe() {
    const auto c = bw_test::reference_curve();
    float previous = dfee::bw_scan_pixel(c, 1.0F);
    for (int i = 1; i <= 16; ++i) {
        const float v = dfee::bw_scan_pixel(c, std::exp2(0.25F * static_cast<float>(i)));
        check(v > previous && v <= 1.0F, "highlights keep separating up to +4 EV, below paper white");
        previous = v;
    }
    const float s2 = bw_test::scan_slope(c, 4.0F);
    const float s3 = bw_test::scan_slope(c, 8.0F);
    const float s4 = bw_test::scan_slope(c, 16.0F);
    check(s4 < s3 && s3 < s2, "the paper toe flattens toward white");
    check(s4 > 0.0F && s4 < 0.1F * dfee::kBwReferencePrintGradient, "the highlight slope tends to 0 at the top");
    check(dfee::bw_scan_pixel(c, 1e6F) <= 1.0F, "far highlights stay at or below paper white");
}

void test_bw_push_raises_upper_contrast() {
    const auto normal = bw_test::develop(0.0F);
    const auto pushed = bw_test::develop(1.0F);
    const float range0 = bw_test::density_at_ev(normal, 2.0F) - bw_test::density_at_ev(normal, -2.0F);
    const float range1 = bw_test::density_at_ev(pushed, 2.0F) - bw_test::density_at_ev(pushed, -2.0F);
    check(range1 > range0, "a push raises the negative's density range");
    const float shadow_gain = bw_test::density_at_ev(pushed, -3.0F) - bw_test::density_at_ev(normal, -3.0F);
    check(shadow_gain < range1 - range0, "a push adds less shadow density than contrast");
}

void test_bw_midgrey_pinned_across_push() {
    for (const float recentre : {0.0F, -1.0F}) {
        const float ref = dfee::bw_scan_pixel(bw_test::develop(0.0F, recentre), std::exp2(recentre));
        for (const float push : {-2.0F, -1.0F, 1.0F, 2.0F}) {
            const float v = dfee::bw_scan_pixel(bw_test::develop(push, recentre), std::exp2(recentre));
            check(std::abs(v - ref) < 1e-4F, "Push/Pull never changes the printed mid-grey");
        }
    }
}

void test_bw_auto_scan_recentres_not_contrast() {
    const auto normal = bw_test::develop(0.0F, -1.0F);
    check(std::abs(dfee::bw_scan_pixel(normal, 0.5F) - 0.18F) < 1e-3F, "Auto scan prints a stop-under negative's grey at 0.18");
    const auto pushed = bw_test::develop(1.0F, -1.0F);
    check(bw_test::scan_slope(pushed, 0.5F) > bw_test::scan_slope(normal, 0.5F), "Auto scan keeps a pushed negative contrastier");
}

void test_bw_no_floor_and_shadow_lift() {
    const auto c = bw_test::develop(0.0F);
    check(dfee::bw_scan_pixel(c, std::exp2(-8.0F)) < 0.002F, "eight stops under prints black, not a grey floor");
    float previous = dfee::bw_scan_pixel(c, 1.0F);
    for (int i = 1; i <= 40; ++i) {
        const float v = dfee::bw_scan_pixel(c, std::exp2(-0.25F * static_cast<float>(i)));
        check(v < previous || previous == 0.0F, "black-and-white shadows darken strictly until black");
        check(v >= 0.0F, "black-and-white shadows stay non-negative");
        previous = v;
    }
    auto plan = bw_test::stage_plan(c);
    const float flat = bw_test::stage_out(plan, 0.02F);
    plan.shadow_lift_norm = 0.5F;
    check(bw_test::stage_out(plan, 0.0F) == 0.0F, "Shadow lift keeps true black");
    check(bw_test::stage_out(plan, 0.02F) > flat, "Shadow lift lifts the shadows");
}

void test_bw_stage_extremes_finite() {
    for (const float push : {-2.0F, 0.0F, 2.0F}) {
        const auto c = bw_test::develop(push);
        const auto plan = bw_test::stage_plan(c);
        float previous = -1.0F;
        for (const float v : {0.0F, 1e-12F, 0.18F * std::exp2(-8.0F), 0.18F, 0.18F * std::exp2(8.0F), 1e6F}) {
            const float direct = dfee::bw_scan_pixel(c, v / 0.18F);
            const float out = bw_test::stage_out(plan, v);
            check(std::isfinite(direct) && direct >= 0.0F && direct <= 1.0F, "bw scan is finite in [0,1] at extremes");
            check(std::isfinite(out) && out >= 0.0F && out <= 1.0F, "bw stage is finite in [0,1] at extremes");
            check(out >= previous, "bw stage is monotone in input");
            previous = out;
        }
    }
}

void test_bw_stage_film_exposure_once() {
    const auto stock = bw_test::tri_x_fixture();
    const auto solve = [&](float ev, bool scan_auto) {
        auto controls = reversal_test::v5_controls(ev);
        controls.scan_auto = scan_auto;
        dfee::SolverInput input;
        input.tonal_distribution.midtone_anchor = 0.18F;
        input.provenance.input_kind = "developed_raw";
        return dfee::RenderPlanSolver().solve(input, stock, controls);
    };
    const auto plan0 = solve(0.0F, false);
    const auto plan1 = solve(1.0F, false);
    const auto& f = plan1.film_response;
    check(f.use_bw_negative_stage && f.bw_curve != nullptr, "a monochrome stock with the block uses the black-and-white stage");
    check(!f.use_negative_stage && f.recentre_ref_ev == 0.0F && !f.use_reversal_stage, "the generic negative stage is off");
    check(f.tone_response_strength == 1.0F, "the stage runs at Strength");
    check(!plan1.material_effects.grain_on_negative, "black-and-white grain keeps its display stage");
    // Film exposure +1 reaches the stage as a pixel one stop brighter (the pre-film gain).
    const float placement = std::exp2(f.scene_exposure_shift);
    const float once = dfee::bw_scan_pixel(*f.bw_curve, 2.0F * placement);
    const float twice = dfee::bw_scan_pixel(*f.bw_curve, 4.0F * placement);
    const float out = reversal_test::tone_out(plan1, 0.36F);
    check(std::abs(out - once) < 2e-3F * std::max(once, 0.18F), "Film exposure +1 prints one stop of the developed curve brighter");
    check(std::abs(out - twice) > 0.02F, "Film exposure is not applied twice");
    check(std::abs(out - reversal_test::tone_out(plan0, 0.36F)) < 1e-6F, "Film exposure does not also move the stage placement");
    check(out > reversal_test::tone_out(plan0, 0.18F) + 0.02F, "a stop over without Auto scan prints brighter");
    const auto auto1 = solve(1.0F, true);
    check(auto1.film_response.use_bw_negative_stage && !auto1.film_response.use_negative_stage,
          "Auto scan recentres inside the black-and-white curve, not the generic negative stage");
    check(std::abs(reversal_test::tone_out(auto1, 0.36F) - reversal_test::tone_out(plan0, 0.18F)) < 2e-3F,
          "Auto scan prints a stop-over negative back to normal");
    const std::filesystem::path stocks = std::filesystem::path(DFEE_REPO_ROOT) / "profiles" / "stocks";
    const auto plain = reversal_test::solve(dfee::load_film_stock_profile(stocks / "delta_400.yaml"), 0.0F);
    check(!plain.film_response.use_bw_negative_stage && plain.film_response.use_negative_stage,
          "a monochrome stock without the block keeps today's path");
    // Film exposure -2 and +2: the stage sees the pre-film gain once, with Auto scan off and on.
    const float grey0 = reversal_test::tone_out(plan0, 0.18F);
    for (const float ev : {-2.0F, 2.0F}) {
        const float gain = std::exp2(ev);
        const auto off = solve(ev, false);
        const auto& fo = off.film_response;
        check(fo.use_bw_negative_stage && fo.bw_curve != nullptr, "Film exposure +-2 keeps the black-and-white stage");
        const float place = std::exp2(fo.scene_exposure_shift);
        const float expected = dfee::bw_scan_pixel(*fo.bw_curve, gain * place);
        const float doubled = dfee::bw_scan_pixel(*fo.bw_curve, gain * gain * place);
        const float got = reversal_test::tone_out(off, 0.18F * gain);
        check(std::abs(got - expected) < 2e-3F * std::max(expected, 0.18F),
              "Film exposure " + std::to_string(ev) + " moves mid-grey by exactly two stops of the developed curve");
        check(std::abs(got - doubled) > 0.01F, "Film exposure +-2 is not applied twice");
        check(std::abs(got - grey0) > 0.02F && (ev > 0.0F) == (got > grey0), "Film exposure +-2 without Auto scan moves the print");
        check(std::abs(reversal_test::tone_out(off, 0.18F) - grey0) < 1e-6F, "Film exposure +-2 does not move the stage placement");
        const auto on = solve(ev, true);
        const auto& fa = on.film_response;
        check(fa.use_bw_negative_stage && !fa.use_negative_stage, "Auto scan at +-2 recentres inside the black-and-white curve");
        const float r = dfee::scan_recentre_ev(fa);
        check(r * ev > 0.0F && std::abs(r) <= std::abs(ev) + 1e-4F, "Auto scan at +-2 recentres toward the exposure, within its latitude");
        check(std::abs(fa.bw_curve->pin_density - dfee::bw_curve_density(*fa.bw_curve, fa.bw_curve->grey_log_h + std::log10(2.0F) * r)) < 1e-5F,
              "the pin sits on the developed curve at the recentre exposure");
        const float back = reversal_test::tone_out(on, 0.18F * gain);        check(std::abs(back - grey0) <= std::abs(got - grey0) + 1e-4F, "Auto scan at +-2 prints the negative back toward normal");
        // Within 2 %: the solved placement shift moves the pixel slightly off the pin, where the
        // two-stop-under curve's toe slope differs from normal's (about 1 % at -2 on this family).
        if (std::abs(std::abs(r) - std::abs(ev)) < 1e-4F)
            check(std::abs(back - grey0) < 0.02F * grey0, "a full print-back at " + std::to_string(ev) + " restores mid-grey (" +
                                                              std::to_string(back) + " vs " + std::to_string(grey0) + ")");
    }
}

// A non-finite or negative grey enters the black-and-white stage's table as black, not NaN.
void test_bw_stage_non_finite_input() {
    const auto plan = bw_test::stage_plan(bw_test::develop(0.0F));
    for (const float v : {std::numeric_limits<float>::quiet_NaN(), -1.0F, std::numeric_limits<float>::infinity()}) {
        const float out = bw_test::stage_out(plan, v);
        check(std::isfinite(out) && out >= 0.0F && out <= 1.0F, "bw stage output is finite in [0,1] for a non-finite input");
    }
}

void test_print_density_dispatch() {
    const dfee::FilmRenderer renderer;
    const auto in = print_test::ramp_image(16, 16);
    const auto density = renderer.apply_print_finish(in, print_test::density_plan(false));
    const auto v2 = renderer.apply_print_finish(in, print_test::print_v2_plan());
    check(density.pixels != v2.pixels && density.pixels != in.pixels, "a density plan uses the density print stage");
    const auto plan = print_test::density_plan(false);
    for (const std::size_t px : {std::size_t{0}, std::size_t{100}, std::size_t{255}}) {
        const auto expected = dfee::print_pixel(*plan.density_tables, plan.negative, dfee::PrintSettings{},
                                                in.pixels[px * 3], in.pixels[px * 3 + 1], in.pixels[px * 3 + 2]);
        for (std::size_t c = 0; c < 3; ++c) {
            check(std::abs(density.pixels[px * 3 + c] - expected[c]) < 2e-3F * std::max(1.0F, expected[c]),
                  "the density print stage matches print_pixel");
        }
    }
}

void test_print_auto_timing_exposure_invariance() {
    const dfee::FilmRenderer renderer;
    const auto mid = [](const dfee::Image& img) {   // centre column pixel = scene mid-grey at ev 0
        const std::size_t b = (16U * 32U + 16U) * 3U;
        return 0.2126F * img.pixels[b] + 0.7152F * img.pixels[b + 1] + 0.0722F * img.pixels[b + 2];
    };
    const float auto0 = mid(renderer.apply_print_finish(print_test::film_frame(0.0F), print_test::density_plan(true)));
    const float auto1 = mid(renderer.apply_print_finish(print_test::film_frame(1.0F), print_test::density_plan(true)));
    const float off0 = mid(renderer.apply_print_finish(print_test::film_frame(0.0F), print_test::density_plan(false)));
    const float off1 = mid(renderer.apply_print_finish(print_test::film_frame(1.0F), print_test::density_plan(false)));
    check(std::abs(auto1 / auto0 - 1.0F) < 0.15F, "auto timing prints two exposures alike");
    check(off1 / off0 > 1.40F, "without auto timing an overexposed negative prints brighter");
}

void test_print_gate_non_negative() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto print_2383 = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    const dfee::RenderPlanSolver solver;
    for (const char* id : {"velvia_50", "kodachrome_64", "hp5_plus"}) {
        const auto stock = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / (std::string(id) + ".yaml"));
        check(!solver.solve(input, stock, {}, &print_2383).print_finish.has_value(),
              std::string("print films print only from colour negatives: ") + id);
    }
    const auto v250d = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "vision3_250d.yaml");
    const auto plan = solver.solve(input, v250d, {}, &print_2383);
    check(plan.print_finish.has_value() && plan.print_finish->use_print_density && plan.print_finish->density_tables.has_value(),
          "Vision3 250D prints through the 2383 density model");
    check(plan.print_finish->negative.curve.gamma == plan.film_response.characteristic_curve.gamma &&
              plan.print_finish->negative.tone_strength == plan.film_response.tone_response_strength,
          "the print inverts the camera stock's own tone curve");
}

// The session changes the film stage after solve (a developed TIFF softens the tone
// strength; Shadows, Film exposure headroom). The print must invert the film stage that
// actually ran, or it reads the wrong exposure: on a TIFF at 80, +2 EV came back as
// about +3.8 stops and printed near paper white.
void test_print_inversion_follows_render_plan() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto print_2383 = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    const auto v250d = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "vision3_250d.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    dfee::SolverControls controls;   // as the desktop's filmic_v4 sets them
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    auto plan = dfee::RenderPlanSolver{}.solve(input, v250d, controls, &print_2383);
    check(plan.print_finish.has_value() && plan.film_response.use_characteristic_curve,
          "250D + 2383 has a print plan on the characteristic curve");
    struct Case { float strength; float shadow_lift; bool headroom; float material_ev; };
    const Case cases[] = {{0.44F, 0.0F, false, 0.0F}, {0.44F, 0.4F, false, 0.0F}, {0.44F, 0.0F, true, 1.0F}};
    const dfee::FilmRenderer renderer;
    for (const auto& c : cases) {
        plan.film_response.tone_response_strength = c.strength;
        plan.film_response.shadow_lift_norm = c.shadow_lift;
        plan.film_response.preserve_film_exposure_headroom = c.headroom;
        plan.film_response.material_exposure_ev = c.material_ev;
        dfee::sync_print_inversion(plan);
        for (const float stops : {-2.0F, 0.0F, 1.0F, 2.0F}) {
            const float luma = 0.18F * std::exp2(stops);
            dfee::Image grey(1, 1, 3);
            grey.pixels = {luma, luma, luma};
            const auto film = renderer.apply_film_tone_response(grey, plan.film_response);
            // Luminance only: the stock's own crossover tints a grey pixel, which the print keeps.
            const float film_y = 0.2126F * film.pixels[0] + 0.7152F * film.pixels[1] + 0.0722F * film.pixels[2];
            const float got = dfee::invert_film_tone(plan.print_finish->negative, film_y);
            const float expected = std::log2(luma / plan.film_response.scene_midtone_anchor) + plan.film_response.scene_exposure_shift;
            // The image stage uses the same inversion through a lookup table. Checked below the
            // headroom dip: at its peak the lowest-exposure inverse jumps inside one table cell.
            if (stops < 1.5F) {
                auto pf = *plan.print_finish;
                pf.auto_timing = false;
                const auto printed = renderer.apply_print_finish(film, pf);
                const auto direct = dfee::print_pixel(*pf.density_tables, pf.negative, dfee::PrintSettings{},
                                                      film.pixels[0], film.pixels[1], film.pixels[2]);
                check(std::abs(printed.pixels[1] - direct[1]) < 4e-3F * std::max(1.0F, direct[1]),
                      "the print image stage uses the synced inversion (stops " + std::to_string(stops) + ")");
            }
            check(std::abs(got - expected) < 0.05F,
                  "print inverts the film stage that ran (strength " + std::to_string(c.strength) + ", lift " +
                      std::to_string(c.shadow_lift) + ", headroom " + std::to_string(c.headroom) + ", stops " +
                      std::to_string(stops) + "): got " + std::to_string(got) + " stops, want " + std::to_string(expected));
        }
    }
}

// The print rebuilds its inversion table on every render (twice with Auto timing), so the
// build must stay cheap: a tiny frame is almost all table build.
void test_print_lut_build_budget() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto print_2383 = dfee::load_print_stock_profile(repo_root / "profiles" / "print_stocks" / "kodak_2383.yaml");
    const auto v250d = dfee::load_film_stock_profile(repo_root / "profiles" / "stocks" / "vision3_250d.yaml");
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.characteristic_pipeline = true;
    controls.scene_analysis_v2 = true;
    auto plan = dfee::RenderPlanSolver{}.solve(input, v250d, controls, &print_2383);
    plan.film_response.tone_response_strength = 0.44F;   // developed TIFF at 80
    dfee::sync_print_inversion(plan);
    dfee::Image tiny(2, 2, 3);
    tiny.pixels.assign(12, 0.18F);
    const dfee::FilmRenderer renderer;
    double best_ms = 1e9;
    for (int run = 0; run < 5; ++run) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto out = renderer.apply_print_finish(tiny, *plan.print_finish);
        const auto t1 = std::chrono::steady_clock::now();
        check(std::isfinite(out.pixels[0]), "the tiny print is finite");
        best_ms = std::min(best_ms, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    check(best_ms < 8.0, "the print's lookup tables build in under 8 ms (took " + std::to_string(best_ms) + " ms)");
}

void test_print_summary_pipeline() {
    // Auto timing is off by default: RAW placement has already exposed the frame, and
    // grey-world timing pulled scene colour (a green garden went magenta).
    check(!dfee::NativePreviewRenderRequest{}.print_auto_timing && !dfee::SolverControls{}.print_auto_timing,
          "print auto timing is off by default");
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    dfee::EngineSession session(repo_root);
    const auto profiles = session.list_profiles();
    bool saw_2383 = false, saw_3510 = false;
    for (const auto& p : profiles.print_stocks) {
        if (p.print_stock_id == "kodak_2383") {
            saw_2383 = true;
            check(p.pipeline == "print_density_v1", "2383 lists the density pipeline");
            check(p.default_timing == std::array<float, 4>{0.0F, 0.0F, 1.0F, 2.0F},
                  "2383's default timing is the warm Hollywood print (M +1, Y +2)");
        }
        if (p.print_stock_id == "fuji_3510") {
            saw_3510 = true;
            check(p.pipeline == "print_v2", "3510 stays on print_v2");
        }
    }
    check(saw_2383 && saw_3510, "print stock summaries list 2383 and 3510");
}

// Matte paper finish = the former Editorial Matte print stock, unchanged.
void test_paper_finish_matches_editorial_matte() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto paper = dfee::load_print_stock_profile(repo_root / "profiles" / "paper_finishes" / "matte.yaml");
    check(paper.print_stock_id == "matte" && paper.print_stock_name == "Matte", "matte paper finish profile");
    const auto plan = dfee::RenderPlanSolver().paper_finish_plan(paper);
    const dfee::FilmRenderer renderer;
    const auto out = renderer.apply_print_finish(print_test::ramp_image(16, 16), plan);
    // Captured from print_stock = editorial_matte (portra_400, default controls) before the move.
    check(print_test::image_hash(out) == 14946557644124420478ULL, "Matte renders exactly as Editorial Matte did");
}

void test_paper_finish_keeps_black() {
    const std::filesystem::path repo_root = DFEE_REPO_ROOT;
    const auto plan = dfee::RenderPlanSolver().paper_finish_plan(
        dfee::load_print_stock_profile(repo_root / "profiles" / "paper_finishes" / "matte.yaml"));
    const dfee::FilmRenderer renderer;
    auto img = print_test::ramp_image(16, 1);
    img.pixels[0] = img.pixels[1] = img.pixels[2] = 0.0F;
    const auto out = renderer.apply_print_finish(img, plan);
    const auto lum = [&](std::size_t px) {
        return 0.2126F * out.pixels[px * 3] + 0.7152F * out.pixels[px * 3 + 1] + 0.0722F * out.pixels[px * 3 + 2];
    };
    for (std::size_t px = 1; px < 16; ++px) check(lum(0) <= lum(px), "a black input stays the darkest matte output");
}

void test_geometry_map_matches_apply_geometry() {
    const int src_w = 301;
    const int src_h = 199;
    dfee::Image image(src_w, src_h, 3);
    std::fill(image.pixels.begin(), image.pixels.end(), 0.0F);
    const dfee::Point2 dot{217.0F, 61.0F};
    for (int c = 0; c < 3; ++c) image.at(217, 61, c) = 1.0F;

    std::vector<dfee::GeometryParams> cases(7);
    cases[1].flip_h = true;
    cases[2].rotate_quadrant = 1;
    cases[3].rotate_quadrant = 3; cases[3].flip_v = true;
    cases[4].straighten_deg = 7.5F;
    cases[5].straighten_deg = -12.0F;
    cases[5].crop_x = 0.1F; cases[5].crop_y = 0.05F; cases[5].crop_w = 0.7F; cases[5].crop_h = 0.8F;
    cases[6].rotate_quadrant = 2; cases[6].straighten_deg = 4.0F;
    cases[6].crop_x = 0.2F; cases[6].crop_y = 0.2F; cases[6].crop_w = 0.5F; cases[6].crop_h = 0.5F;

    for (std::size_t i = 0; i < cases.size(); ++i) {
        const auto& g = cases[i];
        const std::string label = "geometry case " + std::to_string(i);
        const dfee::Image out = dfee::apply_geometry(image, g);
        check(dfee::geometry_output_size(src_w, src_h, g) == std::make_pair(out.width, out.height),
              label + ": predicted size matches apply_geometry");
        int bx = -1;
        int by = -1;
        float best = -1.0F;
        for (int y = 0; y < out.height; ++y) {
            for (int x = 0; x < out.width; ++x) {
                if (out.at(x, y, 1) > best) { best = out.at(x, y, 1); bx = x; by = y; }
            }
        }
        const dfee::Point2 mapped = dfee::map_source_to_output(g, src_w, src_h, dot);
        check(mapped.x >= 0.0F && mapped.y >= 0.0F && mapped.x < static_cast<float>(out.width) &&
                  mapped.y < static_cast<float>(out.height),
              label + ": the dot stays inside the output");
        check(best > 0.2F, label + ": the dot survives resampling");
        check(std::hypot(mapped.x - static_cast<float>(bx), mapped.y - static_cast<float>(by)) <= 1.0F,
              label + ": source-to-output lands on the dot (mapped " + std::to_string(mapped.x) + "," +
                  std::to_string(mapped.y) + " found " + std::to_string(bx) + "," + std::to_string(by) + ")");
        const dfee::Point2 back = dfee::map_output_to_source(g, src_w, src_h, mapped);
        check(std::hypot(back.x - dot.x, back.y - dot.y) <= 0.01F, label + ": output-to-source round trips");
    }
    std::printf("test_geometry_map_matches_apply_geometry passed\n");
}

void test_spot_mode_names() {
    for (const auto mode : {dfee::SpotMode::Auto, dfee::SpotMode::Repair, dfee::SpotMode::Heal, dfee::SpotMode::Clone}) {
        const auto parsed = dfee::parse_spot_mode(dfee::spot_mode_name(mode));
        check(parsed.has_value() && *parsed == mode, "spot mode name round-trips");
    }
    check(dfee::spot_mode_name(dfee::SpotMode::Repair) == "repair", "repair is spelled repair");
    check(!dfee::parse_spot_mode("x").has_value(), "unknown spot mode is rejected");
    std::printf("test_spot_mode_names passed\n");
}


// Spot-removal fixtures: sum-of-sines texture (same in all channels) plus per-channel
// Gaussian noise of sigma 0.004 around 0.18 linear.
constexpr float kSpotNoise = 0.004F;

dfee::Image spot_texture_wh(const int width, const int height, const unsigned seed, const float noise_sigma,
                            const bool sines, const float gradient = 0.0F) {
    dfee::Image img(width, height, 3);
    std::mt19937 rng(seed);
    std::normal_distribution<float> noise(0.0F, noise_sigma);
    constexpr float two_pi = 6.2831853F;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float fx = static_cast<float>(x);
            const float fy = static_cast<float>(y);
            float base = 0.18F + gradient * (fx - 0.5F * static_cast<float>(width));
            if (sines) {
                base += 0.02F * std::sin(two_pi * fx / 7.3F + 0.4F) + 0.02F * std::sin(two_pi * fy / 5.9F) +
                        0.015F * std::sin(two_pi * (fx + fy) / 9.1F) + 0.01F * std::sin(two_pi * fx / 150.0F);
            }
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = base + noise(rng);
        }
    }
    return img;
}

dfee::Image spot_texture(const int size, const unsigned seed) {
    return spot_texture_wh(size, size, seed, kSpotNoise, true);
}

float spot_smoothstep(const float e0, const float e1, const float v) {
    const float t = std::clamp((v - e0) / (e1 - e0), 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

// Multiplies a dust shadow into img: alpha(d) = 1 - depth_c * (1 - smoothstep(r/2, r, d)).
void apply_dust(dfee::Image& img, const float cx, const float cy, const float r, const std::array<float, 3> depth) {
    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            const float fall = 1.0F - spot_smoothstep(0.5F * r, r, d);
            for (int c = 0; c < 3; ++c) img.at(x, y, c) *= 1.0F - depth[static_cast<std::size_t>(c)] * fall;
        }
    }
}

dfee::Spot centred_spot_wh(const int width, const int height, const float cx, const float cy, const float r) {
    dfee::Spot spot;
    spot.id = "s1";
    spot.x = (cx + 0.5F) / static_cast<float>(width);
    spot.y = (cy + 0.5F) / static_cast<float>(height);
    spot.radius = r / static_cast<float>(std::max(width, height));
    return spot;
}

dfee::Spot centred_spot(const int size, const float cx, const float cy, const float r) {
    return centred_spot_wh(size, size, cx, cy, r);
}

float disk_rms(const dfee::Image& a, const dfee::Image& b, const float cx, const float cy, const float r) {
    double sum = 0.0;
    int n = 0;
    for (int y = 0; y < a.height; ++y) {
        for (int x = 0; x < a.width; ++x) {
            if (std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy) >= r) continue;
            for (int c = 0; c < 3; ++c) {
                const double e = a.at(x, y, c) - b.at(x, y, c);
                sum += e * e;
                ++n;
            }
        }
    }
    return static_cast<float>(std::sqrt(sum / std::max(1, n)));
}

float disk_highpass_correlation(const dfee::Image& a, const dfee::Image& b, const float cx, const float cy, const float r) {
    auto highpass = [](const dfee::Image& img) {
        cv::Mat g(img.height, img.width, CV_32F);
        for (int y = 0; y < img.height; ++y)
            for (int x = 0; x < img.width; ++x) g.at<float>(y, x) = img.at(x, y, 1);
        cv::Mat low;
        cv::GaussianBlur(g, low, cv::Size(0, 0), 2.0);
        return cv::Mat(g - low);
    };
    const cv::Mat ha = highpass(a);
    const cv::Mat hb = highpass(b);
    double sab = 0, saa = 0, sbb = 0, sa = 0, sb = 0;
    int n = 0;
    for (int y = 0; y < a.height; ++y) {
        for (int x = 0; x < a.width; ++x) {
            if (std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy) >= r) continue;
            const double va = ha.at<float>(y, x);
            const double vb = hb.at<float>(y, x);
            sab += va * vb; saa += va * va; sbb += vb * vb; sa += va; sb += vb; ++n;
        }
    }
    const double cov = sab / n - (sa / n) * (sb / n);
    const double var_a = saa / n - (sa / n) * (sa / n);
    const double var_b = sbb / n - (sb / n) * (sb / n);
    return static_cast<float>(cov / std::sqrt(std::max(1e-12, var_a * var_b)));
}

void test_repair_recovers_texture_under_dust() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, r = 24.0F;
    const dfee::Image clean = spot_texture(size, 11);
    dfee::Image dusty = clean;
    apply_dust(dusty, cx, cy, r, {0.3F, 0.3F, 0.3F});
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, cx, cy, r), size, size);
    check(std::fabs(px.cx - cx) < 1e-3F && std::fabs(px.cy - cy) < 1e-3F && std::fabs(px.r - r) < 1e-3F,
          "spot_to_pixels maps normalised centre and radius to pixel centres");
    const dfee::DustEstimate est = dfee::estimate_dust(dusty, px, 0.98F);
    check(est.valid, "dust estimate is valid on a textured, unclipped background");
    check(est.alpha_min >= 0.62F && est.alpha_min <= 0.78F,
          "alpha_min near the true 0.7 (got " + std::to_string(est.alpha_min) + ")");
    check(est.alpha_spread < 0.03F, "grey dust reads as colourless (spread " + std::to_string(est.alpha_spread) + ")");
    dfee::Image repaired = dusty;
    dfee::repair_dust(repaired, px, est, 1.0F);
    const float rms = disk_rms(repaired, clean, cx, cy, r);
    check(rms < 2.5F * kSpotNoise, "repair restores the texture (rms " + std::to_string(rms) + ")");
    const float corr = disk_highpass_correlation(repaired, clean, cx, cy, r);
    check(corr > 0.9F, "repair keeps the original detail (corr " + std::to_string(corr) + ")");
    std::printf("test_repair_recovers_texture_under_dust passed\n");
}

void test_repair_rejects_coloured_or_clipped() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, r = 24.0F;
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, cx, cy, r), size, size);
    dfee::Image coloured = spot_texture(size, 12);
    apply_dust(coloured, cx, cy, r, {0.3F, 0.1F, 0.1F});
    const dfee::DustEstimate est = dfee::estimate_dust(coloured, px, 0.98F);
    check(est.alpha_spread > 0.08F, "coloured attenuation is flagged (spread " + std::to_string(est.alpha_spread) + ")");
    std::printf("test_repair_rejects_coloured_or_clipped passed\n");
}

void test_repair_rejects_clipped_ring() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, r = 24.0F;
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, cx, cy, r), size, size);
    dfee::Image clipped = spot_texture(size, 13);
    apply_dust(clipped, cx, cy, r, {0.3F, 0.3F, 0.3F});
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            if (d >= r && d <= 1.6F * r) for (int c = 0; c < 3; ++c) clipped.at(x, y, c) = 1.0F;
        }
    }
    check(!dfee::estimate_dust(clipped, px, 0.98F).valid, "a clipped ring cannot anchor a repair");
    std::printf("test_repair_rejects_clipped_ring passed\n");
}

void test_repair_identity_on_clean() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, r = 24.0F;
    const dfee::Image clean = spot_texture(size, 14);
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, cx, cy, r), size, size);
    const dfee::DustEstimate est = dfee::estimate_dust(clean, px, 0.98F);
    check(est.alpha_min > 0.95F, "no dust reads as alpha near 1 (got " + std::to_string(est.alpha_min) + ")");
    dfee::Image repaired = clean;
    dfee::repair_dust(repaired, px, est, 1.0F);
    const float rms = disk_rms(repaired, clean, cx, cy, r);
    check(rms < 0.5F * kSpotNoise, "repair leaves a clean patch nearly untouched (rms " + std::to_string(rms) + ")");
    std::printf("test_repair_identity_on_clean passed\n");
}


// A spot drawn a little larger than the speck (as people do) puts the speck's rim in
// the feather band. The repair must still remove all of it: the estimated
// attenuation already fades to 1, so feathering the correction leaves a ring.
void test_repair_removes_rim_of_smaller_speck() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, dust_r = 18.0F, r = 24.0F;
    const dfee::Image clean = spot_texture(size, 15);
    dfee::Image dusty = clean;
    apply_dust(dusty, cx, cy, dust_r, {0.35F, 0.35F, 0.35F});
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, cx, cy, r), size, size);
    const dfee::DustEstimate est = dfee::estimate_dust(dusty, px, 0.98F);
    check(est.valid, "estimate valid for a speck smaller than the spot");
    dfee::Image repaired = dusty;
    dfee::repair_dust(repaired, px, est, 1.0F);
    // The rim band, where the feather used to fade the correction out.
    double sum = 0.0;
    int n = 0;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            if (d < 0.5F * dust_r || d >= dust_r) continue;
            for (int c = 0; c < 3; ++c) {
                const double e = repaired.at(x, y, c) - clean.at(x, y, c);
                sum += e * e;
                ++n;
            }
        }
    }
    const float rim_rms = static_cast<float>(std::sqrt(sum / std::max(1, n)));
    check(rim_rms < 2.5F * kSpotNoise, "repair removes the speck's rim (rms " + std::to_string(rim_rms) + ")");
    std::printf("test_repair_removes_rim_of_smaller_speck passed\n");
}


// A small speck under a click, found inside a much larger search circle.
void check_speck_found(const dfee::Image& img, const float search_x, const float search_y, const float search_r,
                       const float true_x, const float true_y, const float true_r, const bool dark, const std::string& name) {
    const dfee::SpeckFit fit = dfee::find_speck(img, {search_x, search_y, search_r, 0.5F});
    check(fit.found, name + ": speck found");
    check(fit.dark == dark, name + ": polarity");
    check(std::hypot(fit.cx - true_x, fit.cy - true_y) < 1.5F,
          name + ": centred on the speck (off by " + std::to_string(std::hypot(fit.cx - true_x, fit.cy - true_y)) + ")");
    check(fit.r >= true_r && fit.r <= true_r * 1.8F + 2.0F,
          name + ": radius covers the speck snugly (r " + std::to_string(fit.r) + ")");
}

void test_find_speck_dark_and_bright() {
    dfee::Image dark = spot_texture(200, 21);
    apply_dust(dark, 120.0F, 70.0F, 6.0F, {0.6F, 0.6F, 0.6F});
    check_speck_found(dark, 116.0F, 74.0F, 30.0F, 120.0F, 70.0F, 6.0F, true, "dark speck");

    dfee::Image bright = spot_texture(200, 22);
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x) {
            const float d = std::hypot(static_cast<float>(x) - 60.0F, static_cast<float>(y) - 130.0F);
            const float w = 1.0F - spot_smoothstep(2.0F, 4.0F, d);
            for (int c = 0; c < 3; ++c) bright.at(x, y, c) *= 1.0F + 1.5F * w;
        }
    check_speck_found(bright, 62.0F, 128.0F, 20.0F, 60.0F, 130.0F, 4.0F, false, "bright speck");
    std::printf("test_find_speck_dark_and_bright passed\n");
}

void test_find_speck_none_on_clean_texture() {
    const dfee::Image clean = spot_texture(200, 23);
    check(!dfee::find_speck(clean, {100.0F, 100.0F, 30.0F, 0.5F}).found, "no speck on clean texture");
    std::printf("test_find_speck_none_on_clean_texture passed\n");
}

// The review case: a few-pixel speck inside a circle tens of times larger.
void test_find_speck_small_in_huge_circle() {
    dfee::Image img = spot_texture_wh(600, 400, 24, kSpotNoise, false, 0.0002F);
    apply_dust(img, 300.0F, 180.0F, 3.0F, {0.7F, 0.7F, 0.7F});
    check_speck_found(img, 290.0F, 200.0F, 110.0F, 300.0F, 180.0F, 3.0F, true, "speck in a huge circle");
    std::printf("test_find_speck_small_in_huge_circle passed\n");
}


// Out-of-focus sensor dust: a soft shadow 20% deep at the centre that fades linearly
// to nothing 60 px out (measured on real sky frames). The spot covers the whole
// shadow, not just the dark core, so no ring is left.
void apply_soft_dust(dfee::Image& img, const float cx, const float cy, const float extent, const float depth) {
    for (int y = 0; y < img.height; ++y)
        for (int x = 0; x < img.width; ++x) {
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            const float a = 1.0F - depth * std::max(0.0F, 1.0F - d / extent);
            for (int c = 0; c < 3; ++c) img.at(x, y, c) *= a;
        }
}

void test_find_speck_covers_soft_dust() {
    dfee::Image img = spot_texture_wh(400, 400, 41, kSpotNoise, false, 0.0001F);
    apply_soft_dust(img, 200.0F, 190.0F, 60.0F, 0.2F);
    for (const float search_r : {40.0F, 70.0F, 120.0F}) {
        const dfee::SpeckFit fit = dfee::find_speck(img, {205.0F, 195.0F, search_r, 0.5F});
        const std::string tag = " (search r " + std::to_string(search_r) + ")";
        check(fit.found, "soft dust found" + tag);
        check(std::hypot(fit.cx - 200.0F, fit.cy - 190.0F) < 3.0F, "soft dust centred" + tag);
        check(fit.r >= 54.0F && fit.r <= 80.0F, "spot covers the whole soft shadow (r " + std::to_string(fit.r) + ")" + tag);
    }
    std::printf("test_find_speck_covers_soft_dust passed\n");
}

// Snapped and removed, soft dust leaves no ring: in every 6 px ring out to the
// shadow's edge the mean difference from the clean image stays within the noise.
void test_soft_dust_removed_without_ring() {
    constexpr int size = 400;
    const dfee::Image clean = spot_texture_wh(size, size, 42, kSpotNoise, false, 0.0001F);
    for (const char* mode : {"auto", "heal"}) {
        dfee::Image img = clean;
        apply_soft_dust(img, 200.0F, 190.0F, 60.0F, 0.2F);
        const dfee::SpeckFit fit = dfee::find_speck(img, {205.0F, 195.0F, 70.0F, 0.5F});
        check(fit.found, "soft dust found");
        dfee::Spot spot = centred_spot(size, fit.cx, fit.cy, fit.r);
        spot.mode = *dfee::parse_spot_mode(mode);
        spot.source_dx = 150.0F / size;
        dfee::apply_spots(img, {spot}, 0.98F);
        float worst = 0.0F;
        for (int k = 0; k < 66; k += 6) {
            double sum = 0.0; int n = 0;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    const float d = std::hypot(static_cast<float>(x) - 200.0F, static_cast<float>(y) - 190.0F);
                    if (d < static_cast<float>(k) || d >= static_cast<float>(k + 6)) continue;
                    sum += img.at(x, y, 1) - clean.at(x, y, 1); ++n;
                }
            worst = std::max(worst, static_cast<float>(std::fabs(sum / std::max(1, n))));
        }
        check(worst < 1.5F * kSpotNoise, std::string(mode) + ": no ring left (worst ring mean " + std::to_string(worst) + ")");
    }
    std::printf("test_soft_dust_removed_without_ring passed\n");
}

// A painted stroke: an irregular floater (a dark curved line) is healed along the
// brushed path; pixels clear of the brush are untouched.
dfee::Spot floater_stroke(const int size, std::vector<dfee::Point2>& line_px) {
    line_px = {{60.0F, 120.0F}, {90.0F, 100.0F}, {120.0F, 110.0F}, {150.0F, 90.0F}, {170.0F, 95.0F}};
    dfee::Spot s = centred_spot(size, line_px[0].x, line_px[0].y, 6.0F);
    for (const dfee::Point2& p : line_px)
        s.path.push_back({(p.x - line_px[0].x) / size, (p.y - line_px[0].y) / size});
    return s;
}

float distance_to_polyline(const std::vector<dfee::Point2>& line, const float x, const float y) {
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
        const float vx = line[i + 1].x - line[i].x, vy = line[i + 1].y - line[i].y;
        const float t = std::clamp(((x - line[i].x) * vx + (y - line[i].y) * vy) / (vx * vx + vy * vy), 0.0F, 1.0F);
        best = std::min(best, std::hypot(x - line[i].x - t * vx, y - line[i].y - t * vy));
    }
    return best;
}

void test_stroke_heals_floater() {
    constexpr int size = 240;
    const dfee::Image clean = spot_texture_wh(size, size, 51, kSpotNoise, false, 0.0001F);
    std::vector<dfee::Point2> line;
    dfee::Spot stroke = floater_stroke(size, line);
    dfee::Image img = clean;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float d = distance_to_polyline(line, static_cast<float>(x), static_cast<float>(y));
            const float a = 1.0F - 0.45F * (1.0F - spot_smoothstep(1.5F, 3.0F, d));
            for (int c = 0; c < 3; ++c) img.at(x, y, c) *= a;
        }
    for (const char* mode : {"auto", "heal", "clone"}) {
        dfee::Image out = img;
        stroke.mode = *dfee::parse_spot_mode(mode);
        const dfee::SpotApplyReport report = dfee::apply_spots(out, {stroke}, 0.98F);
        check(report.modes.size() == 1 && report.modes[0] != "skipped", std::string(mode) + ": stroke applied");
        check(report.modes[0] != "repair", std::string(mode) + ": strokes are never repaired");
        double err = 0.0; int n = 0; float untouched = 0.0F;
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x) {
                const float d = distance_to_polyline(line, static_cast<float>(x), static_cast<float>(y));
                if (d < 3.0F) { err += std::fabs(out.at(x, y, 1) - clean.at(x, y, 1)); ++n; }
                if (d > 8.0F)
                    for (int c = 0; c < 3; ++c) untouched = std::max(untouched, std::fabs(out.at(x, y, c) - img.at(x, y, c)));
            }
        const float mean_err = static_cast<float>(err / std::max(1, n));
        check(mean_err < 2.5F * kSpotNoise, std::string(mode) + ": floater removed (mean error " + std::to_string(mean_err) + ")");
        check(untouched == 0.0F, std::string(mode) + ": pixels clear of the brush untouched (" + std::to_string(untouched) + ")");
    }
    std::printf("test_stroke_heals_floater passed\n");
}

// The source chosen for a stroke does not overlap the stroke itself.
void test_stroke_source_clear_of_stroke() {
    constexpr int size = 240;
    const dfee::Image img = spot_texture_wh(size, size, 52, kSpotNoise, false, 0.0001F);
    std::vector<dfee::Point2> line;
    const dfee::Spot stroke = floater_stroke(size, line);
    const dfee::SpotPx px = dfee::spot_to_pixels(stroke, size, size);
    check(px.path.size() == line.size(), "stroke path converted to pixels");
    check(std::fabs(px.path[3].x - (line[3].x - line[0].x)) < 0.01F, "stroke path in pixels from the anchor");
    const dfee::Point2 off = dfee::find_spot_source(img, px);
    float gap = std::numeric_limits<float>::max();
    for (const dfee::Point2& p : line) gap = std::min(gap, distance_to_polyline(line, p.x + off.x, p.y + off.y));
    check(gap > 2.0F * px.r, "stroke source clear of the stroke (gap " + std::to_string(gap) + ")");
    std::printf("test_stroke_source_clear_of_stroke passed\n");
}

// Find dust: soft specks across a smooth sky are found, once each; the textured
// ground and the dark skyline below it give nothing.
void test_find_dust_on_sky_only() {
    constexpr int w = 900, h = 600;
    dfee::Image img = spot_texture_wh(w, h, 61, kSpotNoise, false, 0.00005F);
    // Ground: a dark band with texture from y = 400 down.
    const dfee::Image ground = spot_texture_wh(w, h, 62, 3.0F * kSpotNoise, true);
    for (int y = 400; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = 0.25F * ground.at(x, y, c);
    struct Dust { float x, y, extent, depth; };
    const std::vector<Dust> dust = {{120, 90, 24, 0.20F}, {400, 60, 30, 0.12F}, {700, 150, 18, 0.25F},
                                    {250, 260, 36, 0.08F}, {560, 300, 12, 0.30F}, {820, 320, 26, 0.15F}};
    for (const Dust& d : dust) apply_soft_dust(img, d.x, d.y, d.extent, d.depth);
    const std::vector<dfee::SpeckFit> found = dfee::find_dust(img, 0.5F);
    for (const Dust& d : dust) {
        int hits = 0;
        for (const dfee::SpeckFit& f : found)
            if (std::hypot(f.cx - d.x, f.cy - d.y) < 0.5F * d.extent) {
                ++hits;
                check(f.r >= 0.85F * d.extent && f.r <= 1.4F * d.extent + 3.0F,
                      "found dust covers its shadow (r " + std::to_string(f.r) + " for extent " + std::to_string(d.extent) + ")");
            }
        check(hits == 1, "dust at " + std::to_string(d.x) + "," + std::to_string(d.y) + " found once (hits " + std::to_string(hits) + ")");
    }
    int ground_hits = 0;
    for (const dfee::SpeckFit& f : found) if (f.cy > 380.0F) ++ground_hits;
    check(ground_hits == 0, "nothing found on the ground or skyline (" + std::to_string(ground_hits) + ")");
    check(found.size() == dust.size(), "no false dust on the sky (found " + std::to_string(found.size()) + ")");
    std::printf("test_find_dust_on_sky_only passed\n");
}

// Repair chosen by hand on a nearly opaque blemish would multiply it into a bright
// blob; it heals instead.
void test_explicit_repair_heals_opaque_blemish() {
    constexpr int size = 160;
    const dfee::Image clean = spot_texture(size, 31);
    dfee::Image img = clean;
    apply_dust(img, 80.0F, 80.0F, 12.0F, {0.95F, 0.95F, 0.95F});
    dfee::Spot spot = centred_spot(size, 80.0F, 80.0F, 14.0F);
    spot.mode = dfee::SpotMode::Repair;
    const dfee::SpotApplyReport report = dfee::apply_spots(img, {spot}, 0.98F);
    check(report.modes.size() == 1 && report.modes[0] == "heal",
          "an opaque blemish under Repair is healed (got " + (report.modes.empty() ? std::string("none") : report.modes[0]) + ")");
    float peak = 0.0F;
    for (int y = 66; y < 94; ++y)
        for (int x = 66; x < 94; ++x) peak = std::max(peak, img.at(x, y, 1));
    check(peak < 0.35F, "no bright blob where the blemish was (peak " + std::to_string(peak) + ")");
    std::printf("test_explicit_repair_heals_opaque_blemish passed\n");
}

// A source dragged partly off the frame would fill the spot with repeated edge
// pixels; it is pulled back so its disk lies in frame.
void test_source_off_frame_is_pulled_in() {
    constexpr int size = 160;
    constexpr float cx = 40.0F, cy = 80.0F, r = 10.0F;
    const dfee::Image base = spot_texture(size, 32);
    const dfee::SpotPx px{cx, cy, r, 0.5F};
    dfee::Image off = base;
    dfee::heal_spot(off, px, {-60.0F, 0.0F}, 1.0F);          // source centre at x = -20
    dfee::Image pulled = base;
    dfee::heal_spot(pulled, px, {-(cx - (r + 2.0F)), 0.0F}, 1.0F);   // source disk at the left edge
    double diff = 0.0;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
            for (int c = 0; c < 3; ++c) diff = std::max(diff, static_cast<double>(std::fabs(off.at(x, y, c) - pulled.at(x, y, c))));
    check(diff < 1e-6, "an off-frame source heals as the nearest in-frame source (max diff " + std::to_string(diff) + ")");
    std::printf("test_source_off_frame_is_pulled_in passed\n");
}

// Spots are capped at 15% of the long edge, and the export memory estimate counts
// the largest spot's heal buffers (about 2.5 GB unbounded on a 61 MP frame).
void test_spot_radius_is_capped() {
    dfee::Spot spot = centred_spot(1000, 500.0F, 500.0F, 250.0F);
    const dfee::SpotPx px = dfee::spot_to_pixels(spot, 1000, 800);
    check(std::fabs(px.r - 150.0F) < 1e-3F, "radius capped at 15% of the long edge (got " + std::to_string(px.r) + ")");
    check(dfee::spot_heal_working_bytes({}, 9566, 6374) == 0, "no spots, no heal memory");
    dfee::Spot big;
    big.x = 0.5F; big.y = 0.5F; big.radius = 0.15F;
    const std::uint64_t bytes = dfee::spot_heal_working_bytes({big, centred_spot(9566, 100.0F, 100.0F, 5.0F)}, 9566, 6374);
    check(bytes > 300ULL << 20 && bytes < 1200ULL << 20,
          "a 15% spot on 61 MP is counted (" + std::to_string(bytes >> 20) + " MiB)");
    std::printf("test_spot_radius_is_capped passed\n");
}


// "/" asks for another source: offsets already tried (within a radius) are skipped.
void test_find_spot_source_skips_tried() {
    const dfee::Image img = spot_texture(200, 33);
    const dfee::SpotPx px{100.0F, 100.0F, 10.0F, 0.5F};
    const dfee::Point2 first = dfee::find_spot_source(img, px);
    const dfee::Point2 second = dfee::find_spot_source(img, px, {first});
    check(std::hypot(second.x - first.x, second.y - first.y) >= px.r,
          "the next source is away from the tried one");
    const dfee::Point2 third = dfee::find_spot_source(img, px, {first, second});
    check(std::hypot(third.x - second.x, third.y - second.y) >= px.r &&
              std::hypot(third.x - first.x, third.y - first.y) >= px.r,
          "each request finds a new source");
    std::printf("test_find_spot_source_skips_tried passed\n");
}


float green_gradient(const dfee::Image& img, const int x, const int y) {
    const int x0 = std::max(0, x - 1), x1 = std::min(img.width - 1, x + 1);
    const int y0 = std::max(0, y - 1), y1 = std::min(img.height - 1, y + 1);
    const float gx = (img.at(x1, y, 1) - img.at(x0, y, 1)) / static_cast<float>(std::max(1, x1 - x0));
    const float gy = (img.at(x, y1, 1) - img.at(x, y0, 1)) / static_cast<float>(std::max(1, y1 - y0));
    return std::hypot(gx, gy);
}

// Mean of f(x, y) over pixels whose distance from (cx, cy) lies in [d0, d1).
template <typename F>
float annulus_mean(const dfee::Image& img, const float cx, const float cy, const float d0, const float d1, F f) {
    double sum = 0.0;
    int n = 0;
    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            if (d < d0 || d >= d1) continue;
            sum += f(x, y);
            ++n;
        }
    }
    return n > 0 ? static_cast<float>(sum / n) : 0.0F;
}

bool image_finite(const dfee::Image& img) {
    return std::all_of(img.pixels.begin(), img.pixels.end(), [](const float v) { return std::isfinite(v); });
}

void test_heal_has_no_seam() {
    constexpr int size = 160;
    constexpr float cx = 80.0F, cy = 80.0F, r = 20.0F;
    dfee::Image img = spot_texture_wh(size, size, 21, kSpotNoise, true, 0.0008F);
    apply_dust(img, cx, cy, 0.75F * r, {0.8F, 0.8F, 0.8F});
    const dfee::SpotApplyReport report = dfee::apply_spots(img, {centred_spot(size, cx, cy, r)}, 0.98F);
    check(report.healed == 1 && report.repaired == 0, "an opaque blemish is healed, not repaired");
    check(report.modes.size() == 1 && report.modes[0] == "heal", "the report names the mode used");
    const auto grad = [&](int x, int y) { return green_gradient(img, x, y); };
    const float edge = annulus_mean(img, cx, cy, r - 0.75F, r + 0.75F, grad);
    const float ring = annulus_mean(img, cx, cy, r + 2.0F, 1.4F * r, grad);
    check(edge <= 1.5F * ring, "no seam on the disk edge (edge " + std::to_string(edge) + " ring " + std::to_string(ring) + ")");
    const auto luma = [&](int x, int y) { return img.at(x, y, 1); };
    const float inside = annulus_mean(img, cx, cy, 0.0F, r, luma);
    const float around = annulus_mean(img, cx, cy, r, 1.4F * r, luma);
    check(std::fabs(inside - around) < 0.01F, "healed level matches the surround (" + std::to_string(inside) + " vs " + std::to_string(around) + ")");
    std::printf("test_heal_has_no_seam passed\n");
}

void test_heal_keeps_grain() {
    constexpr int size = 256;
    constexpr float cx = 128.0F, cy = 128.0F, r = 32.0F;
    dfee::Image img = spot_texture_wh(size, size, 22, 0.02F, false, 0.0005F);
    apply_dust(img, cx, cy, 0.75F * r, {0.8F, 0.8F, 0.8F});
    dfee::Spot spot = centred_spot(size, cx, cy, r);
    spot.mode = dfee::SpotMode::Heal;
    (void)dfee::apply_spots(img, {spot}, 0.98F);
    cv::Mat g(size, size, CV_32F);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) g.at<float>(y, x) = img.at(x, y, 1);
    cv::Mat low;
    cv::GaussianBlur(g, low, cv::Size(0, 0), 1.5);
    const cv::Mat hp = g - low;
    dfee::Image hp_img(size, size, 3);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) hp_img.at(x, y, 0) = hp.at<float>(y, x);
    const auto var = [&](int x, int y) { const float v = hp_img.at(x, y, 0); return v * v; };
    const float inside = annulus_mean(hp_img, cx, cy, 0.0F, r, var);
    const float around = annulus_mean(hp_img, cx, cy, r + 2.0F, 1.6F * r, var);
    check(std::fabs(inside / around - 1.0F) <= 0.10F,
          "healed grain matches the surround (variance ratio " + std::to_string(inside / around) + ")");
    std::printf("test_heal_keeps_grain passed\n");
}

void test_clone_copies_source() {
    constexpr int size = 160;
    constexpr float cx = 60.0F, cy = 80.0F, r = 20.0F;
    const dfee::Image original = spot_texture(size, 23);
    dfee::Image img = original;
    dfee::Spot spot = centred_spot(size, cx, cy, r);
    spot.mode = dfee::SpotMode::Clone;
    spot.source_dx = 50.0F / static_cast<float>(size);
    const dfee::SpotApplyReport report = dfee::apply_spots(img, {spot}, 0.98F);
    check(report.cloned == 1, "clone mode is reported");
    float worst = 0.0F;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy) >= 0.5F * r) continue;
            for (int c = 0; c < 3; ++c) worst = std::max(worst, std::fabs(img.at(x, y, c) - original.at(x + 50, y, c)));
        }
    }
    check(worst <= 1.0e-6F, "the clone core equals the source (worst " + std::to_string(worst) + ")");
    std::printf("test_clone_copies_source passed\n");
}

void test_find_source_prefers_matching_texture() {
    constexpr int size = 200;
    dfee::Image img(size, size, 3);
    std::mt19937 rng(24);
    std::normal_distribution<float> noise(0.0F, 0.05F);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float v = x < size / 2 ? 0.18F + 0.08F * std::sin(6.2831853F * static_cast<float>(y) / 6.0F) : 0.18F + noise(rng);
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }
    }
    const dfee::SpotPx px = dfee::spot_to_pixels(centred_spot(size, 75.0F, 100.0F, 10.0F), size, size);
    const dfee::Point2 offset = dfee::find_spot_source(img, px);
    const float sx = px.cx + offset.x;
    check(sx < static_cast<float>(size / 2), "the source is taken from the matching stripes (x " + std::to_string(sx) + ")");
    check(std::hypot(offset.x, offset.y) >= 2.0F * px.r, "the source does not overlap the spot");
    std::printf("test_find_source_prefers_matching_texture passed\n");
}

void test_spot_edge_is_safe() {
    constexpr int size = 120;
    const dfee::Image original = spot_texture(size, 25);
    dfee::Image img = original;
    dfee::Spot corner = centred_spot(size, 5.0F, 5.0F, 30.0F);
    dfee::Spot off = centred_spot(size, 60.0F, 60.0F, 10.0F);
    off.id = "s2";
    off.mode = dfee::SpotMode::Heal;
    off.source_dx = 200.0F / static_cast<float>(size);
    dfee::SpotApplyReport report;
    try {
        report = dfee::apply_spots(img, {corner, off}, 0.98F);
    } catch (const std::exception& e) {
        check(false, std::string("spots at the frame edge must not throw: ") + e.what());
    }
    check(report.modes.size() == 2, "both edge spots are reported");
    check(image_finite(img), "edge spots leave finite pixels");
    bool outside_unchanged = true;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float fx = static_cast<float>(x), fy = static_cast<float>(y);
            if (std::hypot(fx - 5.0F, fy - 5.0F) < 30.0F || std::hypot(fx - 60.0F, fy - 60.0F) < 10.0F) continue;
            for (int c = 0; c < 3; ++c) outside_unchanged = outside_unchanged && img.at(x, y, c) == original.at(x, y, c);
        }
    }
    check(outside_unchanged, "pixels outside the spots are untouched");
    std::printf("test_spot_edge_is_safe passed\n");
}

void test_spot_size_extremes() {
    {
        constexpr int size = 80;
        dfee::Image img = spot_texture(size, 26);
        apply_dust(img, 40.0F, 40.0F, 2.0F, {0.9F, 0.9F, 0.9F});
        const dfee::Image before = img;
        (void)dfee::apply_spots(img, {centred_spot(size, 40.0F, 40.0F, 2.0F)}, 0.98F);
        check(image_finite(img), "a tiny spot leaves finite pixels");
        check(img.at(40, 40, 1) != before.at(40, 40, 1), "a tiny spot is filled");
        check(img.at(40, 40, 1) > 0.1F, "a tiny spot is filled with surrounding values (" + std::to_string(img.at(40, 40, 1)) + ")");
    }
    {
        constexpr int w = 1600, h = 1067;
        constexpr float cx = 800.0F, cy = 533.0F, r = 0.15F * 1600.0F;
        dfee::Image img = spot_texture_wh(w, h, 27, kSpotNoise, true);
        apply_dust(img, cx, cy, 0.75F * r, {0.8F, 0.8F, 0.8F});
        const auto t0 = std::chrono::steady_clock::now();
        const dfee::SpotApplyReport report = dfee::apply_spots(img, {centred_spot_wh(w, h, cx, cy, r)}, 0.98F);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        check(report.healed == 1, "a large opaque spot is healed");
        check(image_finite(img), "a large spot leaves finite pixels");
        check(ms < 150.0, "a large spot heals in under 150 ms (took " + std::to_string(ms) + " ms)");
        const auto luma = [&](int x, int y) { return img.at(x, y, 1); };
        const float inside = annulus_mean(img, cx, cy, 0.0F, r, luma);
        const float around = annulus_mean(img, cx, cy, r, 1.4F * r, luma);
        check(std::fabs(inside - around) < 0.01F, "a large heal matches the surround (" + std::to_string(inside) + " vs " + std::to_string(around) + ")");
        const auto grad = [&](int x, int y) { return green_gradient(img, x, y); };
        const float edge = annulus_mean(img, cx, cy, r - 0.75F, r + 0.75F, grad);
        const float ring = annulus_mean(img, cx, cy, r + 2.0F, 1.4F * r, grad);
        check(edge <= 1.5F * ring, "a large heal has no seam (edge " + std::to_string(edge) + " ring " + std::to_string(ring) + ")");
    }
    std::printf("test_spot_size_extremes passed\n");
}


int main() {
#if defined(_WIN32) && defined(_DEBUG)
    // Route Debug CRT assert/error reporting to stderr instead of a modal dialog so
    // headless test runs fail fast (non-zero exit) rather than blocking on a popup.
    for (int report_type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(report_type, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(report_type, _CRTDBG_FILE_STDERR);
    }
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    try {
        test_oklab_roundtrip();
        test_film_spill_energy();
        test_film_spill_grows_with_exposure();
        test_film_spill_far_black();
        test_film_spill_keeps_hue();
        test_film_spill_thin_bar();
        test_film_spill_exponential_shape();
        test_film_spill_rejects_gaussian_glow();
        test_film_spill_core_loss();
        test_film_spill_small_and_mono();
        test_film_spill_scale_invariant();
        test_film_spill_no_proxy_rings();
        test_film_spill_finite();
        test_zone_partition();
        test_tonal_analysis();
        test_color_analysis();
        test_spatial_analysis();
        test_camera_bias_estimator();
        test_render_plan_solver();
        test_neutral_scene_placement();
        test_render_plan_solver_rich_grain_profile_fields();
        test_pre_film_normalization();
        test_raw_baseline_develop_preserves_chroma_and_gamut();
        test_panchromatic_conversion();
        test_film_tone_response();
        test_toe_length_controls_shadow_latitude();
        test_cinestill_profile_exposure_ramps_are_distinct();
        test_monochrome_profile_exposure_ramps_are_distinct();
        test_double_x_v4_motion_picture_role();
        test_reversal_profile_roles_are_distinct();
        test_color_negative_profiles_are_distinct();
        test_shadow_lift_floor_and_footprint();
        test_color_response();
        test_yellow_green_muting();
        test_luminance_chroma_coupling();
        test_acutance_shaping();
        test_clarity();
        test_texture();
        test_dehaze();
        test_halation_bloom();
        test_filmic_halation_bloom_compresses_and_diffuses_highlights();
        test_filmic_halation_profile_geometry_and_colour();
        test_film_grain_determinism();
        test_filmic_grain_density_response_and_stock_character();
        test_filmic_grain_density_domain_preserves_flat_mean_and_endpoints();
        test_filmic_grain_avoids_low_frequency_blotches();
        test_filmic_grain_roughness_does_not_become_pixel_noise();
        test_filmic_high_speed_grain_remains_bounded();
        test_filmic_grain_profile_placement_and_texture_masking();
        test_print_finish();
        test_print_per_channel_curve();
        test_print_v2_material_response();
        test_print_v2_profile_roles();
        test_profile_loading();
#if DFEE_HAS_OPENCV
        test_input_kind_classification();
        test_cancel_token();
        test_parallel_thread_budget();
        test_open_path_fingerprints();
        test_prefetch_next_photo();
        test_export_fingerprints();
        test_tiff_ingestion();
#endif
        test_raw_failure_paths();
        test_color_character_request_fields_default_to_neutral_zero();
        test_loader_accepts_optional_color_character_group();
        test_highlight_color_hold_increases_only_highlight_chroma();
        test_shadow_color_retention_increases_shadow_chroma_without_lifting_blacks();
        test_filmic_v3_version_is_supported_and_subtractive();
        test_emulsion_color_density_increases_mid_saturation_chroma();
        test_solver_color_character_family_defaults();
        test_solver_density_defaults();
        test_solver_compression_defaults();
        test_solver_tone_steering();
        test_profile_strength_scales_authored_reversal_tone();
        test_solver_auto_exposure_protects_highlights();
        test_hue_saturation_targets_hue_bounded();
        test_color_grading_zones();
        test_crossbalance_stock_and_exposure();
        test_scene_referred_tone_zones();
        test_scene_referred_tone_chroma_symmetry_noop();
        test_highlight_rolloff_compresses_highlights();
        test_filmic_grain_uniform_softlight();
        test_halation_threshold_and_strength();
        test_halation_preserves_small_emitters_after_proxy_reduction();
        test_halation_matches_preview_at_export_resolution();
        test_halation_uses_precurve_exposure_source();
        test_color_compression_compresses_high_chroma_preserves_neutral();
        test_color_compression_leans_neighbours_preserves_neutral();
        test_subtractive_density_darkens_saturated_preserves_hue_and_neutrals();
        test_color_character_synthetic_zone_hue_fixture();
        test_characteristic_curve();
        test_pipeline_gate();
        test_filmic_v5_is_accepted();
        test_negative_curve_and_recentre();
        test_monotone_shoulder();
        test_negative_stage_latitude();
        test_negative_stage_fixed_scan();
        test_negative_stage_ramps_monotonic();
        test_negative_stage_blend_recentres();
        test_negative_stage_colour_follows_scan();
        test_negative_stage_toe_drains_colour();
        test_negative_stage_thin_negative_floor();
        test_negative_stage_halation_follows_scan();
        test_grain_relative_controls();
        test_grain_negative_plan();
        test_grain_coarse_plane();
        test_negative_grain_tones();
        test_negative_grain_exposure();
        test_negative_grain_invariants();
        test_negative_grain_origin();
        test_grain_granularity_order();
        test_curve_render();
        test_curve_mapping();
        test_stock_tonal_cast_is_a_film_stage();
        test_development_push_curve();
        test_development_push_solver();
        test_crossover_ratio_identity();
        test_crossover_ratio_luminance_preserving();
        test_crossover_ratio_direction_and_bounds();
        test_curve_render_applies_crossover_ratio();
        test_crossover_scales_curve_gamma_mult();
        test_light_character_cast_identity();
        test_light_character_cast_tungsten_on_daylight();
        test_light_character_cast_daylight_on_tungsten_stock();
        test_light_character_cast_rejects_garbage();
        test_shooting_light_white_balance();
        test_profile_design_illuminant_range();
        test_light_character_green_light_goes_green();
        test_light_character_fourth_layer_rejects_green();
        test_profile_green_light_rejection();
        test_solver_light_cast_requires_developed_raw();
        test_solver_auto_scan_keeps_white_balance();
        test_v2_stock_crossover_direction();
        test_print_2383_density_tables();
        test_print_density_interpolation();
        test_print_inversion_roundtrip();
        test_print_inversion_partial_tone();
        test_print_mid_grey_hits_lad();
        test_print_points_scale();
        test_print_projection_grey();
        test_print_projection_dim_surround();
        test_print_density_extremes();
        test_print_v2_unchanged();
        test_print_density_identity_at_zero_strength();
        test_print_density_dispatch();
        test_reversal_density_tables();
        test_bw_tables_round_trip();
        test_bw_interpolation_between_times();
        test_bw_extrapolation_capped_monotone();
        test_bw_extrapolation_trend_and_normal_cap();
        test_bw_tables_reject_malformed();
        test_bw_weights_sum_to_one();
        test_bw_untouched_stocks_have_no_block();
        test_reversal_stock_tables_load();
        test_reversal_plan_rules();
        test_reversal_stage_exposure_is_real();
        test_reversal_auto_scan_keeps_color();
        test_reversal_extremes();
        test_reversal_rendered_input_blend();
        test_reversal_clear_film_is_white();
        test_reversal_raw_highlights_end_at_clear_film();
        test_reversal_tiff_exposure_headroom();
        test_bw_stage_leaves_other_stocks();
        test_bw_scan_reference_slope();
        test_bw_auto_scan_visible_to_other_stages();
        test_bw_paper_highlight_toe();
        test_bw_push_raises_upper_contrast();
        test_bw_midgrey_pinned_across_push();
        test_bw_auto_scan_recentres_not_contrast();
        test_bw_no_floor_and_shadow_lift();
        test_bw_stage_extremes_finite();
        test_bw_stage_film_exposure_once();
        test_bw_stage_non_finite_input();
        test_geometry_map_matches_apply_geometry();
        test_spot_mode_names();
        test_repair_recovers_texture_under_dust();
        test_repair_rejects_coloured_or_clipped();
        test_repair_rejects_clipped_ring();
        test_repair_identity_on_clean();
        test_repair_removes_rim_of_smaller_speck();
        test_find_speck_dark_and_bright();
        test_find_speck_none_on_clean_texture();
        test_find_speck_small_in_huge_circle();
        test_find_speck_covers_soft_dust();
        test_soft_dust_removed_without_ring();
        test_stroke_heals_floater();
        test_stroke_source_clear_of_stroke();
        test_find_dust_on_sky_only();
        test_explicit_repair_heals_opaque_blemish();
        test_source_off_frame_is_pulled_in();
        test_spot_radius_is_capped();
        test_find_spot_source_skips_tried();
        test_heal_has_no_seam();
        test_heal_keeps_grain();
        test_clone_copies_source();
        test_find_source_prefers_matching_texture();
        test_spot_edge_is_safe();
        test_spot_size_extremes();
        test_print_auto_timing_exposure_invariance();
        test_print_gate_non_negative();
        test_print_inversion_follows_render_plan();
        test_print_lut_build_budget();
        test_print_summary_pipeline();
        test_paper_finish_matches_editorial_matte();
        test_paper_finish_keeps_black();
#if DFEE_HAS_OPENCV
        test_v2_stock_authored_character();
#endif
    test_solver_v5_has_no_stock_bloom();
    test_solver_develop_scan_plan();
    test_profile_fade_base_validation();
        std::cout << "dfee_tests passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "dfee_tests exception: " << ex.what() << "\n";
        return 1;
    }
}
