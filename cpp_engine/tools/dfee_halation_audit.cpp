// Offline observations of the shipping spatial stage; no alternate renderer.
#include "dfee/renderer.hpp"
#include "dfee/session.hpp"
#include "research_storage.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdlib>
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
namespace fs = std::filesystem;

void stock_look_audit(const fs::path& root, const fs::path& raw, const fs::path& output, bool full_export, bool maps = false, bool focused = false, bool tone_bracket = false) {
    dfee::research::check_storage(output);
    if (!fs::create_directory(output)) throw std::runtime_error("stock audit output must be new");
    Json report{{"schema", "dfee.stock-halation.v1"}, {"status", "running"},
        {"raw", raw.string()}, {"stock", "cinestill_800t"}, {"renders", Json::array()}};
    const auto save = [&] {
        std::ofstream stream(output / "report.json");
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << report.dump(2) << '\n';
    };
    save();
    try {
        dfee::EngineSession session(root);
        dfee::NativeLookProxyRequest request;
        request.look.filename = raw.string();
        // Keep diagnostic reports beside an owned copy, never beside the user's RAW.
        if (full_export) {
            const auto owned_raw = output / raw.filename();
            if (!fs::copy_file(raw, owned_raw)) throw std::runtime_error("cannot copy diagnostic RAW");
            request.look.filename = owned_raw.string();
        }
        request.look.stock = "cinestill_800t";
        request.look.effect_pipeline_version = "filmic_v4";
        request.look.scene_analysis_version = 2;
        request.look.grain_strength = 0;
        request.max_edge = focused ? 1024 : 2048;
        request.use_draft_source = true;
        const std::vector<std::string> names = tone_bracket
            ? std::vector<std::string>{"no_stock", "ev_minus1", "ev_zero", "ev_plus1"}
            : focused
            ? std::vector<std::string>{"halation_zero", "stock_default"}
            : std::vector<std::string>{"halation_zero", "stock_default", "strong_halation", "extra_bloom",
                                       "desaturated", "saturated", "red", "amber", "red_extreme"};
        for (const std::string& name : names) {
            dfee::research::check_storage(output, (focused ? 4ULL : 32ULL) * 1024 * 1024);
            request.look.stock = name == "no_stock" ? "none" : "cinestill_800t";
            request.look.halation_strength = name == "halation_zero" || name == "extra_bloom" ? 0 :
                name == "strong_halation" || name == "red_extreme" ? 200 : 100;
            if (tone_bracket) request.look.halation_strength = 0;
            request.look.film_exposure_ev = name == "ev_minus1" ? -1.0F : name == "ev_plus1" ? 1.0F : 0.0F;
            request.look.halation_threshold = name == "strong_halation" || name == "red_extreme" ? 0 : 50;
            request.look.bloom = name == "extra_bloom" ? 100 : 0;
            request.look.halation_saturation = name == "desaturated" ? 0 : name == "saturated" || name == "red_extreme" ? 200 : 100;
            request.look.halation_color = name == "red" || name == "red_extreme" ? -100 : name == "amber" ? 100 : 0;
            const auto map_dir = output / (name + "_maps");
            const bool capture_maps = maps && (name == "stock_default" || name == "red_extreme");
            if (capture_maps && !fs::create_directory(map_dir)) throw std::runtime_error("map directory must be new");
#if defined(_WIN32)
            if (_putenv_s("DFEE_HALATION_AUDIT_DIR", capture_maps ? map_dir.string().c_str() : "") != 0)
                throw std::runtime_error("cannot configure emitter diagnostics");
#else
            if (setenv("DFEE_HALATION_AUDIT_DIR", capture_maps ? map_dir.string().c_str() : "", 1) != 0)
                throw std::runtime_error("cannot configure emitter diagnostics");
#endif
            const auto rendered = session.render_look_proxy(request);
            if (!rendered.ok) throw std::runtime_error("stock look: " + rendered.error.detail);
            cv::Mat rgb(rendered.height, rendered.width, CV_8UC3,
                const_cast<std::uint8_t*>(rendered.rgb8.data()));
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            if (!cv::imwrite((output / (name + ".png")).string(), bgr))
                throw std::runtime_error("cannot save stock look");
            if (full_export && (name == "stock_default" || name == "red_extreme")) {
                dfee::research::check_storage(output, 192ULL * 1024 * 1024);
                dfee::NativeExportRequest export_request;
                static_cast<dfee::NativePreviewRenderRequest&>(export_request) = request.look;
                export_request.export_format = "tiff";
                export_request.output_path = output / (name + "_export.tif");
                export_request.embed_metadata = false;
                export_request.write_report = true;
                const auto exported = session.export_image(export_request);
                if (!exported.ok) throw std::runtime_error("stock export: " + exported.error.detail);
                fs::rename(exported.report_path, output / (name + "_export_report.json"));
                const auto encoded = cv::imread(export_request.output_path.string(), cv::IMREAD_UNCHANGED);
                if (encoded.empty() || encoded.type() != CV_16UC3)
                    throw std::runtime_error("stock export did not encode RGB16");
                report["exports"].push_back(export_request.output_path.string());
                report["export_dimensions"] = {encoded.cols, encoded.rows};
            }
            report["renders"].push_back({{"name", name}, {"width", rendered.width}, {"height", rendered.height}, {"film_exposure_ev", request.look.film_exposure_ev}});
            save();
            std::cout << "stock look complete " << name << std::endl;
        }
        report["status"] = "complete";
        save();
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save();
        throw;
    }
}

