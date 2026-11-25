// Offline experiment: same decoder, two controls and one deferred-normalization candidate.
#include "dfee/dcp_developer.hpp"
#include "research_storage.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using Mode = dfee::dcp::RawReferenceMode;
constexpr std::array<Mode, 3> kModes{Mode::Existing, Mode::FixedScaledV1, Mode::DeferredNormalizationV1};
constexpr std::array<const char*, 3> kNames{"existing", "fixed_scaled_v1", "deferred_normalization_v1"};

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void save(const fs::path& file, const Json& report) {
    std::ofstream stream(file);
    stream << report.dump(2) << '\n';
    stream.close();
    require(bool(stream), "Report write failed");
}

std::string fingerprint(const cv::Mat& image) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (int y = 0; y < image.rows; ++y)
        for (std::size_t i = 0; i < image.cols * image.elemSize(); ++i) {
            hash ^= image.ptr<unsigned char>(y)[i];
            hash *= 1099511628211ULL;
        }
    std::ostringstream result;
    result << std::hex << std::setfill('0') << std::setw(16) << hash;
    return result.str();
}

Json camera_stats(const cv::Mat& image) {
    require(image.type() == CV_32FC3 && cv::checkRange(image, true, nullptr, 0, 1e6), "Invalid camera samples");
    std::array<double, 3> sum{}, high{};
    std::array<std::uint64_t, 3> above{};
    for (int y = 0; y < image.rows; ++y) {
        const auto* row = image.ptr<cv::Vec3f>(y);
        for (int x = 0; x < image.cols; ++x)
            for (int c = 0; c < 3; ++c) {
                sum[c] += row[x][c];
                high[c] = std::max(high[c], double(row[x][c]));
                above[c] += row[x][c] > 1;
            }
    }
    for (double& value : sum) value /= image.total();
    return {{"mean_rgb", sum}, {"maximum_rgb", high}, {"above_reference_white_rgb", above},
            {"float32_fnv1a64", fingerprint(image)}, {"width", image.cols}, {"height", image.rows}};
}

Json differences(const cv::Mat& control, const cv::Mat& candidate) {
    require(control.size() == candidate.size() && control.type() == candidate.type(), "Geometry changed");
    // Full-resolution quantiles, bounded to one 16-bit output unit. Overflow is explicit.
    std::vector<std::uint64_t> histogram(65538);
    double sum = 0, maximum = -1;
    std::uint64_t changed = 0, above_control_one = 0;
    cv::Point location;
    for (int y = 0; y < control.rows; ++y) {
        const auto* a = control.ptr<cv::Vec3f>(y);
        const auto* b = candidate.ptr<cv::Vec3f>(y);
        for (int x = 0; x < control.cols; ++x)
            for (int c = 0; c < 3; ++c) {
                const double error = std::abs(double(a[x][c]) - b[x][c]);
                require(std::isfinite(error), "Nonfinite difference");
                ++histogram[std::min<std::size_t>(65537, static_cast<std::size_t>(std::ceil(std::min(error, 2.0) * 65536)))];
                sum += error;
                changed += error > 1.0 / 65535;
                above_control_one += a[x][c] >= 1 && b[x][c] > 1;
                if (error > maximum) { maximum = error; location = {x, y}; }
            }
    }
    const auto channels = control.total() * 3;
    Json quantiles;
    for (const auto& [name, fraction] : std::array<std::pair<const char*, double>, 3>{{{"p50", .5}, {"p95", .95}, {"p99", .99}}}) {
        const auto target = static_cast<std::uint64_t>(std::ceil(fraction * channels));
        std::uint64_t count = 0;
        for (std::size_t i = 0; i < histogram.size(); ++i) {
            count += histogram[i];
            if (count >= target) { quantiles[name] = i == 65537 ? Json(nullptr) : Json(double(i) / 65536); break; }
        }
    }
    return {{"mean_absolute_error", sum / channels}, {"maximum_absolute_error", maximum},
        {"quantile_upper_bounds", quantiles}, {"quantile_bin_width", 1.0 / 65536},
        {"quantile_overflow_channels", histogram.back()}, {"channels_above_one_output_unit_error", changed},
        {"control_ceiling_channels_with_candidate_above_one", above_control_one},
        {"maximum_error_xy", {location.x, location.y}}, {"channels", channels}};
}

std::vector<std::uint16_t> patch(const cv::Vec3i& rgb, int size = 96) {
    std::vector<std::uint16_t> result(size * size);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const int c = y % 2 ? (x % 2 ? 2 : 1) : (x % 2 ? 1 : 0);
            result[y * size + x] = static_cast<std::uint16_t>(rgb[c]);
        }
    return result;
}

