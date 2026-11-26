#include "dfee/independent_material.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <limits>
#include <sstream>
#include <locale>
#include <set>
#include <stdexcept>
#include <utility>
#include <yaml-cpp/yaml.h>

namespace dfee {
namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

void keys(const YAML::Node& node, const std::set<std::string>& allowed) {
    require(node.IsMap(), "Material node must be a mapping");
    std::set<std::string> seen;
    for (const auto& item : node) {
        const auto name = item.first.as<std::string>();
        require(allowed.contains(name) && seen.insert(name).second, "Unknown or duplicate material field");
    }
}

// Standard PCHIP endpoint limiter; interior slopes use Fritsch-Butland means.
double endpoint(double h0, double h1, double d0, double d1) {
    double m = ((2 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
    if (m * d0 <= 0) return 0;
    if (d0 * d1 <= 0 && std::abs(m) > 3 * std::abs(d0)) m = 3 * d0;
    return m;
}
}

IndependentMaterialDefinition load_independent_material(const std::filesystem::path& path) {
    require(std::filesystem::file_size(path) <= 1024 * 1024, "Material file exceeds 1 MiB");
    const auto root = YAML::LoadFile(path.string());
    keys(root, {"schema", "id", "revision", "process", "input_basis", "output_basis",
                "exposure_units", "evidence", "source_url", "source_sha256", "reference_log_h",
                "reference_evidence", "model_evidence", "records"});
    require(root["schema"].as<std::string>() == "dfee.independent-material.v1", "Unsupported material schema");
    IndependentMaterialDefinition p;
    p.id = root["id"].as<std::string>();
    p.revision = root["revision"].as<std::string>();
    p.process = root["process"].as<std::string>();
    p.input_basis = root["input_basis"].as<std::string>();
    p.output_basis = root["output_basis"].as<std::string>();
    p.exposure_units = root["exposure_units"].as<std::string>();
    p.evidence = root["evidence"].as<std::string>();
    p.reference_evidence = root["reference_evidence"].as<std::string>();
    p.model_evidence = root["model_evidence"].as<std::string>();
    p.source_url = root["source_url"].as<std::string>();
    p.source_sha256 = root["source_sha256"].as<std::string>();
    p.reference_log_h = root["reference_log_h"].as<double>();
    const auto records = root["records"];
    require(records.IsSequence() && (records.size() == 1 || records.size() == 3), "Expected one or three records");
    for (const auto& node : records) {
        keys(node, {"label", "direction", "zero_density", "knots"});
        IndependentRecord r;
        r.label = node["label"].as<std::string>();
        const auto direction = node["direction"].as<std::string>();
        require(direction == "increasing" || direction == "decreasing", "Unknown density direction");
        r.direction = direction == "increasing" ? DensityDirection::Increasing : DensityDirection::Decreasing;
        if (node["zero_density"] && !node["zero_density"].IsNull()) r.zero_density = node["zero_density"].as<double>();
        require(node["knots"].IsSequence() && node["knots"].size() <= 256, "Invalid curve sequence");
        for (const auto& point : node["knots"]) {
            require(point.IsSequence() && point.size() == 2, "Expected log10 exposure/density pair");
            r.knots.push_back({point[0].as<double>(), point[1].as<double>()});
        }
        p.records.push_back(std::move(r));
    }
    // Apply the same validation to file and programmatic definitions.
    const IndependentMaterial validated(std::move(p));
    return validated.definition();
}

IndependentMaterial::IndependentMaterial(IndependentMaterialDefinition p) : definition_(std::move(p)) {
    const auto& d = definition_;
    require(!d.id.empty() && !d.revision.empty() && !d.process.empty() && !d.input_basis.empty(), "Missing material identity/basis");
    require(d.output_basis == "effective_status_M" || d.output_basis == "effective_status_A"
            || d.output_basis == "authored_effective_records", "Unsupported material representation");
    require(!d.exposure_units.empty() && !d.reference_evidence.empty() && d.model_evidence == "authored_independent_record_surrogate",
            "Missing units or misleading model evidence");
    require(d.evidence == "derived_published_neutral_curves" || d.evidence == "authored_control", "Unsupported curve evidence");
    if (d.evidence == "derived_published_neutral_curves") {
        require(!d.source_url.empty() && d.source_sha256.size() == 64
                && std::all_of(d.source_sha256.begin(), d.source_sha256.end(), [](unsigned char c) { return std::isxdigit(c); }),
                "Published curve controls need source URL and SHA256");
    }
    require(std::isfinite(d.reference_log_h) && std::abs(d.reference_log_h) <= 100, "Invalid reference exposure");
    require(d.records.size() == 1 || d.records.size() == 3, "Expected one or three records");
    std::set<std::string> labels;
    for (const auto& r : d.records) {
        require(!r.label.empty() && labels.insert(r.label).second, "Empty or duplicate record label");
        require(r.direction == DensityDirection::Increasing || r.direction == DensityDirection::Decreasing, "Invalid direction");
        const auto& k = r.knots;
        require(k.size() >= 2 && k.size() <= 256, "Expected 2..256 curve knots");
        std::vector<double> h, delta;
        for (std::size_t i = 0; i < k.size(); ++i) {
            require(std::isfinite(k[i].log_h) && std::abs(k[i].log_h) <= 100
                    && std::isfinite(k[i].density) && k[i].density >= 0 && k[i].density <= 8, "Invalid curve knot");
            if (i == 0) continue;
            require(k[i].log_h > k[i - 1].log_h, "Exposure knots must strictly increase");
            const double dy = k[i].density - k[i - 1].density;
            require(r.direction == DensityDirection::Increasing ? dy >= 0 : dy <= 0, "Curve violates declared direction");
            h.push_back(k[i].log_h - k[i - 1].log_h);
            delta.push_back(dy / h.back());
        }
        require(d.reference_log_h >= k.front().log_h && d.reference_log_h <= k.back().log_h, "Reference outside curve support");
        if (r.zero_density) {
            require(std::isfinite(*r.zero_density) && *r.zero_density >= 0 && *r.zero_density <= 8, "Invalid zero limit");
            require(r.direction == DensityDirection::Increasing ? *r.zero_density <= k.front().density
                                                                : *r.zero_density >= k.front().density,
                    "Zero limit violates density direction");
        }
        std::vector<double> m(k.size(), delta.front());
        if (k.size() > 2) {
            m.front() = endpoint(h[0], h[1], delta[0], delta[1]);
            m.back() = endpoint(h.back(), h[h.size() - 2], delta.back(), delta[delta.size() - 2]);
            for (std::size_t i = 1; i + 1 < k.size(); ++i) {
                if (delta[i - 1] * delta[i] <= 0) m[i] = 0;
                else {
                    const double w1 = 2 * h[i] + h[i - 1], w2 = h[i] + 2 * h[i - 1];
                    m[i] = (w1 + w2) / (w1 / delta[i - 1] + w2 / delta[i]);
                }
            }
        }
        for (double slope : m) require(std::isfinite(slope), "Unrepresentable curve derivative");
        slopes_.push_back(std::move(m));
    }
    std::ostringstream binding;
    binding.imbue(std::locale::classic());
    binding << std::hexfloat;
    const auto field = [&](const std::string& value) { binding << value.size() << ':' << value; };
    for (const auto* value : {&d.id, &d.revision, &d.process, &d.input_basis, &d.output_basis,
                              &d.exposure_units, &d.evidence, &d.source_url, &d.source_sha256,
                              &d.reference_evidence, &d.model_evidence}) field(*value);
    binding << ':' << d.reference_log_h << ':' << d.records.size();
    for (const auto& record : d.records) {
        field(record.label);
        binding << ':' << static_cast<int>(record.direction) << ':' << record.knots.size()
                << ':' << record.zero_density.has_value();
        if (record.zero_density) binding << ':' << *record.zero_density;
        for (const auto& knot : record.knots) binding << ':' << knot.log_h << ':' << knot.density;
    }
    binding_ = std::make_shared<const std::string>(binding.str());
}

MaterialRecordSample IndependentMaterial::evaluate_record(std::size_t record, double h) const {
    require(record < definition_.records.size(), "Invalid record index");
    require(std::isfinite(h) && h >= 0, "Effective relative exposure must be finite and nonnegative");
    const auto& r = definition_.records[record];
    if (h == 0) {
        if (!r.zero_density) return {MaterialSupport::UnknownZeroLimit, {}, {}};
        return {MaterialSupport::Supported, r.zero_density, {}};
    }
    double x = definition_.reference_log_h + std::log10(h);
    const auto& k = r.knots;
    // Allow only round-trip floating-point error at exact supported endpoints.
    const double tolerance = 16 * std::numeric_limits<double>::epsilon()
                           * std::max({1.0, std::abs(x), std::abs(definition_.reference_log_h)});
    if (std::abs(x - k.front().log_h) <= tolerance) x = k.front().log_h;
    if (std::abs(x - k.back().log_h) <= tolerance) x = k.back().log_h;
    if (x < k.front().log_h) return {MaterialSupport::BelowSupport, {}, {}};
    if (x > k.back().log_h) return {MaterialSupport::AboveSupport, {}, {}};
    const auto upper = std::upper_bound(k.begin(), k.end(), x,
        [](double value, const DensityKnot& knot) { return value < knot.log_h; });
    const auto i = std::min(static_cast<std::size_t>(upper - k.begin() - 1), k.size() - 2);
    const double width = k[i + 1].log_h - k[i].log_h, t = (x - k[i].log_h) / width;
    const double a = slopes_[record][i], b = slopes_[record][i + 1], t2 = t * t, t3 = t2 * t;
    const double density = (2*t3-3*t2+1)*k[i].density + (t3-2*t2+t)*width*a
                         + (-2*t3+3*t2)*k[i+1].density + (t3-t2)*width*b;
    const double slope = (6*t2-6*t)*(k[i].density-k[i+1].density)/width
                       + (3*t2-4*t+1)*a + (3*t2-2*t)*b;
    return {MaterialSupport::Supported, density, slope * std::log10(2.0)};
}

IndependentMaterialState IndependentMaterial::evaluate(const FilmExposureInput& input) const {
    require(input.basis == definition_.input_basis && !input.source_revision.empty(), "Input basis/revision mismatch");
    require(input.relative_exposures.size() == definition_.records.size(), "Input record count mismatch");
    IndependentMaterialState state{definition_.revision, input.source_revision, definition_.output_basis, {}};
    state.definition_binding = binding_;
    for (std::size_t i = 0; i < input.relative_exposures.size(); ++i)
        state.records.push_back(evaluate_record(i, input.relative_exposures[i]));
    return state;
}

const char* material_support_name(MaterialSupport support) {
    switch (support) {
    case MaterialSupport::Supported: return "supported";
    case MaterialSupport::BelowSupport: return "below_support";
    case MaterialSupport::AboveSupport: return "above_support";
    case MaterialSupport::UnknownZeroLimit: return "unknown_zero_limit";
    }
    throw std::invalid_argument("Unknown material support state");
}
} // namespace dfee
