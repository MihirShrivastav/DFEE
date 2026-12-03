#pragma once
#include <array>

namespace dfee {

// Light character: how much of the shooting light's colour the film keeps, relative to the
// stock's design illuminant. Inputs are the scene's correlated colour temperature and DNG tint
// (from the RAW's recorded white balance, not an inferred spectrum). Returns an OKLab {a, b}
// offset applied before the film response. {0, 0} when the light is unknown or implausible
// (outside 2000-12000 K), any input is non-finite, or strength <= 0.
[[nodiscard]] std::array<float, 2> light_character_cast(float scene_cct_k, float scene_tint,
                                                        float design_illuminant_k, float strength_0_100);

}  // namespace dfee
