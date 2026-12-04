#include "dfee/curve_mapping.hpp"
#include <algorithm>
namespace dfee {
CharacteristicCurve map_characteristic_curve(const CharacteristicCurve& a,
                                             float film_contrast, float highlight_rolloff, float shadow_lift) {
    // The display-referred film tone (renderer) uses gamma (luma contrast), d_min (black floor)
    // and d_max (soft white ceiling / highlight shoulder). Map the creative controls onto those.
    CharacteristicCurve c = a;
    const float con = std::clamp(film_contrast / 100.0f, 0.0f, 2.0f);        // 1.0 = neutral
    c.gamma = std::clamp(a.gamma * (0.7f + 0.3f * con), 0.3f, 3.0f);         // Film Contrast scales luma contrast
    const float roll = std::clamp(highlight_rolloff / 100.0f, 0.0f, 2.0f);   // 1.0 = neutral
    c.d_max = std::clamp(a.d_max - (roll - 1.0f) * 0.14f, 0.72f, 1.0f);      // Highlight Rolloff lowers the white ceiling
    // Shadow Lift is intentionally NOT mapped onto d_min: raising the black floor
    // lifts true black uniformly and reads as a milky fog. It is applied instead as
    // a black-preserving shadow toe in the renderer (see shadow_lift_norm). d_min
    // stays at the stock's authored fog level. (shadow_lift consumed downstream.)
    (void)shadow_lift;
    return c;
}
float map_exposure_shift(float film_exposure_ev, bool is_reversal) {
    const float bias = is_reversal ? 0.0f : 0.20f; // gentle expose-to-right for negatives; larger blows highlights
    return film_exposure_ev + bias;
}

DevelopmentPush development_push(float stops) {
    const float p = std::clamp(stops, -2.0f, 2.0f);
    DevelopmentPush d;
    d.stops = p;
    if (p == 0.0f) return d;
    d.gamma_mult = 1.0f + (p > 0.0f ? 0.12f : 0.10f) * p;
    d.shoulder_hardness_mult = 1.0f + 0.15f * p;
    d.toe_onset_mult = 1.0f - 0.08f * p;
    d.grain_strength_mult = 1.0f + (p > 0.0f ? 0.25f : 0.12f) * p;
    d.grain_size_mult = 1.0f + 0.08f * p;
    d.density_mult = 1.0f + 0.08f * p;
    d.crossover_mult = 1.0f + 0.30f * p;
    d.highlight_b_bias = 0.35f * std::max(p, 0.0f);
    return d;
}

CharacteristicCurve apply_development_push(const CharacteristicCurve& c, const DevelopmentPush& push) {
    // Every change leaves logE = 0 on the straight line, so mid-grey output is unchanged.
    CharacteristicCurve out = c;
    out.gamma = std::clamp(c.gamma * push.gamma_mult, 0.3f, 3.0f);
    out.shoulder_hardness = std::max(c.shoulder_hardness * push.shoulder_hardness_mult, 0.05f);
    out.toe_onset = std::max(c.toe_onset * push.toe_onset_mult, 0.05f);
    return out;
}
}
