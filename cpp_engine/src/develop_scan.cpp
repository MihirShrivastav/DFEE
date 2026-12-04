#include "dfee/develop_scan.hpp"
#include "dfee/parallel.hpp"
#include "dfee/tone_controls.hpp"

#include <algorithm>
#include <cmath>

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

bool develop_scan_is_identity(const DevelopScanParams& p) {
    return !p.auto_scan && p.punch == 0.0F && p.highlights == 0.0F && p.shadows == 0.0F &&
           p.fade == 0.0F && p.color == 0.0F && p.palette == 0.0F && p.balance_warmth == 0.0F &&
           p.balance_tint == 0.0F;
}

float scan_tone_L(float L, const DevelopScanParams& p, const ScanBaseline& base) {
    float x = L;
    if (base.black_l != 0.0F || base.white_l != 1.0F) x = (x - base.black_l) / (base.white_l - base.black_l);
    if (p.punch != 0.0F) x = punch_curve(x, p.punch);
    if (p.highlights != 0.0F) x = highlights_curve(x, p.highlights);
    if (p.shadows != 0.0F) x = shadow_toe(x, p.shadows);
    if (p.fade != 0.0F) x = 0.12F * p.fade + x * (1.0F - 0.18F * p.fade);
    return x;
}

Image apply_develop_scan(const Image& rgb_linear, const DevelopScanParams& p, const ScanBaseline& base,
                         const LuminanceImage* /*exposure_proxy*/) {
    if (develop_scan_is_identity(p) && baseline_is_identity(base)) return rgb_linear;
    Image out = rgb_linear;
    parallel_for_index(static_cast<std::ptrdiff_t>(out.pixel_count()), [&](std::ptrdiff_t i) {
        float* px = &out.pixels[static_cast<std::size_t>(i) * 3U];
        auto lab = to_oklab(px[0], px[1], px[2]);
        lab[0] = scan_tone_L(lab[0], p, base);
        const auto rgb = from_oklab(lab[0], lab[1], lab[2]);
        px[0] = rgb[0]; px[1] = rgb[1]; px[2] = rgb[2];
    });
    return out;
}

}  // namespace dfee
