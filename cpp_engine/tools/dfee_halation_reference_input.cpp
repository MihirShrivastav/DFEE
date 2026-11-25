// Offline RAW adapter only; no shipping renderer or stock defaults are changed.
#include "dfee/dcp_developer.hpp"
#include "research_storage.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using Json = nlohmann::json;
    try {
        if (argc < 4 || argc > 6) throw std::invalid_argument(
            "Usage: dfee_halation_reference_input INPUT_RAW NEW_OUTPUT LONG_EDGE (256..2048) [--reports-only] [--audit-levels]");
        bool reports_only = false, audit_levels = false;
        for (int i = 4; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "--reports-only" && !reports_only) reports_only = true;
            else if (option == "--audit-levels" && !audit_levels) audit_levels = true;
            else throw std::invalid_argument("Unknown or duplicate option");
        }
        const fs::path output = fs::absolute(argv[2]);
        std::size_t consumed = 0;
        const int edge = std::stoi(argv[3], &consumed);
        if (consumed != std::string(argv[3]).size() || edge < 256 || edge > 2048 || fs::exists(output))
            throw std::invalid_argument("Invalid size or existing output");
        fs::create_directory(output);
        dfee::research::check_storage(output, reports_only ? 1024 * 1024 : 64ULL * 1024 * 1024);
        std::clog << "halation_reference_input:decode:start\n";
        std::string error;
        auto raw = dfee::dcp::decode_raw(argv[1], false, error, audit_levels);
        if (!raw) throw std::runtime_error(error);
        std::optional<dfee::dcp::Profile> profile;
        if (const auto path = dfee::dcp::find_adobe_standard(
                raw->unique_camera_model, raw->make, raw->model, nullptr, "v2"))
            profile = dfee::dcp::load_dcp(*path);
        if (!profile) profile = raw->fallback_profile;
        if (!profile) throw std::runtime_error("No technical camera profile available");
        auto technical = dfee::dcp::develop_scene_linear(*raw, *profile);
        const auto technical_mean = cv::mean(technical.rgb);
        const Json technical_summary{
            {"working_space", "linear_prophoto_d50"}, {"exposure_ev", technical.exposure_ev},
            {"minimum", technical.minimum}, {"maximum", technical.maximum},
            {"negative_channels", technical.negative_channels},
            {"above_one_channels", technical.above_one_channels},
            {"mean_rgb", {technical_mean[0], technical_mean[1], technical_mean[2]}}};
        technical.rgb.release(); // Only the signed display transform/context is needed here.
        if (reports_only) {
            // Fingerprint every output byte without writing a second image or retaining another buffer.
            std::uint64_t hash = 14695981039346656037ULL;
            for (int y = 0; y < raw->camera.rows; ++y) {
                const auto* bytes = raw->camera.ptr<unsigned char>(y);
                for (std::size_t i = 0; i < raw->camera.cols * raw->camera.elemSize(); ++i) {
                    hash ^= bytes[i];
                    hash *= 1099511628211ULL;
                }
            }
            std::ostringstream fingerprint;
            fingerprint << std::hex << std::setfill('0') << std::setw(16) << hash;
            const auto mean = cv::mean(raw->camera);
            const Json report{
                {"schema", "dfee.raw-exposure-input.v1"}, {"status", "complete"},
                {"source", fs::absolute(argv[1]).string()}, {"full_width", raw->camera.cols},
                {"full_height", raw->camera.rows}, {"camera_float32_fnv1a64", fingerprint.str()},
                {"full_camera_mean_rgb", {mean[0], mean[1], mean[2]}},
                {"camera_to_prophoto_d50", technical.camera_to_working},
                {"technical_full_resolution", technical_summary},
                {"technical_context", Json::parse(technical.context_json)},
                {"reports_only", true}, {"image_artifacts_written", false}};
            std::ofstream stream(output / "input.json");
            stream << report.dump(2) << '\n';
            stream.close();
            if (!stream) throw std::runtime_error("Exposure input report write failed");
            std::clog << "halation_reference_input:reports_only:complete\n";
            return 0;
        }
        const double scale = std::min(1.0, double(edge) / std::max(raw->camera.cols, raw->camera.rows));
        const cv::Size size(std::max(1, int(std::lround(raw->camera.cols * scale))),
                            std::max(1, int(std::lround(raw->camera.rows * scale))));
        cv::Mat proxy;
        cv::resize(raw->camera, proxy, size, 0, 0, cv::INTER_AREA);
        const auto full_mean = cv::mean(raw->camera);
        const auto proxy_mean = cv::mean(proxy);
        Json mean_errors = Json::array();
        for (int c = 0; c < 3; ++c) {
            mean_errors.push_back(std::abs(full_mean[c] - proxy_mean[c]));
            if (std::abs(full_mean[c] - proxy_mean[c]) > 2e-6)
                throw std::runtime_error("Area reduction changed integrated exposure");
        }
        auto write_rgb = [&](const char* name, const cv::Mat& rgb) {
            dfee::research::check_storage(output, rgb.total() * rgb.elemSize());
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            const std::vector<int> options = fs::path(name).extension() == ".tif"
                ? std::vector<int>{cv::IMWRITE_TIFF_COMPRESSION, 8} : std::vector<int>{};
            if (!cv::imwrite((output / name).string(), bgr, options)) throw std::runtime_error("Float write failed");
            const auto restored = cv::imread((output / name).string(), cv::IMREAD_UNCHANGED);
            if (restored.type() != bgr.type() || restored.size() != bgr.size()
                    || cv::norm(restored, bgr, cv::NORM_INF) != 0)
                throw std::runtime_error("Float RGB round-trip changed samples");
        };
        write_rgb("camera.pfm", proxy);
        proxy.release();
        // A processing-ceiling flag, NOT evidence that a sensor site saturated.
        // The existing CFA audit separately records the night RAW's 4094 plateau.
        cv::Mat ceiling(raw->camera.size(), CV_32FC3);
        for (int y = 0; y < ceiling.rows; ++y) {
            const auto* src = raw->camera.ptr<cv::Vec3f>(y);
            auto* dst = ceiling.ptr<cv::Vec3f>(y);
            for (int x = 0; x < ceiling.cols; ++x)
                for (int c = 0; c < 3; ++c) dst[x][c] = src[x][c] >= .999F ? 1.F : 0.F;
        }
        cv::resize(ceiling, proxy, size, 0, 0, cv::INTER_AREA);
        write_rgb("ceiling_fraction.tif", proxy);
        const Json report{
            {"schema", "dfee.halation-reference-input.v1"}, {"status", "complete"},
            {"source", fs::absolute(argv[1]).string()}, {"full_width", raw->camera.cols},
            {"full_height", raw->camera.rows}, {"width", size.width}, {"height", size.height},
            {"camera_rgb", "camera.pfm"}, {"ceiling_fraction", "ceiling_fraction.tif"},
            {"storage", "float32_RGB_PFM_and_TIFF"}, {"tiff_compression_requested", 8},
            {"tiff_compression_verified", false},
            {"float_roundtrip_verified_exact", true}, {"reduction", "full_decode_then_area_mean"},
            {"area_mean_absolute_errors", mean_errors},
            {"full_camera_mean_rgb", {full_mean[0], full_mean[1], full_mean[2]}},
            {"incident_proxy", "unbalanced_decoded_camera_RGB_nonnegative_not_spectral_energy"},
            {"camera_to_prophoto_d50", technical.camera_to_working},
            {"technical_full_resolution", technical_summary},
            {"technical_context", Json::parse(technical.context_json)},
            {"processing_ceiling_flag_threshold", .999}, {"sensor_saturation_verified", false},
            {"sensor_headroom_known", false}, {"highlight_reconstruction", false}};
        std::ofstream stream(output / "input.json");
        stream << report.dump(2) << '\n';
        stream.close();
        if (!stream) throw std::runtime_error("Input report write failed");
        std::clog << "halation_reference_input:complete\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << Json{{"stage", "halation_reference_input"}, {"status", "failed"},
                          {"error", error.what()}}.dump() << '\n';
        return 1;
    }
}
