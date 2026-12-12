#include "dfee/develop_scan.hpp"
#include "dfee/film_character.hpp"
#include "dfee/optimizations.hpp"
#include "dfee/parallel.hpp"
#include "dfee/tone_controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <execution>
#include <vector>
#include <stdexcept>

namespace dfee {

float shadow_toe(float y, float amount) {
    constexpr float kShadowKnee = 0.5F;       // tone below this is treated as shadow
    constexpr float kShadowGammaSpan = 0.55F; // + lifts (gamma<1), - deepens (gamma>1)
    if (!(y > 0.0F) || y >= kShadowKnee) return y;
    const float sgamma = 1.0F - amount * kShadowGammaSpan;
    const float u = y / kShadowKnee;
    const float lifted = kShadowKnee * std::pow(u, sgamma);
    const float w = 1.0F - u;   // feather to identity at the knee (no slope kink)
    return y + (lifted - y) * w;
}

namespace {

// Ottosson's OKLab on linear sRGB, without the floors and clamps of rgb_to_oklab /
// oklab_to_rgb, so highlights above 1 (halation, bloom) survive the stage.
std::array<float, 3> to_oklab(float r, float g, float b) {
    const float l = std::cbrt(0.4122214708F * r + 0.5363325363F * g + 0.0514459929F * b);
    const float m = std::cbrt(0.2119034982F * r + 0.6806995451F * g + 0.1073969566F * b);
    const float s = std::cbrt(0.0883024619F * r + 0.2817188376F * g + 0.6299787005F * b);
    return {0.2104542553F * l + 0.7936177850F * m - 0.0040720468F * s,
            1.9779984951F * l - 2.4285922050F * m + 0.4505937099F * s,
            0.0259040371F * l + 0.7827717612F * m - 0.8086757983F * s};
}

std::array<float, 3> from_oklab(float L, float a, float b) {
    const float lp = L + 0.3963377774F * a + 0.2158017574F * b;
    const float mp = L - 0.1055613458F * a - 0.0638541728F * b;
    const float sp = L - 0.0894841775F * a - 1.2914855480F * b;
    const float l = lp * lp * lp, m = mp * mp * mp, s = sp * sp * sp;
    return {4.0767416621F * l - 3.3077115913F * m + 0.2309699292F * s,
            -1.2684380046F * l + 2.6097574011F * m - 0.3413193965F * s,
            -0.0041960863F * l - 0.7034186147F * m + 1.7076147010F * s};
}

float smoothstep(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

bool baseline_is_identity(const ScanBaseline& b) {
    return b.black_l == 0.0F && b.white_l == 1.0F && b.balance_a == 0.0F && b.balance_b == 0.0F;
}

// Scan contrast about mid-grey (OKLab L of 18% grey), black and white held.
float punch_curve(float x, float punch) {
    constexpr float kPivot = 0.56F;
    if (!(x > 0.0F) || x >= 1.0F) return x;
    const float g = punch >= 0.0F ? 1.0F + 0.8F * punch : 1.0F / (1.0F + 0.8F * -punch);
    if (x < kPivot) return kPivot * std::pow(x / kPivot, g);
    return 1.0F - (1.0F - kPivot) * std::pow((1.0F - x) / (1.0F - kPivot), g);
}

// Open: a soft shoulder into white. Held: denser highlights. Mids and white untouched.
float highlights_curve(float x, float h) {
    if (!(x > 0.0F) || x >= 1.0F) return x;
    const float k = 1.0F + 0.6F * std::abs(h);
    const float s = h > 0.0F ? 1.0F - std::pow(1.0F - x, k) : std::pow(x, k);
    return x + (s - x) * smoothstep(0.45F, 0.8F, x);
}

}  // namespace

std::array<float, 2> resolve_fade_tint(FadeColor color, StockType type,
                                       const std::optional<std::array<float, 2>>& stock_override) {
    if (type == StockType::Monochrome) return {0.0F, 0.0F};
    switch (color) {
        case FadeColor::Stock:
            if (stock_override.has_value()) return *stock_override;
            return type == StockType::ColorReversal ? std::array<float, 2>{-0.004F, -0.012F}
                                                    : std::array<float, 2>{0.012F, 0.030F};
        case FadeColor::Neutral: return {0.0F, 0.0F};
        case FadeColor::Warm: return {0.010F, 0.030F};
        case FadeColor::Cool: return {-0.006F, -0.024F};
    }
    return {0.0F, 0.0F};
}

// Palette tables at palette = +1 (cool), nodes 0, 30, ..., 330 deg of OKLab hue; golden
// negates. Cool turns orange skin toward pink, yellow-greens toward green and cyan toward
// blue, and deepens and enriches blues; golden does the reverse (golden skin, lush
// yellow-greens, lighter, softer skies). 2026-12-04: raised from at most 6 deg, hue only,
// which was too subtle to see.
namespace {
constexpr std::array<double, 12> kPaletteHue{-7, -12, -15, -7, 12, 15, 7, 0, 10, 15, 5, 0};
constexpr std::array<double, 12> kPaletteChroma{0, 0, -0.03, -0.06, -0.08, -0.04, 0, 0.04, 0.08, 0.10, 0.04, 0};
constexpr std::array<double, 12> kPaletteLightnessEv{0, 0, 0, 0, 0, 0, 0, -0.05, -0.15, -0.20, -0.08, 0};

std::array<double, 12> scaled(const std::array<double, 12>& table, float palette, double base) {
    std::array<double, 12> out{};
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = base + table[i] * static_cast<double>(palette);
    return out;
}
}  // namespace

std::array<double, 12> palette_hue_shifts(float palette) { return scaled(kPaletteHue, palette, 0.0); }
std::array<double, 12> palette_chroma_gains(float palette) { return scaled(kPaletteChroma, palette, 1.0); }
std::array<double, 12> palette_lightness_ev(float palette) { return scaled(kPaletteLightnessEv, palette, 0.0); }

namespace {
// Auto scan's grey balance (2026-12-06-negative-scan-separation-design.md, section 4).
// Grey world over mid-tone near-neutrals, made robust the way camera AWB filters grey
// regions: pale sky is excluded (it is blue, not a cast), only the least coloured 40% of
// the candidates count, and the mean is trimmed 10% each side. Capped at 0.012 OKLab,
// about 1.5x the largest camera white-balance error in the 2026-12-06 review set.
constexpr float kBalanceCap = 0.012F;

// Pixels per block of the parallel scans below. Blocks are combined in index order, so
// results match the serial scan exactly.
constexpr std::size_t kScanBlock = std::size_t{1} << 18;

float trimmed_mean(std::vector<float>& v) {
    // Sorting equal values in any order gives the same sequence, so the sum is unchanged.
    std::sort(std::execution::par, v.begin(), v.end());
    const std::size_t cut = v.size() / 10;
    double sum = 0.0;
    for (std::size_t i = cut; i < v.size() - cut; ++i) sum += v[i];
    return static_cast<float>(sum / static_cast<double>(v.size() - 2 * cut));
}

std::array<float, 2> grey_balance(const Image& rgb_linear, const DevelopScanParams& p) {
    const std::size_t n = rgb_linear.pixel_count();
    if (!p.auto_scan || p.monochrome || p.keep_color || n == 0) return {0.0F, 0.0F};
    std::vector<std::array<float, 3>> candidates;   // a, b, chroma
    const auto classify = [&](std::size_t i, std::array<float, 3>& result) {
        const float* px = &rgb_linear.pixels[i * 3U];
        const auto [L, a, b] = to_oklab(px[0], px[1], px[2]);
        if (!(L >= 0.35F && L <= 0.75F)) return false;
        const float c = std::hypot(a, b);
        if (c >= 0.03F) return false;
        const float hue = std::atan2(b, a) * 57.29578F;   // -180..180
        const bool sky = b < -0.005F && hue < -80.0F && hue > -160.0F;   // 200..280 degrees
        if (sky) return false;
        result = {a, b, c};
        return true;
    };
    if (optimization_enabled("DFEE_RESEARCH_PARALLEL_SCAN_BALANCE")) {
        // Each block keeps its candidates in pixel order; blocks are joined in order, so
        // the list is the serial one. Memory stays proportional to the candidates.
        const std::size_t blocks = (n + kScanBlock - 1) / kScanBlock;
        std::vector<std::vector<std::array<float, 3>>> parts(blocks);
        parallel_for_index(static_cast<std::ptrdiff_t>(blocks), [&](std::ptrdiff_t block) {
            const std::size_t begin = static_cast<std::size_t>(block) * kScanBlock;
            const std::size_t end = std::min(n, begin + kScanBlock);
            auto& part = parts[static_cast<std::size_t>(block)];
            for (std::size_t i = begin; i < end; ++i) {
                std::array<float, 3> value;
                if (classify(i, value)) part.push_back(value);
            }
        });
        std::size_t total = 0;
        for (const auto& part : parts) total += part.size();
        candidates.reserve(total);
        for (const auto& part : parts) candidates.insert(candidates.end(), part.begin(), part.end());
    } else {
        for (std::size_t i = 0; i < n; ++i) {
            std::array<float, 3> value;
            if (classify(i, value)) candidates.push_back(value);
        }
    }
    if (candidates.empty() || static_cast<double>(candidates.size()) < 0.005 * static_cast<double>(n)) return {0.0F, 0.0F};
    std::vector<float> chroma;
    chroma.reserve(candidates.size());
    for (const auto& c : candidates) chroma.push_back(c[2]);
    const std::size_t k = (chroma.size() * 2) / 5;
    std::nth_element(chroma.begin(), chroma.begin() + static_cast<std::ptrdiff_t>(k), chroma.end());
    const float gate = std::max(chroma[k], 0.008F);
    std::vector<float> as, bs;
    for (const auto& c : candidates)
        if (c[2] <= gate) { as.push_back(c[0]); bs.push_back(c[1]); }
    return {std::clamp(trimmed_mean(as) - p.light_cast_ab[0], -kBalanceCap, kBalanceCap),
            std::clamp(trimmed_mean(bs) - p.light_cast_ab[1], -kBalanceCap, kBalanceCap)};
}
}  // namespace

std::array<float, 2> estimate_scan_balance(const Image& scene_rgb_linear, const DevelopScanParams& p) {
    return grey_balance(scene_rgb_linear, p);
}

ScanBaseline estimate_scan_baseline(const Image& film_rgb_linear, const DevelopScanParams& p,
                                    const std::optional<std::array<float, 2>>& scene_balance) {
    ScanBaseline out;
    const std::size_t n = film_rgb_linear.pixel_count();
    // Black point / White point ride on Auto's levels (none without Auto), within the
    // film's own black and white and the slider's full range.
    const auto apply_levels = [&p](ScanBaseline& b) {
        const float black = std::clamp(b.auto_black_l / kScanLevelRange + p.black, 0.0F, 1.0F);
        const float white = std::clamp((1.0F - b.auto_white_l) / kScanLevelRange + p.white, 0.0F, 1.0F);
        b.black_l = p.black == 0.0F ? b.auto_black_l : black * kScanLevelRange;
        b.white_l = p.white == 0.0F ? b.auto_white_l : 1.0F - white * kScanLevelRange;
    };
    if (!p.auto_scan || n == 0) {
        apply_levels(out);
        return out;
    }
    constexpr int kBins = 4096;
    constexpr float kMaxL = 1.5F;
    constexpr float kStrength = 0.35F;   // designer's call: keep each stock's toe and latitude
    // Per-block integer histograms, summed: counts do not depend on order.
    const std::size_t blocks = (n + kScanBlock - 1) / kScanBlock;
    std::vector<std::vector<std::uint32_t>> parts(blocks, std::vector<std::uint32_t>(kBins, 0));
    parallel_for_index(static_cast<std::ptrdiff_t>(blocks), [&](std::ptrdiff_t block) {
        const std::size_t begin = static_cast<std::size_t>(block) * kScanBlock;
        const std::size_t end = std::min(n, begin + kScanBlock);
        auto& part = parts[static_cast<std::size_t>(block)];
        for (std::size_t i = begin; i < end; ++i) {
            const float* px = &film_rgb_linear.pixels[i * 3U];
            const float L = to_oklab(px[0], px[1], px[2])[0];
            const float clamped = std::isfinite(L) ? std::clamp(L, 0.0F, kMaxL) : 0.0F;
            ++part[static_cast<std::size_t>(std::min(kBins - 1, static_cast<int>(clamped / kMaxL * kBins)))];
        }
    });
    std::vector<std::uint32_t> histogram(kBins, 0);
    for (const auto& part : parts)
        for (int bin = 0; bin < kBins; ++bin) histogram[static_cast<std::size_t>(bin)] += part[static_cast<std::size_t>(bin)];
    const auto percentile = [&](double q) {
        const double target = q * static_cast<double>(n);
        double seen = 0.0;
        for (int bin = 0; bin < kBins; ++bin) {
            seen += histogram[static_cast<std::size_t>(bin)];
            if (seen >= target) return (static_cast<float>(bin) + 0.5F) * kMaxL / kBins;
        }
        return kMaxL;
    };
    out.auto_black_l = kStrength * std::clamp(percentile(0.001), 0.0F, 0.15F);
    out.auto_white_l = 1.0F - kStrength * std::clamp(1.0F - percentile(0.999), 0.0F, 0.15F);
    apply_levels(out);
    const auto balance = (scene_balance && !p.monochrome && !p.keep_color) ? *scene_balance : grey_balance(film_rgb_linear, p);
    out.balance_a = balance[0];
    out.balance_b = balance[1];
    return out;
}

bool develop_scan_is_identity(const DevelopScanParams& p) {
    return !p.auto_scan && p.punch == 0.0F && p.highlights == 0.0F && p.shadows == 0.0F &&
           p.fade == 0.0F && p.color == 0.0F && p.palette == 0.0F && p.balance_warmth == 0.0F &&
           p.balance_tint == 0.0F && p.black == 0.0F && p.white == 0.0F;
}

ScanTone scan_tone(float L, const DevelopScanParams& p, const ScanBaseline& base) {
    float x = L;
    float k = 1.0F;
    if (base.black_l != 0.0F || base.white_l != 1.0F) x = (x - base.black_l) / (base.white_l - base.black_l);
    if (p.punch != 0.0F) {
        // Colour follows the curve's local slope, like a harder or softer paper grade.
        if (x > 0.0F && x < 1.0F) {
            constexpr float kPivot = 0.56F;
            const float g = p.punch >= 0.0F ? 1.0F + 0.8F * p.punch : 1.0F / (1.0F + 0.8F * -p.punch);
            const float u = x < kPivot ? x / kPivot : (1.0F - x) / (1.0F - kPivot);
            const float slope = g * std::pow(u, g - 1.0F);
            k *= std::clamp(1.0F + 0.5F * (slope - 1.0F), 0.85F, 1.2F);
        }
        x = punch_curve(x, p.punch);
    }
    if (p.highlights != 0.0F) {
        // Highlight colour follows the dye left above it: thinner as tones open toward white.
        const float y = highlights_curve(x, p.highlights);
        if (x > 0.0F && x < 1.0F) {
            const float w = smoothstep(0.45F, 0.8F, x);
            const float ratio = std::max(1.0F - y, 1.0e-4F) / (1.0F - x);
            k *= std::min(std::pow(ratio, 0.5F * w), 1.15F);
        }
        x = y;
    }
    if (p.shadows != 0.0F) {
        // Deepened shadows keep their purity; opened shadows gain colour slower than tone.
        const float y = shadow_toe(x, p.shadows);
        if (x > 1.0e-4F && x < 0.5F) {
            const float alpha = p.shadows < 0.0F ? 1.0F : 0.5F;
            k *= std::min(std::pow(y / x, alpha), 2.0F);
        }
        x = y;
    }
    if (p.fade != 0.0F) x = 0.12F * p.fade + x * (1.0F - 0.18F * p.fade);
    return {x, k};
}

float scan_tone_L(float L, const DevelopScanParams& p, const ScanBaseline& base) {
    return scan_tone(L, p, base).L;
}

Image apply_develop_scan(const Image& rgb_linear, const DevelopScanParams& p, const ScanBaseline& base,
                         const LuminanceImage* exposure_proxy) {
    if (develop_scan_is_identity(p) && baseline_is_identity(base)) return rgb_linear;
    const bool colour = !p.monochrome;
    Image out = rgb_linear;

    // Pass 1: scan levels and tone on L; grey balance, Color and Fade on chroma.
    const bool tone = p.punch != 0.0F || p.highlights != 0.0F || p.shadows != 0.0F || p.fade != 0.0F ||
                      base.black_l != 0.0F || base.white_l != 1.0F;
    const float gain = 1.0F + 0.5F * p.color;
    const bool tone_colour = p.punch != 0.0F || p.highlights != 0.0F || p.shadows != 0.0F;
    const bool chroma = colour && (gain != 1.0F || tone_colour || p.fade != 0.0F ||
                                   base.balance_a != 0.0F || base.balance_b != 0.0F);
    if (tone || chroma) {
        parallel_for_index(static_cast<std::ptrdiff_t>(out.pixel_count()), [&](std::ptrdiff_t i) {
            float* px = &out.pixels[static_cast<std::size_t>(i) * 3U];
            auto [L, a, b] = to_oklab(px[0], px[1], px[2]);
            const ScanTone t = scan_tone(L, p, base);
            L = t.L;
            if (chroma) {
                a = (a - base.balance_a) * t.chroma;
                b = (b - base.balance_b) * t.chroma;
                if (gain != 1.0F) {
                    // Colour behaves like dye density: richer colours darken, thinner ones
                    // lighten (never past white). Neutrals are protected.
                    const float c = std::hypot(a, b);
                    const float f = 1.0F + (gain - 1.0F) * smoothstep(0.008F, 0.04F, c);
                    a *= f;
                    b *= f;
                    const float lit = L - 0.35F * (c * f - c);
                    L = lit > L ? std::min(lit, std::max(L, 1.0F)) : std::max(0.0F, lit);
                }
                if (p.fade != 0.0F) {
                    // Strongest in the shadows: the faded base shows where the print is thinnest.
                    const float t = std::clamp(1.0F - L, 0.0F, 1.0F) * p.fade;
                    const float soften = 1.0F - 0.5F * t;
                    a = a * soften + p.fade_tint_ab[0] * t;
                    b = b * soften + p.fade_tint_ab[1] * t;
                }
            }
            const auto rgb = from_oklab(L, a, b);
            px[0] = rgb[0]; px[1] = rgb[1]; px[2] = rgb[2];
        });
    }

    // Pass 2: Palette through the film_character hue evaluator (neutrals cannot rotate).
    if (colour && p.palette != 0.0F) {
#if DFEE_HAS_OPENCV
        if (exposure_proxy == nullptr) throw std::invalid_argument("Palette needs the exposure proxy");
        CharacterProfile profile;
        profile.id = "develop_scan:palette";
        for (auto& zone : profile.zones) {
            zone.hue_shift_degrees = palette_hue_shifts(p.palette);
            zone.hue_chroma_gain = palette_chroma_gains(p.palette);
            zone.hue_lightness_ev = palette_lightness_ev(p.palette);
        }
        out = apply_developed_character(out, *exposure_proxy, profile, 0.0F);
#else
        (void)exposure_proxy;
        throw std::invalid_argument("Palette requires OpenCV support");
#endif
    }

    // Pass 3: Balance, a uniform OKLab a/b offset (hue relationships unchanged).
    if (colour && (p.balance_warmth != 0.0F || p.balance_tint != 0.0F)) {
        parallel_for_index(static_cast<std::ptrdiff_t>(out.pixel_count()), [&](std::ptrdiff_t i) {
            float* px = &out.pixels[static_cast<std::size_t>(i) * 3U];
            const auto lab = to_oklab(px[0], px[1], px[2]);
            const auto rgb = from_oklab(lab[0], lab[1] + 0.03F * p.balance_tint, lab[2] + 0.03F * p.balance_warmth);
            px[0] = rgb[0]; px[1] = rgb[1]; px[2] = rgb[2];
        });
    }
    return out;
}

}  // namespace dfee
