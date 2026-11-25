// No reconstruction algorithm: qualify reversible full-CFA transport independently.
#include "dfee/dcp_developer.hpp"
#include "research_storage.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using Settings = dfee::dcp::MosaicReference;
void require(bool value, const std::string &message) {
    if (!value)
        throw std::runtime_error(message);
}
Settings identity(double scale, const std::array<double, 3> &white = {1, 1, 1}) {
    Settings settings;
    settings.codes_per_balanced_unit = scale;
    settings.camera_white = white;
    settings.process = [](const cv::Mat &input, const std::string &) { return input.clone(); };
    return settings;
}
std::vector<std::uint16_t> fixture(const std::array<double, 3> &rgb, bool edge = false) {
    std::vector<std::uint16_t> codes(96 * 96);
    for (int y = 0; y < 96; ++y)
        for (int x = 0; x < 96; ++x) {
            const int c = (y % 2) ? ((x % 2) ? 2 : 1) : ((x % 2) ? 1 : 0);
            const double multiplier = edge ? (x < 48 ? .15 : 1.0) : 1;
            codes[y * 96 + x] = static_cast<std::uint16_t>(std::lround(rgb[c] * multiplier * 4095));
        }
    return codes;
}
dfee::dcp::RawInput decode(const std::vector<std::uint16_t> &codes, const Settings &settings) {
    std::string error;
    const auto result = dfee::dcp::decode_bayer_mosaic_reference(codes, 96, 96, 4095, 0, settings, error);
    require(result.has_value(), error);
    return *result;
}
Json self_test() {
    Json report{{"schema", "dfee.mosaic-bridge-controls.v1"},
                {"status", "running"},
                {"tests", Json::array()},
                {"quantization_cases", Json::array()}};
    auto pass = [&](const char *name) { report["tests"].push_back(name); };
    const cv::Rect interior(12, 12, 72, 72);
    for (const auto white : {std::array<double, 3>{.5, 1, .6}, std::array<double, 3>{.85, 1, .35}}) {
        for (const auto rgb :
             {std::array<double, 3>{0, 0, 0}, {.99, .05, .99}, {.99, .99, .99}, {.55, .35, .22}, {1.5, 2.8, 1.7}}) {
            const auto codes = fixture(rgb), original = codes;
            const auto low = decode(codes, identity(4096, white));
            const auto high = decode(codes, identity(16384, white));
            require(codes == original, "Authored source codes mutated");
            const auto mean = cv::mean(low.camera(interior));
            const double min_white = *std::min_element(white.begin(), white.end());
            for (int c = 0; c < 3; ++c) {
                const double gain = min_white / white[c];
                require(std::abs(mean[c] - rgb[c]) <= 1.0 / 4095 + 1.0 / (4096 * gain),
                        "Flat camera patch changed beyond integer precision");
            }
            if (rgb[0] == 0)
                require(cv::norm(low.camera, cv::NORM_INF) == 0, "Black not exact");
            if (rgb[0] > 1)
                require(mean[0] > 1.49 && mean[1] > 2.79, "Headroom lost");
            const double error = cv::norm(low.camera(interior), high.camera(interior), cv::NORM_INF);
            require(error < .002, "Flat precision comparison exceeded bound");
            report["quantization_cases"].push_back(
                {{"white", white},
                 {"rgb", rgb},
                 {"flat_4096_vs_16384_max_error", error},
                 {"bridge", Json::parse(low.decode_context_json)["mosaic_reference"]}});
        }
        const auto codes = fixture({.95, .6, .3}, true);
        const auto a = decode(codes, identity(4096, white));
        const auto b = decode(codes, identity(16384, white));
        const double error = cv::norm(a.camera, b.camera, cv::NORM_INF);
        report["quantization_cases"].push_back({{"white", white}, {"edge_4096_vs_16384_max_error", error}});
        require(error < .02, "Edge demosaic precision difference too large");
    }
    pass("full_cfa_black_valid_colors_above_one_source_immutability_and_precision");
    const auto codes = fixture({.4, .5, .3});
    const auto a = decode(codes, identity(4096));
    const auto b = decode(codes, identity(4096));
    require(cv::norm(a.camera, b.camera, cv::NORM_INF) == 0, "Identity bridge is not deterministic");
    pass("identity_processor_exact_matched_baseline");
    auto doubled = identity(4096);
    doubled.process = [](const cv::Mat &input, const std::string &) { return cv::Mat(input * 2); };
    const auto c = decode(codes, doubled);
    require(cv::norm(c.camera(interior), a.camera(interior) * 2, cv::NORM_INF) < .001, "Exposure scaling failed");
    pass("balanced_exposure_scaling_and_wb_undo");
    auto expect_failure = [&](Settings settings, const std::string &expected) {
        std::string error;
        auto value = dfee::dcp::decode_bayer_mosaic_reference(codes, 96, 96, 4095, 0, settings, error);
        require(!value && error.find(expected) != std::string::npos, "Missing failure: " + expected + "; got " + error);
    };
    auto invalid = identity(4096);
    invalid.codes_per_balanced_unit = std::numeric_limits<double>::quiet_NaN();
    expect_failure(invalid, "Invalid mosaic");
    invalid = identity(4096);
    invalid.camera_white = {.5, .5, .5};
    expect_failure(invalid, "Invalid mosaic");
    invalid = identity(4096);
    invalid.process = {};
    expect_failure(invalid, "Invalid mosaic");
    invalid = identity(4096);
    invalid.process = [](const cv::Mat &, const std::string &) { return cv::Mat(96, 96, CV_32F, cv::Scalar(16)); };
    expect_failure(invalid, "headroom");
    invalid.process = [](const cv::Mat &, const std::string &) { return cv::Mat(96, 96, CV_32F, cv::Scalar(-1)); };
    expect_failure(invalid, "headroom");
    invalid.process = [](const cv::Mat &, const std::string &) {
        return cv::Mat(96, 96, CV_32F, cv::Scalar(65535.0 / 4096));
    };
    expect_failure(invalid, "integer ceiling");
    invalid.process = [](const cv::Mat &, const std::string &) {
        return cv::Mat(96, 96, CV_32F, cv::Scalar(std::numeric_limits<float>::infinity()));
    };
    expect_failure(invalid, "headroom");
    invalid.process = [](const cv::Mat &, const std::string &) { return cv::Mat(1, 1, CV_32F); };
    expect_failure(invalid, "shape/type");
    invalid.process = [](const cv::Mat &input, const std::string &) {
        cv::Mat alias = input;
        alias.at<float>(0, 0) = .123F;
        return alias;
    };
    expect_failure(invalid, "original observations");
    invalid.process = [](const cv::Mat &, const std::string &) -> cv::Mat {
        throw std::runtime_error("authored callback failure");
    };
    expect_failure(invalid, "authored callback failure");
    pass("invalid_controls_estimates_mutation_and_callback_exceptions_rejected");
    // Nonzero black is corrected by the shared decoder, not the callback.
    auto black_codes = codes;
    for (auto &value : black_codes)
        value += 255;
    std::string error;
    const auto with_black =
        dfee::dcp::decode_bayer_mosaic_reference(black_codes, 96, 96, 4350, 255, identity(4096), error);
    require(with_black.has_value(), error);
    require(cv::norm(a.camera, with_black->camera, cv::NORM_INF) == 0, "Black correction changed relative exposure");
    pass("shared_black_correction_matches_zero_black_fixture");
    auto texture = codes;
    std::uint32_t state = 1729;
    for (auto &code : texture) {
        state = state * 1664525u + 1013904223u;
        code = static_cast<std::uint16_t>(state >> 20);
    }
    std::array<dfee::dcp::RawInput, 2> textured;
    for (int i = 0; i < 2; ++i) {
        const auto settings = identity(i == 0 ? 4096 : 16384);
        const auto decoded = dfee::dcp::decode_bayer_mosaic_reference(texture, 96, 96, 4096, 0, settings, error);
        require(decoded.has_value(), error);
        const auto context = Json::parse(decoded->decode_context_json)["mosaic_reference"];
        require(context["maximum_packing_error_balanced"] == 0, "Exact binary texture packing was not exact");
        textured[i] = *decoded;
    }
    report["exact_packing_texture"] = {
        {"nominal_white", 4096},
        {"wb_gains", {1, 1, 1}},
        {"packing_error_both_scales", 0},
        {"camera_max_error", cv::norm(textured[0].camera, textured[1].camera, cv::NORM_INF)},
        {"camera_mean_error", cv::norm(textured[0].camera, textured[1].camera, cv::NORM_L1) / (96 * 96 * 3)},
        {"interpretation",
         "Records demosaic scale dependence independently of CFA packing error; not an acceptance claim"}};
    pass("exact_binary_packing_texture_records_demosaic_scale_dependence");
    report["status"] = "complete";
    report["decision"] =
        "transport qualification only; reconstruction and arbitrary CFA geometry remain separate gates";
    return report;
}
void write_scene(const fs::path &path, const cv::Mat &rgb) {
    dfee::research::check_storage(path.parent_path(), rgb.total() * rgb.elemSize() + 1024);
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    require(cv::imwrite(path.string(), bgr), "Proxy write failed");
    const auto readback = cv::imread(path.string(), cv::IMREAD_UNCHANGED);
    require(readback.type() == bgr.type() && readback.size() == bgr.size() &&
                cv::norm(readback, bgr, cv::NORM_INF) == 0,
            "Proxy readback differs");
}
cv::Rect region(cv::Point center, cv::Size extent) {
    const int width = std::min(384, extent.width), height = std::min(384, extent.height);
    return {std::clamp(center.x - width / 2, 0, extent.width - width),
            std::clamp(center.y - height / 2, 0, extent.height - height), width, height};
}
Json audit(const fs::path &input, const fs::path &output, bool evidence) {
    std::string error;
    const auto technical =
        dfee::dcp::decode_raw_reference(input, dfee::dcp::RawReferenceMode::DeferredNormalizationV1, error);
    require(technical.has_value(), error);
    Settings settings = identity(4096);
    // This is an adapter test, using the recorded as-shot neutral, not a new WB model.
    const double maximum = *std::max_element(technical->neutral.begin(), technical->neutral.end());
    for (int c = 0; c < 3; ++c)
        settings.camera_white[c] = technical->neutral[c] / maximum;
    Json result{{"schema", "dfee.mosaic-bridge-audit.v1"},
                {"source", fs::absolute(input).string()},
                {"reconstruction_applied", false},
                {"app_changed", false},
                {"cases", Json::array()}};
    cv::Mat previous;
    std::vector<dfee::dcp::RawInput> decoded_cases;
    for (double scale : {4096.0, 16384.0}) {
        settings.codes_per_balanced_unit = scale;
        const auto decoded = dfee::dcp::decode_raw_mosaic_reference(input, settings, error);
        require(decoded.has_value(), error);
        require(decoded->camera.size() == technical->camera.size(), "Output orientation/geometry changed");
        const auto context = Json::parse(decoded->decode_context_json);
        const auto &bridge = context["mosaic_reference"];
        for (const auto &count : bridge["output_integer_ceiling_rgb"])
            require(count.get<std::uint64_t>() == 0,
                    "Integer output ceiling hit; reduce shared scale and repeat both controls");
        Json entry{{"scale", scale},
                   {"decode_context", context},
                   {"width", decoded->camera.cols},
                   {"height", decoded->camera.rows}};
        if (!previous.empty()) {
            entry["previous_scale_max_rgb_error"] = cv::norm(previous, decoded->camera, cv::NORM_INF);
            entry["previous_scale_mean_rgb_error"] =
                cv::norm(previous, decoded->camera, cv::NORM_L1) / (decoded->camera.total() * 3);
        }
        previous = decoded->camera;
        if (evidence)
            decoded_cases.push_back(*decoded);
        result["cases"].push_back(entry);
    }
    if (evidence) {
        const auto profile_path = dfee::dcp::find_adobe_standard(technical->unique_camera_model, technical->make,
                                                                 technical->model, nullptr, "v2");
        require(profile_path.has_value(), "Installed DCP not found for scene comparison");
        const auto profile = dfee::dcp::load_dcp(*profile_path);
        require(profile.has_value(), "DCP cannot be loaded");
        cv::Point worst{}, brightest{};
        double maximum_error = -1, maximum_brightness = -1;
        for (int y = 0; y < previous.rows; ++y)
            for (int x = 0; x < previous.cols; ++x) {
                const auto a = decoded_cases[0].camera.at<cv::Vec3f>(y, x),
                           b = decoded_cases[1].camera.at<cv::Vec3f>(y, x);
                const double error = std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])});
                if (error > maximum_error) {
                    maximum_error = error;
                    worst = {x, y};
                }
                const auto t = technical->camera.at<cv::Vec3f>(y, x);
                const double brightness = std::min({t[0], t[1], t[2]});
                if (brightness > maximum_brightness) {
                    maximum_brightness = brightness;
                    brightest = {x, y};
                }
            }
        const auto error_region = region(worst, previous.size()), highlight_region = region(brightest, previous.size());
        result["regions"] = {
            {"worst_precision", {error_region.x, error_region.y, error_region.width, error_region.height}},
            {"bright_control",
             {highlight_region.x, highlight_region.y, highlight_region.width, highlight_region.height}}};
        for (std::size_t i = 0; i < decoded_cases.size(); ++i) {
            const auto scene = dfee::dcp::develop_scene_linear(decoded_cases[i], *profile, 0);
            const std::string prefix = i == 0 ? "q4096" : "q16384";
            cv::Mat overview;
            const double factor = 1024.0 / std::max(scene.rgb.cols, scene.rgb.rows);
            cv::resize(scene.rgb, overview, {}, factor, factor, cv::INTER_AREA);
            write_scene(output / (prefix + "_overview.pfm"), overview);
            write_scene(output / (prefix + "_worst_precision.pfm"), scene.rgb(error_region));
            write_scene(output / (prefix + "_bright_control.pfm"), scene.rgb(highlight_region));
            result["cases"][i]["scene_context"] = Json::parse(scene.context_json);
        }
        result["profile_path"] = profile_path->string();
        result["overview_order"] =
            "AREA reduction of linear scene, then viewing; not a claim of full-resolution view parity";
    }
    result["status"] = "complete";
    return result;
}
} // namespace
int main(int argc, char **argv) {
    try {
        const bool synthetic = argc == 3 && std::string(argv[1]) == "--self-test";
        const bool evidence = argc == 4 && std::string(argv[3]) == "--dump-evidence";
        require(synthetic || argc == 3 || evidence,
                "Usage: dfee_mosaic_bridge_reference --self-test NEW_OUTPUT | INPUT_RAW NEW_OUTPUT [--dump-evidence]");
        const fs::path output = fs::absolute(argv[2]);
        require(!fs::exists(output), "Output must be new");
        fs::create_directory(output);
        dfee::research::check_storage(output);
        Json report;
        try {
            report = synthetic ? self_test() : audit(argv[1], output, evidence);
        } catch (const std::exception &error) {
            std::ofstream(output / "failure.json") << Json{{"status", "failed"}, {"error", error.what()}}.dump(2);
            throw;
        }
        std::ofstream file(output / "report.json");
        file << report.dump(2) << '\n';
        file.close();
        require(bool(file), "Report write failed");
        std::cerr << "mosaic_bridge:complete:" << output << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "mosaic_bridge:failed:" << error.what() << '\n';
        return 1;
    }
}
