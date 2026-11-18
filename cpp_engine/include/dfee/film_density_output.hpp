#pragma once

#include "dfee/film_density.hpp"

namespace dfee {

struct DensityReferenceOutputControls {
    DensityDiagnosticView view{};
    std::array<float, 3> balance_ev{};
};

// Authored neutral reference, not a measured scanner or spectral dye model.
class DensityReferenceOutput {
public:
    explicit DensityReferenceOutput(const FilmDensityPrototype& film);
    [[nodiscard]] std::array<float, 3> positive(const DensitySample& sample,
                                               DensityReferenceOutputControls controls = {}) const;
    // Diagnostic inverse, including the model's explicitly authored tails.
    // Zero excess has no finite equivalent exposure and is rejected here.
    [[nodiscard]] double equivalent_log_h(int record, double image_density) const;
    [[nodiscard]] double common_image_density(float log_h) const;
    [[nodiscard]] std::size_t inverse_table_bytes() const noexcept;
private:
    struct InversePoint { double image_density; float log_h; };
    FilmDensityPrototype film_;
    std::array<std::vector<InversePoint>, 3> inverse_;
    double reference_image_density_ = 0;
};

}  // namespace dfee
