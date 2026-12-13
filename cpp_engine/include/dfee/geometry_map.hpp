#pragma once

#include "dfee/renderer.hpp"

#include <utility>

namespace dfee {

// Pixel coordinates use pixel centres (the OpenCV convention).
struct Point2 {
    float x = 0.0F;
    float y = 0.0F;
};

struct IntRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Maps between source pixels and pixels of apply_geometry's output, following its
// order exactly: flip, quadrant rotation, straighten, crop. The size of the output
// is geometry_output_size (renderer.hpp).
[[nodiscard]] Point2 map_source_to_output(const GeometryParams& g, int src_w, int src_h, Point2 src_px);
[[nodiscard]] Point2 map_output_to_source(const GeometryParams& g, int src_w, int src_h, Point2 out_px);

// Shared with apply_geometry so the mapping cannot drift from the render.
// The largest axis-aligned rectangle inside a w x h frame rotated by straighten_deg.
[[nodiscard]] std::pair<int, int> straightened_inscribed_size(int w, int h, float straighten_deg);
[[nodiscard]] IntRect normalized_crop_rect(int cols, int rows, float cx, float cy, float cw, float ch);

}  // namespace dfee
