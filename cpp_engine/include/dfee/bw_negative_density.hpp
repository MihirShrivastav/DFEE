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
//     follows a least-squares line of CI against minutes fitted over every published row, with
//     that slope anchored at the nearest row (so the curve is continuous at the published end).
//     The target is capped against the normal development's CI, CI(normal_minutes) with
//     normal_minutes held inside the published range: a pull is held at or above
//     0.75 x CI(normal), a push at or below 1.25 x CI(normal); a pull never steepens past the
//     nearest row and a push never flattens below it (a row already past the cap is held as
//     published). A single-row family has no time trend and extrapolates unscaled. The row's
//     density above base + fog is scaled by k, D = base_fog + k * (row(log H + shift) - base_fog),
//     with the log-H shift chosen so the density at the grey exposure (bw_grey_log_h) is
//     unchanged: contrast pivots about grey, unexposed film keeps its base + fog (no fog lift on
//     a pull), and density is clamped at or above base_fog. k is refined (a few fixed-point
//     steps) until the scaled curve's own CI meets the target to 0.01 %.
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

// ---- Scan: negative density -> display (design step 4) ----
//
// One density-to-display contrast (the scan's "grade") is shared by every black-and-white
// stock; it is never set per stock. It is calibrated once, as a normal darkroom print:
//
//   - Kodak designs normal development for a negative of contrast index about 0.56-0.58
//     printed on a normal (grade 2) paper with a diffusion enlarger (Kodak's starting-point
//     development recommendations aim at CI 0.56; spec 2026-12-20-bw-negative-stage-design.md,
//     "Calibrating the grade"). kBwReferenceCI = 0.57, the middle of 0.56-0.58. [manufacturer]
//   - Grade 2 paper: ILFORD MULTIGRADE IV RC fact sheet (December 2001, p. 2): filter 2 =
//     ISO R110, i.e. log exposure range 1.05-1.14 (ISO 6846:1992 table 2), nominal 1.10.
//     Kodak POLYMAX II RC (G-26, June 2005, p. 3/4) agrees: filter 2 = R110 to R120, grade 2
//     centred on LER 1.05.                                                          [manufacturer]
//   - ISO 6846:1992 clause 6.2 defines the range between T (density 0.04 above D-min) and S
//     (0.90 of the maximum net density D_N); the introduction defines the paper's average
//     gradient as the slope of the line T-S. With D_N = 2.00 (glossy RC: Dmax about 2.05 over
//     a paper white about 0.05, as the G-26 and MULTIGRADE IV RC curves show), the average
//     gradient is (0.90 * 2.00 - 0.04) / 1.10 = 1.60.                                   [derived]
//   - A print's slope against scene log H is the paper gradient times the negative gradient:
//     kBwReferencePrintGradient = 1.60 * 0.57 = 0.912 (display log10 per scene log10 H), and
//     kBwScanGrade = kBwReferencePrintGradient / kBwReferenceCI = 1.60.                 [derived]
//   The ISO value is the T-S average gradient, not a traced mid-scale tangent: real paper
//   curves are somewhat steeper at mid-scale. No per-stock adjustment is allowed.
//
// Scan of a pixel (grey_linear_rel_mid = scene grey / 0.18):
//   log H = grey_log_h + log10(rel);  D = curve(log H)
//   pin_density = curve(grey_log_h + log10(2) * recentre_ev)       (Auto scan; 0 when off)
//   display = 0.18 * 10^(grade * (D - pin_density))                 (denser negative = brighter)
//   Black point: the unexposed film (the developed curve's lowest density, base + fog) prints
//   black. Over the first kBwBlackToeDensity of density above it the print is multiplied by
//   t * (2 - t), t = (D - D_min) / kBwBlackToeDensity, which reaches 0 at D_min with no floor
//   and joins the straight print with zero slope change in the multiplier at t = 1.
//   Above 0.18 the highlight rolloff divides log10(display / 0.18) by 1 + 0.30 * rolloff, as
//   the reversal stage does.
//   White point: the paper's highlight toe, shared by every stock. Above kBwPaperToeStart the
//   print approaches paper white (display 1) as s + (1 - s) * (1 - exp(-(y - s) / (1 - s))):
//   value and slope continuous at the start, strictly increasing, slope -> 0, never past 1.
//   The result is clamped to [0, 1].
//
// kBwPaperToeStart = 0.50, a print density of 0.30 above paper white (10^-0.30). The grade-2
// curves of ILFORD MULTIGRADE IV RC (fact sheet, December 2001, p. 2) and Kodak POLYMAX II RC
// (G-26, p. 7) bend from the straight line into the toe over roughly their lowest 0.3 density
// above D-min; ISO 6846:1992 puts the lightest printable highlight (point T) at 0.04 above
// D-min, inside that toe. Read from the curves' shape, not traced.               [authored]
// It sits well above mid-grey (0.18), so grey and the mid-scale slope are untouched.
inline constexpr float kBwReferenceCI = 0.57F;
inline constexpr float kBwReferencePaperGradient = 1.60F;
inline constexpr float kBwReferencePrintGradient = kBwReferencePaperGradient * kBwReferenceCI;
inline constexpr float kBwScanGrade = kBwReferencePrintGradient / kBwReferenceCI;
// ISO 6 speed point: 0.10 above base + fog is the first printable shadow density (Zone I);
// below it the print falls to the paper's black.                                        [authored]
inline constexpr float kBwBlackToeDensity = 0.10F;
// Display value where the paper's highlight toe starts (see the scan comment).        [authored]
inline constexpr float kBwPaperToeStart = 0.50F;

struct BwScanSettings {
    float contrast = 0.0F;           // -1..1, scales the grade by +-15 %
    float highlight_rolloff = 0.0F;  // -1..1, as ReversalSettings
    float push_stops = 0.0F;         // -2..2
    float recentre_ev = 0.0F;        // Auto scan; 0 when off
};

struct BwDevelopedCurve {            // built once per plan
    std::vector<float> log_h, density;   // the curve at the selected development time
    float pin_density = 0.0F;            // density printed at display mid-grey
    float grade = 0.0F;                  // kBwScanGrade * (1 + 0.15 * contrast)
    float highlight_rolloff = 0.0F;
    float grey_log_h = 0.0F;
};

// Samples the curve developed for settings.push_stops once (uniform log H steps over the
// stage's range) and resolves the scan constants.
[[nodiscard]] BwDevelopedCurve bw_develop(const BwNegativeTables& t, const BwScanSettings& s);

// The sampled developed curve at absolute log10 H: linear between samples, flat beyond.
[[nodiscard]] float bw_curve_density(const BwDevelopedCurve& c, float log_h);

// Scene grey / 0.18 -> display linear in [0, 1]. See the scan comment above.
[[nodiscard]] float bw_scan_pixel(const BwDevelopedCurve& c, float grey_linear_rel_mid);

}  // namespace dfee