dfee::dcp::RawInput synthetic(const std::vector<std::uint16_t>& codes, Mode mode,
    unsigned white = 4095, unsigned black = 0) {
    std::string error;
    auto result = dfee::dcp::decode_bayer_reference(codes, 96, 96, white, black, mode, error);
    require(result.has_value(), error);
    return std::move(*result);
}

Json self_test() {
    Json report{{"schema", "dfee.raw-headroom-synthetic.v1"}, {"status", "running"}, {"tests", Json::array()}};
    const auto pass = [&](const char* name) { report["tests"].push_back(name); };
    const cv::Rect interior(12, 12, 72, 72);
    for (const auto rgb : {cv::Vec3i(0, 0, 0), cv::Vec3i(600, 1000, 1800), cv::Vec3i(2048, 2048, 2048), cv::Vec3i(5000, 4500, 4800)}) {
        const auto codes = patch(rgb), unchanged = codes;
        auto candidate = synthetic(codes, Mode::DeferredNormalizationV1);
        auto fixed = synthetic(codes, Mode::FixedScaledV1);
        require(codes == unchanged, "Decoder mutated supplied Bayer codes");
        const auto meta = Json::parse(candidate.decode_context_json);
        require(meta["reference_decode"]["normalization_denominator"] == 4095, "Synthetic white override not honored");
        const auto observed = meta["normalization_audit"]["stages"]["before_pre_interpolate"]
            ["actual_integer_channel_maxima"].get<std::array<unsigned, 4>>();
        require(*std::max_element(observed.begin(), observed.end()) == unsigned(std::max({rgb[0], rgb[1], rgb[2]})),
            "Read-only pre-interpolation observer does not measure actual fixture codes");
        const auto mean = cv::mean(candidate.camera(interior));
        for (int c = 0; c < 3; ++c)
            require(std::abs(mean[c] - rgb[c] / 4095.0) <= 2.0 / 4095 + 2.0 / 65535,
                    "Known colored flat patch or Bayer packing failed");
        if (rgb[0] == 0) require(cv::norm(candidate.camera, cv::NORM_INF) == 0, "Black not exact");
        if (rgb[0] > 4095) {
            require(mean[0] > 1.2, "Above-nominal codes lost");
            require(cv::mean(fixed.camera(interior))[0] <= 1, "Scaled control should retain integer ceiling");
        }
    }
    pass("actual_decode_black_colored_neutral_above_white_and_source_immutability");
    auto low = synthetic(patch({300, 500, 700}), Mode::DeferredNormalizationV1);
    auto high = synthetic(patch({600, 1000, 1400}), Mode::DeferredNormalizationV1);
    require(cv::norm(high.camera(interior), low.camera(interior) * 2, cv::NORM_INF) <= 2.0 / 4095,
            "Flat incident-code doubling failed");
    pass("incident_code_exposure_scaling_flat_interior");
    auto black = synthetic(patch({1256, 2256, 3256}), Mode::DeferredNormalizationV1, 4351, 256);
    const auto mean = cv::mean(black.camera(interior));
    for (int c = 0; c < 3; ++c)
        require(std::abs(mean[c] - (1000.0 + c * 1000) / 4095) < 2.0 / 4095, "Black correction or denominator failed");
    pass("nonzero_black_corrected_nominal_denominator");
    std::string error;
    require(!dfee::dcp::decode_bayer_reference({}, 96, 96, 0, 0, Mode::DeferredNormalizationV1, error), "Invalid fixture accepted");
    pass("invalid_fixture_rejected");
    for (const char* name : {"ramp", "edge", "impulse", "fine_color"}) {
        auto codes = patch({100, 100, 100});
        for (int y = 0; y < 96; ++y)
            for (int x = 0; x < 96; ++x) {
                if (std::string(name) == "ramp") codes[y * 96 + x] = static_cast<std::uint16_t>(100 + 3000 * x / 95);
                if (std::string(name) == "edge") codes[y * 96 + x] = x < 48 ? 100 : 3000;
                if (std::string(name) == "impulse" && x == 48 && y == 48) codes[y * 96 + x] = 5000;
                if (std::string(name) == "fine_color") codes[y * 96 + x] = (x / 3 + y / 5) % 2 ? 2500 : 300;
            }
        const auto a = synthetic(codes, Mode::FixedScaledV1);
        const auto b = synthetic(codes, Mode::DeferredNormalizationV1);
        report["patterns"][name] = differences(a.camera, b.camera);
        report["patterns"][name]["interior"] = differences(a.camera(interior), b.camera(interior));
        for (int x = 0; x < 96; ++x) {
            const auto pa = a.camera.at<cv::Vec3f>(48, x), pb = b.camera.at<cv::Vec3f>(48, x);
            report["patterns"][name]["center_row_control_rgb"].push_back({pa[0], pa[1], pa[2]});
            report["patterns"][name]["center_row_candidate_rgb"].push_back({pb[0], pb[1], pb[2]});
        }
        require(cv::checkRange(b.camera), "Nonfinite synthetic pattern");
    }
    pass("actual_demosaic_ramps_impulse_edges_and_fine_color_measured_not_assumed_equal");
    report["status"] = "complete";
    return report;
}

