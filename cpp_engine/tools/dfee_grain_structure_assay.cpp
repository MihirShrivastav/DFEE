// Offline diagnosis only: shipping RAW exports and separately labeled fixed-seed probes.
#include "dfee/profile.hpp"
#include "dfee/renderer.hpp"
#include "dfee/session.hpp"
#include "dfee/raw_decode.hpp"

#include <nlohmann/json.hpp>
#include <yaml-cpp/yaml.h>
#include <libraw/libraw.h>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

namespace {
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;

Json process_memory() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX memory{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
        throw std::runtime_error("cannot read projection memory counters");
    return {{"private_bytes", memory.PrivateUsage}, {"resident_bytes", memory.WorkingSetSize},
            {"peak_resident_bytes", memory.PeakWorkingSetSize}};
#else
    return {{"available", false}};
#endif
}

void projection_audit(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::invalid_argument("projection audit output must be new");
    Json report{{"schema", "dfee.grain-projection-audit.v1"}, {"status", "running"},
        {"startup", process_memory()}, {"opencv_threads", cv::getNumThreads()}};
    const auto save = [&] {
        std::ofstream stream(output / "report.json");
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << report.dump(2);
    };
    save();
    try {
        const dfee::FilmRenderer renderer;
        dfee::MaterialEffectsPlan effects;
        effects.grain_size = 0.48F;
        effects.grain_roughness = 0.5F;
        effects.grain_strength = 0.34F;
        effects.grain_chroma_strength = 0.18F;
        auto source = renderer.prepare_filmic_grain_field(4320, 6480,
            {dfee::GrainIdentityPolicy::Legacy, 918273, 0}, effects);
        report["source_ready"] = process_memory();
        report["source_storage_bytes"] = source.info().unique_storage_bytes;
        auto start = Clock::now();
        auto view = renderer.project_filmic_grain_field(source, 683, 1024);
        report["cold_projection_ms"] = std::chrono::duration<double, std::milli>(Clock::now()-start).count();
        report["view_storage_bytes"] = view.info().unique_storage_bytes;
        report["projection_ready"] = process_memory();
        std::vector<double> warm;
        for (int i = 0; i < 30; ++i) {
            start = Clock::now();
            const auto cached = renderer.project_filmic_grain_field(source, 683, 1024);
            warm.push_back(std::chrono::duration<double, std::milli>(Clock::now()-start).count());
            if (!cached.shares_storage_with(view)) throw std::runtime_error("projection warm cache missed");
        }
        std::sort(warm.begin(), warm.end());
        report["warm_projection_samples_ms"] = warm;
        report["warm_projection_p95_ms"] = warm[28];
        // Replace rather than retain old handles; inspect the steady live footprint.
        source = {};
        view = {};
        source = renderer.prepare_filmic_grain_field(6048, 4032,
            {dfee::GrainIdentityPolicy::Legacy, 918274, 0}, effects);
        report["source_replaced_before_projection"] = process_memory();
        view = renderer.project_filmic_grain_field(source, 1024, 683);
        report["replacement_ready"] = process_memory();
        report["status"] = "complete";
        save();
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save();
        throw;
    }
}

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void save_report(const fs::path& output, const Json& report) {
    std::ofstream stream(output / "report.json");
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream << report.dump(2) << '\n';
}

void color_boundary_audit(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::invalid_argument("audit output must be new");
    const std::array<std::pair<const char*, std::array<float, 3>>, 5> colors{{
        {"neutral", {1.0F, 1.0F, 1.0F}},
        {"warm", {1.0F, 0.42F, 0.24F}},
        {"red", {1.0F, 0.10F, 0.04F}},
        {"blue", {0.10F, 0.30F, 1.0F}},
        {"yellow", {1.0F, 0.80F, 0.08F}}
    }};
    const std::array<float, 7> scales{0.25F, 0.5F, 0.8F, 0.99F, 1.0F, 1.1F, 1.5F};
    dfee::Image source(static_cast<int>(scales.size()), static_cast<int>(colors.size()), 3);
    dfee::ZoneMasks masks;
    for (auto& zone : masks.zones) zone = dfee::LuminanceImage(source.width, source.height);
    dfee::FilmResponsePlan response;
    response.chroma_coupling = {{"hi_compression", 0.0F}, {"sh_compression", 0.0F},
        {"hi_hue_conv_str", 0.0F}};
    Json report{{"schema", "dfee.color-boundary-audit.v1"},
        {"description", "Synthetic linear RGB, creative color adjustments disabled; stage includes RGB clipping and Oklab round trips"},
        {"samples", Json::array()}};
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            for (int c = 0; c < 3; ++c) source.at(x, y, c) = colors[y].second[c] * scales[x];
        }
    }
    const auto result = dfee::FilmRenderer{}.apply_color_response_and_coupling(source, masks, response);
    for (int c = 0; c < 3; ++c) {
        require(std::abs(result.at(2, 0, c) - 0.8F) < 1.0e-4F,
            "in-gamut neutral changed unexpectedly");
        require(std::abs(result.at(5, 0, c) - 1.0F) < 1.0e-4F,
            "above-white neutral no longer reaches white");
    }
    require(std::abs(result.at(5, 1, 0) - 1.0F) < 1.0e-4F &&
            std::abs(result.at(5, 1, 1) - 0.462F) < 1.0e-4F,
        "warm out-of-range sample no longer follows the documented channel clamp");
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            report["samples"].push_back({{"color", colors[y].first}, {"scale", scales[x]},
                {"input", {source.at(x,y,0), source.at(x,y,1), source.at(x,y,2)}},
                {"output", {result.at(x,y,0), result.at(x,y,1), result.at(x,y,2)}}});
        }
    }
    save_report(output, report);
}

void exposure_path_audit(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::invalid_argument("audit output must be new");
    const std::array<std::pair<const char*, std::array<float, 3>>, 3> samples{{
        {"bright_flower_proxy", {0.992552698F, 0.958985448F, 0.853579760F}},
        {"warm_face_proxy", {0.487480521F, 0.204201192F, 0.118455410F}},
        {"neutral", {0.6F, 0.6F, 0.6F}}
    }};
    const std::array<float, 7> evs{0.0F, 0.01F, 0.10F, 0.25F, 0.5F, 0.75F, 1.0F};
    dfee::Image input(1, static_cast<int>(samples.size()), 3);
    dfee::ZoneMasks masks;
    for (auto& zone : masks.zones) zone = dfee::LuminanceImage(input.width, input.height);
    for (int y = 0; y < input.height; ++y)
        for (int c = 0; c < 3; ++c) input.at(0, y, c) = samples[y].second[c];
    dfee::FilmResponsePlan response;
    response.use_characteristic_curve = true;
    response.tone_response_strength = 0.44F;
    response.characteristic_curve = {1.38F, 5.8F, 2.15F, 1.05F, 2.85F, 0.92F, 0.036F, 0.985F};
    const dfee::FilmRenderer renderer;
    Json report{{"schema", "dfee.exposure-path-audit.v1"},
        {"description", "Synthetic controlled stage ablation; authored K64 curve and assumed 0.44 blend, not the resolved full-app plan"},
        {"samples", Json::array()}};
    for (float ev : evs) {
        for (bool pre_headroom : {false, true}) {
            dfee::PreFilmNormalization pre;
            pre.exposure_compensation_stops = ev;
            pre.preserve_film_exposure_headroom = pre_headroom;
            const auto normalized = renderer.apply_pre_film_normalization(input, masks, pre);
            for (float shoulder_onset : {2.85F, 2.0F}) {
              response.characteristic_curve.shoulder_onset = shoulder_onset;
              for (float strength : {0.44F, 1.0F}) {
                response.tone_response_strength = strength;
                for (bool tone_weight : {false, true}) {
                    response.preserve_film_exposure_headroom = tone_weight;
                    response.material_exposure_ev = ev;
                    const auto toned = renderer.apply_film_tone_response(normalized, response);
                    for (int y = 0; y < input.height; ++y) {
                        report["samples"].push_back({{"sample", samples[y].first}, {"ev", ev},
                            {"pre_headroom", pre_headroom}, {"tone_weight", tone_weight}, {"tone_strength", strength},
                            {"shoulder_onset", shoulder_onset},
                            {"normalized", {normalized.at(0,y,0), normalized.at(0,y,1), normalized.at(0,y,2)}},
                            {"tone", {toned.at(0,y,0), toned.at(0,y,1), toned.at(0,y,2)}}});
                    }
                }
              }
            }
        }
    }
    save_report(output, report);
}

double variance(const cv::Mat& image) {
    cv::Scalar mean, deviation;
    cv::meanStdDev(image, mean, deviation);
    return deviation[0] * deviation[0];
}

double correlation(const cv::Mat& a, const cv::Mat& b) {
    cv::Scalar ma, sa, mb, sb;
    cv::meanStdDev(a, ma, sa);
    cv::meanStdDev(b, mb, sb);
    if (sa[0] * sb[0] < 1e-12) return 0.0;
    const cv::Mat centered_a = a - ma[0];
    const cv::Mat centered_b = b - mb[0];
    return centered_a.dot(centered_b) / (static_cast<double>(a.total()) * sa[0] * sb[0]);
}

Json structure(const cv::Mat& noise) {
    require(noise.type() == CV_32FC1 && noise.rows >= 128 && noise.cols >= 128,
            "structure requires a float noise patch at least 128 square");
    cv::Scalar mean, deviation;
    cv::meanStdDev(noise, mean, deviation);
    Json result{{"mean", mean[0]}, {"stddev", deviation[0]}};
    for (int lag : {1, 2, 4, 8, 16}) {
        const double horizontal = correlation(noise(cv::Rect(0, 0, noise.cols - lag, noise.rows)),
            noise(cv::Rect(lag, 0, noise.cols - lag, noise.rows)));
        const double vertical = correlation(noise(cv::Rect(0, 0, noise.cols, noise.rows - lag)),
            noise(cv::Rect(0, lag, noise.cols, noise.rows - lag)));
        result["correlation_lag_" + std::to_string(lag)] = (horizontal + vertical) * 0.5;
    }
    const cv::Rect interior(32, 32, noise.cols - 64, noise.rows - 64);
    const double original_variance = variance(noise(interior));
    for (int sigma : {4, 8}) {
        cv::Mat smooth;
        cv::GaussianBlur(noise, smooth, cv::Size(), sigma, sigma, cv::BORDER_REFLECT_101);
        result["blur_sigma_" + std::to_string(sigma) + "_variance_ratio"] =
            original_variance > 1e-12 ? variance(smooth(interior)) / original_variance : 0.0;
    }
    return result;
}

