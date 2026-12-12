#pragma once

#include <array>
#include <optional>

#include "dfee/image.hpp"
#include "dfee/profile.hpp"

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
    // Black point / White point: offsets on Auto scan's levels, -1..1 of kScanLevelRange.
    // The applied level stays between the film's own black (white) and the full range.
    float black = 0.0F, white = 0.0F;
    std::array<float, 2> fade_tint_ab{0.0F, 0.0F};            // OKLab a,b of the fade base at fade = 1
    std::array<float, 2> light_cast_ab{0.0F, 0.0F};           // Light character cast; Auto scan keeps it
    bool monochrome = false;
    bool keep_color = false;   // slides: Auto scan sets levels only; the grey balance stays 0
};

// OKLab L span of the Black point / White point sliders at 100.
inline constexpr float kScanLevelRange = 0.06F;

// Per-photo scan levels and grey balance (Auto scan plus the Black point / White point
// offsets). The default is the identity. auto_* are Auto scan's own levels, for the UI.
struct ScanBaseline {
    float black_l = 0.0F, white_l = 1.0F, balance_a = 0.0F, balance_b = 0.0F;
    float auto_black_l = 0.0F, auto_white_l = 1.0F;
};

// True when the stage changes nothing and is skipped entirely.
[[nodiscard]] bool develop_scan_is_identity(const DevelopScanParams& p);

// The tone mapping of OKLab L: scan levels, Punch, Highlights, Shadows, then Fade.
// Only Fade lifts black.
[[nodiscard]] float scan_tone_L(float L, const DevelopScanParams& p, const ScanBaseline& base);

// The same tone mapping plus the chroma factor that follows it, as on film and paper:
// Contrast enriches colour where it steepens the tones and thins it where it compresses
// them; opened highlights thin toward white and held ones regain a little density;
// deepened shadows keep their purity and opened ones stay subtle. Neutrals stay neutral
// because the factor scales chroma.
struct ScanTone {
    float L = 0.0F;
    float chroma = 1.0F;
};
[[nodiscard]] ScanTone scan_tone(float L, const DevelopScanParams& p, const ScanBaseline& base);

// OKLab a,b of the Fade base at full Fade. Stock: a warm-orange residue for negatives and a
// neutral-cool one for reversal, or the stock's scan.fade_base_oklab override. Monochrome is
// always neutral.
[[nodiscard]] std::array<float, 2> resolve_fade_tint(FadeColor color, StockType type,
                                                     const std::optional<std::array<float, 2>>& stock_override);

// Palette hue shifts (degrees) on the film_character evaluator's 12 nodes (h * 30 deg).
// +1 is cool (neutral-pink skin, truer greens, deeper blues), -1 golden.
[[nodiscard]] std::array<double, 12> palette_hue_shifts(float palette);
[[nodiscard]] std::array<double, 12> palette_chroma_gains(float palette);   // 1 = unchanged
[[nodiscard]] std::array<double, 12> palette_lightness_ev(float palette);

// Auto scan: like a lab operator setting each frame. Measured on the film output before
// grain (grain would make the percentiles depend on resolution). Levels move 35% of the way
// to the frame's darkest and brightest tones (P0.1/P99.9 of OKLab L, each capped at 0.15);
// the grey balance is a robust mean a,b of mid-tone neutrals (pale sky excluded, the least
// coloured 40% kept, 10% trimmed each side) minus the Light character cast, capped at 0.012,
// and needs at least 0.5% neutral pixels. scene_balance, from estimate_scan_balance, replaces
// the balance measured on the film. Identity when auto_scan is off.
[[nodiscard]] ScanBaseline estimate_scan_baseline(const Image& film_rgb_linear, const DevelopScanParams& p,
                                                  const std::optional<std::array<float, 2>>& scene_balance = std::nullopt);

// Auto scan's grey balance measured on the film's input (the developed scene before the
// stock acts), so it removes the source cast and leaves the stock's own neutral cast.
// Pass the result to estimate_scan_baseline. {0,0} when auto_scan is off or monochrome.
[[nodiscard]] std::array<float, 2> estimate_scan_balance(const Image& scene_rgb_linear, const DevelopScanParams& p);

// Applies the stage to linear sRGB. Values above 1 and below 0 pass through unclamped.
// exposure_proxy is the film's exposure map (needed only for Palette).
[[nodiscard]] Image apply_develop_scan(const Image& rgb_linear, const DevelopScanParams& p,
                                       const ScanBaseline& base, const LuminanceImage* exposure_proxy);

}  // namespace dfee
