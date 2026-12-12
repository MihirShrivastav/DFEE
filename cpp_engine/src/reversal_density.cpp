#include "dfee/reversal_density.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace dfee {
namespace {

constexpr float kMidGrey = 0.18F;
constexpr float kContrastRange = 0.15F;
constexpr float kPushSlopePerStop = 0.12F;
constexpr float kRolloffRange = 0.30F;

std::vector<float> read_array(const FilmStockProfile& p, const std::string& key) {
    const auto it = p.numeric_arrays.find(key);
    if (it == p.numeric_arrays.end()) throw std::runtime_error("stock profile is missing " + key);
    std::vector<float> out;
    out.reserve(it->second.size());
    for (const double v : it->second) out.push_back(static_cast<float>(v));
    return out;
}

}  // namespace

ReversalDensityTables build_reversal_density_tables(const std::vector<float>& log_h,
                                                    const std::array<std::vector<float>, 3>& density,
                                                    const std::array<float, 3>& aim,
                                                    const std::array<float, 9>& crosstalk) {
    // Mirror the exposure axis so density rises with u, as the shared print tables expect.
    std::vector<float> u(log_h.rbegin(), log_h.rend());
    for (auto& v : u) v = -v;
    std::array<std::vector<float>, 3> rows;
    for (std::size_t c = 0; c < 3; ++c) {
        if (density[c].size() != log_h.size()) throw std::runtime_error("reversal density row length mismatch");
        rows[c].assign(density[c].rbegin(), density[c].rend());
    }
    ReversalDensityTables t;
    t.mirrored = build_density_tables(std::move(u), std::move(rows), aim, crosstalk);
    t.aim_u = t.mirrored.base_log_h;
    return t;
}

std::optional<ReversalDensityTables> load_reversal_density_tables(const FilmStockProfile& profile) {
    if (profile.numeric_arrays.find("reversal_density.log_h") == profile.numeric_arrays.end()) return std::nullopt;
    std::array<std::vector<float>, 3> density;
    const char* rows[3] = {"reversal_density.red", "reversal_density.green", "reversal_density.blue"};
    for (std::size_t c = 0; c < 3; ++c) density[c] = read_array(profile, rows[c]);
    const auto aim = read_array(profile, "reversal_density.aim");
    const auto xt = read_array(profile, "reversal_density.crosstalk");
    if (aim.size() != 3 || xt.size() != 9) throw std::runtime_error("reversal density tables malformed");
    std::array<float, 3> a{};
    std::array<float, 9> x{};
    std::copy(aim.begin(), aim.end(), a.begin());
    std::copy(xt.begin(), xt.end(), x.begin());
    return build_reversal_density_tables(read_array(profile, "reversal_density.log_h"), density, a, x);
}

float reversal_slope(const ReversalSettings& s) {
    return (1.0F + kContrastRange * std::clamp(s.contrast, -1.0F, 1.0F)) * (1.0F + kPushSlopePerStop * s.push_stops);
}

float reversal_log_exposure(const ReversalSettings& s, float linear) {
    float x = std::log10(std::max(linear, 1e-7F) / kMidGrey);
    if (x > 0.0F) x /= 1.0F + kRolloffRange * std::clamp(s.highlight_rolloff, -1.0F, 1.0F);
    return x * reversal_slope(s);
}

float reversal_analytical(const ReversalDensityTables& t, int channel, float log_exposure) {
    return print_analytical_at(t.mirrored, channel, t.aim_u[static_cast<std::size_t>(channel)] - log_exposure);
}

std::array<float, 3> reversal_project(const ReversalDensityTables& t, const std::array<float, 3>& dye) {
    std::array<float, 3> status_a{};
    const auto& m = t.mirrored.crosstalk;
    for (std::size_t c = 0; c < 3; ++c) status_a[c] = m[c * 3 + 0] * dye[0] + m[c * 3 + 1] * dye[1] + m[c * 3 + 2] * dye[2];
    return project_print(t.mirrored, status_a);
}

std::array<float, 3> reversal_pixel(const ReversalDensityTables& t, const ReversalSettings& s, float r, float g, float b) {
    const float v[3] = {r, g, b};
    std::array<float, 3> dye{};
    for (int c = 0; c < 3; ++c) dye[static_cast<std::size_t>(c)] = reversal_analytical(t, c, reversal_log_exposure(s, v[c]));
    return reversal_project(t, dye);
}

}  // namespace dfee
