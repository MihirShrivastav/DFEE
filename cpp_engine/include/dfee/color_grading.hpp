#pragma once

#include "dfee/image.hpp"

namespace dfee {

// Perceptual 3-way + global colour grading (see documentation/planning/color-grading-spec.md).
// Per-zone hue is degrees (0..360), sat 0..100, lum -100..100. balance -100..100 shifts the
// shadow<->highlight midpoint; blending 0..100 widens the zone overlap; crossbalance
// -100..100 is the film split-tone shortcut (+ teal shadows / warm highlights).
// All zeros = neutral (no-op).
struct ColorGradeParams {
    float shadow_hue = 0.0F;
    float shadow_sat = 0.0F;
    float shadow_lum = 0.0F;
    float midtone_hue = 0.0F;
    float midtone_sat = 0.0F;
    float midtone_lum = 0.0F;
    float highlight_hue = 0.0F;
    float highlight_sat = 0.0F;
    float highlight_lum = 0.0F;
    float global_hue = 0.0F;
    float global_sat = 0.0F;
    float global_lum = 0.0F;
    float balance = 0.0F;
    float blending = 0.0F;
    float crossbalance = 0.0F;
    // Per-stock crossover context for the Crossbalance control (populated from the render
    // plan). Casts are OKLab (a,b) directions; scene_exposure_key -1..1 (under..over) shifts
    // the shadow<->highlight balance. All-zero casts fall back to the classic teal/warm look.
    float cross_shadow_a = 0.0F;
    float cross_shadow_b = 0.0F;
    float cross_highlight_a = 0.0F;
    float cross_highlight_b = 0.0F;
    float cross_exposure_sensitivity = 0.0F;
    float scene_exposure_key = 0.0F;
    // Crossover control (0..2, 1 = stock's authored amount). Drives the film's own
    // crossover cast (per-stock directions above) default-on, via the strong kCrossover
    // path. Crossbalance is the manual split-tone added on top.
    float crossover_strength = 1.0F;
    bool exposure_referenced = false;
    float material_exposure_ev = 0.0F;
};

// Applies the grade in place on linear-ish rendered RGB. Colour shifts are done in OKLab
// (luminance-preserving); neutral params leave the image byte-identical.
void apply_color_grading(Image& rendered, const ColorGradeParams& params,
    const LuminanceImage* exposure_proxy = nullptr);

// Tonal cast: the film's own shadow/highlight cast (cross_* directions) at
// crossover_strength, modulated by exposure. A film-stage effect, applied after the
// film's colour response and before halation, so Auto scan and Develop see it. Uses
// fixed tone zones (the grading Balance and Blending controls do not move it).
void apply_stock_tonal_cast(Image& rendered, const ColorGradeParams& params,
    const LuminanceImage* exposure_proxy = nullptr);

}  // namespace dfee