cv::Rect crop_at(cv::Point point, const cv::Size& size) {
    const int width = std::min(384, size.width), height = std::min(384, size.height);
    return {std::clamp(point.x - width / 2, 0, size.width - width),
            std::clamp(point.y - height / 2, 0, size.height - height), width, height};
}

void write_rgb(const fs::path& output, const std::string& name, const cv::Mat& rgb, Json& files) {
    dfee::research::check_storage(output, rgb.total() * rgb.elemSize());
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    const auto path = output / (name + ".pfm");
    require(cv::imwrite(path.string(), bgr), "Float proxy/crop write failed");
    const auto restored = cv::imread(path.string(), cv::IMREAD_UNCHANGED);
    require(restored.type() == bgr.type() && restored.size() == bgr.size()
        && cv::norm(restored, bgr, cv::NORM_INF) == 0, "Float proxy/crop round-trip failed");
    files.push_back({{"file", path.filename().string()}, {"bytes", fs::file_size(path)},
                     {"width", rgb.cols}, {"height", rgb.rows}, {"roundtrip_exact", true}});
}

Json export_mode(const dfee::dcp::RawInput& raw, const dfee::dcp::Profile& profile,
    const fs::path& output, const std::string& name, int edge, const Json& regions) {
    auto result = camera_stats(raw.camera);
    result["decode_context"] = Json::parse(raw.decode_context_json);
    const auto technical = dfee::dcp::develop_scene_linear(raw, profile);
    result["technical_context"] = Json::parse(technical.context_json);
    result["camera_to_prophoto_d50"] = technical.camera_to_working;
    result["files"] = Json::array();
    const double scale = std::min(1.0, double(edge) / std::max(raw.camera.cols, raw.camera.rows));
    cv::Mat proxy;
    cv::resize(raw.camera, proxy, {std::max(1, int(std::lround(raw.camera.cols * scale))),
                                 std::max(1, int(std::lround(raw.camera.rows * scale)))}, 0, 0, cv::INTER_AREA);
    const auto full_mean = cv::mean(raw.camera), proxy_mean = cv::mean(proxy);
    for (int c = 0; c < 3; ++c) require(std::abs(full_mean[c] - proxy_mean[c]) < 2e-6, "AREA mean changed");
    write_rgb(output, name + "_overview", proxy, result["files"]);
    for (const auto& [label, bounds] : regions.items()) {
        const auto b = bounds.get<std::array<double, 4>>();
        const auto rect = crop_at({int((b[0] + b[2]) * .5 * raw.camera.cols),
                                   int((b[1] + b[3]) * .5 * raw.camera.rows)}, raw.camera.size());
        result["native_crop_rects"][label] = {rect.x, rect.y, rect.width, rect.height};
        write_rgb(output, name + "_" + label, raw.camera(rect), result["files"]);
    }
    return result;
}

