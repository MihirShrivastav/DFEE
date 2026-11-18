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
#include <optional>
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
    if (argc < 3) {
        std::cerr << "Usage: dfee_density_preview <input.raw> <new-output.png> [exposure_ev] [coupling_0_to_0.25]"
                     " [--view-ev value] [--view-exponent value] [--reference-red-density value]"
                     " [--tail-policy constant_low|authored_asymptotic_toe_v1]\n";
        return 2;
    }
    fs::path output, report_path;
    bool wrote_image = false, wrote_report = false;
    try {
        int argument = 3;
        const auto positional = [&]() { return argument < argc && std::string(argv[argument]).rfind("--", 0) != 0; };
        const float exposure = positional() ? number(argv[argument++]) : 0;
        const float coupling = positional() ? number(argv[argument++]) : 0;
        const fs::path profile_path = fs::path(DFEE_REPO_ROOT) / "profiles/experimental/portra_400_density_v0.yaml";
        auto profile = load_density_prototype_profile(profile_path);
        DensityDiagnosticView view{0, profile.scan_exponent};
        std::optional<float> red_reference;
        bool seen_view_ev = false, seen_exponent = false;
        std::optional<DensityTailPolicy> requested_tail;
        while (argument < argc) {
            const std::string option = argv[argument++];
            if (argument == argc) throw std::invalid_argument("Missing value for " + option);
            if (option == "--tail-policy") {
                if (requested_tail) throw std::invalid_argument("Duplicate tail policy");
                const std::string value = argv[argument++];
                if (value == "constant_low") requested_tail = DensityTailPolicy::ConstantLow;
                else if (value == "authored_asymptotic_toe_v1") requested_tail = DensityTailPolicy::AuthoredAsymptoticToeV1;
                else throw std::invalid_argument("Unknown tail policy: " + value);
                continue;
            }
            const float value = number(argv[argument++]);
            if (option == "--view-ev" && !seen_view_ev) { view.exposure_ev = value; seen_view_ev = true; }
            else if (option == "--view-exponent" && !seen_exponent) { view.exponent = value; seen_exponent = true; }
            else if (option == "--reference-red-density" && !red_reference) {
                if (value < 0.77F || value > 0.87F)
                    throw std::invalid_argument("Kodak gray-card red density must be in the published 0.77..0.87 range");
                red_reference = value;
            } else throw std::invalid_argument("Unknown or duplicate option: " + option);
        }
        const auto tail_policy = requested_tail.value_or(DensityTailPolicy::ConstantLow);
        const bool authored_toe = tail_policy == DensityTailPolicy::AuthoredAsymptoticToeV1;
        const std::string tail_name = authored_toe ? "authored_asymptotic_toe_v1" : "constant_low";
        const float source_reference = profile.reference_log_h;
        if (red_reference) {
            const FilmDensityPrototype source_film(profile, tail_policy);
            profile.reference_log_h = source_film.log_h_at_density(0, *red_reference);
        }
        const FilmDensityPrototype film(profile, tail_policy);
        const auto reference_sample = film.evaluate_material({0.18F, 0.18F, 0.18F}, exposure, coupling);
        (void)film.diagnostic_positive(reference_sample, view); // Validate controls before decode.
        std::clog << "density_preview:controls reference_log_h=" << profile.reference_log_h
                  << " material_ev=" << exposure << " view_ev=" << view.exposure_ev
                  << " view_exponent=" << view.exponent << " tail_policy=" << tail_name
                  << " camera_exposure_calibrated=false\n";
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
        std::uint64_t low_tail_pixels = 0, material_zero_records = 0, view_zero_records = 0, encoded_black_pixels = 0;
        std::uint64_t shadow_pixels = 0, shadow_black_pixels = 0;
        double shadow_luma_sum = 0, shadow_rgb_spread_sum = 0;
        std::array<bool, 65536> shadow_levels{};
        const float infinity = std::numeric_limits<float>::infinity();
        std::array<float, 3> min_density{infinity, infinity, infinity}, max_density{};
        for (int y = 0; y < source.rows; ++y) {
            const auto* input = source.ptr<cv::Vec3f>(y);
            auto* target = encoded.ptr<cv::Vec3w>(y);
            for (int x = 0; x < source.cols; ++x) {
                const auto sample = film.evaluate_material({input[x][0], input[x][1], input[x][2]}, exposure, coupling);
                projected_records += sample.nonpositive_records;
                floored_records += sample.floored_records;
                low_tail += sample.low_tail_records; high_tail += sample.high_tail_records;
                low_tail_pixels += sample.low_tail_records > 0;
                for (int c = 0; c < 3; ++c) {
                    min_density[c] = std::min(min_density[c], sample.density[c]);
                    max_density[c] = std::max(max_density[c], sample.density[c]);
                }
                const auto positive = film.diagnostic_positive(sample, view);
                for (int c = 0; c < 3; ++c) {
                    material_zero_records += authored_toe ? sample.image_density[c] == 0
                        : sample.density[c] <= film.profile().curves[c].front()[1];
                    view_zero_records += positive[c] == 0;
                }
                auto rgb = working_rgb_to_linear_srgb(positive, WorkingRgbSpace::LinearProphotoD50);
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
                const bool black = target[x][0] == 0 && target[x][1] == 0 && target[x][2] == 0;
                encoded_black_pixels += black;
                const float source_y = working_rgb_luminance({input[x][0], input[x][1], input[x][2]}, WorkingRgbSpace::LinearProphotoD50);
                if (source_y > 0 && source_y * std::exp2(exposure) <= 0.18F / 64) {
                    ++shadow_pixels;
                    shadow_black_pixels += black;
                    shadow_luma_sum += neutral;
                    const auto bounds = std::minmax_element(rgb.begin(), rgb.end());
                    shadow_rgb_spread_sum += chroma_scale * (*bounds.second - *bounds.first);
                    const unsigned level = (static_cast<unsigned>(target[x][0]) + target[x][1] + target[x][2]) / 3;
                    shadow_levels[level] = true;
                }
            }
        }
        const double render_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - render_start).count();
        std::clog << "density_preview:material_and_view:done elapsed_ms=" << render_ms << '\n';
        if (low_tail > 0)
            std::clog << "density_preview:warning unsupported_low_tail_records=" << low_tail
                      << " policy=" << tail_name << " measured_tail=false sensor_detail_recovery=false\n";
        wrote_image = true;
        if (!cv::imwrite(output.string(), encoded)) throw std::runtime_error("Preview encode failed");
        const auto decoded = cv::imread(output.string(), cv::IMREAD_UNCHANGED);
        if (decoded.type() != encoded.type() || decoded.size() != encoded.size() || cv::norm(decoded, encoded, cv::NORM_INF) != 0)
            throw std::runtime_error("Preview encode verification failed");
        nlohmann::json neutral_wedge = nlohmann::json::array();
        for (float ev : {-14.0F, -10.0F, -6.0F, -2.0F, 0.0F, 2.0F}) {
            const float h = 0.18F * std::exp2(ev);
            const auto sample = film.evaluate_material({h, h, h}, exposure, coupling);
            const auto positive = film.diagnostic_positive(sample, view);
            const auto bounds = std::minmax_element(positive.begin(), positive.end());
            neutral_wedge.push_back({{"input_ev_relative_to_0.18", ev}, {"positive_prophoto", positive},
                {"relative_channel_spread", *bounds.second > 0 ? (*bounds.second - *bounds.first) / *bounds.second : 0}});
        }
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
            {"source_reference_log10_h", source_reference},
            {"reference_placement", red_reference ? "explicit_kodak_gray_card_red_density_aim" : "legacy_authored_log_h"},
            {"reference_red_density_aim", red_reference ? nlohmann::json(*red_reference) : nlohmann::json(nullptr)},
            {"raw_gray_reference", 0.18}, {"camera_exposure_calibrated", false},
            {"density_units", "effective_status_m_optical_density_not_isolated_dyes"},
            {"negative_record_policy", "floor_at_effective_record_exposure_not_working_rgb"},
            {"nonpositive_record_inputs", projected_records}, {"low_tail_records", low_tail}, {"high_tail_records", high_tail},
            {"record_exposure_floor", 1e-12F}, {"floored_record_inputs", floored_records},
            {"tail_policy", authored_toe ? tail_name : "constant_low_tail_linear_high_tail_no_measured_shoulders"},
            {"high_tail_policy", "linear_final_slope_no_measured_shoulder"},
            {"view_base_density", film.base_density()},
            {"base_density_status", authored_toe ? "estimated_from_first_secant_not_measured" : "first_plotted_density_not_measured_base"},
            {"toe_rate_per_log10_h", authored_toe ? nlohmann::json(std::log(10.0)) : nlohmann::json(nullptr)},
            {"toe_join_slopes", {film.density_slope_at(0, profile.curves[0].front()[0]),
                film.density_slope_at(1, profile.curves[1].front()[0]), film.density_slope_at(2, profile.curves[2].front()[0])}},
            {"low_tail_pixels", low_tail_pixels}, {"material_zero_image_density_records", material_zero_records},
            {"view_zero_records", view_zero_records}, {"encoded_black_pixels", encoded_black_pixels},
            {"shadow_metrics", {{"definition", "positive_source_d50_y_times_film_gain_at_most_0.18_div_64"},
                {"pixels", shadow_pixels}, {"encoded_black_pixels", shadow_black_pixels},
                {"occupied_mean_rgb_16bit_codes", std::count(shadow_levels.begin(), shadow_levels.end(), true)},
                {"mean_linear_srgb_y_before_gamut_map", shadow_pixels ? shadow_luma_sum / shadow_pixels : 0},
                {"mean_linear_srgb_channel_spread_after_gamut_map", shadow_pixels ? shadow_rgb_spread_sum / shadow_pixels : 0}}},
            {"density_minimum", min_density}, {"density_maximum", max_density},
            {"output_view", "authored_diagnostic_inversion_not_calibrated_scanner_or_print"},
            {"scan_exponent", view.exponent}, {"view_exposure_ev", view.exposure_ev},
            {"view_exposure_domain", "gain_on_positive_signal_before_diagnostic_shoulder"},
            {"shadow_detail_recovered", false}, {"authored_shadow_response_enabled", authored_toe},
            {"diagnostic_neutral_wedge", neutral_wedge},
            {"output_encoding", "srgb_16bit_png"},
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
