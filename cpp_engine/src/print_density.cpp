#include "dfee/print_density.hpp"

#include "dfee/parallel.hpp"
#include "dfee/tone_controls.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace dfee {
namespace {

constexpr float kLog10Of2 = 0.30103F;
constexpr float kPrinterPoint = 0.025F;     // log10 exposure per printer point
constexpr float kContrastRange = 0.15F;     // print slope x (1 +/- 0.15) at the slider ends
constexpr float kPaperBlackRange = 0.10F;   // largest density reshaping near D-max (fraction of D-max)
constexpr float kDisplayMidGrey = 0.18F;
constexpr float kLadVisualDensity = 1.0F;   // LAD grey above clear base

// Fritsch-Carlson monotone cubic tangents for (x, y).
std::vector<float> monotone_tangents(const std::vector<float>& x, const std::vector<float>& y) {
    const std::size_t n = x.size();
    std::vector<float> secant(n - 1);
    for (std::size_t i = 0; i + 1 < n; ++i) secant[i] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
    std::vector<float> m(n);
    m[0] = secant[0];
    m[n - 1] = secant[n - 2];
    for (std::size_t i = 1; i + 1 < n; ++i) {
        m[i] = secant[i - 1] * secant[i] <= 0.0F ? 0.0F : 0.5F * (secant[i - 1] + secant[i]);
    }
    for (std::size_t i = 0; i + 1 < n; ++i) {
        if (secant[i] == 0.0F) {
            m[i] = 0.0F;
            m[i + 1] = 0.0F;
            continue;
        }
        const float a = m[i] / secant[i];
        const float b = m[i + 1] / secant[i];
        const float h = a * a + b * b;
        if (h > 9.0F) {
            const float t = 3.0F / std::sqrt(h);
            m[i] = t * a * secant[i];
            m[i + 1] = t * b * secant[i];
        }
    }
    return m;
}

float hermite(const std::vector<float>& x, const std::vector<float>& y, const std::vector<float>& m, float v) {
    if (v <= x.front()) return y.front();
    if (v >= x.back()) return y.back();
    const auto it = std::upper_bound(x.begin(), x.end(), v);
    const std::size_t i = static_cast<std::size_t>(it - x.begin()) - 1U;
    const float h = x[i + 1] - x[i];
    const float t = (v - x[i]) / h;
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * y[i] + (t3 - 2 * t2 + t) * h * m[i] + (-2 * t3 + 3 * t2) * y[i + 1] +
           (t3 - t2) * h * m[i + 1];
}

template <typename F>
float bisect_increasing(F f, float target, float lo, float hi) {
    if (target <= f(lo)) return lo;
    if (target >= f(hi)) return hi;
    for (int i = 0; i < 60; ++i) {
        const float mid = 0.5F * (lo + hi);
        (f(mid) < target ? lo : hi) = mid;
    }
    return 0.5F * (lo + hi);
}

std::array<float, 9> invert3(const std::array<float, 9>& m) {
    const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], i = m[8];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::abs(det) < 1e-6F) throw std::runtime_error("print crosstalk matrix is singular");
    const float k = 1.0F / det;
    return {(e * i - f * h) * k, (c * h - b * i) * k, (b * f - c * e) * k,
            (f * g - d * i) * k, (a * i - c * g) * k, (c * d - a * f) * k,
            (d * h - e * g) * k, (b * g - a * h) * k, (a * e - b * d) * k};
}

// Tangents are recomputed per call only in the scalar API below; the image stage
// samples these functions into LUTs once per render.
float analytical_at(const PrintDensityTables& t, int c, float log_h) {
    const auto& y = t.analytical[static_cast<std::size_t>(c)];
    return hermite(t.log_h, y, monotone_tangents(t.log_h, y), log_h);
}

std::vector<float> read_array(const PrintStockProfile& p, const std::string& key) {
    const auto it = p.numeric_arrays.find(key);
    if (it == p.numeric_arrays.end()) throw std::runtime_error("print profile is missing " + key);
    std::vector<float> out;
    out.reserve(it->second.size());
    for (const double v : it->second) out.push_back(static_cast<float>(v));
    return out;
}