Json memory_snapshot() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX memory{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
        throw std::runtime_error("cannot read audit memory counters");
    return {{"private_bytes", memory.PrivateUsage}, {"peak_resident_bytes", memory.PeakWorkingSetSize}};
#else
    return {{"available", false}};
#endif
}

void post_bloom_audit(const fs::path& root, const fs::path& output) {
    if (!fs::create_directory(output)) throw std::runtime_error("audit output must be a new directory");
    Json report{{"schema", "dfee.post-bloom-audit.v1"}, {"status", "running"},
        {"startup_memory", memory_snapshot()}, {"renders", Json::array()}};
    const auto save = [&] {
        std::ofstream stream(output / "report.json");
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << report.dump(2) << '\n';
    };
    save();
    try {
        for (const int width : {512, 2048}) {
            const int height = width * 2 / 3;
            const auto fixture = output / (std::to_string(width) + ".tif");
            cv::Mat source(height, width, CV_16UC3);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x) {
                    const float ramp = static_cast<float>(x) / (width - 1);
                    source.at<cv::Vec3w>(y, x) = y < height / 2
                        ? cv::Vec3w(ramp * 65535, ramp * 65535, ramp * 65535)
                        : cv::Vec3w(x % 67 < 4 ? 65535 : 12000,
                            y % 53 < 4 ? 65535 : 18000, 60000);
                }
            if (!cv::imwrite(fixture.string(), source)) throw std::runtime_error("cannot save bloom fixture");
            source.release();
            dfee::EngineSession session(root);
            dfee::NativeLookProxyRequest request;
            request.look.filename = fixture.string();
            request.look.stock = "none";
            request.look.effect_pipeline_version = "filmic_v4";
            request.look.scene_analysis_version = 2;
            request.max_edge = width;
            request.use_draft_source = true;
            for (const float amount : {0.0F, 100.0F}) {
                request.look.bloom = amount;
                const auto start = std::chrono::steady_clock::now();
                const auto rendered = session.render_look_proxy(request);
                if (!rendered.ok) throw std::runtime_error("post-bloom render: " + rendered.error.detail);
                cv::Mat rgb(rendered.height, rendered.width, CV_8UC3,
                    const_cast<std::uint8_t*>(rendered.rgb8.data()));
                cv::Mat bgr;
                cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
                const auto name = std::to_string(width) + "_bloom_" + std::to_string(int(amount));
                if (!cv::imwrite((output / (name + ".png")).string(), bgr))
                    throw std::runtime_error("cannot save bloom audit render");
                if (width == 2048) {
                    dfee::NativeExportRequest export_request;
                    static_cast<dfee::NativePreviewRenderRequest&>(export_request) = request.look;
                    export_request.export_format = "tiff";
                    export_request.output_path = output / (name + "_export.tif");
                    export_request.embed_metadata = false;
                    export_request.write_report = false;
                    const auto exported = session.export_image(export_request);
                    if (!exported.ok) throw std::runtime_error("bloom export: " + exported.error.detail);
                }
                report["renders"].push_back({{"name", name}, {"width", rendered.width},
                    {"height", rendered.height}, {"memory", memory_snapshot()},
                    {"elapsed_ms", std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count()}});
                save();
                std::cout << "post bloom complete " << name << std::endl;
            }
        }
        report["status"] = "complete";
        save();
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save();
        throw;
    }
}

