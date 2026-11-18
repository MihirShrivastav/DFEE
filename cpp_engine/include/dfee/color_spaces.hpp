#pragma once

#include <array>

#include "dfee/image.hpp"

namespace dfee {

enum class WorkingRgbSpace { LinearSrgb, LinearProphotoD50 };

// Colorimetric conversion only: preserves signed coordinates and values above one.
[[nodiscard]] std::array<float, 3> working_rgb_to_linear_srgb(
    const std::array<float, 3>& rgb, WorkingRgbSpace space);
[[nodiscard]] float working_rgb_luminance(const std::array<float, 3>& rgb, WorkingRgbSpace space);
// Analysis requires non-negative luminance; negative Y is floored, not sensor clipping.
[[nodiscard]] LuminanceImage compute_working_luminance(const Image& rgb, WorkingRgbSpace space);

[[nodiscard]] Image rgb_to_oklab(const Image& rgb);
[[nodiscard]] Image oklab_to_rgb(const Image& oklab);
[[nodiscard]] Image oklab_to_oklch(const Image& oklab);
[[nodiscard]] Image oklch_to_oklab(const Image& oklch);

}  // namespace dfee