float paper_black_shape(float density, float d_max, float paper_black) {
    const float pb = std::clamp(paper_black / 100.0F, -1.0F, 1.0F);
    if (pb == 0.0F || d_max <= 0.0F) return density;
    const float x = density / d_max;
    if (x <= 0.5F || x >= 1.0F) return density;
    const float s = std::sin(3.14159265F * (x - 0.5F) / 0.5F);
    // Positive softens the approach to D-max; negative deepens it. D-max itself is kept.
    return d_max * (x - pb * kPaperBlackRange * s * s);
}

}  // namespace

PrintDensityTables build_density_tables(std::vector<float> log_h, std::array<std::vector<float>, 3> density,
                                        const std::array<float, 3>& aim, const std::array<float, 9>& crosstalk) {
    PrintDensityTables t;
    t.log_h = std::move(log_h);
    t.density = std::move(density);
    if (t.log_h.size() < 4) throw std::runtime_error("print density tables malformed");
    for (std::size_t i = 1; i < t.log_h.size(); ++i) {
        if (!(t.log_h[i] > t.log_h[i - 1])) throw std::runtime_error("print density log_h must increase");
    }
    for (std::size_t c = 0; c < 3; ++c) {
        if (t.density[c].size() != t.log_h.size()) throw std::runtime_error("print density row length mismatch");
    }
    t.lad = aim;
    t.crosstalk = crosstalk;

    // Kodak's curves are integral densities of a neutral exposure: integral = M * analytical
    // with every layer at the same log H. Remove the crosstalk per sample.
    const auto inv = invert3(t.crosstalk);
    for (std::size_t c = 0; c < 3; ++c) t.analytical[c].resize(t.log_h.size());
    for (std::size_t i = 0; i < t.log_h.size(); ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            float v = 0.0F;
            for (std::size_t k = 0; k < 3; ++k) v += inv[c * 3 + k] * t.density[k][i];
            t.analytical[c][i] = i > 0 ? std::max(v, t.analytical[c][i - 1]) : v;
        }
    }
    // Base timing: the layer exposures whose dyes integrate to LAD.
    std::array<float, 3> target{};
    for (std::size_t c = 0; c < 3; ++c) {
        target[c] = inv[c * 3 + 0] * t.lad[0] + inv[c * 3 + 1] * t.lad[1] + inv[c * 3 + 2] * t.lad[2];
    }
    for (int c = 0; c < 3; ++c) {
        t.base_log_h[static_cast<std::size_t>(c)] = bisect_increasing(
            [&](float e) { return analytical_at(t, c, e); }, target[static_cast<std::size_t>(c)],
            t.log_h.front(), t.log_h.back());
    }
    return t;
}

PrintDensityTables load_print_density_tables(const PrintStockProfile& profile) {
    std::array<std::vector<float>, 3> density;
    const char* rows[3] = {"density.red", "density.green", "density.blue"};
    for (std::size_t c = 0; c < 3; ++c) density[c] = read_array(profile, rows[c]);
    const auto lad = read_array(profile, "density.lad");
    const auto xt = read_array(profile, "density.crosstalk");
    if (lad.size() != 3 || xt.size() != 9) throw std::runtime_error("print density tables malformed");
    std::array<float, 3> aim{};
    std::array<float, 9> crosstalk{};
    std::copy(lad.begin(), lad.end(), aim.begin());
    std::copy(xt.begin(), xt.end(), crosstalk.begin());
    return build_density_tables(read_array(profile, "density.log_h"), std::move(density), aim, crosstalk);
}

float print_analytical_at(const PrintDensityTables& t, int channel, float log_h) { return analytical_at(t, channel, log_h); }

float print_density_at(const PrintDensityTables& t, int channel, float log_h) {
    const auto& y = t.density[static_cast<std::size_t>(channel)];
    return hermite(t.log_h, y, monotone_tangents(t.log_h, y), log_h);
}

float print_log_h_for_density(const PrintDensityTables& t, int channel, float density) {
    const auto& y = t.density[static_cast<std::size_t>(channel)];
    const auto m = monotone_tangents(t.log_h, y);
    return bisect_increasing([&](float e) { return hermite(t.log_h, y, m, e); }, density, t.log_h.front(), t.log_h.back());
}

