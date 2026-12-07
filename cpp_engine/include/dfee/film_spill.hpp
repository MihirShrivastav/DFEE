#pragma once

#include "dfee/image.hpp"

namespace dfee {

// Film spill (bloom): light spreading sideways in the emulsion, lens and scan, applied to
// linear scene exposure before the film's tone curve. Energy-conserving:
//   E' = (1 - weight) * E + weight * (K * E),  K normalised to 1,
// where K is a two-exponential radial kernel (Frieser's form) with a short and a long
// component. Scales are fractions of the frame's short edge so preview and export match.
// See docs/superpowers/specs/2026-12-07-film-bloom-design.md.
struct FilmSpillParams {
    float weight = 0.0F;        // w, 0..0.45
    float short_scale = 0.0F;   // exponential decay length, fraction of short edge
    float long_scale = 0.0F;    // exponential decay length, fraction of short edge
    float long_share = 0.0F;    // share of K in the long component, 0..1
};

// Glow slider 0..100 (clamped) to spill parameters. Glow 0 gives weight 0 (no spill).
[[nodiscard]] FilmSpillParams film_spill_params(float glow);

// frame_short_edge <= 0 means min(width, height) of rgb_linear. Non-RGB images and
// weight <= 0 are returned unchanged. Takes the image by value and works in place: pass an
// rvalue at full resolution to keep the peak at three images (input, scatter, one blur).
[[nodiscard]] Image apply_film_spill(Image rgb_linear, const FilmSpillParams& params,
                                     int frame_short_edge = 0);

}  // namespace dfee
