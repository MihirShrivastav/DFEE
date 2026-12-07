#pragma once
#include <array>
namespace dfee {
struct CharacteristicCurve {
    float gamma = 1.0f;             // rendered contrast index (mid-slope)
    float latitude_stops = 8.0f;    // reference span; sets stops-per-output via kStopsRef
    float toe_onset = 2.0f;         // stops below mid where the toe join begins
    float toe_hardness = 1.0f;      // knee tightness (1 = C1 continuous)
    float shoulder_onset = 2.0f;    // stops above mid where the shoulder join begins
    float shoulder_hardness = 1.0f;
    float d_min = 0.0f;             // rendered black floor (perceptual)
    float d_max = 1.0f;             // rendered white ceiling (perceptual)
    // filmic_v5: start the shoulder no later than 0.03 below d_max, so a steep straight line
    // cannot overshoot the ceiling and fall back (a filmic_v4 flaw kept there for byte parity).
    bool monotone_shoulder = false;
};
// Perceptual tone in [0,1] for scene log-exposure `logE` (stops from mid-grey).
float curve_eval(const CharacteristicCurve& c, float logE);
// Scene log-exposure of a linear value relative to the metered mid-grey anchor, plus shift.
float scene_logE(float linear_value, float midtone_anchor, float exposure_shift_stops);
// Per-channel curve crossover: linear-light multipliers for R, G, B at log exposure `logE`,
// from evaluating the curve with each channel's gamma scaled by gamma_mult. Normalised so
// their Rec.709 luminance-weighted sum is 1 (colour only, tone unchanged), each within
// [0.5, 2]. Exactly {1,1,1} when gamma_mult is {1,1,1}.
std::array<float, 3> crossover_channel_ratio(const CharacteristicCurve& c,
                                             const std::array<float, 3>& gamma_mult, float logE);

// ---- Negative stage (filmic_v5; 2026-12-06-negative-scan-separation-design.md) ----
// The negative records scene log exposure (stops from mid-grey) on a long straight line;
// only the deep shadows (toe) and extreme highlights (shoulder) are compressed. All values
// are in stops from mid-grey.
struct NegativeCurve {
    float toe_start = -4.0F;      // where the toe begins
    float toe_span = 2.0F;        // the toe settles on toe_start - toe_span (the base + fog floor)
    float shoulder_start = 6.0F;  // where the shoulder begins
    float shoulder_span = 3.0F;   // the shoulder levels off at shoulder_start + shoulder_span
};
// Defaults from a stock's latitude L: toe at -0.4L (span 0.2L), shoulder at +0.6L (span 0.3L).
NegativeCurve negative_curve_from_latitude(float latitude_stops);
// Identity across the straight line, C1 exponential toe and shoulder.
float negative_logE(const NegativeCurve& n, float logE);
// The negative's floor: toe_start - toe_span.
float negative_floor(const NegativeCurve& n);
// The fraction of the negative's density range in use at `logE`: 0 at base + fog, 1 where
// the shoulder levels off (shoulder_start + shoulder_span).
float negative_fraction(const NegativeCurve& n, float logE);
// The exposure the stock curve sees after the scan undoes a film exposure of `ref` stops.
// The stock curve already models the negative at normal exposure, so the scan applies only
// the difference: a shift by -ref, plus how much more (or less) the negative's toe and
// shoulder compress at the actual exposure than at normal exposure. Exactly logE at ref 0;
// underexposed shadows lose contrast on the toe and overexposed highlights roll on the shoulder.
float scan_display_logE(const NegativeCurve& n, float logE, float ref);
}