namespace {

// Film stage tone for a neutral pixel at `stops` (perceptual tone, pow 1/2.2); mirrors
// FilmRenderer::apply_film_tone_response: strength blend, Film exposure headroom, Shadows.
float film_tone_forward(const NegativeInversion& inv, float stops) {
    const float k = std::clamp(inv.tone_strength, 0.0F, 1.0F);
    const float luma_in = std::max(inv.scene_midtone_anchor, 1e-6F) * std::exp2(stops - inv.scene_exposure_shift);
    const float in_tone = std::pow(luma_in, 1.0F / 2.2F);
    if (k <= 0.0F) return in_tone;   // at zero strength the film stage is identity
    const float t = std::clamp((luma_in - 0.5F) / 0.5F, 0.0F, 1.0F);
    const float highlight = std::clamp(inv.headroom_weight, 0.0F, 1.0F) * t * t * (3.0F - 2.0F * t);
    const float k_eff = k + (1.0F - k) * highlight;
    float out = std::max(0.0F, in_tone + k_eff * (curve_eval(inv.curve, stops) - in_tone));
    const float lift = std::clamp(inv.shadow_lift, -1.0F, 1.0F);
    if (std::abs(lift) > 1.0e-3F) out = std::clamp(shadow_toe(std::clamp(out, 0.0F, 1.0F), lift), 0.0F, 1.0F);
    return out;
}

// Lowest exposure whose film tone reaches `tone`.
float stops_for_tone(const NegativeInversion& inv, float tone) {
    const auto forward = [&](float stops) { return film_tone_forward(inv, stops); };
    const float target = tone;
    // The film stage can dip where Film exposure headroom hands the highlights back to the
    // stock curve, so the same output can come from two exposures. Take the lowest one: scan
    // for the first crossing, then bisect inside it.
    // A narrow peak can sit between scan steps, so where the scan starts falling, find the
    // local peak and take the crossing below it if the peak reaches the target.
    constexpr float kLo = -16.0F, kHi = 12.0F, kStep = 0.25F;
    float fa = forward(kLo);
    if (target <= fa) return kLo;
    float a = kLo;
    for (float b = kLo + kStep; b <= kHi + 1.0e-3F; a = b, b += kStep) {
        const float fb = forward(b);
        if (fb >= target) return bisect_increasing(forward, target, a, b);
        if (fb < fa) {
            float lo = std::max(kLo, a - kStep), hi = b;   // the peak lies in [a - step, b]
            for (int i = 0; i < 40; ++i) {
                const float m1 = lo + (hi - lo) / 3.0F, m2 = hi - (hi - lo) / 3.0F;
                if (forward(m1) < forward(m2)) lo = m1; else hi = m2;
            }
            const float peak = 0.5F * (lo + hi);
            if (forward(peak) >= target) return bisect_increasing(forward, target, std::max(kLo, a - kStep), peak);
        }
        fa = fb;
    }
    return kHi;
}

}  // namespace

float invert_film_tone(const NegativeInversion& inv, float luma_linear) {
    return stops_for_tone(inv, std::pow(std::max(luma_linear, 0.0F), 1.0F / 2.2F));
}

std::array<float, 3> negative_density(const NegativeInversion& inv, float r, float g, float b) {
    const float rr = std::max(r, 0.0F), gg = std::max(g, 0.0F), bb = std::max(b, 0.0F);
    const float y = 0.2126F * rr + 0.7152F * gg + 0.0722F * bb;
    const float stops_y = invert_film_tone(inv, y);
    std::array<float, 3> out{};
    const float v[3] = {rr, gg, bb};
    for (std::size_t c = 0; c < 3; ++c) {
        float stops = stops_y;
        if (y > 1e-9F) stops += std::log2(std::max(v[c], 1e-6F * y) / y);
        stops = std::clamp(stops, -20.0F, 16.0F);
        out[c] = inv.gamma_negative * kLog10Of2 * stops;
    }
    return out;
}

std::array<float, 3> print_log_h(const PrintDensityTables& t, const PrintSettings& s, const std::array<float, 3>& negative) {
    const float lights[3] = {s.light_c, s.light_m, s.light_y};
    std::array<float, 3> out{};
    for (std::size_t c = 0; c < 3; ++c) {
        out[c] = t.base_log_h[c] - negative[c] + kPrinterPoint * (s.density_points + lights[c]) + s.auto_log_h[c];
    }
    return out;
}