float decode_srgb(float value) {
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

float encode_srgb(float value) {
    value = std::clamp(value, 0.0F, 1.0F);
    return value <= 0.0031308F ? value * 12.92F : 1.055F * std::pow(value, 1.0F / 2.4F) - 0.055F;
}

dfee::Image decode_crop(const cv::Mat& bgr16) {
    require(bgr16.type() == CV_16UC3, "expected 16-bit RGB export");
    dfee::Image image(bgr16.cols, bgr16.rows, 3);
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
            for (int c = 0; c < 3; ++c)
                image.at(x, y, c) = decode_srgb(bgr16.at<cv::Vec3w>(y, x)[2 - c] / 65535.0F);
    return image;
}

void save_image(const fs::path& path, const dfee::Image& image) {
    cv::Mat encoded(image.height, image.width, CV_16UC3);
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
            for (int c = 0; c < 3; ++c)
                encoded.at<cv::Vec3w>(y, x)[2 - c] = static_cast<std::uint16_t>(
                    std::lround(encode_srgb(image.at(x, y, c)) * 65535.0F));
    require(cv::imwrite(path.string(), encoded), "cannot write " + path.string());
}

dfee::MaterialEffectsPlan authored_grain(const fs::path& root) {
    const auto profile = dfee::load_film_stock_profile(root / "profiles/stocks/portra_800.yaml");
    auto get = [&](const char* key) { return profile.numeric_values.at(std::string("grain.") + key); };
    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = get("strength");
    effects.grain_size = get("size");
    effects.grain_roughness = 0.5F;
    effects.grain_chroma_strength = get("chroma_strength");
    effects.grain_target_pgi = get("target_pgi_35mm_4x6");
    effects.grain_clumpiness = get("clumpiness");
    effects.grain_micro_grit = get("micro_grit");
    effects.grain_layer_correlation = get("layer_correlation");
    effects.grain_shadow_response = get("shadow_response");
    effects.grain_midtone_response = get("midtone_response");
    effects.grain_highlight_response = get("highlight_response");
    effects.grain_underexposure_coarsening = get("underexposure_coarsening");
    effects.grain_overexposure_smoothing = get("overexposure_smoothing");
    effects.grain_peak_zone = profile.string_values.at("grain.peak_zone");
    return effects;
}

struct Probe { const char* name; float strength, size, roughness; };

// DFEE_PROBE_PIPELINE overrides the character probe's pipeline (default filmic_v4), so a
// candidate pipeline can be measured with the same chart.
std::string probe_pipeline() {
    const char* v = std::getenv("DFEE_PROBE_PIPELINE");
    return v != nullptr && *v != 0 ? std::string(v) : std::string("filmic_v4");
}

void character_probe_preview(const fs::path& root, const fs::path& input,
                             const fs::path& output, const std::string& stock,
                             const std::string& print_stock = "none", bool print_auto_timing = true) {
    require(fs::is_regular_file(input), "probe input must exist");
    require(!fs::exists(output), "probe output must be new");
    dfee::EngineSession session(root);
    dfee::NativePreviewRenderRequest request;
    request.filename = input.string();
    request.stock = stock;
    request.effect_pipeline_version = probe_pipeline();
    request.scene_analysis_version = 2;
    request.adaptive = false;
    request.grain_strength = 0;
    request.halation_strength = 0;
    request.bloom = 0;
    request.print_stock = print_stock;
    request.print_auto_timing = print_auto_timing;
    // DFEE_PROBE_FILM_EV / DFEE_PROBE_SCAN_AUTO: whole-frame film exposure and Auto scan, to
    // measure a stock's over/underexposure response the way the desktop renders it.
    if (const char* film_ev = std::getenv("DFEE_PROBE_FILM_EV")) {
        request.film_exposure_ev = std::stof(film_ev);
        require(std::isfinite(request.film_exposure_ev) && std::abs(request.film_exposure_ev) <= 4.0F,
                "probe film exposure must be between -4 and 4 EV");
    }
    if (const char* scan_auto = std::getenv("DFEE_PROBE_SCAN_AUTO")) request.scan_auto = std::string(scan_auto) == "1";
    const auto response = session.render_preview(request);
    require(response.ok, ("character probe preview: " + response.error.detail).c_str());
    std::ofstream stream(output, std::ios::binary);
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream.write(reinterpret_cast<const char*>(response.jpeg_bytes.data()),
                 static_cast<std::streamsize>(response.jpeg_bytes.size()));
}

void stage_compare(const fs::path& root, const fs::path& raw, const fs::path& output,
                   const std::string& stock, float density, bool v2_only = false, float film_ev = 0.0F,
                   bool auto_grain = false, bool research_lights = false, bool cinestill_character = false, float cinestill_cool = 0.0F,
                   bool cinestill_reference = false) {
    require(fs::is_regular_file(raw), "RAW source must exist");
    require(std::isfinite(density) && density >= 0.0F && density <= 200.0F, "density must be between 0 and 200");
    require(std::isfinite(film_ev) && film_ev >= -4.0F && film_ev <= 4.0F, "film exposure must be between -4 and 4 EV");
    require(fs::create_directory(output), "stage comparison output must be new");
    dfee::EngineSession session(root);
    dfee::NativePreviewRenderRequest request;
    request.filename = raw.string();
    request.stock = stock;
    request.effect_pipeline_version = "filmic_v4";
    if (std::getenv("DFEE_RESEARCH_APP_GRAIN_MODEL")) request.grain_model = "stock";
    if (const char* rendered_input = std::getenv("DFEE_RESEARCH_RENDERED_INPUT")) {
        request.rendered_input = std::stof(rendered_input);
        require(std::isfinite(request.rendered_input) && request.rendered_input >= 0.0F && request.rendered_input <= 100.0F,
            "research rendered-input value must be between 0 and 100");
    }
    if (const char* character = std::getenv("DFEE_RESEARCH_CHARACTER_EDIT"))
        request.film_character_edit = character;
    if (cinestill_character) {
        request.film_character_edit = R"({"version":2,"palette":{"red":{"chroma":0.06,"depth":-0.06},"orange":{"chroma":0.02},"cyan":{"hue":-2,"depth":-0.06},"blue":{"hue":-4,"depth":-0.12}},"crossover":{"families":{"blue":{"shadow":{"chroma":-0.03},"highlight":{"chroma":-0.08}},"red":{"highlight":{"chroma":-0.06}}}}})";
        if (cinestill_cool != 0.0F) {
            auto edit = Json::parse(request.film_character_edit);
            for (const char* zone : {"shadow", "midtone", "highlight"})
                edit["crossover"]["neutral"][zone] = {{"a", -0.25F * cinestill_cool}, {"b", -cinestill_cool}};
            request.film_character_edit = edit.dump();
        }
    }
    if (cinestill_reference) {
        request.film_character_edit = R"({"version":2,"palette":{"red":{"chroma":0.1,"depth":-0.08},"orange":{"chroma":0.04,"depth":-0.02},"yellow":{"chroma":-0.03},"green":{"chroma":-0.04},"cyan":{"hue":-3,"depth":-0.08},"blue":{"hue":-6,"chroma":0.05,"depth":-0.12}},"crossover":{"neutral":{"shadow":{"a":-0.004,"b":-0.016},"midtone":{"a":-0.003,"b":-0.01},"highlight":{"a":-0.001,"b":-0.003}},"families":{"blue":{"shadow":{"chroma":-0.03},"highlight":{"chroma":-0.08}},"red":{"highlight":{"chroma":-0.06}},"orange":{"highlight":{"chroma":-0.04}}}}})";
    }
    if (!auto_grain) request.grain_strength = 0;
    request.halation_strength = 0;
    request.bloom = 0;
    if (research_lights) {
        request.halation_strength = 100;
        request.bloom = 15;
        if (std::getenv("DFEE_RESEARCH_APP_BLOOM_DEFAULT")) request.bloom = 0;
        if (const char* mode = std::getenv("DFEE_RESEARCH_LIGHT_MODE")) {
            const std::string value(mode);
            require(value == "none" || value == "halation" || value == "bloom", "invalid research light mode");
            if (value == "none" || value == "bloom") request.halation_strength = 0;
            if (value == "none" || value == "halation") request.bloom = 0;
            if (value == "bloom") request.bloom = 15;
        }
    }
    request.film_color_density = density;
    request.film_exposure_ev = film_ev;
    if (const char* crossover = std::getenv("DFEE_RESEARCH_CROSSOVER")) {
        request.crossover = std::stof(crossover);
        require(std::isfinite(request.crossover) && request.crossover >= 0.0F && request.crossover <= 200.0F,
            "research crossover must be between 0 and 200");
    }
    if (const char* output_ev = std::getenv("DFEE_RESEARCH_OUTPUT_EV")) {
        request.exposure = std::stof(output_ev);
        require(std::isfinite(request.exposure) && request.exposure >= -3.0F && request.exposure <= 3.0F,
            "research output exposure must be between -3 and 3 EV");
    }
    if (const char* contrast = std::getenv("DFEE_RESEARCH_CONTRAST")) {
        request.contrast = std::stof(contrast);
        require(std::isfinite(request.contrast) && request.contrast >= -100.0F && request.contrast <= 100.0F,
            "research contrast must be between -100 and 100");
    }
    if (const char* color_boost = std::getenv("DFEE_RESEARCH_COLOR_BOOST")) {
        request.emulsion_color_density = std::stof(color_boost);
        require(std::isfinite(request.emulsion_color_density) && request.emulsion_color_density >= -100.0F && request.emulsion_color_density <= 100.0F,
            "research color boost must be between -100 and 100");
    }
    for (int version : {1, 2}) {
        if (v2_only && version == 1) continue;
        const auto directory = output / ("v" + std::to_string(version));
        require(fs::create_directory(directory), "cannot create stage directory");
#if defined(_WIN32)
        require(_putenv_s("DFEE_STAGE_DUMP", directory.string().c_str()) == 0, "cannot configure stage dump");
#else
        require(setenv("DFEE_STAGE_DUMP", directory.string().c_str(), 1) == 0, "cannot configure stage dump");
#endif
        request.scene_analysis_version = version;
        const auto response = session.render_preview(request);
        require(response.ok, ("stage comparison: " + response.error.detail).c_str());
        require(fs::is_regular_file(directory / "10_baseline.jpg") &&
                fs::is_regular_file(directory / "20_tone.jpg") &&
                fs::is_regular_file(directory / "30_color.jpg") &&
                fs::is_regular_file(directory / "31_density.jpg") &&
                fs::is_regular_file(directory / "32_hue_saturation.jpg") &&
                fs::is_regular_file(directory / "33_compression.jpg") &&
                fs::is_regular_file(directory / "40_final.jpg"), "missing stage output");
        std::cout << "stage comparison v" << version << std::endl;
    }
#if defined(_WIN32)
    _putenv_s("DFEE_STAGE_DUMP", "");
#else
    unsetenv("DFEE_STAGE_DUMP");
#endif
}

void profile_isolate(const fs::path& root, const fs::path& raw, const fs::path& output,
                     const std::string& stock, const std::string& variant, float film_ev) {
    const bool portra160_clean = variant == "portra160_clean";
    const bool portra160_grain = variant == "portra160_grain";
    const bool portra160_bloom = variant == "portra160_bloom";
    const bool portra160_trial = variant == "portra160_reference_trial_v1" ||
        portra160_clean || portra160_grain || portra160_bloom;
    const bool portra160_control = variant == "portra160_reference_control";
    const bool cinestill_tone = variant == "800t_tone_trial";
    const bool cinestill_hue = variant == "800t_hue_trial";
    const bool cinestill_final = variant == "800t_reference_v3_final";
    const bool cinestill_reference = variant == "800t_reference_v3" || cinestill_final;
    const bool cinestill_cool = variant == "800t_cool_mild" || variant == "800t_cool_strong";
    const bool cinestill_curve = variant == "800t_toe_trial" || variant == "800t_shoulder_trial" ||
        variant == "800t_toe_strong" || variant == "800t_shoulder_early";
    const bool combined_grain = variant == "superia_combined_grain_soft";
    const bool portra_halo_early = variant == "portra800_halo_gated_early";
    const bool portra_halo_audit = variant == "portra800_halo_gated_audit";
    const bool portra_halo_red = variant == "portra800_halo_red_trial" || variant == "portra800_halo_red_off";
    const bool portra_halo_gated = variant == "portra800_halo_gated_trial" || variant == "portra800_halo_gated_off" || portra_halo_early || portra_halo_audit || portra_halo_red;
    const bool portra_halo_trial = variant == "portra800_halo_scene_trial" || variant == "portra800_halo_scene_off" || portra_halo_gated;
    const bool portra_halo_legacy = variant == "portra800_halo_legacy_trial";
    const bool portra_finish = variant == "portra800_finish_trial_v1" || variant == "portra800_finish_trial_v2" || portra_halo_trial || portra_halo_legacy ||
        variant == "portra800_grain_trial_v1" || variant == "portra800_halation_trial_v1" ||
        variant == "portra800_bloom_trial_v1";
    const bool correlated = variant == "superia_grain_correlated_v1" ||
                            variant == "superia_grain_correlated_soft_v1" || combined_grain;
    require(stock.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos,
            "stock must be a profile identifier");
    require(variant == "control" || variant == "density_off" || variant == "compression_off" ||
            variant == "color_compression_off" || variant == "color_compression_half" ||
            variant == "coupling_off" || variant == "superia_red_test" ||
            variant == "superia_chroma_test" || variant == "superia_source_v2" ||
            variant == "superia_source_v2_half" || variant == "superia_palette_v1" ||
            variant == "superia_palette_grain" || variant == "superia_print_v1" ||
            variant == "superia_print_grain_v1" || variant == "superia_red_balance_v1" ||
            variant == "superia_red_balance_grain_v1" || variant == "superia_grain_rich_v1" ||
            variant == "superia_crossover_off" || variant == "superia_crossover_candidate" ||
            variant == "superia_crossover_color_test" || variant == "k64_body_palette_v1" ||
            variant == "k64_body_palette_v2" || variant == "k64_body_palette_v3" ||
            variant == "k64_highlight_balance_v1" || variant == "k64_palette_separation_v1" ||
            variant == "k64_palette_depth_v2" || variant == "800t_crossover_restrained" || variant == "800t_look_v1" || variant == "800t_look_v2" || cinestill_tone || cinestill_hue || cinestill_cool || cinestill_curve || cinestill_reference || variant == "800t_look_texture_v1" || variant == "800t_look_grain_v1" ||
            variant == "gold_character_v1" || variant == "gold_character_v2" ||
            variant == "gold_v2_no_highlight_desaturation" || variant == "gold_v2_no_crossover" ||
            variant == "gold_v2_blue_highlight_hold" || variant == "gold_v2_complete_trial" ||
            variant == "portra800_color_trial_v1" || variant == "portra800_crossover_trial_v1" ||
            portra_finish || portra160_trial || portra160_control || correlated, "unknown isolation variant");
    require(!(portra160_trial || portra160_control) || stock == "portra_160", "Portra 160 test requires portra_160");
    require((variant != "portra800_color_trial_v1" && variant != "portra800_crossover_trial_v1" &&
             !portra_finish) || stock == "portra_800",
            "Portra 800 test requires portra_800");
    const bool gold_v2 = variant == "gold_character_v2" || variant == "gold_v2_no_highlight_desaturation" ||
        variant == "gold_v2_no_crossover" || variant == "gold_v2_blue_highlight_hold" || variant == "gold_v2_complete_trial";
    require((variant != "gold_character_v1" && !gold_v2) || stock == "gold_200",
            "Gold character test requires gold_200");
    require((variant != "800t_crossover_restrained" && variant != "800t_look_v1" && variant != "800t_look_v2" && !cinestill_tone && !cinestill_hue && !cinestill_cool && !cinestill_curve && !cinestill_reference && variant != "800t_look_texture_v1" && variant != "800t_look_grain_v1") || stock == "cinestill_800t",
            "800T crossover test requires cinestill_800t");
    require((variant != "k64_body_palette_v1" && variant != "k64_body_palette_v2" &&
             variant != "k64_body_palette_v3" && variant != "k64_highlight_balance_v1" &&
             variant != "k64_palette_separation_v1" && variant != "k64_palette_depth_v2") ||
            stock == "kodachrome_64", "K64 test requires kodachrome_64");
    require((variant != "superia_red_test" && variant != "superia_chroma_test" && variant != "superia_source_v2" &&
             variant != "superia_source_v2_half" && variant != "superia_palette_v1" &&
             variant != "superia_palette_grain" && variant != "superia_print_v1" &&
             variant != "superia_print_grain_v1" && variant != "superia_red_balance_v1" &&
             variant != "superia_red_balance_grain_v1" && variant != "superia_grain_rich_v1" &&
             variant != "superia_crossover_off" && variant != "superia_crossover_candidate" &&
             variant != "superia_crossover_color_test" &&
             !correlated) || stock == "superia_400",
            "Superia test requires superia_400");
    require(fs::create_directory(output), "isolation output must be new");
    if (portra_halo_audit) {
        const auto audit_path = output / "emitter-audit";
        require(fs::create_directory(audit_path), "cannot create emitter audit directory");
#if defined(_WIN32)
        require(_putenv_s("DFEE_HALATION_AUDIT_DIR", fs::absolute(audit_path).string().c_str()) == 0, "cannot configure emitter audit");
#else
        require(setenv("DFEE_HALATION_AUDIT_DIR", fs::absolute(audit_path).string().c_str(), 1) == 0, "cannot configure emitter audit");
#endif
    }
    const auto scratch = output / "profile-root";
    fs::create_directories(scratch / "profiles" / "stocks");
    fs::copy(root / "profiles" / "raw", scratch / "profiles" / "raw", fs::copy_options::recursive);
    auto profile = YAML::LoadFile((root / "profiles" / "stocks" / (stock + ".yaml")).string());
    if (variant == "800t_crossover_restrained" || variant == "800t_look_v1" || variant == "800t_look_v2" || cinestill_tone || cinestill_hue || cinestill_cool || cinestill_curve || cinestill_reference || variant == "800t_look_texture_v1" || variant == "800t_look_grain_v1") {
        auto crossover = profile["crossover"];
        crossover["shadow_cast_a"] = -0.04F;
        crossover["shadow_cast_b"] = -0.12F;
        crossover["highlight_cast_a"] = 0.02F;
        crossover["highlight_cast_b"] = 0.03F;
    }
    if (variant == "800t_look_v1" || variant == "800t_look_v2" || cinestill_tone || cinestill_hue || cinestill_cool || cinestill_curve || cinestill_reference || variant == "800t_look_texture_v1" || variant == "800t_look_grain_v1") {
        profile["hue_saturation_response"]["saturation_boost"] = 1.16F;
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.22F;
        profile["hue_saturation_response"]["neon_compression"] = 0.50F;
        profile["hue_saturation_response"]["highlight_desaturation"] = 0.38F;
        profile["hue_chroma_gain"]["red"] = 0.08F;
        profile["hue_chroma_gain"]["cyan"] = 0.07F;
        profile["hue_chroma_gain"]["blue"] = 0.06F;
        profile["compression"]["crosstalk"] = 0.24F;
    }
    if (variant == "800t_look_v2" || cinestill_tone) {
        profile["characteristic_curve"]["gamma"] = 1.16F;
        profile["characteristic_curve"]["shoulder_onset"] = 4.8F;
        profile["characteristic_curve"]["shoulder_hardness"] = 0.50F;
    }
    if (variant == "800t_toe_trial") {
        profile["characteristic_curve"]["toe_onset"] = 3.2F;
        profile["characteristic_curve"]["toe_hardness"] = 0.8F;
    }
    if (variant == "800t_shoulder_trial") {
        profile["characteristic_curve"]["shoulder_onset"] = 3.0F;
        profile["characteristic_curve"]["shoulder_hardness"] = 0.7F;
    }
    if (variant == "800t_toe_strong") {
        profile["characteristic_curve"]["toe_onset"] = 2.0F;
        profile["characteristic_curve"]["toe_hardness"] = 1.3F;
    }
    if (variant == "800t_shoulder_early") {
        profile["characteristic_curve"]["shoulder_onset"] = 1.5F;
        profile["characteristic_curve"]["shoulder_hardness"] = 0.9F;
    }
    if (variant == "800t_look_texture_v1" || variant == "800t_look_grain_v1" || cinestill_final) {
        profile["grain"]["strength"] = 0.55F;
        profile["grain"]["size"] = 0.68F;
        if (const char* grain_profile = std::getenv("DFEE_RESEARCH_GRAIN_PROFILE")) {
            require(std::string(grain_profile) == "800t_fine_shadow_v1", "invalid research grain profile");
            profile["grain"]["strength"] = 0.38F;
            profile["grain"]["size"] = 0.48F;
            profile["grain"]["shadow_response"] = 1.30F;
            profile["grain"]["midtone_response"] = 0.72F;
            profile["grain"]["highlight_response"] = 0.28F;
        }
        if (const char* strength = std::getenv("DFEE_RESEARCH_GRAIN_STRENGTH")) {
            const float value = std::stof(strength);
            require(std::isfinite(value) && value >= 0.0F && value <= 1.0F, "invalid research grain strength");
            profile["grain"]["strength"] = value;
        }
#if defined(_WIN32)
        require(_putenv_s("DFEE_RESEARCH_CORRELATED_GRAIN", "1") == 0, "cannot select research grain");
#else
        require(setenv("DFEE_RESEARCH_CORRELATED_GRAIN", "1", 1) == 0, "cannot select research grain");
#endif
    }
    if (variant == "k64_body_palette_v1" || variant == "k64_body_palette_v2" || variant == "k64_body_palette_v3") {
        profile["characteristic_curve"]["gamma"] = 1.52F;
        profile["characteristic_curve"]["toe_hardness"] = 0.82F;
        profile["characteristic_curve"]["shoulder_hardness"] = 0.85F;
        profile["hue_saturation_response"]["saturation_boost"] = 1.28F;
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.15F;
        profile["hue_chroma_gain"]["red"] = 0.14F;
        profile["hue_chroma_gain"]["green"] = -0.02F;
        profile["hue_chroma_gain"]["blue"] = 0.12F;
        profile["compression"]["crosstalk"] = 0.30F;
    }
    if (variant == "k64_body_palette_v2" || variant == "k64_body_palette_v3") {
        profile["characteristic_curve"]["gamma"] = 1.42F;
        profile["characteristic_curve"]["toe_hardness"] = 0.65F;
        profile["characteristic_curve"]["shoulder_hardness"] = 0.72F;
        profile["hue_saturation_response"]["highlight_desaturation"] = 0.24F;
        profile["density"]["strength"] = 0.78F;
    }
    if (variant == "k64_body_palette_v3") profile["characteristic_curve"]["shoulder_onset"] = 2.0F;
    if (variant == "k64_highlight_balance_v1") {
        profile["characteristic_curve"]["latitude_stops"] = 7.4F;
        profile["characteristic_curve"]["shoulder_onset"] = 1.8F;
    }
    if (variant == "k64_palette_separation_v1") profile["compression"]["crosstalk"] = 0.18F;
    if (variant == "k64_palette_depth_v2") {
        profile["compression"]["crosstalk"] = 0.18F;
        profile["density"]["strength"] = 0.70F;
        profile["hue_chroma_gain"]["red"] = 0.14F;
    }
    if (variant == "density_off") profile["density"]["strength"] = 0.0F;
    if (variant == "compression_off") {
        profile["compression"]["strength"] = 0.0F;
        profile["compression"]["crosstalk"] = 0.0F;
    }
    if (variant == "color_compression_off" || variant == "color_compression_half") {
        auto color = profile["hue_saturation_response"];
        if (variant == "color_compression_off") color["saturation_boost"] = 1.0F;
        for (const char* key : {"red_orange_midtone_compression", "yellow_green_muting",
                                "cyan_blue_highlight_compression", "neon_compression", "highlight_desaturation"})
            color[key] = variant == "color_compression_off" ? 0.0F : color[key].as<float>() * 0.5F;
    }
    if (variant == "coupling_off") {
        auto coupling = profile["chroma_coupling"];
        for (const char* key : {"hi_compression", "sh_compression", "hi_hue_conv_str"}) coupling[key] = 0.0F;
    }
    if (variant == "superia_red_test")
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.18F;
    if (variant == "superia_chroma_test")
        profile["hue_saturation_response"]["red_orange_chroma_protection"] = 0.75F;
    if (variant == "superia_source_v2")
        profile["hue_saturation_response"]["red_source_chroma_protection"] = 0.75F;
    if (variant == "superia_source_v2_half")
        profile["hue_saturation_response"]["red_source_chroma_protection"] = 0.375F;
    if (variant == "superia_palette_v1" || variant == "superia_palette_grain") {
        auto color = profile["hue_saturation_response"];
        color["red_source_chroma_protection"] = 0.375F;
        color["yellow_green_muting"] = 0.12F;
        color["cyan_blue_highlight_compression"] = 0.24F;
        color["neon_compression"] = 0.62F;
        auto gains = profile["hue_chroma_gain"];
        gains["green"] = 0.11F;
        gains["cyan"] = 0.08F;
        gains["blue"] = 0.08F;
    }
    if (variant == "superia_print_v1" || variant == "superia_print_grain_v1") {
        profile["compression"]["strength"] = 0.90F;
        profile["compression"]["threshold"] = 0.32F;
        profile["grain"]["strength"] = 0.50F;
        profile["grain"]["size"] = 0.65F;
    }
    if (variant == "superia_red_balance_v1" || variant == "superia_red_balance_grain_v1" ||
        variant == "superia_grain_rich_v1" || variant == "superia_crossover_off" ||
        variant == "superia_crossover_candidate" || variant == "superia_crossover_color_test" || correlated) {
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.15F;
        profile["hue_saturation_response"]["red_source_chroma_protection"] = 0.375F;
        profile["density"]["strength"] = 0.42F;
        profile["compression"]["strength"] = 0.65F;
        profile["compression"]["crosstalk"] = 0.12F;
        profile["grain"]["strength"] = 0.50F;
        profile["grain"]["size"] = 0.65F;
    }
    if (variant == "superia_crossover_off" || variant == "superia_crossover_candidate" ||
        variant == "superia_crossover_color_test" || combined_grain) {
        auto crossover = profile["crossover"];
        const bool candidate = variant != "superia_crossover_off";
        crossover["shadow_cast_a"] = candidate ? -0.12F : 0.0F;
        crossover["shadow_cast_b"] = candidate ? -0.08F : 0.0F;
        crossover["highlight_cast_a"] = candidate ? 0.04F : 0.0F;
        crossover["highlight_cast_b"] = candidate ? 0.07F : 0.0F;
        crossover["exposure_sensitivity"] = candidate ? 0.65F : 0.0F;
    }
    if (variant == "superia_crossover_color_test") {
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.05F;
        profile["hue_saturation_response"]["yellow_green_muting"] = 0.05F;
    }
    if (variant == "superia_grain_rich_v1" || correlated) {
        profile["grain"]["strength"] = (variant == "superia_grain_correlated_soft_v1" || combined_grain) ? 0.50F : 0.75F;
        profile["grain"]["size"] = 0.85F;
    }
    if (correlated) {
#if defined(_WIN32)
        require(_putenv_s("DFEE_RESEARCH_CORRELATED_GRAIN", "1") == 0, "cannot select research grain");
#else
        require(setenv("DFEE_RESEARCH_CORRELATED_GRAIN", "1", 1) == 0, "cannot select research grain");
#endif
    }
    if (variant == "gold_character_v1" || gold_v2) {
        auto color = profile["hue_saturation_response"];
        color["red_orange_midtone_compression"] = 0.20F;
        color["yellow_green_muting"] = 0.12F;
        color["cyan_blue_highlight_compression"] = 0.26F;
        color["neon_compression"] = 0.55F;
        color["highlight_desaturation"] = 0.38F;
        profile["hue_chroma_gain"]["cyan"] = 0.06F;
        profile["hue_chroma_gain"]["blue"] = 0.04F;
        profile["compression"]["crosstalk"] = 0.16F;
    }
    if (gold_v2) {
        profile["crossover"]["highlight_cast_a"] = 0.08F;
        profile["crossover"]["highlight_cast_b"] = 0.12F;
    }
    if (variant == "gold_v2_no_highlight_desaturation")
        profile["hue_saturation_response"]["highlight_desaturation"] = 0.0F;
    if (variant == "gold_v2_blue_highlight_hold" || variant == "gold_v2_complete_trial")
        profile["hue_saturation_response"]["cyan_blue_highlight_compression"] = 0.0F;
    if (variant == "gold_v2_complete_trial") {
    }
    if (portra160_trial || portra160_control) {
        profile["grain"]["default_model"] = "correlated";
        profile["grain"]["strength"] = 0.22F;
        profile["grain"]["size"] = 0.42F;
        profile["halation"]["strength"] = 0.06F;
#if defined(_WIN32)
        require(_putenv_s("DFEE_RESEARCH_APP_GRAIN_MODEL", "1") == 0, "cannot select stock grain");
        require(_putenv_s("DFEE_RESEARCH_APP_BLOOM_DEFAULT", "1") == 0, "cannot select stock bloom");
#else
        require(setenv("DFEE_RESEARCH_APP_GRAIN_MODEL", "1", 1) == 0, "cannot select stock grain");
        require(setenv("DFEE_RESEARCH_APP_BLOOM_DEFAULT", "1", 1) == 0, "cannot select stock bloom");
#endif
    }
    if (variant == "gold_v2_no_crossover") {
        for (const char* key : {"shadow_cast_a", "shadow_cast_b", "highlight_cast_a", "highlight_cast_b"})
            profile["crossover"][key] = 0.0F;
    }
    if (variant == "portra800_color_trial_v1" || variant == "portra800_crossover_trial_v1" ||
        portra_finish) {
        auto color = profile["hue_saturation_response"];
        color["red_orange_midtone_compression"] = 0.20F;
        color["yellow_green_muting"] = 0.14F;
        color["highlight_desaturation"] = 0.46F;
        profile["compression"]["crosstalk"] = 0.18F;
    }
    if (variant == "portra800_crossover_trial_v1" || portra_finish) {
        profile["crossover"]["highlight_cast_a"] = 0.04F;
        profile["crossover"]["highlight_cast_b"] = 0.06F;
    }
    if (portra160_trial) {
        profile["hue_saturation_response"]["red_orange_midtone_compression"] = 0.22F;
        profile["hue_saturation_response"]["yellow_green_muting"] = 0.18F;
        profile["hue_saturation_response"]["highlight_desaturation"] = 0.48F;
        profile["compression"]["crosstalk"] = 0.18F;
        profile["crossover"]["highlight_cast_a"] = 0.04F;
        profile["crossover"]["highlight_cast_b"] = 0.06F;
        profile["grain"]["default_model"] = "correlated";
        profile["grain"]["strength"] = 0.14F;
        profile["grain"]["size"] = 0.35F;
#if defined(_WIN32)
        require(_putenv_s("DFEE_RESEARCH_APP_GRAIN_MODEL", "1") == 0, "cannot select stock grain");
        if (portra160_bloom) require(_putenv_s("DFEE_RESEARCH_LIGHT_MODE", "bloom") == 0, "cannot select bloom");
#else
        require(setenv("DFEE_RESEARCH_APP_GRAIN_MODEL", "1", 1) == 0, "cannot select stock grain");
        if (portra160_bloom) require(setenv("DFEE_RESEARCH_LIGHT_MODE", "bloom", 1) == 0, "cannot select bloom");
#endif
    }
    if (portra_finish) {
        profile["grain"]["default_model"] = "correlated";
        profile["grain"]["strength"] = variant == "portra800_finish_trial_v2" || portra_halo_trial || portra_halo_legacy ? 0.20F : 0.30F;
        profile["grain"]["size"] = 0.48F;
        profile["halation"]["strength"] = 0.10F;
        if (portra_halo_legacy) profile["halation"]["strength"] = 0.50F;
        if (portra_halo_trial) {
            profile["halation"]["strength"] = portra_halo_gated ? 0.40F : 0.22F;
            profile["halation"]["threshold"] = portra_halo_gated ? 0.75F : 0.68F;
            profile["halation"]["scene_response"] = 1;
            profile["halation"]["reference_v2"] = portra_halo_gated ? 0 : 1;
            profile["halation"]["exposure_gain"] = 1.5F;
        }
        if (portra_halo_red) {
            profile["halation"]["strength"] = 0.55F;
            profile["halation"]["core_weight"] = 0.70F;
            profile["halation"]["fringe_weight"] = 1.40F;
            profile["halation"]["warm_core"] = std::vector<float>{1.0F, 0.18F, 0.03F};
            profile["halation"]["red_fringe"] = std::vector<float>{1.0F, 0.03F, 0.0F};
        }
#if defined(_WIN32)
        require(_putenv_s("DFEE_RESEARCH_APP_GRAIN_MODEL", "1") == 0, "cannot select stock grain");
        if (portra_halo_early) require(_putenv_s("DFEE_RESEARCH_HALATION_EARLY", "1") == 0, "cannot select early halation");
        if (variant != "portra800_finish_trial_v1" && variant != "portra800_finish_trial_v2")
            require(_putenv_s("DFEE_RESEARCH_LIGHT_MODE", variant == "portra800_grain_trial_v1" || variant == "portra800_halo_scene_off" || variant == "portra800_halo_gated_off" || variant == "portra800_halo_red_off" ? "none" :
                variant == "portra800_halo_scene_trial" || variant == "portra800_halo_gated_trial" || variant == "portra800_halo_red_trial" || portra_halo_early || portra_halo_audit || portra_halo_legacy ? "halation" :
                variant == "portra800_halation_trial_v1" ? "halation" : "bloom") == 0, "cannot select light mode");
#else
        require(setenv("DFEE_RESEARCH_APP_GRAIN_MODEL", "1", 1) == 0, "cannot select stock grain");
        if (portra_halo_early) require(setenv("DFEE_RESEARCH_HALATION_EARLY", "1", 1) == 0, "cannot select early halation");
        if (variant != "portra800_finish_trial_v1" && variant != "portra800_finish_trial_v2")
            require(setenv("DFEE_RESEARCH_LIGHT_MODE", variant == "portra800_grain_trial_v1" || variant == "portra800_halo_scene_off" || variant == "portra800_halo_gated_off" || variant == "portra800_halo_red_off" ? "none" :
                variant == "portra800_halo_scene_trial" || variant == "portra800_halo_gated_trial" || variant == "portra800_halo_red_trial" || portra_halo_early || portra_halo_audit || portra_halo_legacy ? "halation" :
                variant == "portra800_halation_trial_v1" ? "halation" : "bloom", 1) == 0, "cannot select light mode");
#endif
    }
    std::ofstream stream(scratch / "profiles" / "stocks" / (stock + ".yaml"));
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream << profile;
    stream.close();
    stage_compare(scratch, raw, output / "stages", stock, 100.0F, true, film_ev,
                  variant == "superia_palette_grain" || variant == "superia_print_grain_v1" ||
                  variant == "superia_red_balance_grain_v1" || variant == "superia_grain_rich_v1" || variant == "800t_look_texture_v1" || variant == "800t_look_grain_v1" || cinestill_final ||
                  correlated || variant == "gold_v2_complete_trial" || portra_finish || (portra160_trial && !portra160_clean && !portra160_bloom) || portra160_control, variant == "800t_look_texture_v1" || cinestill_final || variant == "gold_v2_complete_trial" || portra_finish || (portra160_trial && !portra160_clean && !portra160_grain) || portra160_control, variant == "800t_look_v2" || cinestill_hue || cinestill_cool,
                  variant == "800t_cool_mild" ? 0.012F : variant == "800t_cool_strong" ? 0.03F : 0.0F,
                  cinestill_reference);
}

void decode_comparison(const fs::path& raw, const fs::path& output) {
    require(fs::create_directory(output), "decode comparison output must be new");
    dfee::NativeRawDecodeRequest request;
    request.filename = raw.string();
    request.draft_mode = true;
    auto draft = dfee::decode_raw_image_from_file(request);
    require(draft.ok, "draft decode failed: " + draft.error.detail);
    request.draft_mode = false;
    auto full = dfee::decode_raw_image_from_file(request);
    require(full.ok, "full decode failed: " + full.error.detail);
    auto& a = draft.decoded.rgb_linear;
    auto& b = full.decoded.rgb_linear;
    const double scale = std::min(1.0, 1024.0 / std::max(a.width, a.height));
    const cv::Size size(std::max(1, static_cast<int>(std::lround(a.width * scale))),
                        std::max(1, static_cast<int>(std::lround(a.height * scale))));
    cv::Mat am(a.height, a.width, CV_32FC3, a.pixels.data());
    cv::Mat bm(b.height, b.width, CV_32FC3, b.pixels.data());
    cv::Mat ap, bp, diff;
    cv::resize(am, ap, size, 0, 0, cv::INTER_AREA);
    cv::resize(bm, bp, size, 0, 0, cv::INTER_AREA);
    cv::absdiff(ap, bp, diff);
    const auto signed_mean = cv::mean(ap - bp);
    const auto absolute_mean = cv::mean(diff);
    std::array<double, 3> channel_max{};
    std::array<std::size_t, 3> near_ceiling{};
    std::size_t all_near_ceiling = 0;
    for (std::size_t i = 0; i < b.pixel_count(); ++i) {
        bool all = true;
        for (int c = 0; c < 3; ++c) {
            const float value = b.pixels[i * 3 + c];
            channel_max[c] = std::max(channel_max[c], static_cast<double>(value));
            near_ceiling[c] += value >= 0.99F;
            all = all && value >= 0.99F;
        }
        all_near_ceiling += all;
    }
    Json report{{"schema", "dfee.draft-full-decode-comparison.v1"},
        {"input_kind", draft.decoded.metadata.input_kind},
        {"draft_size", {a.width, a.height}}, {"full_size", {b.width, b.height}},
        {"comparison_size", {size.width, size.height}},
        {"linear_rgb_signed_mean", {signed_mean[0], signed_mean[1], signed_mean[2]}},
        {"linear_rgb_absolute_mean", {absolute_mean[0], absolute_mean[1], absolute_mean[2]}}};
    report["full_developed_rgb"] = {{"channel_max", channel_max},
        {"channel_at_least_0_99_count", near_ceiling}, {"all_channels_at_least_0_99_count", all_near_ceiling},
        {"pixel_count", b.pixel_count()}, {"note", "Developed working RGB ceiling, not a sensor saturation measurement"}};
    std::ofstream stream(output / "report.json");
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream << report.dump(2);
    std::cout << report.dump(2) << std::endl;
}

void portra_halo_parity(const fs::path& root, const fs::path& raw, const fs::path& output) {
    require(fs::is_regular_file(raw), "RAW source must exist");
    require(fs::create_directory(output), "parity output must be new");
    dfee::EngineSession session(root);
    for (const auto& [label, strength] : std::array<std::pair<const char*, float>, 2>{{{"off", 0.0F}, {"on", 100.0F}}}) {
        dfee::NativeExportRequest request;
        request.filename = raw.string();
        request.stock = "portra_800";
        request.effect_pipeline_version = "filmic_v4";
        request.scene_analysis_version = 2;
        request.grain_strength = 0;
        request.halation_strength = strength;
        request.bloom = 0;
        request.export_format = "jpeg";
        request.jpeg_quality = 95;
        request.embed_metadata = false;
        request.write_report = false;
        request.output_path = output / (std::string("export-") + label + ".jpg");
        const auto exported = session.export_image(request);
        require(exported.ok, ("export failed: " + exported.error.code + " " + exported.error.detail).c_str());
        dfee::NativeLookProxyRequest preview;
        preview.look = request;
        preview.max_edge = 1024;
        preview.include_grain = false;
        preview.use_draft_source = false;
        const auto rendered = session.render_look_proxy(preview);
        require(rendered.ok, ("preview failed: " + rendered.error.detail).c_str());
        cv::Mat rgb(rendered.height, rendered.width, CV_8UC3, const_cast<std::uint8_t*>(rendered.rgb8.data()));
        cv::Mat bgr;
        cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
        require(cv::imwrite((output / (std::string("preview-") + label + ".png")).string(), bgr), "cannot save preview");
        std::cout << "parity " << label << " complete" << std::endl;
    }
}

void profile_export_check(const fs::path& root, const fs::path& raw, const fs::path& output,
                          const std::string& stock, bool auto_grain = false, float film_ev = 0.0F) {
    require(fs::is_regular_file(raw), "RAW source must exist");
    require(fs::create_directory(output), "export output must be new");
    dfee::EngineSession session(root);
    const auto selected = session.select_file({raw.string()});
    require(selected.ok, "cannot select export input");
    dfee::NativeExportRequest request;
    request.filename = raw.string();
    request.stock = stock;
    request.effect_pipeline_version = "filmic_v4";
    request.scene_analysis_version = 2;
    if (const char* character = std::getenv("DFEE_RESEARCH_CHARACTER_EDIT"))
        request.film_character_edit = character;
    require(std::isfinite(film_ev) && film_ev >= -4.0F && film_ev <= 4.0F, "film exposure must be between -4 and 4 EV");
    request.film_exposure_ev = film_ev;
    if (!auto_grain) request.grain_strength = 0;
    request.halation_strength = 0;
    request.bloom = 0;
    request.export_format = "jpeg";
    request.jpeg_quality = 95;
    request.embed_metadata = false;
    request.write_report = false;
    request.output_path = output / "export.jpg";
    const auto exported = session.export_image(request);
    require(exported.ok, ("export failed: " + exported.error.code + " " + exported.error.detail).c_str());
    dfee::NativeLookProxyRequest preview;
    preview.look = request;
    preview.max_edge = 1024;
    preview.include_grain = auto_grain;
    preview.use_draft_source = false;
    const auto rendered = session.render_look_proxy(preview);
    require(rendered.ok, ("preview failed: " + rendered.error.detail).c_str());
    cv::Mat rgb(rendered.height, rendered.width, CV_8UC3, const_cast<std::uint8_t*>(rendered.rgb8.data()));
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    require(cv::imwrite((output / "preview.png").string(), bgr), "cannot save preview");
    std::cout << "export and preview complete" << std::endl;
}

void analysis_compare(const fs::path& root, const fs::path& raw, const fs::path& output,
                      const std::string& stock) {
    require(fs::is_regular_file(raw), "RAW source must exist");
    require(fs::create_directory(output), "analysis comparison output must be new");
    dfee::EngineSession session(root);
    dfee::NativeLookProxyRequest request;
    request.look.filename = raw.string();
    request.look.stock = stock;
    request.look.effect_pipeline_version = "filmic_v4";
    request.look.grain_strength = 0;
    request.look.halation_strength = 0;
    request.look.bloom = 0;
    request.max_edge = 1024;
    request.use_draft_source = true;
    Json report{{"schema", "dfee.analysis-compare.v1"}, {"status", "running"},
        {"input", raw.string()}, {"stock", stock}, {"renders", Json::array()}};
    try {
        for (int mode : {1, 2, 3}) for (int crossover : {0, 100}) {
            const int version = mode == 3 ? 1 : mode;
            request.look.scene_analysis_version = version;
            request.look.adaptive = mode != 3;
            request.look.crossover = static_cast<float>(crossover);
            const auto result = session.render_look_proxy(request);
            require(result.ok, ("analysis comparison: " + result.error.detail).c_str());
            cv::Mat rgb(result.height, result.width, CV_8UC3,
                const_cast<std::uint8_t*>(result.rgb8.data()));
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            const auto name = "v" + std::to_string(version) + (mode == 3 ? "-adaptive-off" : "")
                + "-crossover-" + std::to_string(crossover) + ".png";
            require(cv::imwrite((output / name).string(), bgr), "cannot save analysis comparison");
            report["renders"].push_back({{"filename", name}, {"analysis_version", version},
                {"crossover", crossover}, {"adaptive", request.look.adaptive},
                {"width", result.width}, {"height", result.height}});
            std::cout << "analysis comparison " << name << std::endl;
        }
        report["status"] = "complete";
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        std::ofstream(output / "report.json") << report.dump(2) << '\n';
        throw;
    }
    std::ofstream(output / "report.json") << report.dump(2) << '\n';
}

// Regrain an existing grain-off export to isolate control response from tone/RAW
// development. These are diagnostic crops, not full-pipeline export parity tests.
void control_sweep(const fs::path& root, const fs::path& input, const fs::path& output) {
    require(fs::create_directory(output), "control sweep output must be new");
    Json report{{"schema", "dfee.grain-controls.v1"}, {"status", "running"},
        {"control_response", DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT ? "tex01f_anchored_v1" : "legacy"},
        {"input", fs::absolute(input).string()}, {"seed", 918273},
        {"scope", "post-export regrain; source-coordinate crops and projected detail"},
        {"probes", Json::array()}};
    try {
        auto off = cv::imread(input.string(), cv::IMREAD_UNCHANGED);
        require(off.type() == CV_16UC3 && off.cols >= 1200 && off.rows >= 1200,
                "control sweep needs a large 16-bit grain-off TIFF");
        const int width = off.cols, height = off.rows;
        const cv::Rect roi(width / 2 - 300, height / 4, 600, 600);
        const auto crop = decode_crop(off(roi));
        save_image(output / "crop_off.png", crop);
        cv::Mat detail_bgr;
        const double scale = 2048.0 / std::max(width, height);
        cv::resize(off, detail_bgr, cv::Size(std::lround(width * scale), std::lround(height * scale)),
                   0, 0, cv::INTER_AREA);
        const auto detail = decode_crop(detail_bgr);
        off.release();
        detail_bgr.release();
        save_image(output / "detail_off.png", detail);
        const std::array<Probe, 13> sweep{{
            {"default", .34F, .48F, .5F},
            {"strength_060", .6F, 1, .5F}, {"strength_100", 1, 1, .5F},
            {"strength_150", 1.5F, 1, .5F}, {"strength_200", 2, 1, .5F},
            {"size_048", .6F, .48F, .5F}, {"size_060", .6F, .6F, .5F},
            {"size_100", .6F, 1, .5F}, {"size_150", .6F, 1.5F, .5F},
            {"size_200", .6F, 2, .5F},
            {"roughness_000", .6F, 1, 0}, {"roughness_100", .6F, 1, 1},
            {"maximum", 2, 2, 1},
        }};
        const dfee::FilmRenderer renderer;
        for (const auto& probe : sweep) {
            auto effects = authored_grain(root);
            effects.grain_strength = probe.strength;
            effects.grain_size = probe.size;
            effects.grain_roughness = probe.roughness;
            const auto start = Clock::now();
            const auto field = renderer.prepare_filmic_grain_field(width, height,
                {dfee::GrainIdentityPolicy::Legacy, 918273, 0}, effects);
            cv::Mat noise(512, 512, CV_32F);
            double fourth = 0;
            for (int y = 0; y < 512; ++y)
                for (int x = 0; x < 512; ++x) {
                    const float n = field.sample(roi.x + x, roi.y + y)[1];
                    noise.at<float>(y, x) = n;
                    fourth += double(n) * n * n * n;
                }
            Json row{{"name", probe.name}, {"strength", probe.strength},
                {"size", probe.size}, {"roughness", probe.roughness},
                {"field", structure(noise)}, {"field_fourth_moment", fourth / noise.total()},
                {"storage_bytes", field.info().unique_storage_bytes}};
            row["tones"] = Json::array();
            for (const float tone : {.02F, .18F, .6F}) {
                dfee::Image flat(512, 512, 3);
                std::fill(flat.pixels.begin(), flat.pixels.end(), tone);
                const auto rendered = renderer.apply_filmic_grain_region(flat, field, roi.x, roi.y, effects);
                cv::Mat residual(512, 512, CV_32F);
                for (int y = 0; y < 512; ++y)
                    for (int x = 0; x < 512; ++x)
                        residual.at<float>(y, x) = rendered.at(x, y, 1) - tone;
                row["tones"].push_back({{"linear_tone", tone}, {"residual", structure(residual)}});
            }
            save_image(output / (std::string("crop_") + probe.name + ".png"),
                renderer.apply_filmic_grain_region(crop, field, roi.x, roi.y, effects));
            const auto view = renderer.project_filmic_grain_field(field, detail.width, detail.height);
            save_image(output / (std::string("detail_") + probe.name + ".png"),
                renderer.apply_filmic_grain_region(detail, view, 0, 0, effects));
            row["seconds"] = std::chrono::duration<double>(Clock::now() - start).count();
            report["probes"].push_back(row);
            save_report(output, report);
            std::cout << "control sweep complete " << probe.name << std::endl;
        }
        report["status"] = "complete";
        save_report(output, report);
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save_report(output, report);
        throw;
    }
}

void control_renders(const fs::path& root, const fs::path& raw, const fs::path& output,
                     const std::string& only = "all") {
    require(fs::is_regular_file(raw), "RAW source must exist");
    require(only == "all" || only == "off" || only == "default" || only == "middle" || only == "maximum",
        "control render setting must be all/off/default/middle/maximum");
    require(fs::create_directory(output), "control renders output must be new");
    Json report{{"schema", "dfee.grain-control-renders.v1"}, {"status", "running"},
        {"control_response", DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT ? "tex01f_anchored_v1" : "legacy"},
        {"input", fs::absolute(raw).string()}, {"renders", Json::array()}};
    try {
        const std::array<Probe, 4> settings{{
            {"off", 0, -1, -1}, {"default", -1, -1, -1},
            {"middle", 1, 1, .5F}, {"maximum", 2, 2, 1},
        }};
        for (const auto& setting : settings) {
            if (only != "all" && only != setting.name) continue;
            if (only == "all" && std::string(setting.name) == "off") continue;
            // Isolate offline cases: don't let retained full-decode/session
            // caches consume the next case's export memory headroom.
            dfee::EngineSession session(root);
            const auto selected = session.select_file({raw.string()});
            require(selected.ok, "select RAW: " + selected.error.detail);
            report["input_kind"] = selected.metadata.input_kind;
            dfee::NativeExportRequest request;
            request.filename = raw.string();
            request.stock = "portra_800";
            request.effect_pipeline_version = "filmic_v4";
            request.scene_analysis_version = 2;
            request.export_format = "tiff";
            request.embed_metadata = false;
            request.write_report = false;
            request.output_path = output / (std::string("raw_") + setting.name + ".tif");
            request.grain_strength = setting.strength;
            request.grain_size = setting.size;
            request.grain_roughness = setting.roughness;
            if (setting.strength >= 0) request.grain = "Custom";
            std::cout << "control export start " << setting.name << std::endl;
            const auto start = Clock::now();
            const auto exported = session.export_image(request);
            require(exported.ok, "control export: " + exported.error.code + " " + exported.error.detail);
            dfee::NativeLookProxyRequest preview;
            preview.look = request;
            preview.max_edge = 2048;
            preview.include_grain = true;
            preview.use_draft_source = true;
            const auto detail = session.render_look_proxy(preview);
            require(detail.ok, "control detail: " + detail.error.detail);
            cv::Mat rgb(detail.height, detail.width, CV_8UC3,
                const_cast<std::uint8_t*>(detail.rgb8.data()));
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            require(cv::imwrite((output / (std::string("detail_") + setting.name + ".png")).string(), bgr),
                "cannot save control detail");
            report["renders"].push_back({{"name", setting.name},
                {"seconds", std::chrono::duration<double>(Clock::now() - start).count()},
                {"detail_width", detail.width}, {"detail_height", detail.height}});
            save_report(output, report);
            std::cout << "control export complete " << setting.name << std::endl;
        }
        report["status"] = "complete";
        save_report(output, report);
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save_report(output, report);
        throw;
    }
}

const std::array<Probe, 8> probes{{
    {"base", 0.3F, 1.0F, 0.5F},
    {"strength_015", 0.15F, 1.0F, 0.5F},
    {"strength_060", 0.6F, 1.0F, 0.5F},
    {"size_048", 0.3F, 0.48F, 0.5F},
    {"size_150", 0.3F, 1.5F, 0.5F},
    {"roughness_000", 0.3F, 1.0F, 0.0F},
    {"roughness_100", 0.3F, 1.0F, 1.0F},
    {"authored_default", 0.34F, 0.48F, 0.5F},
}};

void self_test() {
    cv::Mat noise(256, 256, CV_32F);
    cv::RNG rng(918273);
    rng.fill(noise, cv::RNG::NORMAL, 0.0, 1.0);
    const auto white = structure(noise);
    require(std::abs(white.at("correlation_lag_1").get<double>()) < 0.03, "white-noise correlation");
    cv::Mat blurred;
    cv::GaussianBlur(noise, blurred, cv::Size(), 4.0);
    require(structure(blurred).at("blur_sigma_4_variance_ratio").get<double>() >
            white.at("blur_sigma_4_variance_ratio").get<double>(), "broadness metric ordering");
    require(structure(cv::Mat::zeros(256, 256, CV_32F)).at("blur_sigma_4_variance_ratio") == 0.0,
            "constant patches must not produce NaN");
    for (float value : {0.0F, 0.001F, 0.02F, 0.18F, 0.75F, 1.0F})
        require(std::abs(decode_srgb(encode_srgb(value)) - value) < 1e-6F, "sRGB roundtrip");
    auto effects = dfee::MaterialEffectsPlan();
    effects.grain_strength = 0.3F;
    effects.grain_size = 1.0F;
    const dfee::FilmRenderer renderer;
    const auto field = renderer.prepare_filmic_grain_field(256, 256,
        {dfee::GrainIdentityPolicy::Legacy, 918273, 0}, effects);
    dfee::Image image(128, 128, 3);
    std::fill(image.pixels.begin(), image.pixels.end(), 0.18F);
    const auto output = renderer.apply_filmic_grain_region(image, field, 32, 32, effects);
    require(output.pixels == renderer.apply_filmic_grain_region(image, field, 32, 32, effects).pixels,
            "fixed-seed application must repeat exactly");
    effects.grain_strength = 0.0F;
    require(image.pixels == renderer.apply_filmic_grain_region(image, field, 32, 32, effects).pixels,
            "grain off must be exact");
    std::cout << "grain structure self-test passed\n";
}

void run(const fs::path& root, const fs::path& raw, const fs::path& output, bool exports_only) {
    require(fs::is_regular_file(raw), "RAW source does not exist");
    const auto authored = authored_grain(root);
    require(fs::create_directory(output), "output must be a NEW directory");
    Json report{{"schema", "dfee.grain-structure.v1"}, {"status", "running"},
        {"grain_model", DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT ? "tex01f_anchored_v1" : "legacy_field"},
        {"exports_only", exports_only},
        {"raw", fs::absolute(raw).string()}, {"opencv_threads", cv::getNumThreads()},
        {"pipeline", "filmic_v4"}, {"scene_analysis_version", 2},
        {"exports", Json::array()}, {"probes", Json::array()},
        {"limitations", {"No shipping renderer change or physical calibration.",
            "Shipping exports keep legacy reseeding; only isolated probes fix the seed.",
            "Portrait probes regrain the final grain-off export, not the original grain stage.",
            "Blurred variance ratios describe spatial broadness, not a calibrated film metric.",
            "Timings are observations, not a comparative performance qualification."}}};
    try {
        save_report(output, report);
        {
            dfee::EngineSession session(root);
            const auto selected = session.select_file({raw.string()});
            require(selected.ok, "select: " + selected.error.code + " " + selected.error.detail);
            report["input_kind"] = selected.metadata.input_kind;
            report["developer_profile"] = selected.metadata.developer_profile;
            require(selected.metadata.input_kind == "raw" || selected.metadata.input_kind == "developed_raw",
                    "expected a RAW source, not an imported rendered image");
            dfee::NativePreviewRenderRequest preview;
            preview.filename = raw.string();
            preview.stock = "portra_800";
            preview.effect_pipeline_version = "filmic_v4";
            preview.scene_analysis_version = 2;
            const auto automatic = session.resolve_auto_grain(preview);
            require(automatic.ok, "auto grain: " + automatic.error.detail);
            report["resolved_auto_controls"] = {{"strength", automatic.grain_strength},
                {"size", automatic.grain_size}, {"roughness", automatic.grain_roughness}};
            for (const auto& name : {"off", "default", "size_100", "size_150"}) {
                dfee::NativeExportRequest request;
                static_cast<dfee::NativePreviewRenderRequest&>(request) = preview;
                request.export_format = "tiff";
                request.embed_metadata = false;
                request.write_report = false;
                request.output_path = fs::absolute(output / (std::string("raw_") + name + ".tif"));
                if (std::string(name) == "off") request.grain = "Off";
                else if (std::string(name) != "default") {
                    request.grain = "Custom";
                    request.grain_strength = 0.3F;
                    request.grain_size = std::string(name) == "size_100" ? 1.0F : 1.5F;
                    request.grain_roughness = 0.5F;
                }
                std::cout << "export start " << name << std::endl;
                const auto start = Clock::now();
                const auto exported = session.export_image(request);
                require(exported.ok, "export " + std::string(name) + ": " + exported.error.code + " " + exported.error.detail);
                Json timings = Json::array();
                for (const auto& timing : exported.engine.timings)
                    timings.push_back({{"stage", timing.stage}, {"milliseconds", timing.milliseconds}});
                report["exports"].push_back({{"name", name}, {"path", exported.output_path.string()},
                    {"seconds", std::chrono::duration<double>(Clock::now() - start).count()}, {"timings", timings}});
                const auto rendered_preview = session.render_preview(request);
                require(rendered_preview.ok, "preview " + std::string(name) + ": " + rendered_preview.error.detail);
                const auto preview_name = std::string("preview_") + name + ".jpg";
                std::ofstream preview_file(output / preview_name, std::ios::binary);
                preview_file.exceptions(std::ios::failbit | std::ios::badbit);
                preview_file.write(reinterpret_cast<const char*>(rendered_preview.jpeg_bytes.data()),
                    static_cast<std::streamsize>(rendered_preview.jpeg_bytes.size()));
                report["exports"].back()["preview"] = preview_name;
                Json preview_timings = Json::array();
                for (const auto& timing : rendered_preview.engine.timings)
                    preview_timings.push_back({{"stage", timing.stage}, {"milliseconds", timing.milliseconds}});
                report["exports"].back()["preview_timings"] = preview_timings;
                const auto warm_preview = session.render_preview(request);
                require(warm_preview.ok && warm_preview.jpeg_bytes == rendered_preview.jpeg_bytes,
                    "warm preview must reproduce identical pixels");
                Json warm_timings = Json::array();
                for (const auto& timing : warm_preview.engine.timings)
                    warm_timings.push_back({{"stage", timing.stage}, {"milliseconds", timing.milliseconds}});
                report["exports"].back()["warm_preview_timings"] = warm_timings;
                save_report(output, report);
                std::cout << "export complete " << name << std::endl;
            }
        }

        if (exports_only) {
            report["status"] = "complete";
            save_report(output, report);
            return;
        }

        // Only small ROIs survive loading. No additional full-frame float buffers.
        auto off = cv::imread((output / "raw_off.tif").string(), cv::IMREAD_UNCHANGED);
        require(off.type() == CV_16UC3 && off.cols == 4320 && off.rows == 6480,
                "portrait assay expects a 4320x6480 16-bit export; do not silently change ROI locations");
        const std::array<std::pair<const char*, cv::Rect>, 3> regions{{
            {"forehead", {1850, 700, 600, 600}}, {"background", {3400, 1100, 600, 600}},
            {"cheek", {2100, 1700, 600, 600}},
        }};
        std::vector<dfee::Image> crops;
        for (const auto& [name, rect] : regions) {
            crops.push_back(decode_crop(off(rect)));
            save_image(output / (std::string("probe_off_") + name + ".png"), crops.back());
        }
        const int full_width = off.cols, full_height = off.rows;
        off.release();
        report["probe_authored_parameters"] = {{"chroma", authored.grain_chroma_strength},
            {"pgi", authored.grain_target_pgi}, {"layer_correlation", authored.grain_layer_correlation},
            {"shadow_response", authored.grain_shadow_response}, {"midtone_response", authored.grain_midtone_response},
            {"highlight_response", authored.grain_highlight_response}, {"peak_zone", authored.grain_peak_zone}};
        const dfee::FilmRenderer renderer;
        for (std::uint32_t seed : {918273U, 184275U, 722119U}) {
            cv::Mat base_noise;
            for (const auto& probe : probes) {
                auto effects = authored;
                effects.grain_strength = probe.strength;
                effects.grain_size = probe.size;
                effects.grain_roughness = probe.roughness;
                const auto start = Clock::now();
                const auto field = renderer.prepare_filmic_grain_field(full_width, full_height,
                    {dfee::GrainIdentityPolicy::Legacy, seed, 0}, effects);
                cv::Mat noise(512, 512, CV_32F);
                for (int y = 0; y < noise.rows; ++y)
                    for (int x = 0; x < noise.cols; ++x)
                        noise.at<float>(y, x) = field.sample(3400 + x, 1100 + y)[1];
                auto measurement = structure(noise);
                measurement["name"] = probe.name;
                measurement["seed"] = seed;
                measurement["strength"] = probe.strength;
                measurement["size"] = probe.size;
                measurement["roughness"] = probe.roughness;
                measurement["field_storage_bytes"] = field.info().unique_storage_bytes;
                if (std::string(probe.name) == "base") base_noise = noise.clone();
                if (std::string(probe.name).starts_with("strength_"))
                    require(cv::norm(base_noise, noise, cv::NORM_INF) == 0.0,
                            "strength-only change unexpectedly altered the fixed-seed field");
                dfee::Image flat(512, 512, 3);
                std::fill(flat.pixels.begin(), flat.pixels.end(), 0.18F);
                const auto flat_rendered = renderer.apply_filmic_grain_region(flat, field, 3400, 1100, effects);
                cv::Mat residual(512, 512, CV_32F);
                for (int y = 0; y < 512; ++y)
                    for (int x = 0; x < 512; ++x)
                        residual.at<float>(y, x) = 0.2126F * flat_rendered.at(x, y, 0) +
                            0.7152F * flat_rendered.at(x, y, 1) + 0.0722F * flat_rendered.at(x, y, 2) - 0.18F;
                measurement["flat_linear_luma_residual"] = structure(residual);
                if (seed == 918273U) {
                    for (std::size_t i = 0; i < regions.size(); ++i) {
                        const auto& [name, rect] = regions[i];
                        const auto rendered = renderer.apply_filmic_grain_region(crops[i], field, rect.x, rect.y, effects);
                        save_image(output / (std::string("probe_") + probe.name + "_" + name + ".png"), rendered);
                    }
                    save_image(output / (std::string("flat_") + probe.name + ".png"),
                        flat_rendered);
                }
                measurement["seconds"] = std::chrono::duration<double>(Clock::now() - start).count();
                report["probes"].push_back(measurement);
                save_report(output, report);
                std::cout << "probe complete " << seed << ' ' << probe.name << std::endl;
            }
        }
        report["status"] = "complete";
        save_report(output, report);
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save_report(output, report);
        throw;
    }
}
}  // namespace

