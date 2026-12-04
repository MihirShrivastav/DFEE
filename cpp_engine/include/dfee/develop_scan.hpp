#pragma once

#include <array>

#include "dfee/image.hpp"

namespace dfee {

// Develop & Scan: what development and scanning do to a finished negative or slide, as
// outcome controls (spec 2026-12-04-develop-and-scan-design.md). Runs after grain and
// before print. Tone works on OKLab L, colour on OKLab chroma and hue, Balance is a
// uniform OKLab a/b offset. Neutral parameters are an exact bypass.

enum class FadeColor { Stock, Neutral, Warm, Cool };

struct DevelopScanParams {
    bool auto_scan = false;
    float punch = 0.0F, highlights = 0.0F, shadows = 0.0F;   // -1..1
    float fade = 0.0F;                                        // 0..1
    float color = 0.0F, palette = 0.0F;                       // -1..1 (palette: -1 golden, +1 cool)
    float balance_warmth = 0.0F, balance_tint = 0.0F;         // -1..1 (+ warm, + magenta)
    std::array<float, 2> fade_tint_ab{0.0F, 0.0F};            // OKLab a,b of the fade base at fade = 1
    std::array<float, 2> light_cast_ab{0.0F, 0.0F};           // Light character cast; Auto scan keeps it
    bool monochrome = false;
};

// Per-photo scan levels and grey balance (Auto scan). The default is the identity.
struct ScanBaseline {
    float black_l = 0.0F, white_l = 1.0F, balance_a = 0.0F, balance_b = 0.0F;
};

// True when the stage changes nothing and is skipped entirely.
[[nodiscard]] bool develop_scan_is_identity(const DevelopScanParams& p);

// The tone mapping of OKLab L: scan levels, Punch, Highlights, Shadows, then Fade.
// Only Fade lifts black.
[[nodiscard]] float scan_tone_L(float L, const DevelopScanParams& p, const ScanBaseline& base);

// Applies the stage to linear sRGB. Values above 1 and below 0 pass through unclamped.
// exposure_proxy is the film's exposure map (needed only for Palette).
[[nodiscard]] Image apply_develop_scan(const Image& rgb_linear, const DevelopScanParams& p,
                                       const ScanBaseline& base, const LuminanceImage* exposure_proxy);

}  // namespace dfee