std::array<float, 3> print_status_a(const PrintDensityTables& t, const PrintSettings& s, const std::array<float, 3>& negative) {
    const auto log_h = print_log_h(t, s, negative);
    const float slope = 1.0F + kContrastRange * std::clamp(s.contrast / 100.0F, -1.0F, 1.0F);
    std::array<float, 3> dye{};
    for (int c = 0; c < 3; ++c) {
        const std::size_t i = static_cast<std::size_t>(c);
        dye[i] = analytical_at(t, c, t.base_log_h[i] + (log_h[i] - t.base_log_h[i]) * slope);
    }
    std::array<float, 3> out{};
    for (std::size_t c = 0; c < 3; ++c) {
        const float integral = t.crosstalk[c * 3 + 0] * dye[0] + t.crosstalk[c * 3 + 1] * dye[1] + t.crosstalk[c * 3 + 2] * dye[2];
        out[c] = paper_black_shape(integral, t.density[c].back(), s.paper_black);
    }
    return out;
}

std::array<float, 3> project_print(const PrintDensityTables& t, const std::array<float, 3>& status_a) {
    // Power view transform on transmittance: LAD (visual density 1.0 above base) -> 0.18,
    // clear base -> about 1, D-max -> near 0. Smooth and monotone; no clip, no floor.
    const float p = std::log(kDisplayMidGrey) / std::log(std::pow(10.0F, -kLadVisualDensity));
    std::array<float, 3> out{};
    std::array<float, 3> black{};
    std::array<float, 3> white{};
    for (std::size_t c = 0; c < 3; ++c) {
        const float d_min = t.density[c].front();
        const float lad_t = std::pow(10.0F, -(t.lad[c] - d_min));
        const float scale = kDisplayMidGrey / std::pow(lad_t, p);
        const float transmittance = std::pow(10.0F, -std::max(status_a[c] - d_min, 0.0F));
        out[c] = scale * std::pow(transmittance, p);
        black[c] = scale * std::pow(std::pow(10.0F, -(t.density[c].back() - d_min)), p);
        white[c] = scale;   // the clear base
    }
    // Viewing surround. The print is made for a dark cinema (system contrast about 1.5); a
    // desktop is viewed in a lit room (about 1.1), where the same print reads crushed and hot.
    // Ease the contrast in log luminance by 1.1/1.5 on both sides of mid-grey, toward fixed
    // ends: the print's own D-max black and its clear-base white. Blended in over the first
    // stop each side so there is no kink at grey; black and white do not move, so nothing is
    // lifted to a haze and whites stay white.
    constexpr float kSurroundContrast = 1.1F / 1.5F;
    const auto luma = [](const std::array<float, 3>& v) { return 0.2126F * v[0] + 0.7152F * v[1] + 0.0722F * v[2]; };
    const float y = luma(out);
    const float y_black = luma(black);
    const float y_white = luma(white);
    // Beyond D-max or the clear base (unreachable for a real print) the projection is left as it was.
    if (y > y_black && y < y_white && y_black > 0.0F && y_black < kDisplayMidGrey && y_white > kDisplayMidGrey) {
        const float x = std::log(y / kDisplayMidGrey);
        const float x_end = std::log((x < 0.0F ? y_black : y_white) / kDisplayMidGrey);
        const float u = std::clamp(x / x_end, 0.0F, 1.0F);
        const float s = kSurroundContrast;
        const float eased = x_end * (s * u + (1.0F - s) * u * u);   // slope s at grey, the end fixed
        const float b = std::clamp(std::abs(x) / std::log(2.0F), 0.0F, 1.0F);
        const float w = b * b * (3.0F - 2.0F * b);
        const float gain = std::exp(w * (eased - x));
        for (auto& v : out) v *= gain;
    }
    return out;
}

std::array<float, 3> print_pixel(const PrintDensityTables& t, const NegativeInversion& inv, const PrintSettings& s,
                                 float r, float g, float b) {
    return project_print(t, print_status_a(t, s, negative_density(inv, r, g, b)));
}


