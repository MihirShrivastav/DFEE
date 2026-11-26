#pragma once

#include <filesystem>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace dfee {

enum class DensityDirection { Increasing, Decreasing };
enum class MaterialSupport { Supported, BelowSupport, AboveSupport, UnknownZeroLimit };

struct DensityKnot { double log_h = 0, density = 0; };
struct IndependentRecord {
    std::string label;
    DensityDirection direction = DensityDirection::Increasing;
    std::vector<DensityKnot> knots;
    std::optional<double> zero_density;
};

// Effective records, not isolated physical layers. No mapper, gain or readout.
struct IndependentMaterialDefinition {
    std::string id, revision, process, input_basis, output_basis;
    std::string exposure_units, evidence, source_url, source_sha256;
    std::string reference_evidence, model_evidence;
    double reference_log_h = 0;
    std::vector<IndependentRecord> records;
};

struct FilmExposureInput {
    std::string basis;
    std::string source_revision;
    // H/H_ref; Film EV and any transport have already been applied by the producer.
    std::vector<double> relative_exposures;
};

struct MaterialRecordSample {
    MaterialSupport support = MaterialSupport::Supported;
    std::optional<double> density;
    std::optional<double> slope_per_ev;
};

struct IndependentMaterialState {
    std::string material_revision, source_revision, output_basis;
    std::vector<MaterialRecordSample> records;
    // Canonical full-definition binding, shared rather than copied per sample.
    std::shared_ptr<const std::string> definition_binding;
};

[[nodiscard]] IndependentMaterialDefinition load_independent_material(const std::filesystem::path& path);
[[nodiscard]] const char* material_support_name(MaterialSupport support);

class IndependentMaterial {
public:
    explicit IndependentMaterial(IndependentMaterialDefinition definition);
    [[nodiscard]] const IndependentMaterialDefinition& definition() const noexcept { return definition_; }
    [[nodiscard]] MaterialRecordSample evaluate_record(std::size_t record, double relative_exposure) const;
    [[nodiscard]] IndependentMaterialState evaluate(const FilmExposureInput& input) const;
private:
    IndependentMaterialDefinition definition_;
    std::vector<std::vector<double>> slopes_;
    std::shared_ptr<const std::string> binding_;
};

} // namespace dfee
