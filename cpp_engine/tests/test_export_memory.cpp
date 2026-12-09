// Export memory budget: the commit headroom Windows can still provide, including a
// system-managed page file's room to grow (2026-12-04: exports of 61 MP RAWs were refused
// on a busy 13 GB laptop although the page file could grow by ~20 GB).
#include "dfee/export_memory_budget.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

constexpr std::uint64_t kMiB = 1024ULL * 1024ULL;
constexpr std::uint64_t kGiB = 1024ULL * kMiB;

void check(const bool condition, const std::string& what) {
    if (!condition) throw std::runtime_error("check failed: " + what);
}

void test_parse_paging_file_entries() {
    const auto automatic = dfee::parse_paging_file_entry("?:\\pagefile.sys", 'C');
    check(automatic.has_value(), "automatic entry parses");
    check(automatic->drive == 'C', "? resolves to the system drive");
    check(automatic->system_managed, "no sizes = system managed");

    const auto zeros = dfee::parse_paging_file_entry("D:\\pagefile.sys 0 0", 'C');
    check(zeros.has_value() && zeros->drive == 'D' && zeros->system_managed, "0 0 = system managed");

    const auto fixed = dfee::parse_paging_file_entry("c:\\pagefile.sys 4096 8192", 'C');
    check(fixed.has_value() && fixed->drive == 'C' && !fixed->system_managed, "sizes = fixed");
    check(fixed->max_bytes == 8192ULL * kMiB, "max size is the second number, in MB");

    check(!dfee::parse_paging_file_entry("", 'C').has_value(), "empty entry is ignored");
}

dfee::VolumeSpace big_volume(char) { return {.total_bytes = 455ULL * kGiB, .free_bytes = 43ULL * kGiB}; }
dfee::VolumeSpace nearly_full(char) { return {.total_bytes = 455ULL * kGiB, .free_bytes = 3ULL * kGiB}; }

void test_system_managed_growth() {
    const std::vector<dfee::PagingFileSpec> files{{.drive = 'C', .system_managed = true, .max_bytes = 0}};
    // 13.3 GB RAM, page file currently 17.7 GB: may grow to 3 x RAM (~40 GB).
    const std::uint64_t ram = 13600ULL * kMiB;
    const std::uint64_t current = 17731ULL * kMiB;
    const auto growth = dfee::page_file_growth_bytes(files, ram, current, big_volume);
    check(growth == 3ULL * ram - current, "system managed grows to 3 x RAM");

    // Growth is limited by free disk space, minus a reserve kept for the system.
    const auto tight = dfee::page_file_growth_bytes(files, ram, current, nearly_full);
    check(tight == 3ULL * kGiB - dfee::kPageFileDiskReserveBytes, "growth capped by free disk minus reserve");
}

void test_fixed_page_file_growth() {
    const std::vector<dfee::PagingFileSpec> files{{.drive = 'C', .system_managed = false, .max_bytes = 8192ULL * kMiB}};
    check(dfee::page_file_growth_bytes(files, 16ULL * kGiB, 8192ULL * kMiB, big_volume) == 0ULL,
          "a page file already at its fixed maximum cannot grow");
    check(dfee::page_file_growth_bytes(files, 16ULL * kGiB, 4096ULL * kMiB, big_volume) == 4096ULL * kMiB,
          "a fixed page file can grow up to its maximum");
    check(dfee::page_file_growth_bytes({}, 16ULL * kGiB, 0ULL, big_volume) == 0ULL, "no page file, no growth");
}

void test_budget_counts_growth() {
    dfee::NativeMemorySnapshot snapshot;
    snapshot.available = true;
    snapshot.total_physical = 13600ULL * kMiB;
    snapshot.available_physical = 1800ULL * kMiB;
    snapshot.available_page_file = 2200ULL * kMiB;
    // The 2026-12-04 refusal: 2.3 GB needed, 1.4 GB allowed without growth.
    check(dfee::compute_safe_export_budget_bytes(snapshot) < 2300ULL * kMiB, "without growth: refused");
    snapshot.page_file_growth = 20ULL * kGiB;
    check(dfee::compute_safe_export_budget_bytes(snapshot) > 2300ULL * kMiB, "with page file growth: allowed");
    check(dfee::compute_safe_export_budget_bytes(snapshot) ==
              2200ULL * kMiB + 20ULL * kGiB - 768ULL * kMiB,
          "budget = headroom + growth - reserve");

    dfee::NativeMemorySnapshot unknown;
    check(dfee::compute_safe_export_budget_bytes(unknown) == 0ULL, "no snapshot, no budget");
}

void test_estimate_counts_output_size() {
    // Same render, larger output: an enlargement must be refused before it allocates.
    const std::uint64_t same = dfee::estimate_export_peak_bytes(6000, 4000, 6000, 4000, "tiff", true);
    const std::uint64_t enlarged = dfee::estimate_export_peak_bytes(6000, 4000, 18000, 12000, "tiff", true);
    check(enlarged > same, "a larger output raises the estimate");
    check(enlarged - same >= 18000ULL * 12000ULL * 3ULL * sizeof(float), "the enlarged float image is counted");
    // A reduced render costs less than a full one for the same output.
    const std::uint64_t reduced = dfee::estimate_export_peak_bytes(3072, 2048, 2048, 1365, "jpeg", true);
    const std::uint64_t full = dfee::estimate_export_peak_bytes(6000, 4000, 2048, 1365, "jpeg", true);
    check(reduced < full, "a reduced render needs less memory");
    // The old signature is the same render and output.
    check(dfee::estimate_export_peak_bytes(6000, 4000, "tiff", true) == same, "old signature wraps the new one");
    // Output sharpening holds three float planes at output size.
    const std::uint64_t sharpened = dfee::estimate_export_peak_bytes(6000, 4000, 18000, 12000, "tiff", true, true);
    check(sharpened - enlarged >= 18000ULL * 12000ULL * 3ULL * sizeof(float), "sharpening planes are counted");
}

}  // namespace

int main() {
    try {
        test_parse_paging_file_entries();
        test_system_managed_growth();
        test_fixed_page_file_growth();
        test_budget_counts_growth();
        test_estimate_counts_output_size();
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << "\n";
        return 1;
    }
    // Informational: this machine's live numbers (not asserted).
    const auto live = dfee::query_native_memory_snapshot();
    if (live.available) {
        std::cout << "live: commit headroom " << live.available_page_file / kMiB << " MB, page file growth "
                  << live.page_file_growth / kMiB << " MB, budget "
                  << dfee::compute_safe_export_budget_bytes(live) / kMiB << " MB\n";
    }
    std::cout << "export memory budget tests passed\n";
    return 0;
}