namespace {

// Per-render lookup tables: inverse film tone and the three analytical dye curves.
struct PrintLuts {
    static constexpr int kN = 4096;
    float tone_max = 1.0F;
    std::vector<float> stops_of_tone;                 // index: tone / tone_max
    float log_h_lo = 0.0F, log_h_hi = 1.0F;
    std::array<std::vector<float>, 3> dye;            // index: (log_h - lo) / (hi - lo)
};

float lut_at(const std::vector<float>& lut, float u) {
    const float f = std::clamp(u, 0.0F, 1.0F) * static_cast<float>(lut.size() - 1U);
    const std::size_t i = std::min(static_cast<std::size_t>(f), lut.size() - 2U);
    const float t = f - static_cast<float>(i);
    return lut[i] + (lut[i + 1] - lut[i]) * t;
}

PrintLuts build_luts(const PrintDensityTables& t, const NegativeInversion& inv) {
    PrintLuts l;
    // Sample the film stage once on a fine stop grid and keep its running maximum: the first
    // grid point whose maximum reaches a tone is the lowest exposure that produces it (the
    // same answer as stops_for_tone), and one sweep fills the whole table.
    constexpr int kGrid = 8192;
    constexpr float kLo = -16.0F, kHi = 12.0F;
    const float dx = (kHi - kLo) / static_cast<float>(kGrid - 1);
    std::vector<float> envelope(kGrid);
    float running = 0.0F;
    for (int j = 0; j < kGrid; ++j) {
        running = std::max(running, film_tone_forward(inv, kLo + dx * static_cast<float>(j)));
        envelope[static_cast<std::size_t>(j)] = running;
    }
    l.tone_max = std::max(running, 1e-3F);
    l.stops_of_tone.resize(PrintLuts::kN);
    std::size_t j = 0;
    for (int i = 0; i < PrintLuts::kN; ++i) {
        const float tone = l.tone_max * static_cast<float>(i) / static_cast<float>(PrintLuts::kN - 1);
        while (j + 1 < envelope.size() && envelope[j] < tone) ++j;
        float stops = kLo + dx * static_cast<float>(j);
        if (j > 0 && envelope[j] > envelope[j - 1] && envelope[j] >= tone) {
            const float f = (tone - envelope[j - 1]) / (envelope[j] - envelope[j - 1]);
            stops -= dx * (1.0F - std::clamp(f, 0.0F, 1.0F));
        }
        l.stops_of_tone[static_cast<std::size_t>(i)] = stops;
    }
    l.log_h_lo = t.log_h.front();
    l.log_h_hi = t.log_h.back();
    for (std::size_t c = 0; c < 3; ++c) {
        const auto m = monotone_tangents(t.log_h, t.analytical[c]);
        l.dye[c].resize(PrintLuts::kN);
        for (int i = 0; i < PrintLuts::kN; ++i) {
            const float e = l.log_h_lo + (l.log_h_hi - l.log_h_lo) * static_cast<float>(i) / static_cast<float>(PrintLuts::kN - 1);
            l.dye[c][static_cast<std::size_t>(i)] = hermite(t.log_h, t.analytical[c], m, e);
        }
    }
    return l;
}

std::array<float, 3> lut_negative_density(const PrintLuts& l, const NegativeInversion& inv, float r, float g, float b) {
    const float rr = std::max(r, 0.0F), gg = std::max(g, 0.0F), bb = std::max(b, 0.0F);
    const float y = 0.2126F * rr + 0.7152F * gg + 0.0722F * bb;
    const float tone = std::pow(y, 1.0F / 2.2F);
    const float stops_y = tone >= l.tone_max ? 12.0F : lut_at(l.stops_of_tone, tone / l.tone_max);
    const float v[3] = {rr, gg, bb};
    std::array<float, 3> out{};
    for (std::size_t c = 0; c < 3; ++c) {
        float stops = stops_y;
        if (y > 1e-9F) stops += std::log2(std::max(v[c], 1e-6F * y) / y);
        out[c] = inv.gamma_negative * kLog10Of2 * std::clamp(stops, -20.0F, 16.0F);
    }
    return out;
}

std::array<float, 3> lut_print_rgb(const PrintLuts& l, const PrintDensityTables& t, const PrintSettings& s,
                                   const std::array<float, 3>& negative) {
    const auto log_h = print_log_h(t, s, negative);
    const float slope = 1.0F + kContrastRange * std::clamp(s.contrast / 100.0F, -1.0F, 1.0F);
    std::array<float, 3> dye{};
    for (std::size_t c = 0; c < 3; ++c) {
        const float e = t.base_log_h[c] + (log_h[c] - t.base_log_h[c]) * slope;
        dye[c] = lut_at(l.dye[c], (e - l.log_h_lo) / (l.log_h_hi - l.log_h_lo));
    }
    std::array<float, 3> status_a{};
    for (std::size_t c = 0; c < 3; ++c) {
        const float integral = t.crosstalk[c * 3 + 0] * dye[0] + t.crosstalk[c * 3 + 1] * dye[1] + t.crosstalk[c * 3 + 2] * dye[2];
        status_a[c] = paper_black_shape(integral, t.density[c].back(), s.paper_black);
    }
    return project_print(t, status_a);
}

}  // namespace