void save_image(const fs::path& path, const dfee::Image& image) {
    cv::Mat encoded(image.height, image.width, CV_16UC3);
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
            for (int c = 0; c < 3; ++c) {
                const float linear = std::clamp(image.at(x, y, c), 0.0F, 1.0F);
                const float srgb = linear <= .0031308F ? linear * 12.92F
                    : 1.055F * std::pow(linear, 1.0F / 2.4F) - .055F;
                encoded.at<cv::Vec3w>(y, x)[2 - c] = std::lround(srgb * 65535);
            }
    if (!cv::imwrite(path.string(), encoded)) throw std::runtime_error("cannot save audit image");
}

Json observe(const fs::path& output, const std::string& name, const dfee::Image& image,
             const dfee::MaterialEffectsPlan& effects) {
    const dfee::FilmRenderer renderer;
    const auto source = renderer.build_filmic_halation_source(image, 0, effects);
    const auto rendered = renderer.apply_filmic_halation_bloom(image, source, {}, {}, effects);
    double max_change = 0, mean_change = 0, red = 0, blue = 0;
    for (std::size_t i = 0; i < image.pixels.size(); ++i) {
        if (!std::isfinite(rendered.pixels[i])) throw std::runtime_error("nonfinite spatial output");
        const double delta = std::abs(rendered.pixels[i] - image.pixels[i]);
        max_change = std::max(max_change, delta);
        mean_change += delta;
        if (i % 3 == 0) red += rendered.pixels[i] - image.pixels[i];
        if (i % 3 == 2) blue += rendered.pixels[i] - image.pixels[i];
    }
    double emitter_sum = 0;
    for (const float value : source.glow) emitter_sum += value;
    save_image(output / (name + ".png"), rendered);
    std::cout << name << " source_sum=" << emitter_sum << " max_delta=" << max_change << std::endl;
    return {{"name", name}, {"width", image.width}, {"height", image.height},
        {"source_sum", emitter_sum}, {"max_abs_delta", max_change},
        {"mean_abs_delta", mean_change / image.pixels.size()},
        {"red_delta_sum", red}, {"blue_delta_sum", blue}};
}

