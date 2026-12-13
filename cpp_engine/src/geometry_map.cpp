#include "dfee/geometry_map.hpp"
#include "dfee/spots.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace dfee {

std::optional<SpotMode> parse_spot_mode(const std::string_view name) {
    if (name == "auto") return SpotMode::Auto;
    if (name == "repair") return SpotMode::Repair;
    if (name == "heal") return SpotMode::Heal;
    if (name == "clone") return SpotMode::Clone;
    return std::nullopt;
}

std::string_view spot_mode_name(const SpotMode mode) {
    switch (mode) {
        case SpotMode::Repair: return "repair";
        case SpotMode::Heal: return "heal";
        case SpotMode::Clone: return "clone";
        case SpotMode::Auto: break;
    }
    return "auto";
}

std::pair<int, int> straightened_inscribed_size(const int w, const int h, const float straighten_deg) {
    const double a = std::fabs(static_cast<double>(straighten_deg)) * 3.14159265358979323846 / 180.0;
    const double sin_a = std::fabs(std::sin(a));
    const double cos_a = std::fabs(std::cos(a));
    const double side_long = std::max(w, h);
    const double side_short = std::min(w, h);
    double wr = 0.0;
    double hr = 0.0;
    if (side_short <= 2.0 * sin_a * cos_a * side_long || std::fabs(sin_a - cos_a) < 1.0e-10) {
        const double x = 0.5 * side_short;
        if (w >= h) { wr = x / sin_a; hr = x / cos_a; }
        else { wr = x / cos_a; hr = x / sin_a; }
    } else {
        const double cos_2a = cos_a * cos_a - sin_a * sin_a;
        wr = (static_cast<double>(w) * cos_a - static_cast<double>(h) * sin_a) / cos_2a;
        hr = (static_cast<double>(h) * cos_a - static_cast<double>(w) * sin_a) / cos_2a;
    }
    return {std::clamp(static_cast<int>(std::floor(wr)), 1, w), std::clamp(static_cast<int>(std::floor(hr)), 1, h)};
}

IntRect normalized_crop_rect(const int cols, const int rows, const float cx, const float cy, const float cw,
                             const float ch) {
    const int x = std::clamp(static_cast<int>(std::lround(cx * cols)), 0, cols - 1);
    const int y = std::clamp(static_cast<int>(std::lround(cy * rows)), 0, rows - 1);
    const int cwid = std::clamp(static_cast<int>(std::lround(cw * cols)), 1, cols - x);
    const int chei = std::clamp(static_cast<int>(std::lround(ch * rows)), 1, rows - y);
    return {x, y, cwid, chei};
}

namespace {

// The resolved steps of apply_geometry for one source size.
struct GeometrySteps {
    int src_w = 0;
    int src_h = 0;
    int quadrant = 0;
    int rot_w = 0;  // size after the quadrant rotation
    int rot_h = 0;
    bool straighten = false;
    double m[6] = {1, 0, 0, 0, 1, 0};  // cv::getRotationMatrix2D, forward (src -> dst)
    int rx = 0;
    int ry = 0;
    int str_w = 0;  // size after straighten
    int str_h = 0;
    bool crop = false;
    IntRect crop_rect;
};

GeometrySteps resolve(const GeometryParams& g, const int src_w, const int src_h) {
    GeometrySteps s;
    s.src_w = src_w;
    s.src_h = src_h;
    s.quadrant = ((g.rotate_quadrant % 4) + 4) % 4;
    s.rot_w = s.quadrant % 2 == 1 ? src_h : src_w;
    s.rot_h = s.quadrant % 2 == 1 ? src_w : src_h;
    s.str_w = s.rot_w;
    s.str_h = s.rot_h;
    const float straighten = std::clamp(g.straighten_deg, -45.0F, 45.0F);
    if (std::fabs(straighten) > 1.0e-3F) {
        s.straighten = true;
        // Same matrix as cv::getRotationMatrix2D(centre, -straighten, 1.0).
        const double cx = static_cast<double>(static_cast<float>(s.rot_w) / 2.0F);
        const double cy = static_cast<double>(static_cast<float>(s.rot_h) / 2.0F);
        const double angle = -static_cast<double>(straighten) * 3.14159265358979323846 / 180.0;
        const double alpha = std::cos(angle);
        const double beta = std::sin(angle);
        s.m[0] = alpha; s.m[1] = beta; s.m[2] = (1.0 - alpha) * cx - beta * cy;
        s.m[3] = -beta; s.m[4] = alpha; s.m[5] = beta * cx + (1.0 - alpha) * cy;
        std::tie(s.str_w, s.str_h) = straightened_inscribed_size(s.rot_w, s.rot_h, straighten);
        s.rx = (s.rot_w - s.str_w) / 2;
        s.ry = (s.rot_h - s.str_h) / 2;
    }
    const float cx = std::clamp(g.crop_x, 0.0F, 1.0F);
    const float cy = std::clamp(g.crop_y, 0.0F, 1.0F);
    const float cw = std::clamp(g.crop_w, 0.0F, 1.0F - cx);
    const float ch = std::clamp(g.crop_h, 0.0F, 1.0F - cy);
    if (cw > 0.0F && ch > 0.0F && (cx > 0.0F || cy > 0.0F || cw < 1.0F || ch < 1.0F)) {
        s.crop = true;
        s.crop_rect = normalized_crop_rect(s.str_w, s.str_h, cx, cy, cw, ch);
    }
    return s;
}

}  // namespace

