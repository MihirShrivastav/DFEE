#pragma once

// The memory budget a full-resolution export must fit in before it starts allocating.
//
// Windows grants allocations against the commit limit (RAM + page files). A
// system-managed page file grows on demand up to 3 x RAM (or 4 GB, whichever is larger),
// no more than an eighth of its volume, so the room an export can count on is the commit
// headroom available now plus the page file's remaining room to grow, less a reserve for
// the OS, Qt and Lightroom. Sources: learn.microsoft.com "Introduction to page files" and
// "How to determine the appropriate page file size for 64-bit versions of Windows".

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace dfee {

struct NativeMemorySnapshot {
    bool available = false;
    std::uint64_t total_physical = 0;
    std::uint64_t available_physical = 0;
    std::uint64_t total_page_file = 0;        // the commit limit (RAM + page files)
    std::uint64_t available_page_file = 0;    // commit headroom now
    std::uint64_t page_file_growth = 0;       // room page files can still grow into
    bool low_memory_signal = false;
};

// One entry of the registry's PagingFiles value: "C:\pagefile.sys 4096 8192" (fixed,
// sizes in MB), "C:\pagefile.sys 0 0" or "?:\pagefile.sys" (system managed; "?" is the
// system drive).
struct PagingFileSpec {
    char drive = 'C';
    bool system_managed = true;
    std::uint64_t max_bytes = 0;              // fixed files only
};

struct VolumeSpace {
    std::uint64_t total_bytes = 0;
    std::uint64_t free_bytes = 0;
};

// Disk space growth must leave free on the page file's volume.
inline constexpr std::uint64_t kPageFileDiskReserveBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;

[[nodiscard]] std::optional<PagingFileSpec> parse_paging_file_entry(const std::string& entry, char system_drive);

// How far the page files can still grow: each file's maximum (3 x RAM or 4 GB, capped at
// an eighth of its volume, when system managed) less the current total, limited by free
// disk space minus kPageFileDiskReserveBytes on the volumes involved.
[[nodiscard]] std::uint64_t page_file_growth_bytes(
    const std::vector<PagingFileSpec>& files,
    std::uint64_t total_physical,
    std::uint64_t current_page_file_bytes,
    const std::function<VolumeSpace(char)>& volume);

// Commit headroom now plus page-file growth, less a reserve (larger while Windows reports
// low memory). 0 when nothing is known.
// Peak memory of an export that renders at render_w x render_h and writes output_w x output_h
// in the given format ("tiff", "tiff8", "png8", "png16", "jpeg"); stock_enabled selects
// the film path's working set; sharpened adds output sharpening's planes. Includes a 20% margin.
[[nodiscard]] std::uint64_t estimate_export_peak_bytes(int render_w, int render_h, int output_w, int output_h,
                                                       const std::string& format, bool stock_enabled,
                                                       bool sharpened = false);
// Render and output at the same size.
[[nodiscard]] std::uint64_t estimate_export_peak_bytes(int width, int height, const std::string& format,
                                                       bool stock_enabled);

[[nodiscard]] std::uint64_t compute_safe_export_budget_bytes(const NativeMemorySnapshot& snapshot);

// Reads RAM, commit headroom, the low-memory signal and page-file growth (Windows only;
// elsewhere `available` stays false).
[[nodiscard]] NativeMemorySnapshot query_native_memory_snapshot();

}  // namespace dfee
