#pragma once

// Spot removal.
//  - Repair (dust): the attenuation model of Zhou & Lin 2007, "Removal of Image
//    Artifacts Due to Sensor Dust" (CVPR): I = alpha * U, alpha colourless and smooth.
//  - Heal: Perez, Gangnet & Blake 2003, "Poisson Image Editing" (SIGGRAPH): a source
//    patch plus a membrane that interpolates the boundary difference.

#include "dfee/point2.hpp"
#include "dfee/image.hpp"

#include <cstdint>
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
// A painted stroke has a path: points as offsets from (x, y), in fractions of the
// long edge; its area is every pixel within `radius` of the polyline. An empty
// path is a round spot.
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
    std::vector<Point2> path;

    bool operator==(const Spot&) const = default;
};

[[nodiscard]] std::optional<SpotMode> parse_spot_mode(std::string_view name);
[[nodiscard]] std::string_view spot_mode_name(SpotMode mode);

// A spot in pixel units on the working image (pixel centres: x = nx * width - 0.5).
// path: a stroke's points as pixel offsets from (cx, cy); empty for a round spot.
struct SpotPx {
    float cx = 0.0F;
    float cy = 0.0F;
    float r = 0.0F;
    float feather = 0.5F;
    std::vector<Point2> path;
};
// Distance from (x, y) to the spot's shape: its centre, or its stroke's polyline.
[[nodiscard]] float spot_shape_distance(const SpotPx& spot, float x, float y);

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

// The largest spot radius, as a fraction of the long edge. It bounds the heal's
// working memory on a full-resolution export.
inline constexpr float kMaxSpotRadius = 0.15F;
// Radius capped at kMaxSpotRadius.
[[nodiscard]] SpotPx spot_to_pixels(const Spot& spot, int width, int height);
// clip_level: ring pixels at or above it make the estimate invalid.
[[nodiscard]] DustEstimate estimate_dust(const Image& linear, const SpotPx& spot, float clip_level);
// U = I / alpha, blended by opacity and the spot's feather.
void repair_dust(Image& linear, const SpotPx& spot, const DustEstimate& estimate, float opacity);

// The speck under a click. Within the search radius `search.r` around the click,
// a black (dark specks) or white (bright specks) morphological top-hat of log luma
// finds detail smaller than the search disk; a threshold scaled to the local noise
// keeps the speck, and the component nearest the click is fitted with a circle.
// Not found: nothing stands out from the noise near the click.
struct SpeckFit {
    bool found = false;
    bool dark = true;
    float cx = 0.0F;  // pixel centres, like SpotPx
    float cy = 0.0F;
    float r = 0.0F;   // covers the speck with a small margin
};
[[nodiscard]] SpeckFit find_speck(const Image& linear, const SpotPx& search);

// Dark dust specks across the whole frame, where the image is smooth enough to
// show them (sky, plain walls). Dark round blobs are maxima of the scale-normalised
// Laplacian of Gaussian of log luma (Lindeberg 1998), at a scale where the long edge
// is at most 1600 px, above each scale's own noise; ridges and edges fail the
// Hessian test of Lowe 2004; blobs near texture or strong edges, at the frame's
// border or on near-black surroundings are left out. Each is fitted with find_speck
// so its radius covers the soft shadow. sensitivity 0..1: higher finds fainter
// dust. Strongest first, at most 400.
[[nodiscard]] std::vector<SpeckFit> find_dust(const Image& linear, float sensitivity);

// The pixel offset (dx, dy) from the spot to the source patch whose surround best
// matches the spot's surround. Deterministic; the caller stores it.
// Offsets in `tried` (and candidates within the spot radius of them) are skipped,
// so repeated requests walk through the next-best sources.
[[nodiscard]] Point2 find_spot_source(const Image& linear, const SpotPx& spot, const std::vector<Point2>& tried = {});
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

// Transient memory the largest of these spots needs while healing a width x height
// image (spots heal one at a time); the export memory estimate adds it.
[[nodiscard]] std::uint64_t spot_heal_working_bytes(const std::vector<Spot>& spots, int width, int height);

// Applies the spots in list order, each to the image as healed so far.
SpotApplyReport apply_spots(Image& linear, const std::vector<Spot>& spots, float clip_level);

}  // namespace dfee
