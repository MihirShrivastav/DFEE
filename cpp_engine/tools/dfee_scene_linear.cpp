#include "dfee/dcp_developer.hpp"

#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using Clock = std::chrono::steady_clock;
    if (argc < 3 || argc > 5) {
        std::cerr << "Usage: dfee_scene_linear <input.raw> <new-output.pfm> [exposure_ev] [--half]\n";
        return 2;
    }
    fs::path output;
    fs::path report;
    bool wrote_image = false, wrote_report = false;
    try {
        output = fs::absolute(argv[2]);
        report = output.string() + ".json";
        if (output.extension() != ".pfm") throw std::invalid_argument("Output must be .pfm (float RGB, not a display image)");
        if (fs::exists(output) || fs::exists(report)) throw std::invalid_argument("Output or report exists; choose a new output name");
        float exposure = 0.0F;
        bool half = false;
        if (argc >= 4) {
            std::size_t consumed = 0;
            exposure = std::stof(argv[3], &consumed);
            if (consumed != std::string(argv[3]).size() || !std::isfinite(exposure) || std::abs(exposure) > 16)
                throw std::invalid_argument("Exposure must be finite and within [-16,16] stops");
        }
        if (argc == 5) {
            if (std::string(argv[4]) != "--half") throw std::invalid_argument("Unknown option; expected --half");
            half = true;
        }
        std::clog << "scene_linear:decode_and_characterize:start\n";
        const auto start = Clock::now();
        std::string error;
        const auto linear = dfee::dcp::develop_scene_linear_file(argv[1], half, exposure, error);
        if (!linear) throw std::runtime_error(error);
        const double duration = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        std::clog << "scene_linear:decode_and_characterize:done elapsed_ms=" << duration << '\n';
        cv::Mat bgr;
        cv::cvtColor(linear->rgb, bgr, cv::COLOR_RGB2BGR);
        wrote_image = true;
        if (!cv::imwrite(output.string(), bgr)) throw std::runtime_error("Float image write failed");
        bgr.release();
        const auto restored = cv::imread(output.string(), cv::IMREAD_UNCHANGED);
        if (restored.type() != linear->rgb.type() || restored.size() != linear->rgb.size())
            throw std::runtime_error("Float image round-trip changed scene samples");
        for (int y = 0; y < restored.rows; ++y) {
            const auto* actual = restored.ptr<cv::Vec3f>(y);
            const auto* expected = linear->rgb.ptr<cv::Vec3f>(y);
            for (int x = 0; x < restored.cols; ++x)
                for (int c = 0; c < 3; ++c)
                    if (actual[x][2 - c] != expected[x][c])
                        throw std::runtime_error("Float image round-trip changed scene samples");
        }
        const nlohmann::json metadata{
            {"schema_version", 1}, {"input_kind", "scene_linear_raw"},
            {"light_domain", "scene_linear_relative"}, {"working_space", "linear_prophoto_d50"},
            {"storage_channel_order", "RGB"}, {"display_encoded", false},
            {"negative_policy", "preserved_signed_working_coordinates"},
            {"sensor_headroom_known", false}, {"decoder", "LibRaw_camera_rgb_16bit"},
            {"highlight_reconstruction", false}, {"decode_half_size", half},
            {"white_balance", "relative_as_shot"}, {"automatic_baseline_exposure", false},
            {"exposure_ev", linear->exposure_ev}, {"camera_profile", linear->profile_source},
            {"camera_to_working_matrix", linear->camera_to_working},
            {"raw_context", nlohmann::json::parse(linear->context_json)},
            {"width", linear->rgb.cols}, {"height", linear->rgb.rows},
            {"minimum", linear->minimum}, {"maximum", linear->maximum},
            {"negative_channels", linear->negative_channels}, {"above_one_channels", linear->above_one_channels},
            {"decode_and_characterize_ms", duration}, {"float_export_verified_exact", true},
            {"film_rendering_applied", false}
        };
        wrote_report = true;
        std::ofstream stream(report);
        stream << metadata.dump(2) << '\n';
        stream.close();
        if (!stream) throw std::runtime_error("Metadata report write failed");
        std::clog << "scene_linear:export:done\n";
        std::cout << metadata.dump(2) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::error_code ignored;
        if (wrote_image) fs::remove(output, ignored);
        if (wrote_report) fs::remove(report, ignored);
        std::cerr << nlohmann::json{{"stage", "scene_linear"}, {"status", "error"}, {"detail", error.what()}}.dump() << '\n';
        return 1;
    }
}
