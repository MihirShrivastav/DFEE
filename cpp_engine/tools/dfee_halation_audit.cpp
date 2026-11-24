// Offline observations of the shipping spatial stage; no alternate renderer.
#include "dfee/renderer.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;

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
        if (argc != 2) throw std::runtime_error("usage: dfee_halation_audit NEW_OUTPUT_DIRECTORY");
        run(fs::absolute(argv[1]));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "halation audit failed: " << error.what() << '\n';
        return 1;
    }
}
