#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>

namespace dfee::research {

// Producer-side checks complement the supervisor: refuse large writes before
// they start, rather than relying solely on a periodic disk-space poll.
inline void check_storage(const std::filesystem::path& output, std::uintmax_t next_bytes = 1024 * 1024) {
    namespace fs = std::filesystem;
    constexpr std::uintmax_t reserve = 5ULL * 1024 * 1024 * 1024;
    constexpr std::uintmax_t run_limit = 512ULL * 1024 * 1024;
    const auto existing = fs::exists(output) ? output : output.parent_path();
    if (next_bytes > run_limit || fs::space(existing).available < reserve + next_bytes)
        throw std::runtime_error("Research output needs a 5 GiB free-space reserve; choose a smaller evidence set");
    std::uintmax_t used = 0;
    if (fs::exists(output)) {
        for (const auto& item : fs::recursive_directory_iterator(output)) {
            if (item.is_symlink()) throw std::runtime_error("Research output must not contain links");
            if (item.is_regular_file()) used += item.file_size();
        }
    }
    if (used > run_limit - next_bytes)
        throw std::runtime_error("Research run would exceed 512 MiB; retain reports or prune reviewed evidence first");
}

} // namespace dfee::research
