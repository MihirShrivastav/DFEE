#pragma once
#include <array>
#include <optional>

namespace dfee {

// OKLab a/b offset per Temperature / Tint slider unit, applied before the film response.
inline constexpr float kWhiteBalanceOklabPerUnit = 0.0008F;

// Light character: how much of the shooting light's colour the film keeps, relative to the
// stock's design illuminant. Inputs are the scene's correlated colour temperature and DNG tint
// (from the RAW's recorded white balance, not an inferred spectrum). Returns an OKLab {a, b}
// offset applied before the film response. {0, 0} when the light is unknown or implausible
// (outside 2000-12000 K), any input is non-finite, or strength <= 0. green_rejection (0..1) is
// the share of a green light's cast the stock suppresses (a fourth colour layer).
[[nodiscard]] std::array<float, 2> light_character_cast(float scene_cct_k, float scene_tint,
                                                        float design_illuminant_k, float strength_0_100,
                                                        float green_rejection = 0.0F);

struct WhiteBalanceSetting {
    float temp = 0.0F;   // Temperature slider units, -100..100
    float tint = 0.0F;   // Tint slider units, -100..100
};

// The Temperature / Tint that make the film see the shooting light ("Film sees: Shooting
// light"): the full light cast in slider units, clamped to the sliders' range. nullopt when
// the light is unknown or implausible.
[[nodiscard]] std::optional<WhiteBalanceSetting> shooting_light_white_balance(
    float scene_cct_k, float scene_tint, float design_illuminant_k, float green_rejection = 0.0F);

}  // namespace dfee
