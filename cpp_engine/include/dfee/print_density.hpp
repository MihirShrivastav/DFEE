#pragma once
// Density-domain print model (print_pipeline: print_density_v1), used for Kodak 2383.
//
// Chain per pixel:
//   1. film-stage output -> scene exposure, by inverting the camera stock's tone curve
//      (the film stage maps luminance only; colour rides along as channel ratios);
//   2. exposure -> reference camera-negative density (slope gamma_negative, mid-grey at 0);
//   3. printer lights in printer points (0.025 log10 E each) -> print log exposure;
//   4. print layer curves: each dye's analytical density from its own layer's exposure,
//      then Status A integral density = crosstalk * analytical;
//   5. projection: transmittance relative to clear base, then a power view transform
//      that puts the LAD grey (visual density 1.0) at display 0.18 and clear base near 1.
// Data and method: docs/film-look-development/kodak-2383-print-data.md.
#include "dfee/characteristic_curve.hpp"
#include "dfee/image.hpp"
#include "dfee/profile.hpp"

#include <array>
#include <vector>

namespace dfee {

struct PrintDensityTables {
    std::vector<float> log_h;                       // relative log10 exposure, increasing
    std::array<std::vector<float>, 3> density;      // Status A integral density, neutral exposure, R G B
    std::array<std::vector<float>, 3> analytical;   // per-dye analytical density (crosstalk removed)
    std::array<float, 3> lad{1.09F, 1.06F, 1.03F};  // Status A aim of a mid-grey negative
    std::array<float, 9> crosstalk{1, 0, 0, 0, 1, 0, 0, 0, 1};  // rows R G B channel, cols C M Y dye
    std::array<float, 3> base_log_h{0, 0, 0};       // print exposure that prints a mid-grey negative at LAD
};

// Reads density.* from a print profile and derives the analytical curves and base timing.
// Throws std::runtime_error if the tables are missing or malformed.
[[nodiscard]] PrintDensityTables load_print_density_tables(const PrintStockProfile& profile);
// The same from arrays: log_h increasing, Status A density of a neutral exposure per channel,
// the Status A aim that projects to display mid-grey, and the crosstalk (rows R G B, cols C M Y).
[[nodiscard]] PrintDensityTables build_density_tables(std::vector<float> log_h, std::array<std::vector<float>, 3> density,
                                                      const std::array<float, 3>& aim, const std::array<float, 9>& crosstalk);
// Per-dye analytical density at a layer log exposure (monotone cubic, flat beyond the ends).
[[nodiscard]] float print_analytical_at(const PrintDensityTables& tables, int channel, float log_h);

// Status A integral density of the neutral-exposure table (monotone cubic, flat beyond the ends).
[[nodiscard]] float print_density_at(const PrintDensityTables& tables, int channel, float log_h);
// Inverse of print_density_at (bisection); clamps to the table's range.
[[nodiscard]] float print_log_h_for_density(const PrintDensityTables& tables, int channel, float density);

struct NegativeInversion {
    CharacteristicCurve curve;          // the camera stock's tone curve
    float scene_midtone_anchor = 0.18F;
    float scene_exposure_shift = 0.0F;
    float tone_strength = 1.0F;         // FilmResponsePlan::tone_response_strength
    float shadow_lift = 0.0F;           // FilmResponsePlan::shadow_lift_norm
    float headroom_weight = 0.0F;       // Film exposure headroom: smoothstep(0, 1, material EV) when preserved
    float gamma_negative = 0.60F;       // ECN-2 camera negative slope
};

// Film-output linear luminance -> scene exposure in stops from mid-grey, inverting the
// film stage's own blend in perceptual tone: out = in + k' * (curve - in), where k' rises
// toward 1 in the highlights when Film exposure headroom is preserved, then Shadows.
[[nodiscard]] float invert_film_tone(const NegativeInversion& inversion, float luma_linear);
// Per-channel negative density relative to the mid-grey negative (mid-grey = 0).
[[nodiscard]] std::array<float, 3> negative_density(const NegativeInversion& inversion, float r, float g, float b);

struct PrintSettings {
    float density_points = 0.0F;   // + = more light = darker print
    float light_c = 0.0F;          // + = more cyan in the print (more red light)
    float light_m = 0.0F;          // + = more magenta (more green light)
    float light_y = 0.0F;          // + = more yellow (more blue light)
    std::array<float, 3> auto_log_h{0.0F, 0.0F, 0.0F};  // auto timing offset; 0 when off
    float contrast = 0.0F;         // -100..100: print slope about LAD x (1 +/- 0.15)
    float paper_black = 0.0F;      // -100..100: deeper / softer approach to D-max (D-max kept)
};

// Print log exposure per layer for a negative density.
[[nodiscard]] std::array<float, 3> print_log_h(const PrintDensityTables& tables, const PrintSettings& settings,
                                               const std::array<float, 3>& negative);
// Print Status A integral density for a negative density.
[[nodiscard]] std::array<float, 3> print_status_a(const PrintDensityTables& tables, const PrintSettings& settings,
                                                  const std::array<float, 3>& negative);
// Status A density -> display linear RGB.
[[nodiscard]] std::array<float, 3> project_print(const PrintDensityTables& tables, const std::array<float, 3>& status_a);
// Auto timing (integrate to grey): the print exposure offset per layer that makes the
// frame's weighted mean negative density print at LAD. Weights favour the centre
// (Gaussian, sigma 0.35 of the short side) and damp strongly coloured areas
// (1 / (1 + 4 * density spread)) so one dominant colour does not swing the balance.
[[nodiscard]] std::array<float, 3> auto_timing_log_h(const PrintDensityTables& tables, const NegativeInversion& inversion,
                                                     const Image& film_output);
// The print stage over an image. strength blends input and print in perceptual tone;
// 0 returns the input unchanged.
[[nodiscard]] Image apply_print_density(const Image& film_output, const PrintDensityTables& tables,
                                        const NegativeInversion& inversion, const PrintSettings& settings, float strength);
// The whole chain for one film-output pixel.
[[nodiscard]] std::array<float, 3> print_pixel(const PrintDensityTables& tables, const NegativeInversion& inversion,
                                               const PrintSettings& settings, float r, float g, float b);

}  // namespace dfee
