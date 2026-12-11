#include "dfee/light_character.hpp"

#include <algorithm>
#include <cmath>

namespace dfee {
namespace {
// Starting constants, to be tuned in photographic review. kLightB is OKLab b per mired of
// mismatch: tungsten (2900 K) on daylight film (5500 K) at full strength gives b ~0.049,
// comparable to the Temperature slider at about +60.
constexpr float kLightB = 0.0003F;
// OKLab a per 10 DNG tint units. DNG tint is the white-balance setting for the light: a green
// light (fluorescent, mercury vapour) records a positive tint because the setting adds magenta
// (Adobe Camera Raw: raising Tint adds magenta), so the film's cast is the negative of it.
// Weighted like kLightB per unit of chromaticity: a tint unit is 1/3000 of a CIE 1960 uv
// offset from the Planckian locus, which runs ~0.00035 uv per mired near daylight (Krystek
// locus, 2900-6000 K), so 10 tint units ~ 9.5 mired ~ 0.0028 OKLab.
constexpr float kLightA = 0.0028F;
constexpr float kMinCct = 2000.0F;
constexpr float kMaxCct = 12000.0F;
}  // namespace

std::array<float, 2> light_character_cast(float scene_cct_k, float scene_tint,
                                          float design_illuminant_k, float strength_0_100,
                                          float green_rejection) {
    if (!std::isfinite(scene_cct_k) || !std::isfinite(scene_tint) || !std::isfinite(design_illuminant_k) ||
        !std::isfinite(strength_0_100)) {
        return {0.0F, 0.0F};
    }
    const float s = strength_0_100 / 100.0F;
    if (s <= 0.0F || scene_cct_k < kMinCct || scene_cct_k > kMaxCct || design_illuminant_k <= 0.0F) {
        return {0.0F, 0.0F};
    }
    const float dmired = 1.0e6F / scene_cct_k - 1.0e6F / design_illuminant_k;   // > 0: warmer light
    float a = -kLightA * (scene_tint / 10.0F) * s;
    // A fourth colour layer (cyan-sensitive, inhibiting the red record) suppresses the green
    // spike of discharge lighting: the stock keeps only part of a green cast.
    if (a < 0.0F && std::isfinite(green_rejection)) a *= 1.0F - std::clamp(green_rejection, 0.0F, 1.0F);
    return {a, kLightB * dmired * s};
}

std::optional<WhiteBalanceSetting> shooting_light_white_balance(float scene_cct_k, float scene_tint,
                                                                float design_illuminant_k, float green_rejection) {
    if (!std::isfinite(scene_cct_k) || !std::isfinite(scene_tint) || !std::isfinite(design_illuminant_k) ||
        scene_cct_k < kMinCct || scene_cct_k > kMaxCct || design_illuminant_k <= 0.0F) {
        return std::nullopt;
    }
    const auto cast = light_character_cast(scene_cct_k, scene_tint, design_illuminant_k, 100.0F, green_rejection);
    const auto units = [](float offset) {
        return std::clamp(offset / kWhiteBalanceOklabPerUnit, -100.0F, 100.0F);
    };
    return WhiteBalanceSetting{.temp = units(cast[1]), .tint = units(cast[0])};
}

}  // namespace dfee
