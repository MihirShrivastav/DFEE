#include "dfee/renderer.hpp"
#include "dfee/solver.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>

#include <opencv2/core.hpp>
#if DFEE_HAS_OPENMP
#include <omp.h>
#endif
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

namespace {
using Clock = std::chrono::steady_clock;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void test_halation_controls() {
    dfee::FilmStockProfile stock;
    stock.stock_type = dfee::StockType::ColorNegative;
    stock.numeric_values = {{"halation.strength", 0.4}, {"halation.threshold", 0.68}};
    dfee::SolverControls controls;
    controls.subtractive_pipeline = true;
    controls.adaptive = false;
    dfee::SolverInput input;
    input.tonal_distribution.midtone_anchor = 0.18F;
    const dfee::RenderPlanSolver solver;
    const auto effects_at = [&](float threshold) {
        controls.halation_threshold = threshold;
        auto effects = solver.solve(input, stock, controls).material_effects;
        effects.bloom_strength = 0.0F;
        return effects;
    };
    const auto low = effects_at(0);
    const auto normal = effects_at(50);
    const auto high = effects_at(100);
    require(low.halation_threshold < normal.halation_threshold &&
        normal.halation_threshold < high.halation_threshold,
        "lower UI threshold must make halation easier, not harder, to trigger");
    require(std::fabs(normal.halation_threshold - 0.68F) < 1e-6F,
        "neutral threshold must preserve stock onset");

    dfee::Image scene(160, 160, 3);
    std::fill(scene.pixels.begin(), scene.pixels.end(), 0.08F);
    for (int y = 70; y < 90; ++y)
        for (int x = 70; x < 90; ++x)
            for (int c = 0; c < 3; ++c) scene.at(x, y, c) = 0.72F;
    const dfee::FilmRenderer renderer;
    const dfee::ZoneMasks zones;
    const dfee::SpatialMasks masks;
    const auto render = [&](const dfee::MaterialEffectsPlan& effects) {
        const auto source = renderer.build_filmic_halation_source(scene, 0, effects);
        return renderer.apply_filmic_halation_bloom(scene, source, zones, masks, effects);
    };
    const auto easy = render(low);
    const auto hard = render(high);
    require(easy.at(69, 80, 0) > hard.at(69, 80, 0) + 0.001F,
        "lower UI threshold must produce a stronger visible halo");
    require(easy.at(69, 80, 0) - scene.at(69, 80, 0) >
        2 * (easy.at(69, 80, 2) - scene.at(69, 80, 2)), "halo must remain warm");
    auto off = low;
    off.halation_strength = 0;
    require(render(off).pixels == scene.pixels, "zero halation and bloom must be exact no-op");
    auto stronger = low;
    stronger.halation_strength *= 2;
    require(render(stronger).at(69, 80, 0) > easy.at(69, 80, 0), "strength must increase halo");

    auto upper = normal;
    upper.halation_threshold = 0.85F;
    std::fill(scene.pixels.begin(), scene.pixels.end(), 0.82F);
    const auto source = renderer.build_filmic_halation_source(scene, 0, upper);
    require(*std::max_element(source.glow.begin(), source.glow.end()) == 0,
        "renderer must honor solver thresholds up to 0.85 without silently lowering them");
}

std::uint64_t hash_pixels(const dfee::Image& image) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (float v : image.pixels) {
        const auto bits = std::bit_cast<std::uint32_t>(v);
        for (int shift = 0; shift < 32; shift += 8) {
            hash ^= (bits >> shift) & 0xffU;
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

std::uint64_t peak_working_bytes() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        throw std::runtime_error("cannot read process memory counters");
    return counters.PeakWorkingSetSize;
#else
    return 0; // Not available: never report this as a measured zero-byte peak.
#endif
}

double p95(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    return samples[static_cast<std::size_t>(std::ceil(samples.size() * 0.95)) - 1];
}

// A fixed wall budget applies to the complete run, not separately to each image.
int grain_baseline(const std::filesystem::path& directory, const int timeout_seconds) {
    require(!std::filesystem::exists(directory), "baseline destination must not already exist");
    std::filesystem::create_directories(directory);
    std::ofstream report(directory / "events.csv");
    require(report.good(), "cannot open baseline report");
    report << std::setprecision(17);
    report << "width,height,chroma,pattern,phase,iteration,ms,hash,peak_working_bytes\n";
    std::cout << "Grain baseline budget_seconds=" << timeout_seconds
              << " OpenCV_threads=" << cv::getNumThreads() << std::endl;
    const auto start = Clock::now();
    const auto check_budget = [&] {
        if (std::chrono::duration<double>(Clock::now() - start).count() >= timeout_seconds)
            throw std::runtime_error("TEX-01A baseline stopped: total budget exhausted; incomplete evidence is not qualification");
    };
    const dfee::FilmRenderer renderer;
    const dfee::SpatialMasks masks;
    for (auto [width, height] : std::array<std::pair<int, int>, 4>{
        {{512, 512}, {2048, 2048}, {2304, 2176}, {4096, 3072}}}) {
        for (float chroma : {0.0F, 0.18F}) {
            dfee::Image scene(width, height, 3);
            dfee::MaterialEffectsPlan effects;
            effects.grain_strength = 0.6F;
            effects.grain_size = 0.55F;
            effects.grain_roughness = 0.4F;
            effects.grain_chroma_strength = chroma;
            effects.grain_seed = 918273;
            for (int pattern = 0; pattern < 3; ++pattern) {
                for (int y = 0; y < height; ++y) {
                    for (int x = 0; x < width; ++x) {
                        const float value = pattern == 0 ? 0.36F : pattern == 1
                            ? float(x) / float(width - 1)
                            : 0.36F + (((x / 3 + y / 5) % 2) ? 0.09F : -0.09F);
                        for (int c = 0; c < 3; ++c) scene.at(x, y, c) = value;
                    }
                }
                effects.grain_seed = 918273;
                effects.grain_strength = 0;
                check_budget();
                require(renderer.apply_filmic_grain(scene, masks, effects).pixels == scene.pixels,
                    "grain-off output changed");
                effects.grain_strength = 0.6F;
                check_budget();
                const auto output = renderer.apply_filmic_grain(scene, masks, effects);
                const auto hash = hash_pixels(output);
                report << width << ',' << height << ',' << chroma << ',' << pattern
                       << ",fixture,0,0," << hash << ',' << peak_working_bytes() << std::endl;
                // Persist exact floats for later bytewise comparison, not only a checksum.
                const auto name = std::to_string(width) + "x" + std::to_string(height) +
                    (chroma == 0 ? "-mono-" : "-color-") + std::to_string(pattern) + ".f32";
                std::ofstream pixels(directory / name, std::ios::binary);
                pixels.write(reinterpret_cast<const char*>(output.pixels.data()),
                    static_cast<std::streamsize>(output.pixels.size() * sizeof(float)));
                require(pixels.good(), "failed to persist baseline pixels");
            }
            for (bool cold : {true, false}) {
                std::vector<double> timings;
                for (int iteration = 0; iteration < (cold ? 10 : 30); ++iteration) {
                    check_budget();
                    if (cold) ++effects.grain_seed;
                    const auto before = Clock::now();
                    const auto output = renderer.apply_filmic_grain(scene, masks, effects);
                    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - before).count();
                    timings.push_back(ms);
                    report << width << ',' << height << ',' << chroma << ",2,"
                           << (cold ? "cold" : "warm") << ',' << iteration << ',' << ms
                           << ',' << hash_pixels(output) << ',' << peak_working_bytes() << std::endl;
                }
                std::cout << width << 'x' << height << " chroma=" << chroma
                          << (cold ? " cold" : " warm") << " p95_ms=" << p95(timings) << std::endl;
            }
        }
    }
    check_budget();
    report.close();
    require(!report.fail(), "failed to finish baseline report");
    std::ofstream complete(directory / "COMPLETE");
    complete << "baseline complete; one OpenCV/OpenMP thread; exact f32 fixtures; budget_seconds="
             << timeout_seconds << '\n';
    complete.close();
    require(!complete.fail(), "failed to write baseline completion marker");
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    cv::setNumThreads(1);
#if DFEE_HAS_OPENMP
    omp_set_num_threads(1);
#endif
    try {
        if ((argc == 3 || argc == 5) && std::string(argv[1]) == "--grain-baseline") {
            int timeout_seconds = 900;
            if (argc == 5) {
                require(std::string(argv[3]) == "--timeout-seconds", "expected --timeout-seconds SECONDS");
                const std::string value(argv[4]);
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), timeout_seconds);
                require(error == std::errc{} && end == value.data() + value.size() &&
                    timeout_seconds >= 1 && timeout_seconds <= 86400, "timeout must be an integer from 1 to 86400 seconds");
            }
            return grain_baseline(argv[2], timeout_seconds);
        }
        require(argc == 1, "usage: dfee_spatial_tests [--grain-baseline NEW_DIRECTORY [--timeout-seconds SECONDS]]");
        test_halation_controls();
        std::cout << "Spatial material tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
