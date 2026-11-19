#include "dfee/film_density_output.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    using namespace dfee;
    using Json = nlohmann::json;
    namespace fs = std::filesystem;
    if (argc != 3) {
        std::cerr << "Usage: dfee_record_matrix_assay <benchmark.json> <new-report.json>\n";
        return 2;
    }
    bool created = false;
    fs::path destination;
    try {
        destination = fs::absolute(argv[2]);
        if (fs::exists(destination) || destination.extension() != ".json")
            throw std::invalid_argument("Choose a new .json report; existing files are never replaced");
        if (fs::file_size(argv[1]) > 16 * 1024 * 1024)
            throw std::invalid_argument("Benchmark exceeds the research assay input limit");
        std::ifstream input(argv[1]);
        const auto benchmark = Json::parse(input);
        if (benchmark.at("schema_version") != 1
                || benchmark.at("benchmark") != "col01a_synthetic_spectral_reference_v1"
                || benchmark.at("calibration_status") != "model_derived_not_measured_film")
            throw std::invalid_argument("Unsupported benchmark contract");
        const auto matrix = benchmark.at("candidate_matrix").get<std::array<std::array<float, 3>, 3>>();
        auto profile = load_density_prototype_profile(fs::path(DFEE_REPO_ROOT) / "profiles/experimental/portra_400_density_v0.yaml");
        const FilmDensityPrototype identity(profile, DensityTailPolicy::AuthoredAsymptoticToeV1);
        for (int c = 0; c < 3; ++c)
            for (int j = 0; j < 3; ++j) profile.record_matrix[c * 3 + j] = matrix[c][j];
        const FilmDensityPrototype candidate(profile, DensityTailPolicy::AuthoredAsymptoticToeV1);
        const DensityReferenceOutput identity_output(identity), candidate_output(candidate);
        const auto& samples = benchmark.at("samples");
        if (!samples.is_array() || samples.empty() || samples.size() > 10000)
            throw std::invalid_argument("Invalid benchmark sample count");
        std::clog << "record_matrix_assay:start samples=" << samples.size() << " coupling=0 film_ev=0 output_ev=0\n";
        Json rows = Json::array();
        std::array<double, 3> identity_sse{}, candidate_sse{};
        std::uint64_t heldout_records = 0;
        for (const auto& row : samples) {
            const auto rgb = row.at("input_prophoto_d50").get<std::array<float, 3>>();
            const auto records = row.at("reference_records_nominal").get<std::array<float, 3>>();
            for (const auto value : records)
                if (!std::isfinite(value) || value < 0)
                    throw std::invalid_argument("Spectral reference records must be finite and nonnegative");
            const auto a = identity.evaluate_material(rgb);
            const auto b = candidate.evaluate_material(rgb);
            const auto target = identity.evaluate_material(records);
            const std::array<std::array<float, 3>, 3> av{a.density, identity.diagnostic_positive(a, {}), identity_output.positive(a)};
            const std::array<std::array<float, 3>, 3> bv{b.density, candidate.diagnostic_positive(b, {}), candidate_output.positive(b)};
            const std::array<std::array<float, 3>, 3> tv{target.density, identity.diagnostic_positive(target, {}), identity_output.positive(target)};
            if (row.at("role") == "heldout") {
                heldout_records += 3;
                for (int stage = 0; stage < 3; ++stage)
                    for (int c = 0; c < 3; ++c) {
                        identity_sse[stage] += std::pow(static_cast<double>(av[stage][c]) - tv[stage][c], 2);
                        candidate_sse[stage] += std::pow(static_cast<double>(bv[stage][c]) - tv[stage][c], 2);
                    }
            }
            rows.push_back({{"id", row.at("id")}, {"role", row.at("role")},
                {"identity_density_diagnostic_neutral", av}, {"candidate_density_diagnostic_neutral", bv},
                {"spectral_reference_density_diagnostic_neutral", tv}});
        }
        if (heldout_records == 0) throw std::invalid_argument("Benchmark has no held-out samples");
        for (int stage = 0; stage < 3; ++stage) {
            identity_sse[stage] /= heldout_records;
            candidate_sse[stage] /= heldout_records;
        }
        const Json report{{"schema_version", 1}, {"assay", "offline_matrix_native_patch_assay_v1"},
            {"calibration_status", "model_derived_not_measured_film"}, {"desktop_enabled", false},
            {"profile_written", false}, {"candidate_matrix", matrix},
            {"source_fixture_sha256", benchmark.at("source_fixture_sha256")}, {"corpus_sha256", benchmark.at("corpus_sha256")},
            {"benchmark_integration_decision", benchmark.at("integration_decision")},
            {"controls", {{"film_ev", 0}, {"output_ev", 0}, {"coupling", 0}, {"exponent", 1.5},
                {"tail", "authored_asymptotic_toe_v1"}}},
            {"stage_order", {"effective_density", "diagnostic_positive_prophoto", "neutral_reference_positive_prophoto"}},
            {"heldout_record_count", heldout_records}, {"identity_mse", identity_sse}, {"candidate_mse", candidate_sse},
            {"metric_note", "MSE against synthetic spectral-model targets; not perceptual or measured film accuracy"}, {"samples", rows}};
        created = true;
        std::ofstream stream(destination);
        stream << report.dump(2) << '\n';
        stream.close();
        if (!stream) throw std::runtime_error("Native assay report write failed");
        std::cout << Json{{"status", "ok"}, {"identity_mse", identity_sse}, {"candidate_mse", candidate_sse}}.dump() << '\n';
        return 0;
    } catch (const std::exception& error) {
        if (created) { std::error_code ignored; fs::remove(destination, ignored); }
        std::cerr << Json{{"status", "error"}, {"stage", "record_matrix_assay"}, {"detail", error.what()}}.dump() << '\n';
        return 1;
    }
}
