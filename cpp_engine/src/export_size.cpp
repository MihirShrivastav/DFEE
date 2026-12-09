#include "dfee/export_size.hpp"

#include <algorithm>
#include <cmath>

namespace dfee {

namespace {

int scaled(int side, double scale) {
    return std::max(1, static_cast<int>(std::lround(static_cast<double>(side) * scale)));
}

}  // namespace

namespace {
ExportSize resolve_uncovered(const int source_width, const int source_height, const ExportSizeSettings& s) {
    ExportSize result{.width = std::max(1, source_width), .height = std::max(1, source_height), .effective_dpi = s.dpi};
    const double w = result.width;
    const double h = result.height;
    const double long_side = std::max(w, h);
    const double short_side = std::min(w, h);
    double scale = 1.0;
    switch (s.mode) {
    case ExportSizeMode::Original: return result;
    case ExportSizeMode::LongEdge: scale = s.pixels / long_side; break;
    case ExportSizeMode::ShortEdge: scale = s.pixels / short_side; break;
    case ExportSizeMode::Width: scale = s.pixels / w; break;
    case ExportSizeMode::Height: scale = s.pixels / h; break;
    case ExportSizeMode::Fit: scale = std::min(s.fit_width / w, s.fit_height / h); break;
    case ExportSizeMode::Megapixels: scale = std::sqrt(s.megapixels * 1.0e6 / (w * h)); break;
    case ExportSizeMode::Percent: scale = s.percent / 100.0; break;
    case ExportSizeMode::Print: {
        // The print box turns with the photo: its long side goes with the photo's long side.
        const double per_unit = s.print_unit == PrintUnit::Centimetres ? s.dpi / 2.54 : static_cast<double>(s.dpi);
        const double box_long = std::max(s.print_width, s.print_height) * per_unit;
        const double box_short = std::min(s.print_width, s.print_height) * per_unit;
        scale = std::min(box_long / long_side, box_short / short_side);
        break;
    }
    case ExportSizeMode::Exact: {
        double box_w = std::max(1, s.fit_width);
        double box_h = std::max(1, s.fit_height);
        double cover = std::max(box_w / w, box_h / h);
        if (!(cover > 0.0)) return result;
        if (s.dont_enlarge && cover > 1.0) {
            // Keep the box's shape at the source's scale.
            result.limited_by_source = true;
            box_w /= cover;
            box_h /= cover;
            cover = 1.0;
        }
        const int out_w = std::max(1, static_cast<int>(std::lround(box_w)));
        const int out_h = std::max(1, static_cast<int>(std::lround(box_h)));
        result.cover_width = std::max(out_w, scaled(result.width, cover));
        result.cover_height = std::max(out_h, scaled(result.height, cover));
        result.width = out_w;
        result.height = out_h;
        return result;
    }
    }
    if (!(scale > 0.0)) return result;
    if (s.dont_enlarge && scale > 1.0) {
        result.limited_by_source = true;
        // Held at the source size, a print keeps its physical size by printing at fewer ppi.
        if (s.mode == ExportSizeMode::Print) result.effective_dpi = static_cast<int>(std::lround(s.dpi / scale));
        return result;
    }
    result.width = scaled(result.width, scale);
    result.height = scaled(result.height, scale);
    return result;
}
}  // namespace

ExportSize resolve_export_size(const int source_width, const int source_height, const ExportSizeSettings& s) {
    ExportSize result = resolve_uncovered(source_width, source_height, s);
    if (result.cover_width <= 0 || result.cover_height <= 0) {
        result.cover_width = result.width;
        result.cover_height = result.height;
    }
    return result;
}

ExportRenderPlan plan_export_render(const int cropped_width, const int cropped_height, const ExportSize& out,
                                    const double oversample, const double threshold) {
    ExportRenderPlan plan;
    const double cropped_long = std::max(cropped_width, cropped_height);
    // An exact size renders for the cover it is cropped from.
    const double out_long = std::max({out.width, out.height, out.cover_width, out.cover_height});
    if (cropped_long <= 0.0 || out_long <= 0.0) return plan;
    plan.reduced = out_long <= threshold * cropped_long;
    if (plan.reduced) plan.scale = std::min(1.0, out_long * oversample / cropped_long);
    if (plan.scale >= 1.0) {
        plan.scale = 1.0;
        plan.reduced = false;
    }
    return plan;
}

std::pair<int, int> oriented_dims(const int width, const int height, const int rotation_degrees) {
    const int quarter = (((rotation_degrees / 90) % 4) + 4) % 4;
    return quarter % 2 == 1 ? std::make_pair(height, width) : std::make_pair(width, height);
}

}  // namespace dfee
