#pragma once

#include "dfee/mask_sample.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dfee {

// V2 local exposure handoff for the existing developed-input renderer. The proxy
// stores log2(Y / 0.18) before material exposure; it is not scene radiance.
class EmulationExposureV2 {
public:
    static constexpr int contract_version = 2;

    EmulationExposureV2(const LuminanceImage& proxy, int width, int height, float material_exposure_ev)
        : proxy_(&proxy), width_(width), height_(height), material_exposure_ev_(material_exposure_ev) {
        if (width <= 0 || height <= 0 || proxy.width <= 0 || proxy.height <= 0 ||
            proxy.values.size() != static_cast<std::size_t>(proxy.width) * static_cast<std::size_t>(proxy.height) ||
            !std::isfinite(material_exposure_ev) ||
            !std::all_of(proxy.values.begin(), proxy.values.end(), [](float v) { return std::isfinite(v); })) {
            throw std::invalid_argument("Invalid v2 emulation exposure proxy or geometry");
        }
    }

    // Material exposure is added to the lookup coordinate, not to image pixels.
    [[nodiscard]] float at(int x, int y) const {
        return sample_mask_scaled(*proxy_, x, y, width_, height_) + material_exposure_ev_;
    }

private:
    const LuminanceImage* proxy_;
    int width_;
    int height_;
    float material_exposure_ev_;
};

} // namespace dfee
