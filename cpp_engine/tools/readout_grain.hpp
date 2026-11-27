#pragma once

#include "dfee/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace dfee::research {

struct GrainGeometry {
    int full_width = 0, full_height = 0;
    int origin_x = 0, origin_y = 0;
    bool whole_frame = true;
};

inline void validate_readout_grain(const Image& image, const GrainGeometry& geometry,
    const GrainFieldIdentity& identity, const MaterialEffectsPlan& effects) {
    if (image.width <= 0 || image.height <= 0 || image.channels != 3
        || image.pixels.size() != std::size_t(image.width)*image.height*3
        || geometry.full_width <= 0 || geometry.full_height <= 0
        || std::max(geometry.full_width, geometry.full_height) > 16384
        || std::int64_t(geometry.full_width)*geometry.full_height > 64000000
        || image.width > geometry.full_width || image.height > geometry.full_height
        || geometry.origin_x < 0 || geometry.origin_y < 0
        || geometry.origin_x > geometry.full_width-image.width
        || geometry.origin_y > geometry.full_height-image.height)
        throw std::invalid_argument("Invalid readout-grain geometry");
    if (geometry.whole_frame && (geometry.origin_x != 0 || geometry.origin_y != 0
        || std::abs(std::int64_t(image.width)*geometry.full_height-
            std::int64_t(image.height)*geometry.full_width) > std::max(geometry.full_width,geometry.full_height)))
        throw std::invalid_argument("Whole-frame grain requires zero origin and matching aspect ratio");
    if (identity.policy != GrainIdentityPolicy::Material || identity.source_id == 0 || identity.seed == 0)
        throw std::invalid_argument("Readout grain requires explicit stable material identity");
    const auto bounded = [](float value, float low, float high) {
        if (!std::isfinite(value) || value < low || value > high)
            throw std::invalid_argument("Invalid readout-grain control");
    };
    bounded(effects.grain_strength,0,2);
    bounded(effects.grain_size,0,2);
    bounded(effects.grain_roughness,0,1);
    bounded(effects.grain_chroma_strength,0,1);
    bounded(effects.grain_target_pgi,1,100);
    bounded(effects.grain_clumpiness,0,1);
    bounded(effects.grain_micro_grit,0,1);
    bounded(effects.grain_layer_correlation,0,1);
    bounded(effects.grain_shadow_response,0,1.5F);
    bounded(effects.grain_midtone_response,0,1.5F);
    bounded(effects.grain_highlight_response,0,.85F);
    bounded(effects.grain_underexposure_coarsening,0,2);
    bounded(effects.grain_overexposure_smoothing,0,2);
    if (effects.grain_peak_zone != "lower_mid_to_mid" && effects.grain_peak_zone != "midtones"
        && effects.grain_peak_zone != "midtones_heavy" && effects.grain_peak_zone != "highlights_light")
        throw std::invalid_argument("Unknown grain tonal envelope");
    if (std::any_of(image.pixels.begin(),image.pixels.end(),[](float v) {
        return !std::isfinite(v) || v < 0 || v > 1;
    })) throw std::invalid_argument("Readout grain accepts bounded linear sRGB, NOT signed/HDR scene RGB");
}

inline Image readout_grain(const Image& image, const GrainGeometry& geometry,
    const GrainFieldIdentity& identity, const MaterialEffectsPlan& effects) {
    validate_readout_grain(image,geometry,identity,effects);
    if (effects.grain_strength == 0) return image;
    const FilmRenderer renderer;
    const auto field = renderer.prepare_filmic_grain_field(geometry.full_width,geometry.full_height,identity,effects);
    if (geometry.whole_frame) {
        const auto projected = renderer.project_filmic_grain_field(field,image.width,image.height);
        return renderer.apply_filmic_grain_region(image,projected,0,0,effects);
    }
    return renderer.apply_filmic_grain_region(image,field,geometry.origin_x,geometry.origin_y,effects);
}

} // namespace dfee::research
