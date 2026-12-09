#include "dfee/export_memory_budget.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace dfee {

namespace {
constexpr std::uint64_t kMiB = 1024ULL * 1024ULL;
constexpr std::uint64_t kGiB = 1024ULL * kMiB;
}  // namespace

std::optional<PagingFileSpec> parse_paging_file_entry(const std::string& entry, const char system_drive) {
    std::istringstream in(entry);
    std::string path;
    if (!(in >> path) || path.size() < 2 || path[1] != ':') {
        return std::nullopt;
    }
    PagingFileSpec spec;
    const char letter = path[0] == '?' ? system_drive : path[0];
    spec.drive = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    unsigned long long min_mb = 0;
    unsigned long long max_mb = 0;
    if ((in >> min_mb >> max_mb) && max_mb > 0ULL) {
        spec.system_managed = false;
        spec.max_bytes = static_cast<std::uint64_t>(max_mb) * kMiB;
    }
    return spec;
}

std::uint64_t page_file_growth_bytes(
    const std::vector<PagingFileSpec>& files,
    const std::uint64_t total_physical,
    const std::uint64_t current_page_file_bytes,
    const std::function<VolumeSpace(char)>& volume) {
    if (files.empty()) {
        return 0ULL;
    }
    std::uint64_t max_total = 0;
    std::uint64_t disk_room = 0;
    std::set<char> drives;
    for (const auto& file : files) {
        const VolumeSpace space = volume(file.drive);
        std::uint64_t max_bytes = file.max_bytes;
        if (file.system_managed) {
            max_bytes = std::max(3ULL * total_physical, 4ULL * kGiB);
            if (space.total_bytes > 0ULL) {
                max_bytes = std::min(max_bytes, space.total_bytes / 8ULL);
            }
        }
        max_total += max_bytes;
        if (drives.insert(file.drive).second && space.free_bytes > kPageFileDiskReserveBytes) {
            disk_room += space.free_bytes - kPageFileDiskReserveBytes;
        }
    }
    if (max_total <= current_page_file_bytes) {
        return 0ULL;
    }
    return std::min(max_total - current_page_file_bytes, disk_room);
}

std::uint64_t compute_safe_export_budget_bytes(const NativeMemorySnapshot& snapshot) {
    if (!snapshot.available) {
        return 0ULL;
    }
    // Windows allocations succeed against the commit limit (free physical + free page
    // file), not free physical RAM, and a system-managed page file grows on demand.
    // Basing the budget on free physical alone over-refuses whenever the machine is
    // merely busy; keep a reserve so the whole machine is never driven to the ceiling.
    const std::uint64_t commit_headroom =
        std::max(snapshot.available_page_file, snapshot.available_physical) + snapshot.page_file_growth;
    if (commit_headroom == 0ULL) {
        return 0ULL;
    }
    const std::uint64_t reserve = snapshot.low_memory_signal
        ? std::max<std::uint64_t>(1536ULL * kMiB, snapshot.total_physical / 8ULL)
        : 768ULL * kMiB;
    if (commit_headroom <= reserve) {
        return 0ULL;
    }
    return commit_headroom - reserve;
}

#if defined(_WIN32)
namespace {

char system_drive_letter() {
    char buffer[MAX_PATH] = {};
    const UINT length = GetWindowsDirectoryA(buffer, MAX_PATH);
    return length >= 1U ? buffer[0] : 'C';
}

std::vector<PagingFileSpec> read_paging_files() {
    std::vector<PagingFileSpec> files;
    DWORD bytes = 0;
    constexpr const char* kKey = "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
    if (RegGetValueA(HKEY_LOCAL_MACHINE, kKey, "PagingFiles", RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &bytes) !=
            ERROR_SUCCESS ||
        bytes == 0) {
        return files;
    }
    std::vector<char> data(bytes + 2, '\0');
    if (RegGetValueA(HKEY_LOCAL_MACHINE, kKey, "PagingFiles", RRF_RT_REG_MULTI_SZ, nullptr, data.data(), &bytes) !=
        ERROR_SUCCESS) {
        return files;
    }
    const char system_drive = system_drive_letter();
    for (const char* entry = data.data(); *entry != '\0'; entry += std::char_traits<char>::length(entry) + 1) {
        if (auto spec = parse_paging_file_entry(entry, system_drive)) {
            files.push_back(*spec);
        }
    }
    return files;
}

VolumeSpace volume_space(const char drive) {
    const char root[] = {drive, ':', '\\', '\0'};
    ULARGE_INTEGER free_to_caller{};
    ULARGE_INTEGER total{};
    ULARGE_INTEGER free_total{};
    if (!GetDiskFreeSpaceExA(root, &free_to_caller, &total, &free_total)) {
        return {};
    }
    return {.total_bytes = total.QuadPart, .free_bytes = free_total.QuadPart};
}

}  // namespace
#endif

