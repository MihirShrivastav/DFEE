#pragma once
// Density-domain black-and-white negative: the stock's published characteristic-curve family
// (one curve per development time), the Push/Pull -> development-time table, and the
// developed curve D(log H) at any time.
//
// Data and method: docs/film-look-development/<stock>-bw-negative-data.md; design:
// docs/superpowers/specs/2026-12-20-bw-negative-stage-design.md, steps 2 and 3.
//
// Developed curve at `minutes`:
//   - Each published row is a monotone (Fritsch-Carlson) cubic over log H, flat beyond the
//     ends, as print_density_at.
//   - Between published times: linear in minutes at constant log H.
//   - Beyond the published range: the nearest row, contrast-scaled. The target contrast index
//     is extrapolated linearly in minutes from the two nearest rows; the ratio target / CI of
//     the nearest row is capped to [0.75, 1.25] (a single-row family has no time trend and
//     extrapolates with ratio 1). The ratio k scales the row's density above base + fog,
//     D = base_fog + k * (row(log H + shift) - base_fog), with the log-H shift chosen so the
//     density at the grey exposure (bw_grey_log_h) is unchanged: contrast pivots about grey,
//     unexposed film keeps its base + fog (no fog lift on a pull), and density is clamped at or
//     above base_fog. Every gradient is scaled by exactly k, so for a toe-then-straight curve
//     the realised CI lies within k times the nearest row's.
//
// Contrast index: bw_contrast_index is the mean gradient over a fixed 2.0 log-H window
// starting where the curve is 0.1 above its own base + fog (its density at the lowest log H).
// It approximates Kodak's contrast index (which uses an arc construction from the same 0.1
// point); it is the same fixed-window gradient tools/bw_datasheet_data.py prints.
//
// Grey exposure: ISO 6 defines the speed point H_m = 0.8 / S lux-s (density 0.10 above base +
// fog); the meter calibration of ISO 2720 (K = 12.5) puts a metered mid-grey at about
// H_g = 8 / S lux-s, ten times H_m. So mid-grey sits 1.0 log H (about 3 1/3 stops) above the
// speed point: bw_grey_log_h = log10(0.8 / speed_iso) + 1.0.
//
// Scalar API: tangents are recomputed per call. Image stages should sample bw_density_at
// into a table once per render (the development time is fixed per render).
#include "dfee/profile.hpp"

#include <array>
#include <optional>
#include <vector>

namespace dfee {

struct BwNegativeTables {
    std::vector<float> log_h;                  // increasing, absolute log10 lux-s
    std::vector<float> minutes;                // increasing
    std::vector<std::vector<float>> density;   // [time][log_h], base+fog included
    float base_fog = 0.0F;
    float normal_minutes = 0.0F;
    std::array<float, 5> push_minutes{};       // stops -2..+2
    float speed_iso = 100.0F;
};

// bw_negative_density.* from a stock profile: log_h, development_minutes, density (flat,
// row-major, one row per time), base_fog, normal_minutes, push_minutes (5), speed_iso.
// nullopt when the stock has no bw_negative_density keys; throws std::runtime_error naming
// the key when the block is present but malformed.
[[nodiscard]] std::optional<BwNegativeTables> load_bw_negative_tables(const FilmStockProfile& profile);

// Validates and assembles the tables. Throws std::runtime_error (message starting
// "bw_negative_density") on mismatched row lengths, non-increasing log_h or minutes, a row
// whose density falls with exposure, or non-positive / non-finite scalars.
[[nodiscard]] BwNegativeTables build_bw_negative_tables(std::vector<float> log_h, std::vector<float> minutes,
                                                        std::vector<std::vector<float>> density, float base_fog,
                                                        float normal_minutes, std::array<float, 5> push_minutes,
                                                        float speed_iso);

// Development time for Push/Pull in stops: piecewise linear through push_minutes at -2..+2,
// held at the ends beyond that range.
[[nodiscard]] float bw_development_minutes(const BwNegativeTables& t, float push_stops);

// Diffuse density (base + fog included) of the negative developed for `minutes`, at absolute
// log10 exposure `log_h`. See the header comment for interpolation and extrapolation.
[[nodiscard]] float bw_density_at(const BwNegativeTables& t, float minutes, float log_h);

// Fixed-window contrast index of the curve developed for `minutes` (see the header comment;
// approximates Kodak's CI). 0 when the curve never rises 0.1 above its base + fog.
[[nodiscard]] float bw_contrast_index(const BwNegativeTables& t, float minutes);

// Absolute log10 exposure of a metered mid-grey: log10(0.8 / speed_iso) + 1.0.
[[nodiscard]] float bw_grey_log_h(const BwNegativeTables& t);

}  // namespace dfee
