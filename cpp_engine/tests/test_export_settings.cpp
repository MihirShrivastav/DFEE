// Export settings: output size, encoding, colour profile, metadata, finishing and the
// reduced-size render plan (docs/superpowers/specs/2026-12-09-export-settings-design.md).
#include "dfee/export_size.hpp"

#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void check(const bool condition, const std::string& what) {
    if (!condition) throw std::runtime_error("check failed: " + what);
}

using dfee::ExportSizeMode;
using dfee::ExportSizeSettings;

dfee::ExportSize size_of(int w, int h, ExportSizeSettings s) { return dfee::resolve_export_size(w, h, s); }

bool is(const dfee::ExportSize& r, int w, int h) { return r.width == w && r.height == h; }

void test_resolve_export_size() {
    ExportSizeSettings s;
    check(is(size_of(6000, 4000, s), 6000, 4000), "original keeps the source size");

    s.mode = ExportSizeMode::LongEdge; s.pixels = 2048;
    check(is(size_of(6000, 4000, s), 2048, 1365), "long edge 2048");
    s.mode = ExportSizeMode::ShortEdge; s.pixels = 1080;
    check(is(size_of(6000, 4000, s), 1620, 1080), "short edge 1080");
    s.mode = ExportSizeMode::Width; s.pixels = 1080;
    check(is(size_of(6000, 4000, s), 1080, 720), "width 1080, landscape");
    check(is(size_of(4000, 6000, s), 1080, 1620), "width 1080, portrait");
    s.mode = ExportSizeMode::Height; s.pixels = 1350;
    check(is(size_of(6000, 4000, s), 2025, 1350), "height 1350");
    s.mode = ExportSizeMode::Fit; s.fit_width = 2048; s.fit_height = 2048;
    check(is(size_of(6000, 4000, s), 2048, 1365), "fit within 2048 x 2048");
    s.mode = ExportSizeMode::Megapixels; s.megapixels = 12.0;
    check(is(size_of(6000, 4000, s), 4243, 2828), "12 megapixels");
    s.mode = ExportSizeMode::Percent; s.percent = 50.0;
    check(is(size_of(6000, 4000, s), 3000, 2000), "50 percent");

    s.mode = ExportSizeMode::LongEdge; s.pixels = 8000; s.dont_enlarge = true;
    const auto capped = size_of(6000, 4000, s);
    check(is(capped, 6000, 4000) && capped.limited_by_source, "don't enlarge caps at the source");
    s.dont_enlarge = false;
    check(is(size_of(6000, 4000, s), 8000, 5333), "enlarging when allowed");

    s = {};
    s.mode = ExportSizeMode::Print; s.print_width = 8.0; s.print_height = 10.0; s.dpi = 300;
    const auto print = size_of(6000, 4000, s);
    check(is(print, 3000, 2000) && print.effective_dpi == 300 && !print.limited_by_source,
          "8 x 10 in at 300 dpi turns with the photo and fits within");
    s.print_width = 20.0; s.print_height = 30.0; s.dont_enlarge = true;
    const auto big = size_of(6000, 4000, s);
    check(is(big, 6000, 4000) && big.limited_by_source && big.effective_dpi == 200,
          "20 x 30 in without enlarging prints at 200 ppi");
    s.print_width = 20.32; s.print_height = 25.4; s.print_unit = dfee::PrintUnit::Centimetres; s.dont_enlarge = true;
    check(is(size_of(6000, 4000, s), 3000, 2000), "centimetres match inches");

    s = {};
    s.mode = ExportSizeMode::Percent; s.percent = 0.001;
    check(is(size_of(10, 10, s), 1, 1), "never below one pixel");
    std::printf("test_resolve_export_size passed\n");
}

}  // namespace

int main() {
    try {
        test_resolve_export_size();
    } catch (const std::exception& ex) {
        std::cerr << "dfee_export_settings_tests exception: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