void source_resolution_audit(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::runtime_error("audit output must be a new directory");
    dfee::FilmRenderer renderer;
    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.4F;
    effects.halation_scene_response = true;
    effects.halation_threshold = 0.75F;
    effects.halation_exposure_gain = 1.5F;
    Json measurements = Json::array();
    for (const float level : {1.0F, 4.0F}) {
        for (const int radius : {1, 2, 4, 8, 16, 64}) {
            dfee::Image full(2048, 2048, 3);
            std::fill(full.pixels.begin(), full.pixels.end(), 0.02F);
            for (int y = 1024 - radius; y <= 1024 + radius; ++y)
                for (int x = 1024 - radius; x <= 1024 + radius; ++x)
                    if ((x - 1024) * (x - 1024) + (y - 1024) * (y - 1024) <= radius * radius)
                        for (int c = 0; c < 3; ++c) full.at(x, y, c) = level;
            cv::Mat src(2048, 2048, CV_32FC3, full.pixels.data());
            const auto full_source = renderer.build_filmic_halation_source(full, 0.0F, effects);
            const auto stats = [](const dfee::FilmicHalationSource& source) {
                double sum = 0.0;
                float peak = 0.0F;
                for (const float v : source.glow) { sum += v; peak = std::max(peak, v); }
                return Json{{"sum", sum}, {"peak", peak}, {"width", source.width}, {"height", source.height}};
            };
            for (const int reduced_width : {1024, 256}) {
                cv::Mat reduced;
                cv::resize(src, reduced, cv::Size(reduced_width, reduced_width), 0, 0, cv::INTER_AREA);
                dfee::Image preview(reduced_width, reduced_width, 3);
                std::copy(reduced.ptr<float>(), reduced.ptr<float>() + preview.pixels.size(), preview.pixels.begin());
                const auto preview_source = renderer.build_filmic_halation_source(preview, 0.0F, effects);
                measurements.push_back({{"radius_full_pixels", radius}, {"source_level", level},
                    {"reduced_width", reduced_width}, {"full_resolution_emitter", stats(full_source)},
                    {"reduced_input_emitter", stats(preview_source)}});
            }
        }
    }
    std::ofstream stream(output / "report.json");
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    stream << Json({{"schema", "dfee.halation-source-resolution.v1"},
        {"scope", "synthetic linear float source; no raw, tone, bloom, grain or encoding"},
        {"background", 0.02}, {"full_width", 2048},
        {"measurements", measurements}}).dump(2) << '\n';
}

void size_audit(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::runtime_error("audit output must be a new directory");
    dfee::MaterialEffectsPlan effects;
    effects.halation_strength = 0.6F;
    effects.halation_scene_response = true;
    effects.halation_threshold = 0.58F;
    effects.halation_radius_inner = 8.0F;
    effects.halation_radius_outer = 48.0F;
    dfee::FilmRenderer renderer;
    Json observations = Json::array();
    for (const float background : {0.02F, 0.20F, 0.45F}) {
    for (const float brightness : {1.0F, 4.0F}) {
        for (const int radius : {4, 12, 32, 64}) {
            dfee::Image image(512, 512, 3);
            std::fill(image.pixels.begin(), image.pixels.end(), background);
            for (int y = 0; y < 512; ++y)
                for (int x = 0; x < 512; ++x)
                    if ((x - 256) * (x - 256) + (y - 256) * (y - 256) <= radius * radius)
                        for (int c = 0; c < 3; ++c) image.at(x, y, c) = brightness;
            const auto source = renderer.build_filmic_halation_source(image, 0, effects);
            const auto result = renderer.apply_filmic_halation_bloom(image, source, {}, {}, effects);
            const int x = 256 + radius + 3;
            const std::string name = "background_" + std::to_string(static_cast<int>(background * 100)) + "_radius_" + std::to_string(radius) + "_level_" + std::to_string(static_cast<int>(brightness));
            save_image(output / (name + ".png"), result);
            double source_sum = 0;
            for (float value : source.glow) source_sum += value;
            observations.push_back({{"radius_px", radius}, {"source_level", brightness}, {"background_level", background},
                {"source_sum", source_sum}, {"sample_offset_from_edge_px", 3},
                {"edge_rgb_linear", {result.at(x, 256, 0), result.at(x, 256, 1), result.at(x, 256, 2)}}});
        }
    }
    }
    std::ofstream stream(output / "report.json");
    stream << Json({{"schema", "dfee.halation-size-audit.v1"},
        {"scope", "synthetic direct early material stage; no film tone, color or bloom; illustrative parameters"},
        {"observations", observations}}).dump(2) << '\n';
}

