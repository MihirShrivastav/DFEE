#include "dfee/independent_material.hpp"
#include "dfee/material_diagnostic.hpp"
#include <nlohmann/json.hpp>

#include <array>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using Json = nlohmann::json;
Json sample_json(const dfee::MaterialRecordSample& sample) {
    return {{"support", dfee::material_support_name(sample.support)},
            {"density", sample.density ? Json(*sample.density) : Json(nullptr)},
            {"slope_per_ev", sample.slope_per_ev ? Json(*sample.slope_per_ev) : Json(nullptr)}};
}
}

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::cerr << "Usage: dfee_material_reference <material.yaml> <new-report.json> [sample-probes.json]\n";
        return 2;
    }
    try {
        const auto destination = std::filesystem::absolute(argv[2]);
        if (std::filesystem::exists(destination) || destination.extension() != ".json"
                || !std::filesystem::is_directory(destination.parent_path()))
            throw std::invalid_argument("Choose a new .json report in an existing directory");
        const dfee::IndependentMaterial film(dfee::load_independent_material(argv[1]));
        const auto& p = film.definition();
        const dfee::MaterialDiagnosticReadout view(film);
        Json report{{"schema", "dfee.independent-material-reference.v1"},
                    {"material", p.id}, {"material_revision", p.revision}, {"process", p.process},
                    {"input_basis", p.input_basis}, {"output_basis", p.output_basis},
                    {"reference_log_h", p.reference_log_h}, {"exposure_units", p.exposure_units},
                    {"curve_evidence", p.evidence}, {"model_evidence", p.model_evidence},
                    {"reference_evidence", p.reference_evidence},
                    {"source_url", p.source_url}, {"source_sha256", p.source_sha256},
                    {"protocol", "effective_record_atlas_v1"},
                    {"interpolation", "fritsch_butland_pchip_strict_support_v1"},
                    {"perceptual_features", {{"status", "unavailable"}, {"reason", "no_qualified_readout"}}},
                    {"review_status", "numerical_control_only_not_photographic_acceptance"}};
        report["diagnostic_readout"] = {{"id", "authored_record_density_view_v1"},
            {"reference_positive", .18}, {"density_exponent", 1}, {"view_ev", 0},
            {"direction_sign", p.records.front().direction == dfee::DensityDirection::Increasing ? 1 : -1},
            {"claim", "authored_record_coordinates_not_calibrated_scan_RGB"}};
        if (argc == 4) {
            if (std::filesystem::file_size(argv[3]) > 1024*1024) throw std::invalid_argument("Probe input exceeds 1 MiB");
            std::ifstream stream(argv[3]);
            const auto input = Json::parse(stream);
            const auto& samples = input.at("samples");
            if (!samples.is_array() || samples.empty() || samples.size() > 10000) throw std::invalid_argument("Invalid probe count");
            report["sample_probes"] = Json::array();
            for (const auto& sample : samples) {
                const auto state = film.evaluate({input.at("basis").get<std::string>(), input.at("source_revision").get<std::string>(),
                                                   sample.get<std::vector<double>>()});
                const auto positive = view.positive_records(state);
                Json row{{"density", Json::array()}, {"positive_records", Json::array()}, {"support", Json::array()}};
                for (std::size_t i = 0; i < state.records.size(); ++i) {
                    row["density"].push_back(state.records[i].density ? Json(*state.records[i].density) : Json(nullptr));
                    row["positive_records"].push_back(positive[i] ? Json(*positive[i]) : Json(nullptr));
                    row["support"].push_back(dfee::material_support_name(state.records[i].support));
                }
                report["sample_probes"].push_back(row);
            }
        }
        const std::array<double, 8> edges{-10,-6,-3,-1,1,3,6,10};
        report["records"] = Json::array();
        for (std::size_t c = 0; c < p.records.size(); ++c) {
            Json record{{"label", p.records[c].label},
                        {"zero_exposure", sample_json(film.evaluate_record(c, 0))},
                        {"tiny_exposure", sample_json(film.evaluate_record(c, 1e-100))},
                        {"large_exposure", sample_json(film.evaluate_record(c, 1e100))}};
            record["source_knots"] = Json::array();
            for (const auto& knot : p.records[c].knots)
                record["source_knots"].push_back({knot.log_h, knot.density});
            record["neutral_samples"] = Json::array();
            std::array<int, 7> total{}, supported{};
            std::array<double, 7> sum{}, minimum{}, maximum{};
            minimum.fill(std::numeric_limits<double>::infinity());
            maximum.fill(-std::numeric_limits<double>::infinity());
            for (int step = 0; step <= 40; ++step) {
                const double ev = -10 + step * .5;
                const auto sample = film.evaluate_record(c, std::exp2(ev));
                auto item = sample_json(sample); item["ev"] = ev;
                const auto state = film.evaluate({p.input_basis, "fixed_atlas_v1", std::vector<double>(p.records.size(), std::exp2(ev))});
                const auto positive = view.positive_records(state)[c];
                item["authored_positive_record"] = positive ? Json(*positive) : Json(nullptr);
                record["neutral_samples"].push_back(item);
                std::size_t zone = 6;
                for (std::size_t z = 0; z < 7; ++z) if (ev < edges[z+1]) { zone = z; break; }
                ++total[zone];
                if (sample.density) {
                    ++supported[zone]; sum[zone] += *sample.slope_per_ev;
                    minimum[zone] = std::min(minimum[zone], *sample.slope_per_ev);
                    maximum[zone] = std::max(maximum[zone], *sample.slope_per_ev);
                }
            }
            record["neutral_windows"] = Json::array();
            for (std::size_t z = 0; z < 7; ++z) {
                record["neutral_windows"].push_back({{"ev_low", edges[z]}, {"ev_high", edges[z+1]},
                    {"upper_inclusive", z == 6}, {"total", total[z]}, {"supported", supported[z]},
                    {"availability", supported[z] == 0 ? "unknown" : supported[z] == total[z] ? "available" : "partial"},
                    {"slope_min_per_ev", supported[z] ? Json(minimum[z]) : Json(nullptr)},
                    {"slope_max_per_ev", supported[z] ? Json(maximum[z]) : Json(nullptr)},
                    {"slope_mean_per_ev", supported[z] ? Json(sum[z]/supported[z]) : Json(nullptr)}});
            }
            report["records"].push_back(record);
        }
        Json counts = Json::object();
        int controls = 0, all_supported = 0;
        const double pi = std::acos(-1.0);
        for (int step = 0; step <= 40; ++step) for (int amplitude = 0; amplitude <= 4; ++amplitude) {
            const double chroma = std::array<double,5>{0,.25,.5,.75,.95}[amplitude];
            for (int angle = 0; angle < (amplitude == 0 ? 1 : 24); ++angle) {
                const double theta = angle * pi / 12;
                bool supported = true;
                for (std::size_t c = 0; c < p.records.size(); ++c) {
                    const double ratio = 1 + chroma * std::cos(theta - c * 2*pi/3);
                    const auto sample = film.evaluate_record(c, std::exp2(-10 + step*.5) * ratio);
                    const std::string status = dfee::material_support_name(sample.support);
                    counts[status] = counts.value(status, 0) + 1;
                    supported = supported && sample.density.has_value();
                }
                ++controls; all_supported += supported;
            }
        }
        report["atlas"] = {{"controls", controls}, {"all_records_supported", all_supported},
                            {"record_status_counts", counts},
                            {"coordinates", "authored_record_ratio_angles_not_perceptual_hue"}};
        std::ofstream stream(destination, std::ios::out | std::ios::trunc);
        if (!stream) throw std::runtime_error("Cannot create report");
        stream << report.dump(2) << '\n';
        stream.close();
        if (!stream) throw std::runtime_error("Cannot finish report");
        std::cerr << "Material reference: " << p.id << ", " << controls << " controls, "
                  << all_supported << " fully supported; report=" << destination.string() << '\n';
        return 0;
    } catch (const std::exception& e) { std::cerr << "Material reference failed: " << e.what() << '\n'; return 1; }
}