NativeMemorySnapshot query_native_memory_snapshot() {
    NativeMemorySnapshot snapshot;
#if defined(_WIN32)
    MEMORYSTATUSEX memory_status{};
    memory_status.dwLength = sizeof(memory_status);
    if (GlobalMemoryStatusEx(&memory_status)) {
        snapshot.available = true;
        snapshot.total_physical = static_cast<std::uint64_t>(memory_status.ullTotalPhys);
        snapshot.available_physical = static_cast<std::uint64_t>(memory_status.ullAvailPhys);
        snapshot.total_page_file = static_cast<std::uint64_t>(memory_status.ullTotalPageFile);
        snapshot.available_page_file = static_cast<std::uint64_t>(memory_status.ullAvailPageFile);
        // The commit limit is RAM plus the page files, so their current size is the rest.
        const std::uint64_t current_page_files = snapshot.total_page_file > snapshot.total_physical
            ? snapshot.total_page_file - snapshot.total_physical
            : 0ULL;
        snapshot.page_file_growth =
            page_file_growth_bytes(read_paging_files(), snapshot.total_physical, current_page_files, volume_space);
    }

    HANDLE low_memory_handle = CreateMemoryResourceNotification(LowMemoryResourceNotification);
    if (low_memory_handle != nullptr) {
        BOOL low_memory = FALSE;
        if (QueryMemoryResourceNotification(low_memory_handle, &low_memory)) {
            snapshot.low_memory_signal = low_memory != FALSE;
        }
        CloseHandle(low_memory_handle);
    }
#endif
    return snapshot;
}

std::uint64_t estimate_export_peak_bytes(const int render_w, const int render_h, const int output_w, const int output_h,
                                         const std::string& format, const bool stock_enabled,
                                         const bool sharpened) {
    const auto area = [](int w, int h) {
        return static_cast<std::uint64_t>(std::max(w, 0)) * static_cast<std::uint64_t>(std::max(h, 0));
    };
    const std::uint64_t pixels = area(render_w, render_h);
    const std::uint64_t output_pixels = area(output_w, output_h);
    const std::uint64_t rgb_float = pixels * 3ULL * sizeof(float);  // one render-size RGB image
    // The resampled float image exists alongside the render when the sizes differ.
    const std::uint64_t resampled = (output_w != render_w || output_h != render_h) ? output_pixels * 3ULL * sizeof(float) : 0ULL;
    const bool eight_bit = format == "png8" || format == "jpeg" || format == "tiff8";
    // The quantised image, plus (JPEG, PNG) the encoded bytes held in memory before the write.
    const bool encoded_in_memory = format == "png8" || format == "png16" || format == "jpeg";
    const std::uint64_t output_bytes = output_pixels * (eight_bit ? 3ULL : 6ULL) * (encoded_in_memory ? 2ULL : 1ULL);
    // Output sharpening: luminance, its blur and the gain, three float planes at output size.
    const std::uint64_t sharpen_planes = sharpened ? output_pixels * 3ULL * sizeof(float) : 0ULL;

    std::uint64_t estimate;
    if (stock_enabled) {
        // The decode cache (rgb + luminance + clipping masks) is freed once the pre-film image
        // exists, so it is not concurrent with the render peak. The masks are low-res proxies and
        // grain is a bounded wrap-around tile, so the peak is about three concurrent render-size
        // RGB images (rendered + a stage intermediate + a blur/copy), the bounded proxy masks
        // (<= 2048^2 x 10 channels), the grain tile and the output buffers.
        constexpr std::uint64_t kProxyDim = 2048ULL;
        const std::uint64_t proxy_pixels = std::min<std::uint64_t>(pixels, kProxyDim * kProxyDim);
        const std::uint64_t proxy_masks = proxy_pixels * 10ULL * sizeof(float);  // 7 zone + 3 spatial
        const std::uint64_t grain_tile = proxy_pixels * 3ULL * 2ULL * sizeof(float);  // 2 octaves x 3 channels
        estimate = rgb_float * 3ULL + proxy_masks + grain_tile + resampled + sharpen_planes + output_bytes;
    } else {
        // Passthrough: decoded image + a copy + output.
        estimate = rgb_float * 2ULL + resampled + sharpen_planes + output_bytes;
    }
    return static_cast<std::uint64_t>(static_cast<long double>(estimate) * 1.20L);
}

std::uint64_t estimate_export_peak_bytes(const int width, const int height, const std::string& format,
                                         const bool stock_enabled) {
    return estimate_export_peak_bytes(width, height, width, height, format, stock_enabled);
}

}  // namespace dfee
