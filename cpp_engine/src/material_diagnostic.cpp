#include "dfee/material_diagnostic.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace dfee {
ExposureMappingResult checked_mapping_result(ExposureMappingContext context,
                                             std::vector<double> values, bool exact_zero) {
    if (context.mapper_revision.empty() || context.normalization_id.empty() || context.illumination_id.empty()
            || context.source_revision.empty() || context.output_basis.empty() || (values.size() != 1 && values.size() != 3))
        throw std::invalid_argument("Mapping result lacks identity, assumptions or record basis");
    ExposureMappingResult result{MappingSupport::Supported, std::move(context), {}};
    if (result.context.nonpositive_y) result.support = MappingSupport::NonpositiveY;
    else if (result.context.intensity_floor_used) result.support = MappingSupport::IntensityFloor;
    else if (result.context.lookup_bounded) result.support = MappingSupport::CoordinateBounded;
    else if (std::any_of(values.begin(), values.end(), [](double x) { return !std::isfinite(x) || x < 0; }))
        result.support = MappingSupport::InvalidExposure;
    if (result.support != MappingSupport::Supported) return result;
    const bool all_zero = std::all_of(values.begin(), values.end(), [](double x) { return x == 0; });
    if (exact_zero != all_zero) throw std::invalid_argument("Zero exposure must agree with producer's exact-zero observation");
    if (exact_zero) result.support = MappingSupport::Zero;
    result.exposure = FilmExposureInput{result.context.output_basis, result.context.source_revision, std::move(values)};
    return result;
}

MaterialDiagnosticReadout::MaterialDiagnosticReadout(const IndependentMaterial& material) {
    const auto& p = material.definition();
    const auto direction = p.records.front().direction;
    if (std::any_of(p.records.begin(), p.records.end(), [&](const IndependentRecord& r) { return r.direction != direction; }))
        throw std::invalid_argument("Diagnostic view requires consistent declared record direction");
    sign_ = direction == DensityDirection::Increasing ? 1 : -1;
    reference_ = material.evaluate({p.input_basis, "authored_unit_reference", std::vector<double>(p.records.size(), 1)});
    for (const auto& record : reference_.records)
        if (!record.density) throw std::invalid_argument("Diagnostic reference is outside material support");
}

std::vector<std::optional<double>> MaterialDiagnosticReadout::positive_records(
        const IndependentMaterialState& state, double view_ev) const {
    if (!std::isfinite(view_ev) || std::abs(view_ev) > 16)
        throw std::invalid_argument("View EV must be finite within [-16,16]");
    if (!state.definition_binding || !reference_.definition_binding || *state.definition_binding != *reference_.definition_binding
            || state.material_revision != reference_.material_revision || state.output_basis != reference_.output_basis
            || state.records.size() != reference_.records.size() || state.source_revision.empty())
        throw std::invalid_argument("Material/readout identity, process, basis or record-order mismatch");
    std::vector<std::optional<double>> values;
    for (std::size_t i = 0; i < state.records.size(); ++i) {
        const auto& record = state.records[i];
        if (!record.density) {
            if (record.support == MaterialSupport::Supported)
                throw std::invalid_argument("Supported material record lacks density");
            values.push_back({});
            continue;
        }
        if (record.support != MaterialSupport::Supported || !std::isfinite(*record.density)
                || *record.density < 0 || *record.density > 8)
            throw std::invalid_argument("Invalid material density/support");
        const double value = .18 * std::pow(10., sign_ * (*record.density - *reference_.records[i].density)) * std::exp2(view_ev);
        if (!std::isfinite(value)) throw std::invalid_argument("Diagnostic readout overflow");
        values.push_back(value);
    }
    return values;
}
} // namespace dfee
