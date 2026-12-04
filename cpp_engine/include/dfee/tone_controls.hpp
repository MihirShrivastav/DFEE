#pragma once

#include "dfee/image.hpp"

namespace dfee {

// Scene-referred EV-masked tone stage (filmic_v3). Region controls (Shadows/Midtones/
// Highlights) are EV dodge/burn through smooth luminance-zone masks applied as a uniform
// RGB multiply (hue/chroma-ratio preserving). Whites/Blacks set the endpoints; Contrast
// is a pivot power around mid-grey. Operates in place on linear (scene-referred) RGB.
// Control values are the raw slider units (-100..+100; 0 = no-op).
// See documentation/planning/tone-controls-rebuild-spec.md.
void apply_scene_referred_tone(
    Image& adjusted,
    float contrast_value,
    float highlights_value,
    float shadows_value,
    float whites_value,
    float blacks_value,
    float midtones_value);

// Black-preserving shadow toe on a [0, 1] tone: 0 -> 0 and the 0.5 knee -> 0.5, with a
// gamma of 1 - amount*0.55 below the knee, feathered to identity at the knee. amount in
// [-1, 1]: + opens shadow detail, - deepens it. Shared by the v4 renderer's Shadow Lift and
// Develop & Scan Shadows; never a floor lift (no haze).
[[nodiscard]] float shadow_toe(float y, float amount);

}  // namespace dfee