void run(const fs::path& output) {
    if (!fs::create_directory(output)) throw std::runtime_error("audit output must be a new directory");
    Json report{{"schema", "dfee.halation-audit.v1"}, {"status", "running"},
        {"scope", "direct material stage, no RAW decode or post-film Bloom slider"},
        {"observations", Json::array()}};
    const auto save = [&] {
        std::ofstream stream(output / "report.json");
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << report.dump(2) << '\n';
    };
    save();
    try {
        dfee::MaterialEffectsPlan effects;
        effects.halation_strength = .6F;
        effects.halation_threshold = .55F;
        effects.halation_radius_inner = 8;
        effects.halation_radius_outer = 28;
        effects.bloom_strength = 0;
        dfee::Image edge(512, 512, 3);
        std::fill(edge.pixels.begin(), edge.pixels.end(), .04F);
        for (int y = 190; y < 322; ++y)
            for (int x = 190; x < 322; ++x)
                for (int c = 0; c < 3; ++c) edge.at(x, y, c) = .95F;
        save_image(output / "edge_off.png", edge);
        report["observations"].push_back(observe(output, "edge_halation", edge, effects));
        auto bloom = effects;
        bloom.halation_strength = 0;
        bloom.bloom_strength = .6F;
        report["observations"].push_back(observe(output, "edge_bloom", edge, bloom));
        auto off = effects;
        off.halation_strength = 0;
        const auto bypass = observe(output, "edge_all_off", edge, off);
        if (bypass.at("max_abs_delta") != 0) throw std::runtime_error("all-off bypass is not exact");
        report["observations"].push_back(bypass);

        dfee::Image saturated(256, 256, 3);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x) {
                saturated.at(x, y, 0) = .98F;
                saturated.at(x, y, 1) = saturated.at(x, y, 2) = .1F;
            }
        save_image(output / "no_emitter_off.png", saturated);
        report["observations"].push_back(observe(output, "no_emitter_halation", saturated, effects));

        dfee::Image point(2048, 1024, 3);
        std::fill(point.pixels.begin(), point.pixels.end(), .02F);
        for (int c = 0; c < 3; ++c) point.at(1000, 500, c) = 1;
        report["observations"].push_back(observe(output, "point_full", point, effects));
        cv::Mat full(point.height, point.width, CV_32FC3, point.pixels.data());
        cv::Mat reduced;
        cv::resize(full, reduced, cv::Size(1024, 512), 0, 0, cv::INTER_AREA);
        dfee::Image preview(1024, 512, 3);
        std::copy_n(reduced.ptr<float>(), preview.pixels.size(), preview.pixels.begin());
        report["observations"].push_back(observe(output, "point_reduced_before_threshold", preview, effects));
        report["status"] = "complete";
        save();
    } catch (const std::exception& error) {
        report["status"] = "failed";
        report["error"] = error.what();
        save();
        throw;
    }
}
} // namespace

int main(int argc, char** argv) {
    cv::setNumThreads(1);
    try {
        if (argc == 5 && (std::string(argv[1]) == "--stock-look" || std::string(argv[1]) == "--stock-export" || std::string(argv[1]) == "--stock-maps" || std::string(argv[1]) == "--stock-focused" || std::string(argv[1]) == "--tone-bracket"))
            stock_look_audit(fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]),
                std::string(argv[1]) == "--stock-export", std::string(argv[1]) == "--stock-maps", std::string(argv[1]) == "--stock-focused" || std::string(argv[1]) == "--tone-bracket", std::string(argv[1]) == "--tone-bracket");
        else if (argc == 4 && std::string(argv[1]) == "--post-bloom")
            post_bloom_audit(fs::absolute(argv[2]), fs::absolute(argv[3]));
        else if (argc == 3 && std::string(argv[1]) == "--size-audit") size_audit(fs::absolute(argv[2]));
        else if (argc == 3 && std::string(argv[1]) == "--source-resolution-audit") source_resolution_audit(fs::absolute(argv[2]));
        else if (argc == 2) run(fs::absolute(argv[1]));
        else throw std::runtime_error("usage: dfee_halation_audit NEW_OUTPUT_DIRECTORY | --post-bloom ROOT NEW_OUTPUT | --stock-look ROOT RAW NEW_OUTPUT | --stock-export ROOT RAW NEW_OUTPUT | --stock-maps ROOT RAW NEW_OUTPUT");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "halation audit failed: " << error.what() << '\n';
        return 1;
    }
}