std::array<float, 3> auto_timing_log_h(const PrintDensityTables& t, const NegativeInversion& inv, const Image& img) {
    if (img.channels != 3 || img.width <= 0 || img.height <= 0) return {0.0F, 0.0F, 0.0F};
    const PrintLuts l = build_luts(t, inv);
    const int stride = std::max(1, std::max(img.width, img.height) / 256);
    const float cx = 0.5F * static_cast<float>(img.width - 1);
    const float cy = 0.5F * static_cast<float>(img.height - 1);
    const float sigma = 0.35F * static_cast<float>(std::min(img.width, img.height));
    double sum[3] = {0.0, 0.0, 0.0};
    double weight_sum = 0.0;
    for (int y = 0; y < img.height; y += stride) {
        for (int x = 0; x < img.width; x += stride) {
            const std::size_t b = (static_cast<std::size_t>(y) * static_cast<std::size_t>(img.width) + static_cast<std::size_t>(x)) * 3U;
            const auto d = lut_negative_density(l, inv, img.pixels[b], img.pixels[b + 1], img.pixels[b + 2]);
            const float dx = static_cast<float>(x) - cx;
            const float dy = static_cast<float>(y) - cy;
            const float spread = std::max({d[0], d[1], d[2]}) - std::min({d[0], d[1], d[2]});
            const double w = std::exp(-(dx * dx + dy * dy) / (2.0F * sigma * sigma)) / (1.0F + 4.0F * spread);
            for (int c = 0; c < 3; ++c) sum[c] += w * d[static_cast<std::size_t>(c)];
            weight_sum += w;
        }
    }
    if (weight_sum <= 0.0) return {0.0F, 0.0F, 0.0F};
    // log_h = base - D + auto: printing the mean density at base needs auto = mean.
    return {static_cast<float>(sum[0] / weight_sum), static_cast<float>(sum[1] / weight_sum),
            static_cast<float>(sum[2] / weight_sum)};
}

Image apply_print_density(const Image& in, const PrintDensityTables& t, const NegativeInversion& inv,
                          const PrintSettings& s, float strength) {
    if (in.channels != 3) throw std::invalid_argument("apply_print_density expects a 3-channel RGB image");
    const float k = std::clamp(strength, 0.0F, 1.0F);
    if (k <= 0.0F) return in;
    const PrintLuts l = build_luts(t, inv);
    Image out(in.width, in.height, 3);
    parallel_for_index(static_cast<std::ptrdiff_t>(in.pixel_count()), [&](std::ptrdiff_t pidx) {
        const std::size_t b = static_cast<std::size_t>(pidx) * 3U;
        const auto printed = lut_print_rgb(l, t, s, lut_negative_density(l, inv, in.pixels[b], in.pixels[b + 1], in.pixels[b + 2]));
        for (std::size_t c = 0; c < 3; ++c) {
            if (k >= 1.0F) {
                out.pixels[b + c] = printed[c];
            } else {
                const float a = std::pow(std::max(in.pixels[b + c], 0.0F), 1.0F / 2.2F);
                const float p = std::pow(printed[c], 1.0F / 2.2F);
                out.pixels[b + c] = std::pow(std::max(0.0F, a + k * (p - a)), 2.2F);
            }
        }
    });
    return out;
}

}  // namespace dfee
