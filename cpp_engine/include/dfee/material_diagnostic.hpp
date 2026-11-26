#pragma once

#include "dfee/independent_material.hpp"
#include <array>

namespace dfee {

enum class MappingSupport { Supported, Zero, NonpositiveY, IntensityFloor, CoordinateBounded, InvalidExposure };

struct ExposureMappingContext {
    std::string mapper_revision, normalization_id, illumination_id, source_revision, output_basis;
    bool lookup_bounded = false, intensity_floor_used = false, nonpositive_y = false;
};

struct ExposureMappingResult {
    MappingSupport support;
    ExposureMappingContext context;
    std::optional<FilmExposureInput> exposure;
};

// Validates a producer's declared result; this is not a native spectral mapper.
[[nodiscard]] ExposureMappingResult checked_mapping_result(
    ExposureMappingContext context, std::vector<double> relative_exposures, bool exact_zero = false);

class MaterialDiagnosticReadout {
public:
    explicit MaterialDiagnosticReadout(const IndependentMaterial& material);
    // Values are authored positive record coordinates, NOT calibrated scan RGB.
    [[nodiscard]] std::vector<std::optional<double>> positive_records(
        const IndependentMaterialState& state, double view_ev = 0) const;
private:
    IndependentMaterialState reference_;
    double sign_ = 1;
};

} // namespace dfee
