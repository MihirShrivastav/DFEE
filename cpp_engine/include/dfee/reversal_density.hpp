#pragma once
// Density-domain slide model (color reversal film), sharing the print-density core.
//
// A slide is the positive: each dye layer's density falls with exposure, from D-max in the
// shadows to clear film in the highlights. Chain per pixel:
//   1. scene-linear working RGB -> log10 exposure about mid-grey, per channel;
//   2. Highlights roll-off (compresses above grey only), then slope (Contrast, Push/Pull);
//   3. each layer's analytical density from the data-sheet curve, read on a mirrored
//      exposure axis u = -log10 H so the shared tables rise with u;
//   4. Status A integral density = crosstalk * analytical;
//   5. projection as the print stage: the aim grey -> display 0.18, clear film -> about 1,
//      D-max -> near black. No floor, no fog lift.
// Data and method: docs/film-look-development/<stock>-reversal-data.md.
#include "dfee/print_density.hpp"
#include "dfee/profile.hpp"

#include <array>
#include <optional>
#include <vector>

namespace dfee {

struct ReversalDensityTables {
    PrintDensityTables mirrored;              // log_h holds u = -log10 H, increasing
    std::array<float, 3> aim_u{0, 0, 0};      // u per layer at which the aim grey is formed
};

struct ReversalSettings {
    float contrast = 0.0F;            // -1..1: slope x (1 +/- 0.15)
    float highlight_rolloff = 0.0F;   // -1..1: + compresses exposure above grey
    float push_stops = 0.0F;          // Push/Pull: slope x (1 + 0.12 per stop)
};

// From data-sheet arrays: log_h increasing (log10 H), Status A density per channel falling
// with exposure, the Status A aim of an 18 % grey, crosstalk rows R G B, cols C M Y.
[[nodiscard]] ReversalDensityTables build_reversal_density_tables(const std::vector<float>& log_h,
                                                                  const std::array<std::vector<float>, 3>& density,
                                                                  const std::array<float, 3>& aim,
                                                                  const std::array<float, 9>& crosstalk);
// reversal_density.* from a stock profile; nullopt when the stock has no tables.
// Throws std::runtime_error when the tables are present but malformed.
[[nodiscard]] std::optional<ReversalDensityTables> load_reversal_density_tables(const FilmStockProfile& profile);

// Slope applied to log exposure about grey.
[[nodiscard]] float reversal_slope(const ReversalSettings& settings);
// Log10 exposure about grey after Highlights roll-off and slope.
[[nodiscard]] float reversal_log_exposure(const ReversalSettings& settings, float linear);
// Per-layer analytical density for a shaped log exposure (see reversal_log_exposure).
[[nodiscard]] float reversal_analytical(const ReversalDensityTables& tables, int channel, float log_exposure);
// Analytical densities -> display-linear RGB (crosstalk, then projection).
[[nodiscard]] std::array<float, 3> reversal_project(const ReversalDensityTables& tables, const std::array<float, 3>& analytical);
// The whole chain for one scene-linear pixel (mid-grey 0.18) -> display-linear RGB.
[[nodiscard]] std::array<float, 3> reversal_pixel(const ReversalDensityTables& tables, const ReversalSettings& settings,
                                                  float r, float g, float b);

}  // namespace dfee
