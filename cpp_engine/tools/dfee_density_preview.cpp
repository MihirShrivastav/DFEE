#include "dfee/analyzer.hpp"
#include "dfee/dcp_developer.hpp"
#include "dfee/film_density.hpp"

#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
float number(const char* value) {
    std::size_t end = 0;
    const float result = std::stof(value, &end);
    if (end != std::string(value).size() || !std::isfinite(result)) throw std::invalid_argument("Invalid numeric argument");
    return result;
}
cv::Mat bounded_proxy(const cv::Mat& source, int edge) {
    const double scale = std::min(1.0, static_cast<double>(edge) / std::max(source.cols, source.rows));
    cv::Mat result;
    cv::resize(source, result, cv::Size(std::max(1, static_cast<int>(source.cols * scale)),
        std::max(1, static_cast<int>(source.rows * scale))), 0, 0, cv::INTER_AREA);
    return result;
}
float encode_srgb(float value) {
    value = std::clamp(value, 0.0F, 1.0F);
    return value <= 0.0031308F ? 12.92F * value : 1.055F * std::pow(value, 1 / 2.4F) - 0.055F;
}
}

int main(int argc, char** argv) {
    using namespace dfee;
    namespace fs = std::filesystem;
    if (argc < 3 || argc > 5) {
        std::cerr << "Usage: dfee_density_preview <input.raw> <new-output.png> [exposure_ev] [coupling_0_to_0.25]\n";
        return 2;
    }
    fs::path output, report_path;
    bool wrote_image = false, wrote_report = false;
    try {
        const float exposure = argc >= 4 ? number(argv[3]) : 0;
        const float coupling = argc >= 5 ? number(argv[4]) : 0;
        const fs::path profile_path = fs::path(DFEE_REPO_ROOT) / "profiles/experimental/portra_400_density_v0.yaml";
        const FilmDensityPrototype film(load_density_prototype_profile(profile_path));
        (void)film.evaluate({0.18F, 0.18F, 0.18F}, exposure, coupling); // Validate controls before decode.
        output = fs::absolute(argv[2]); report_path = output.string() + ".json";
        if (output.extension() != ".png" || fs::exists(output) || fs::exists(report_path))
            throw std::invalid_argument("Choose a new .png output path; existing files are never replaced");
        const auto start = std::chrono::steady_clock::now();
        std::clog << "density_preview:technical_raw:start\n";
        std::string error;
        auto raw = dcp::develop_scene_linear_file(argv[1], true, 0, error);
        if (!raw) throw std::runtime_error(error);
        const auto source_size = std::array<int, 2>{raw->rgb.cols, raw->rgb.rows};
        const cv::Mat source = bounded_proxy(raw->rgb, 1024);
        raw->rgb.release();
        const cv::Mat proxy = bounded_proxy(source, 512);
        Image analysis_image(proxy.cols, proxy.rows);
        std::uint64_t negative_y = 0;
        for (int y = 0; y < proxy.rows; ++y)
            for (int x = 0; x < proxy.cols; ++x) {
                const auto pixel = proxy.at<cv::Vec3f>(y, x);
                for (int c = 0; c < 3; ++c) analysis_image.at(x, y, c) = pixel[c];
                negative_y += working_rgb_luminance({pixel[0], pixel[1], pixel[2]}, WorkingRgbSpace::LinearProphotoD50) < 0;
            }
        const ImageStateAnalyzer analyzer;
        const auto luminance = compute_working_luminance(analysis_image, WorkingRgbSpace::LinearProphotoD50);
        const auto tonal = analyzer.analyze_tonal(luminance, {});
        const auto zones = analyzer.generate_zone_masks(luminance, 0.18F);
        const auto color = analyzer.analyze_color(analysis_image, zones, WorkingRgbSpace::LinearProphotoD50);
        const auto spatial = analyzer.analyze_spatial(luminance).first;
        std::clog << "density_preview:analysis:done\n";
        const auto render_start = std::chrono::steady_clock::now();
        cv::Mat encoded(source.rows, source.cols, CV_16UC3);
        std::uint64_t projected_records = 0, floored_records = 0, low_tail = 0, high_tail = 0, gamut_mapped = 0;
        const float infinity = std::numeric_limits<float>::infinity();
        std::array<float, 3> min_density{infinity, infinity, infinity}, max_density{};
        for (int y = 0; y < source.rows; ++y) {
            const auto* input = source.ptr<cv::Vec3f>(y);
            auto* target = encoded.ptr<cv::Vec3w>(y);
            for (int x = 0; x < source.cols; ++x) {
                const auto sample = film.evaluate({input[x][0], input[x][1], input[x][2]}, exposure, coupling);
                projected_records += sample.nonpositive_records;
                floored_records += sample.floored_records;
                low_tail += sample.low_tail_records; high_tail += sample.high_tail_records;
                for (int c = 0; c < 3; ++c) {
                    min_density[c] = std::min(min_density[c], sample.density[c]);
                    max_density[c] = std::max(max_density[c], sample.density[c]);
                }
                auto rgb = working_rgb_to_linear_srgb(sample.preview_prophoto, WorkingRgbSpace::LinearProphotoD50);
                const float neutral = std::clamp(working_rgb_luminance(rgb, WorkingRgbSpace::LinearSrgb), 0.0F, 1.0F);
                float chroma_scale = 1;
                for (float value : rgb) {
                    const float difference = value - neutral;
                    if (difference < 0) chroma_scale = std::min(chroma_scale, -neutral / difference);
                    else if (difference > 0) chroma_scale = std::min(chroma_scale, (1 - neutral) / difference);
                }
                gamut_mapped += chroma_scale < 1;
                for (int c = 0; c < 3; ++c)
                    target[x][2 - c] = static_cast<std::uint16_t>(std::lround(encode_srgb(neutral + chroma_scale * (rgb[c] - neutral)) * 65535));
            }
        }
        const double render_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - render_start).count();
        std::clog << "density_preview:material_and_view:done elapsed_ms=" << render_ms << '\n';
        wrote_image = true;
        if (!cv::imwrite(output.string(), encoded)) throw std::runtime_error("Preview encode failed");
        const auto decoded = cv::imread(output.string(), cv::IMREAD_UNCHANGED);
        if (decoded.type() != encoded.type() || decoded.size() != encoded.size() || cv::norm(decoded, encoded, cv::NORM_INF) != 0)
            throw std::runtime_error("Preview encode verification failed");
        const nlohmann::json report{
            {"schema_version", 1}, {"pipeline", "density_prototype_v0"}, {"desktop_enabled", false},
            {"profile", film.profile().id}, {"calibration_status", film.profile().calibration_status},
            {"source_url", film.profile().source_url}, {"camera_profile", raw->profile_source},
            {"source_sha256", film.profile().source_sha256}, {"source_page", 4},
            {"record_matrix", film.profile().record_matrix}, {"curve_knots", film.profile().curves},
            {"working_space", "linear_prophoto_d50"}, {"sensor_headroom_known", false},
            {"raw_half_size", true}, {"raw_dimensions", source_size},
            {"preview_dimensions", {source.cols, source.rows}}, {"analysis_dimensions", {proxy.cols, proxy.rows}},
            {"analysis_sampling", "area_proxy_before_virtual_exposure"}, {"analysis_schema_version", 2},
            {"input_minimum", raw->minimum}, {"input_maximum", raw->maximum},
            {"input_negative_channels", raw->negative_channels}, {"analysis_negative_y_pixels", negative_y},
            {"exposure_ev", exposure}, {"experimental_coupling", coupling},
            {"reference_log10_h", film.profile().reference_log_h},
            {"density_units", "effective_status_m_optical_density_not_isolated_dyes"},
            {"negative_record_policy", "floor_at_effective_record_exposure_not_working_rgb"},
            {"nonpositive_record_inputs", projected_records}, {"low_tail_records", low_tail}, {"high_tail_records", high_tail},
            {"record_exposure_floor", 1e-12F}, {"floored_record_inputs", floored_records},
            {"tail_policy", "constant_low_tail_linear_high_tail_no_measured_shoulders"},
            {"density_minimum", min_density}, {"density_maximum", max_density},
            {"output_view", "authored_diagnostic_inversion_not_calibrated_scanner_or_print"},
            {"scan_exponent", film.profile().scan_exponent}, {"output_encoding", "srgb_16bit_png"},
            {"gamut_mapped_pixels", gamut_mapped}, {"pixel_exact_png_roundtrip", true},
            {"material_and_view_ms", render_ms},
            {"total_ms", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count()},
            {"analysis", {{"image_key_ev", tonal.image_key_ev}, {"occupied_range_stops", tonal.occupied_range_stops},
                {"relative_chroma_mean", color.relative_chroma_mean}, {"neutral_ratio", color.neutral_ratio},
                {"nonpositive_lightness_ratio", color.nonpositive_lightness_ratio},
                {"dominant_hues", color.dominant_hue_bins}, {"joint_color_exposure", color.exposure_hue_chroma},
                {"bright_region_count", spatial.bright_region_count}, {"noise_evidence_confidence", spatial.noise_evidence_confidence}}}
        };
        wrote_report = true;
        std::ofstream stream(report_path);
        stream << report.dump(2) << '\n'; stream.close();
        if (!stream) throw std::runtime_error("Preview report write failed");
        std::cout << nlohmann::json{{"status", "ok"}, {"pipeline", "density_prototype_v0"},
            {"calibration_status", film.profile().calibration_status}, {"render_ms", render_ms},
            {"low_tail_records", low_tail}, {"high_tail_records", high_tail}}.dump() << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::error_code ignored;
        if (wrote_image) fs::remove(output, ignored);
        if (wrote_report) fs::remove(report_path, ignored);
        std::cerr << nlohmann::json{{"status", "error"}, {"stage", "density_preview"}, {"detail", error.what()}}.dump() << '\n';
        return 1;
    }
}