Point2 map_source_to_output(const GeometryParams& g, const int src_w, const int src_h, const Point2 src_px) {
    if (g.is_identity() || src_w <= 0 || src_h <= 0) return src_px;
    const GeometrySteps s = resolve(g, src_w, src_h);
    double x = src_px.x;
    double y = src_px.y;
    if (g.flip_h) x = static_cast<double>(src_w - 1) - x;
    if (g.flip_v) y = static_cast<double>(src_h - 1) - y;
    // Quadrant rotation, clockwise, on a src_w x src_h frame.
    if (s.quadrant == 1) {
        const double nx = static_cast<double>(src_h - 1) - y;
        y = x;
        x = nx;
    } else if (s.quadrant == 2) {
        x = static_cast<double>(src_w - 1) - x;
        y = static_cast<double>(src_h - 1) - y;
    } else if (s.quadrant == 3) {
        const double nx = y;
        y = static_cast<double>(src_w - 1) - x;
        x = nx;
    }
    if (s.straighten) {
        const double nx = s.m[0] * x + s.m[1] * y + s.m[2];
        const double ny = s.m[3] * x + s.m[4] * y + s.m[5];
        x = nx - s.rx;
        y = ny - s.ry;
    }
    if (s.crop) {
        x -= s.crop_rect.x;
        y -= s.crop_rect.y;
    }
    return {static_cast<float>(x), static_cast<float>(y)};
}

Point2 map_output_to_source(const GeometryParams& g, const int src_w, const int src_h, const Point2 out_px) {
    if (g.is_identity() || src_w <= 0 || src_h <= 0) return out_px;
    const GeometrySteps s = resolve(g, src_w, src_h);
    double x = out_px.x;
    double y = out_px.y;
    if (s.crop) {
        x += s.crop_rect.x;
        y += s.crop_rect.y;
    }
    if (s.straighten) {
        // Invert the rigid rotation: R^T (p - t).
        const double px = x + s.rx - s.m[2];
        const double py = y + s.ry - s.m[5];
        x = s.m[0] * px + s.m[3] * py;
        y = s.m[1] * px + s.m[4] * py;
    }
    if (s.quadrant == 1) {
        const double ox = y;
        y = static_cast<double>(src_h - 1) - x;
        x = ox;
    } else if (s.quadrant == 2) {
        x = static_cast<double>(src_w - 1) - x;
        y = static_cast<double>(src_h - 1) - y;
    } else if (s.quadrant == 3) {
        const double ox = static_cast<double>(src_w - 1) - y;
        y = x;
        x = ox;
    }
    if (g.flip_h) x = static_cast<double>(src_w - 1) - x;
    if (g.flip_v) y = static_cast<double>(src_h - 1) - y;
    return {static_cast<float>(x), static_cast<float>(y)};
}

std::pair<int, int> geometry_output_size(const int width, const int height, const GeometryParams& g) {
    if (g.is_identity() || width <= 0 || height <= 0) return {width, height};
    const GeometrySteps s = resolve(g, width, height);
    if (s.crop) return {s.crop_rect.width, s.crop_rect.height};
    return {s.str_w, s.str_h};
}

}  // namespace dfee
