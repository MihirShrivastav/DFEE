#pragma once
#include "dfee/characteristic_curve.hpp"
namespace dfee {
CharacteristicCurve map_characteristic_curve(const CharacteristicCurve& authored,
                                             float film_contrast, float highlight_rolloff, float shadow_lift);
float map_exposure_shift(float film_exposure_ev, bool is_reversal);

// Push/Pull development (develop_push, stops; + = push, - = pull, clamped to +-2).
// Longer development raises contrast and granularity and widens the dye layers'
// mismatch (Kodak, "Push/Pull Processing"); shorter development does the opposite.
// Midtone brightness is not touched: the curve pivots on mid-grey. Values are starting
// points for photographic review, not measurements.
struct DevelopmentPush {
    float stops = 0.0f;
    float gamma_mult = 1.0f;              // contrast
    float shoulder_hardness_mult = 1.0f;  // push blocks up highlights harder
    float toe_onset_mult = 1.0f;          // push drops shadows into the toe sooner
    float grain_strength_mult = 1.0f;
    float grain_size_mult = 1.0f;
    float density_mult = 1.0f;            // film color density (colour stocks only)
    float crossover_mult = 1.0f;          // layer mismatch: tonal cast + channel divergence
    float highlight_b_bias = 0.0f;        // added to highlight_bias_lab b (bias units); push only
};
DevelopmentPush development_push(float stops);
CharacteristicCurve apply_development_push(const CharacteristicCurve& c, const DevelopmentPush& push);
}
