#pragma once

// Export output size: every resize mode of the export dialog, resolved against the
// photo as cropped and rotated (docs/superpowers/specs/2026-12-09-export-settings-design.md).

namespace dfee {

enum class ExportSizeMode { Original, LongEdge, ShortEdge, Width, Height, Fit, Megapixels, Percent, Print };
enum class PrintUnit { Inches, Centimetres };

struct ExportSizeSettings {
    ExportSizeMode mode = ExportSizeMode::Original;
    int pixels = 2048;  // LongEdge, ShortEdge, Width, Height
    int fit_width = 2048;
    int fit_height = 2048;
    double megapixels = 12.0;
    double percent = 50.0;
    double print_width = 8.0;  // in print_unit
    double print_height = 10.0;
    PrintUnit print_unit = PrintUnit::Inches;
    bool dont_enlarge = true;
    int dpi = 300;
};

struct ExportSize {
    int width = 0;
    int height = 0;
    int effective_dpi = 300;        // Print mode held at the source size: the ppi it really prints at
    bool limited_by_source = false; // "don't enlarge" capped the size
};

ExportSize resolve_export_size(int source_width, int source_height, const ExportSizeSettings& settings);

}  // namespace dfee
