#pragma once

// Spot removal.
//  - Repair (dust): the attenuation model of Zhou & Lin 2007, "Removal of Image
//    Artifacts Due to Sensor Dust" (CVPR): I = alpha * U, alpha colourless and smooth.
//  - Heal: Perez, Gangnet & Blake 2003, "Poisson Image Editing" (SIGGRAPH): a source
//    patch plus a membrane that interpolates the boundary difference.

#include "dfee/point2.hpp"
#include "dfee/image.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dfee {

// How a spot is removed. Auto picks Repair for thin, colourless dust shadows and
// Heal otherwise; Clone copies the source patch without blending.
enum class SpotMode { Auto, Repair, Heal, Clone };

// One spot, in normalised source coordinates: after EXIF orientation, before
// crop/straighten/rotate/flip. Positions are fractions of width and height;
// radius and source offset are fractions of the long edge.
struct Spot {
    std::string id;
    std::string origin = "manual";  // manual | detected
    float x = 0.0F;
    float y = 0.0F;
    float radius = 0.0F;
    SpotMode mode = SpotMode::Auto;
    float source_dx = 0.0F;
    float source_dy = 0.0F;
    float feather = 0.5F;
    float opacity = 1.0F;

    bool operator==(const Spot&) const = default;
};

[[nodiscard]] std::optional<SpotMode> parse_spot_mode(std::string_view name);
[[nodiscard]] std::string_view spot_mode_name(SpotMode mode);

// A spot in pixel units on the working image (pixel centres: x = nx * width - 0.5).
struct SpotPx {
    float cx = 0.0F;
    float cy = 0.0F;
    float r = 0.0F;
    float feather = 0.5F;
};

// Dust attenuation estimate. alpha is the per-pixel (luma) attenuation over the
// spot's bounding box [box_x, box_x + box_w) x [box_y, box_y + box_h), row-major;
// 1 outside the disk.
struct DustEstimate {
    bool valid = false;
    float alpha_min = 1.0F;
    float alpha_spread = 0.0F;
    std::vector<float> alpha;
    int box_x = 0;
    int box_y = 0;
    int box_w = 0;
    int box_h = 0;
};

[[nodiscard]] SpotPx spot_to_pixels(const Spot& spot, int width, int height);
// clip_level: ring pixels at or above it make the estimate invalid.
[[nodiscard]] DustEstimate estimate_dust(const Image& linear, const SpotPx& spot, float clip_level);
// U = I / alpha, blended by opacity and the spot's feather.
void repair_dust(Image& linear, const SpotPx& spot, const DustEstimate& estimate, float opacity);

// The pixel offset (dx, dy) from the spot to the source patch whose surround best
// matches the spot's surround. Deterministic; the caller stores it.
[[nodiscard]] Point2 find_spot_source(const Image& linear, const SpotPx& spot);
// Source patch plus the Poisson membrane of the boundary difference, feathered.
void heal_spot(Image& linear, const SpotPx& spot, Point2 offset_px, float opacity);
// Source patch copied as is, feathered.
void clone_spot(Image& linear, const SpotPx& spot, Point2 offset_px, float opacity);

struct SpotApplyReport {
    int repaired = 0;
    int healed = 0;
    int cloned = 0;
    int skipped = 0;
    std::vector<std::string> modes;  // per spot, in order: repair | heal | clone | skipped
};

// Applies the spots in list order, each to the image as healed so far.
SpotApplyReport apply_spots(Image& linear, const std::vector<Spot>& spots, float clip_level);

}  // namespace dfee
