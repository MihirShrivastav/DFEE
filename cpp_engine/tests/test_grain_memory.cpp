// Separate-process legacy-compatible memory assay. No new field API is used, so
// this same executable source can also link the pre-extraction reference library.
#include "dfee/renderer.hpp"
#include "dfee/parallel.hpp"

#include <algorithm>
#include <barrier>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <opencv2/core.hpp>
#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

namespace {
void snapshot(const char* stage, int threads) {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX memory{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
        throw std::runtime_error("cannot read process memory");
    std::cout << stage << ',' << threads << ',' << memory.PrivateUsage << ',' << memory.WorkingSetSize
        << ',' << memory.PeakWorkingSetSize << std::endl;
#else
    throw std::runtime_error("this memory assay requires Windows process counters");
#endif
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2 || (std::string(argv[1]) != "1" && std::string(argv[1]) != "2"))
            throw std::invalid_argument("usage: dfee_grain_memory_assay 1|2");
        const int count = std::stoi(argv[1]);
        cv::setNumThreads(1);
        std::cout << "stage,threads,private_bytes,working_bytes,peak_working_bytes\n";
        snapshot("startup", count);
        std::barrier sync(count + 1);
        std::vector<std::exception_ptr> errors(count);
        std::vector<std::thread> workers;
        for (int i = 0; i < count; ++i) workers.emplace_back([&, i] {
            try {
                dfee::set_thread_count(1);
                dfee::Image scene(2304, 2176, 3);
                std::fill(scene.pixels.begin(), scene.pixels.end(), 0.36F);
                dfee::MaterialEffectsPlan effects;
                effects.grain_strength = 0.6F;
                effects.grain_size = 0.55F;
                effects.grain_roughness = 0.4F;
                effects.grain_chroma_strength = 0.18F;
                effects.grain_seed = 918273 + i;
                const dfee::FilmRenderer renderer;
                const dfee::SpatialMasks masks;
                auto output = renderer.apply_filmic_grain(scene, masks, effects);
                sync.arrive_and_wait();
                sync.arrive_and_wait();
                ++effects.grain_seed;
                output = renderer.apply_filmic_grain(scene, masks, effects);
                sync.arrive_and_wait();
                sync.arrive_and_wait();
                output = {};
                scene = {};
                sync.arrive_and_wait();
                sync.arrive_and_wait();
            } catch (...) {
                errors[i] = std::current_exception();
                sync.arrive_and_drop();
            }
        });
        std::exception_ptr snapshot_error;
        for (const char* stage : {"warm_frames", "replacement_frames", "cache_only"}) {
            sync.arrive_and_wait();
            try { snapshot(stage, count); }
            catch (...) { snapshot_error = std::current_exception(); }
            sync.arrive_and_wait();
        }
        for (auto& worker : workers) worker.join();
        if (snapshot_error) std::rethrow_exception(snapshot_error);
        for (const auto& error : errors) if (error) std::rethrow_exception(error);
        snapshot("threads_joined", count);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