int main(int argc, char** argv) {
    try {
        cv::setNumThreads(1);
        if (argc == 2 && std::string(argv[1]) == "--self-test") self_test();
        else if (argc == 3 && std::string(argv[1]) == "--dng-profile-audit") {
            for (bool relaxed : {false, true}) {
                auto raw = std::make_unique<LibRaw>();
                if (relaxed) raw->imgdata.rawparams.options |= LIBRAW_RAWOPTIONS_DONT_CHECK_DNG_ILLUMINANT;
                const int result = raw->open_file(argv[2]);
                require(result == LIBRAW_SUCCESS, "DNG profile audit open failed");
                const auto& c = raw->imgdata.color;
                std::cout << "relaxed=" << relaxed << " libraw=" << LibRaw::version()
                          << " dng=" << raw->imgdata.idata.dng_version;
                for (const auto& p : c.dng_color)
                    std::cout << " parsed=" << p.parsedfields << " illuminant=" << p.illuminant
                              << " matrix00=" << p.colormatrix[0][0];
                std::cout << " cam_xyz00=" << c.cam_xyz[0][0] << '\n';
            }
        }
        else if ((argc == 6 || argc == 7 || argc == 8) && std::string(argv[1]) == "--character-probe-preview")
            // Optional: print stock id, then "auto" (default) or "noauto" for print timing.
            character_probe_preview(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5],
                                    argc >= 7 ? argv[6] : "none", argc < 8 || std::string(argv[7]) != "noauto");
        else if (argc == 3 && std::string(argv[1]) == "--color-boundary-audit") color_boundary_audit(fs::absolute(argv[2]));
        else if (argc == 3 && std::string(argv[1]) == "--exposure-path-audit") exposure_path_audit(fs::absolute(argv[2]));
        else if (argc == 4 && std::string(argv[1]) == "--decode-comparison")
            decode_comparison(fs::absolute(argv[2]), fs::absolute(argv[3]));
        else if (argc == 5 && std::string(argv[1]) == "--portra-halo-parity")
            portra_halo_parity(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]));
        else if (argc == 6 && std::string(argv[1]) == "--profile-export-check")
            profile_export_check(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5]);
        else if (argc == 6 && std::string(argv[1]) == "--profile-export-check-grain")
            profile_export_check(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5], true);
        else if (argc == 7 && std::string(argv[1]) == "--profile-export-check-exposure")
            profile_export_check(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5], false, std::stof(argv[6]));
        else if (argc == 6 && std::string(argv[1]) == "--profile-export-check-correlated") {
#if defined(_WIN32)
            require(_putenv_s("DFEE_RESEARCH_CORRELATED_GRAIN", "1") == 0, "cannot select research grain");
#else
            require(setenv("DFEE_RESEARCH_CORRELATED_GRAIN", "1", 1) == 0, "cannot select research grain");
#endif
            profile_export_check(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5], true);
        }
        else if ((argc == 7 || argc == 8) && std::string(argv[1]) == "--profile-isolate")
            profile_isolate(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5], argv[6],
                            argc == 8 ? std::stof(argv[7]) : 0.0F);
        else if (argc == 6 && std::string(argv[1]) == "--app-profile-check")
            stage_compare(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5],
                100.0F, true, 0.0F, true, true);
        else if ((argc == 6 || argc == 7) && std::string(argv[1]) == "--stage-compare")
            stage_compare(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5],
                          argc == 7 ? std::stof(argv[6]) : 100.0F);
        else if (argc == 6 && std::string(argv[1]) == "--analysis-compare")
            analysis_compare(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), argv[5]);
        else if (argc == 5 && std::string(argv[1]) == "--control-sweep")
            control_sweep(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]));
        else if ((argc == 5 || argc == 6) && std::string(argv[1]) == "--control-renders")
            control_renders(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]),
                argc == 6 ? argv[5] : "all");
        else if (argc == 3 && std::string(argv[1]) == "--projection-audit") projection_audit(fs::absolute(argv[2]));
        else if ((argc == 3 || argc == 4) && std::string(argv[1]) == "--check-source-extent") {
            dfee::NativeRawDecodeRequest request;
            request.filename = fs::absolute(argv[2]).string();
            if (argc == 4) request.raw_developer = argv[3];
            request.draft_mode = true;
            const auto draft = dfee::decode_raw_image_from_file(request);
            require(draft.ok, "draft extent decode failed: " + draft.error.detail);
            const int source_width = draft.decoded.source_width;
            const int source_height = draft.decoded.source_height;
            request.draft_mode = false;
            const auto full = dfee::decode_raw_image_from_file(request);
            require(full.ok, "full extent decode failed: " + full.error.detail);
            const Json result{{"source_width", source_width}, {"source_height", source_height},
                {"full_width", full.decoded.rgb_linear.width}, {"full_height", full.decoded.rgb_linear.height},
                {"input_kind", draft.decoded.metadata.input_kind}};
            std::cout << result.dump() << std::endl;
            require(source_width == full.decoded.rgb_linear.width && source_height == full.decoded.rgb_linear.height,
                "draft source extent does not match actual full decode");
        }
        else {
            require(argc == 4 || (argc == 5 && std::string(argv[4]) == "--exports-only"),
                    "usage: dfee_grain_structure_assay ROOT RAW NEW_OUTPUT [--exports-only] | "
                    "--control-sweep ROOT GRAIN_OFF_TIFF NEW_OUTPUT | "
                    "--control-renders ROOT RAW NEW_OUTPUT [default|middle|maximum] | --self-test");
            run(fs::absolute(argv[1]), fs::absolute(argv[2]), fs::absolute(argv[3]), argc == 5);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "grain structure assay failed: " << error.what() << '\n';
        return 1;
    }
}
