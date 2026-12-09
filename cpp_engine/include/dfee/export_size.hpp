#pragma once

#include <utility>

// Export output size: every resize mode of the export dialog, resolved against the
// photo as cropped and rotated (docs/superpowers/specs/2026-12-09-export-settings-design.md).

namespace dfee {

// Exact: exactly fit_width x fit_height; the photo fills the box and the overflow is cropped
// evenly from both sides (never stretched).
enum class ExportSizeMode { Original, LongEdge, ShortEdge, Width, Height, Fit, Megapixels, Percent, Print, Exact };
enum class PrintUnit { Inches, Centimetres };

struct ExportSizeSettings {
    ExportSizeMode mode = ExportSizeMode::Original;
    int pixels = 2048;  // LongEdge, ShortEdge, Width, Height
    int fit_width = 2048;   // Fit, Exact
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
    int cover_width = 0;            // the size to resample to before a centre crop (Exact);
    int cover_height = 0;           // equal to width x height in every other mode
};

// Render at reduced size when the output is well below the cropped frame: the long edge
// renders at oversample x the output's, so grain and fine detail survive the final resample.
struct ExportRenderPlan {
    double scale = 1.0;
    bool reduced = false;
};

// reduced when out.long <= threshold * cropped.long; scale = min(1, out.long * oversample / cropped.long).
ExportRenderPlan plan_export_render(int cropped_width, int cropped_height, const ExportSize& out, double oversample = 1.5,
                              double threshold = 0.70);

// Width and height after a quarter-turn rotation: 90 and 270 swap them.
std::pair<int, int> oriented_dims(int width, int height, int rotation_degrees);

ExportSize resolve_export_size(int source_width, int source_height, const ExportSizeSettings& settings);

}  // namespace dfee