void evaluate(const fs::path& source, const fs::path& regions_file, const fs::path& output, int edge) {
    require(fs::is_regular_file(source) && fs::is_regular_file(regions_file), "Missing RAW or regions");
    std::ifstream stream(regions_file);
    Json regions;
    stream >> regions;
    require(regions.is_object() && regions.size() <= 5, "Expected at most five named regions");
    for (const auto& [label, bounds] : regions.items()) {
        require(!label.empty() && label.size() <= 48 && std::all_of(label.begin(), label.end(),
            [](unsigned char c) { return std::isalnum(c) || c == '_'; }), "Invalid crop label");
        const auto b = bounds.get<std::array<double, 4>>();
        for (double value : b) require(std::isfinite(value) && value >= 0 && value <= 1, "Invalid crop bound");
        require(b[0] < b[2] && b[1] < b[3], "Empty crop region");
    }
    Json report{{"schema", "dfee.raw-headroom-input.v1"}, {"status", "running"},
        {"source", fs::absolute(source).string()}, {"scene_ev", 0}, {"view_ev", 0},
        {"source_white_is_physical_saturation", false}, {"modes", Json::object()}, {"files", Json::array()}};
    save(output / "report.json", report);
    try {
        std::string error;
        std::optional<dfee::dcp::RawInput> fixed;
        std::optional<dfee::dcp::Profile> profile;
        for (std::size_t i = 0; i < kModes.size(); ++i) {
            std::clog << "headroom:decode:" << kNames[i] << '\n';
            auto raw = dfee::dcp::decode_raw_reference(source, kModes[i], error);
            require(raw.has_value(), error);
            if (!profile) {
                if (const auto path = dfee::dcp::find_adobe_standard(raw->unique_camera_model, raw->make, raw->model, nullptr, "v2"))
                    profile = dfee::dcp::load_dcp(*path);
                if (!profile) profile = raw->fallback_profile;
                require(profile.has_value(), "Missing technical profile");
            }
            report["modes"][kNames[i]] = export_mode(*raw, *profile, output, kNames[i], edge, regions);
            if (fixed) {
                const auto metrics = differences(fixed->camera, raw->camera);
                report[i == 1 ? "existing_vs_fixed" : "fixed_vs_candidate"] = metrics;
                if (i == 2) {
                    const auto& a = report["modes"][kNames[1]];
                    const auto& b = report["modes"][kNames[2]];
                    require(a["decode_context"]["reference_decode"]["normalization_denominator"]
                        == b["decode_context"]["reference_decode"]["normalization_denominator"], "Normalization denominator changed");
                    require(a["camera_to_prophoto_d50"] == b["camera_to_prophoto_d50"], "Technical matrix changed");
                    const auto xy = metrics["maximum_error_xy"].get<std::array<int, 2>>();
                    const auto rect = crop_at({xy[0], xy[1]}, raw->camera.size());
                    report["maximum_difference_crop_rect"] = {rect.x, rect.y, rect.width, rect.height};
                    write_rgb(output, "fixed_scaled_v1_maximum_difference", fixed->camera(rect), report["files"]);
                    write_rgb(output, "deferred_normalization_v1_maximum_difference", raw->camera(rect), report["files"]);
                }
            }
            if (i < 2) fixed = std::move(raw);
            save(output / "report.json", report);
        }
        report["status"] = "complete";
        save(output / "report.json", report);
    } catch (const std::exception& error) {
        report.update({{"status", "failed"}, {"error", error.what()}});
        save(output / "report.json", report);
        throw;
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        const bool synthetic_mode = argc == 3 && std::string(argv[1]) == "--self-test";
        const bool stage_audit = argc == 4 && std::string(argv[1]) == "--stage-audit";
        require(synthetic_mode || stage_audit || argc == 5, "Usage: dfee_raw_headroom_reference --self-test NEW_OUTPUT | --stage-audit INPUT_RAW NEW_OUTPUT | INPUT_RAW REGIONS_JSON NEW_OUTPUT LONG_EDGE");
        const fs::path output = fs::absolute(argv[synthetic_mode ? 2 : 3]);
        std::size_t consumed = 0;
        const int edge = synthetic_mode || stage_audit ? 1536 : std::stoi(argv[4], &consumed);
        require(synthetic_mode || stage_audit || (consumed == std::string(argv[4]).size() && edge >= 256 && edge <= 1536), "Invalid long edge");
        require(!fs::exists(output), "Output must be new");
        fs::create_directory(output);
        dfee::research::check_storage(output);
        if (stage_audit) {
            std::string error;
            const auto raw = dfee::dcp::decode_raw_reference(argv[2], Mode::DeferredNormalizationV1, error);
            require(raw.has_value(), error);
            save(output / "report.json", {{"schema", "dfee.raw-headroom-stage-audit.v1"},
                {"status", "complete"}, {"camera", camera_stats(raw->camera)},
                {"decode_context", Json::parse(raw->decode_context_json)}});
            return 0;
        }
        if (!synthetic_mode) {
            evaluate(argv[1], argv[2], output, edge);
            return 0;
        }
        Json report;
        try { report = self_test(); }
        catch (const std::exception& error) {
            save(output / "report.json", {{"status", "failed"}, {"error", error.what()}});
            throw;
        }
        save(output / "report.json", report);
        std::cout << "Headroom synthetic tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "raw_headroom_reference:failed:" << error.what() << '\n';
        return 1;
    }
}
