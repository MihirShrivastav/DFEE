#include "dfee/light_character.hpp"

#include <algorithm>
#include <cmath>

namespace dfee {
namespace {
// Starting constants, to be tuned in photographic review. kLightB is OKLab b per mired of
// mismatch: tungsten (2900 K) on daylight film (5500 K) at full strength gives b ~0.049,
// comparable to the Temperature slider at about +60.
constexpr float kLightB = 0.0003F;
constexpr float kLightA = 0.0004F;   // OKLab a per 10 DNG tint units (positive = magenta)
constexpr float kMinCct = 2000.0F;
constexpr float kMaxCct = 12000.0F;
}  // namespace

std::array<float, 2> light_character_cast(float scene_cct_k, float scene_tint,
                                          float design_illuminant_k, float strength_0_100) {
    if (!std::isfinite(scene_cct_k) || !std::isfinite(scene_tint) || !std::isfinite(design_illuminant_k) ||
        !std::isfinite(strength_0_100)) {
        return {0.0F, 0.0F};
    }
    const float s = strength_0_100 / 100.0F;
    if (s <= 0.0F || scene_cct_k < kMinCct || scene_cct_k > kMaxCct || design_illuminant_k <= 0.0F) {
        return {0.0F, 0.0F};
    }
    const float dmired = 1.0e6F / scene_cct_k - 1.0e6F / design_illuminant_k;   // > 0: warmer light
    return {kLightA * (scene_tint / 10.0F) * s, kLightB * dmired * s};
}

std::optional<WhiteBalanceSetting> shooting_light_white_balance(float scene_cct_k, float scene_tint,
                                                                float design_illuminant_k) {
    if (!std::isfinite(scene_cct_k) || !std::isfinite(scene_tint) || !std::isfinite(design_illuminant_k) ||
        scene_cct_k < kMinCct || scene_cct_k > kMaxCct || design_illuminant_k <= 0.0F) {
        return std::nullopt;
    }
    const auto cast = light_character_cast(scene_cct_k, scene_tint, design_illuminant_k, 100.0F);
    const auto units = [](float offset) {
        return std::clamp(offset / kWhiteBalanceOklabPerUnit, -100.0F, 100.0F);
    };
    return WhiteBalanceSetting{.temp = units(cast[1]), .tint = units(cast[0])};
}

}  // namespace dfee
