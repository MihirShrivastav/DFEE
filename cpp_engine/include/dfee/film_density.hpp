#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace dfee {

enum class DensityTailPolicy { ConstantLow, AuthoredAsymptoticToeV1 };

// Experimental effective-record model, NOT isolated dye amounts or a spectral fit.
struct DensityPrototypeProfile {
    std::string id, source_url, source_sha256, calibration_status;
    float reference_log_h = -1.44F;
    float scan_exponent = 1.5F;
    std::array<float, 9> record_matrix{1, 0, 0, 0, 1, 0, 0, 0, 1};
    std::array<std::vector<std::array<float, 2>>, 3> curves;
};

struct DensitySample {
    std::array<float, 3> density{}, transmittance{}, preview_prophoto{};
    // Separate excess avoids cancellation when total density rounds to base.
    std::array<double, 3> image_density{};
    DensityTailPolicy tail_policy = DensityTailPolicy::ConstantLow;
    int nonpositive_records = 0;
    int floored_records = 0;
    int low_tail_records = 0, high_tail_records = 0;
};

struct DensityDiagnosticView {
    float exposure_ev = 0;
    float exponent = 1.5F;
};

[[nodiscard]] DensityPrototypeProfile load_density_prototype_profile(const std::filesystem::path& path);

class FilmDensityPrototype {
public:
    explicit FilmDensityPrototype(DensityPrototypeProfile profile,
                                  DensityTailPolicy tail_policy = DensityTailPolicy::ConstantLow);
    [[nodiscard]] const DensityPrototypeProfile& profile() const noexcept { return profile_; }
    [[nodiscard]] DensityTailPolicy tail_policy() const noexcept { return tail_policy_; }
    [[nodiscard]] const std::array<double, 3>& base_density() const noexcept { return base_density_; }
    // Explicit stops relative to technical RAW output; coupling is an uncalibrated
    // research control (0..0.25), default OFF. No scene histogram is consumed here.
    [[nodiscard]] DensitySample evaluate(const std::array<float, 3>& linear_prophoto,
                                         float exposure_ev = 0, float coupling = 0) const;
    [[nodiscard]] DensitySample evaluate_material(const std::array<float, 3>& linear_prophoto,
                                                  float exposure_ev = 0, float coupling = 0) const;
    // Authored positive view only; never modifies material density/transmittance.
    [[nodiscard]] std::array<float, 3> diagnostic_positive(const DensitySample& sample,
                                                          DensityDiagnosticView view) const;
    [[nodiscard]] float density_at(int record, float log_h) const;
    [[nodiscard]] float density_slope_at(int record, float log_h) const;
    [[nodiscard]] double image_density_at(int record, float log_h) const;
    // Inverts only supported, uniquely identifiable densities. No tail inference.
    [[nodiscard]] float log_h_at_density(int record, float density) const;
private:
    DensityPrototypeProfile profile_;
    DensityTailPolicy tail_policy_;
    std::array<std::vector<float>, 3> slopes_;
    std::array<float, 3> reference_density_{};
    std::array<double, 3> base_density_{};
};
}
