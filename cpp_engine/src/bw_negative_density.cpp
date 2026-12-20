#include "dfee/bw_negative_density.hpp"

#include "dfee/monotone_cubic.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace dfee {
namespace {

// Mid-grey above the ISO 6 speed point, in log10 H: H_g = 8 / S (ISO 2720 meter calibration,
// K = 12.5) against H_m = 0.8 / S (ISO 6), a ratio of 10, about 3 1/3 stops.
constexpr float kGreyAboveSpeedPoint = 1.0F;
constexpr float kSpeedPointRise = 0.10F;     // contrast-index window starts 0.1 above base + fog
constexpr float kContrastWindow = 2.0F;      // ... and spans 2.0 log H
// Extrapolation caps, as a ratio of the normal development's CI: above the last published time
// and below the first.
constexpr float kMaxContrastRatio = 1.25F;
constexpr float kMinContrastRatio = 0.75F;
constexpr int kMaxScaleIterations = 12;      // refinement of k toward the target CI
constexpr float kScaleTolerance = 1e-4F;     // ... relative
constexpr float kSearchMargin = 5.0F;        // log H searched beyond the table for the CI window
// Scan (see the header): Film contrast and Highlight rolloff ranges as ReversalSettings.
constexpr float kScanContrastRange = 0.15F;
constexpr float kRolloffRange = 0.30F;
constexpr float kMidGrey = 0.18F;
constexpr float kLog10Two = 0.30103F;
constexpr float kMinRelative = 1e-30F;
// Developed-curve sampling: the stage's LUT spans -6..+3 log H about grey and Auto scan moves
// the pin by at most 3 stops (0.9 log H), so -8..+5 covers both with margin. 0.005 log H steps.
constexpr float kSampleBelowGrey = 8.0F;
constexpr float kSampleAboveGrey = 5.0F;
constexpr float kSampleStep = 0.005F;

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("bw_negative_density: " + what); }

const char* const kPrefix = "bw_negative_density.";

std::vector<float> read_array(const FilmStockProfile& p, const std::string& name) {
    const std::string key = kPrefix + name;
    const auto it = p.numeric_arrays.find(key);
    if (it == p.numeric_arrays.end()) throw std::runtime_error("stock profile is missing " + key);
    std::vector<float> out;
    out.reserve(it->second.size());
    for (const double v : it->second) out.push_back(static_cast<float>(v));
    return out;
}

float read_value(const FilmStockProfile& p, const std::string& name) {
    const std::string key = kPrefix + name;
    const auto it = p.numeric_values.find(key);
    if (it == p.numeric_values.end()) throw std::runtime_error("stock profile is missing " + key);
    return static_cast<float>(it->second);
}

template <typename Map>
bool has_block_key(const Map& map) {
    return std::any_of(map.begin(), map.end(), [](const auto& kv) { return kv.first.rfind(kPrefix, 0) == 0; });
}

// One published curve: a monotone cubic over log H, flat beyond the ends.
struct Row {
    const std::vector<float>* x = nullptr;
    const std::vector<float>* y = nullptr;
    std::vector<float> m;
    float operator()(float v) const { return detail::hermite(*x, *y, m, v); }
};

Row make_row(const BwNegativeTables& t, std::size_t i) {
    Row r;
    r.x = &t.log_h;
    r.y = &t.density[i];
    r.m = detail::monotone_tangents(t.log_h, t.density[i]);
    return r;
}

// Mean gradient over kContrastWindow log H from the point kSpeedPointRise above the curve's
// own base + fog (its density at the low end). 0 when the curve never rises that far.
template <typename F>
float window_gradient(const F& f, const BwNegativeTables& t) {
    const float lo = t.log_h.front() - kSearchMargin;
    const float hi = t.log_h.back() + kSearchMargin;
    const float target = f(lo) + kSpeedPointRise;
    if (f(hi) < target) return 0.0F;
    const float x = detail::bisect_increasing(f, target, lo, hi);
    return (f(x + kContrastWindow) - f(x)) / kContrastWindow;
}

// The curve developed for a given time: a blend of two rows, or one row contrast-scaled.
struct Developed {
    Row a;
    Row b;
    float w = 0.0F;           // blend toward b
    bool scaled = false;      // beyond the published range: a, contrast-scaled
    float k = 1.0F;           // density-above-base_fog scale
    float shift = 0.0F;       // log H shift that keeps the grey density
    float base_fog = 0.0F;

    float operator()(float v) const {
        if (scaled) return std::max(base_fog, base_fog + k * (a(v + shift) - base_fog));
        const float da = a(v);
        return w <= 0.0F ? da : da + w * (b(v) - da);
    }
};

Developed develop(const BwNegativeTables& t, float minutes) {
    Developed d;
    d.base_fog = t.base_fog;
    const std::size_t n = t.minutes.size();
    const bool below = minutes < t.minutes.front();
    const bool above = minutes > t.minutes.back();
    if (!below && !above) {
        if (n == 1 || minutes >= t.minutes.back()) {
            d.a = make_row(t, n - 1);
            return d;
        }
        const auto it = std::upper_bound(t.minutes.begin(), t.minutes.end(), minutes);
        const std::size_t i = static_cast<std::size_t>(it - t.minutes.begin()) - 1U;
        d.a = make_row(t, i);
        d.b = make_row(t, i + 1);
        d.w = (minutes - t.minutes[i]) / (t.minutes[i + 1] - t.minutes[i]);
        return d;
    }
    const std::size_t nearest = below ? 0U : n - 1U;
    d.a = make_row(t, nearest);
    if (n == 1) return d;   // no time trend to extrapolate from: the one published curve
    const float ci_near = window_gradient(d.a, t);
    if (!(ci_near > 0.0F)) return d;
    // Least-squares CI-vs-time slope over every published row.
    std::vector<float> ci(n);
    float m_mean = 0.0F;
    float c_mean = 0.0F;
    for (std::size_t r = 0; r < n; ++r) {
        ci[r] = r == nearest ? ci_near : window_gradient(make_row(t, r), t);
        m_mean += t.minutes[r] / static_cast<float>(n);
        c_mean += ci[r] / static_cast<float>(n);
    }
    float sxy = 0.0F;
    float sxx = 0.0F;
    for (std::size_t r = 0; r < n; ++r) {
        sxy += (t.minutes[r] - m_mean) * (ci[r] - c_mean);
        sxx += (t.minutes[r] - m_mean) * (t.minutes[r] - m_mean);
    }
    const float per_minute = sxy / sxx;
    // The trend is anchored at the nearest row, so the curve is continuous at the published end.
    const float trend = ci_near + per_minute * (minutes - t.minutes[nearest]);
    // Cap against the normal development's CI (normal_minutes held inside the published range).
    const float ci_normal =
        window_gradient(develop(t, std::clamp(t.normal_minutes, t.minutes.front(), t.minutes.back())), t);
    // A pull never steepens past the nearest row, a push never flattens below it.
    const float ci_target = below ? std::min(ci_near, std::max(trend, kMinContrastRatio * ci_normal))
                                  : std::max(ci_near, std::min(trend, kMaxContrastRatio * ci_normal));
    if (!(ci_target != ci_near)) return d;
    d.scaled = true;
    // Pivot about grey: find where the row's density above base_fog is e(grey) / k.
    const float grey = bw_grey_log_h(t);
    const float above_fog = d.a(grey) - t.base_fog;
    const auto set_k = [&](float k) {
        d.k = k;
        d.shift = 0.0F;
        if (above_fog > 0.0F && k != 1.0F) {
            const float x = detail::bisect_increasing(d.a, t.base_fog + above_fog / k, t.log_h.front(), t.log_h.back());
            d.shift = x - grey;
        }
    };
    // k scales every gradient, but the CI window also moves with k: refine k until the scaled
    // curve's own CI meets the target.
    float k = ci_target / ci_near;
    for (int iter = 0; iter < kMaxScaleIterations; ++iter) {
        set_k(k);
        const float realised = window_gradient(d, t);
        if (!(realised > 0.0F) || std::abs(realised - ci_target) <= kScaleTolerance * ci_target) break;
        k *= ci_target / realised;
    }
    return d;
}

bool finite_positive(float v) { return std::isfinite(v) && v > 0.0F; }

}  // namespace

BwNegativeTables build_bw_negative_tables(std::vector<float> log_h, std::vector<float> minutes,
                                          std::vector<std::vector<float>> density, float base_fog,
                                          float normal_minutes, std::array<float, 5> push_minutes, float speed_iso) {
    if (log_h.size() < 2) fail("log_h needs at least 2 points");
    for (std::size_t i = 0; i < log_h.size(); ++i) {
        if (!std::isfinite(log_h[i]) || (i > 0 && !(log_h[i] > log_h[i - 1]))) fail("log_h must be finite and increase");
    }
    if (minutes.empty()) fail("development_minutes is empty");
    for (std::size_t i = 0; i < minutes.size(); ++i) {
        if (!finite_positive(minutes[i]) || (i > 0 && !(minutes[i] > minutes[i - 1])))
            fail("development_minutes must be positive and increase");
    }
    if (density.size() != minutes.size()) fail("density needs one row per development time");
    for (const auto& row : density) {
        if (row.size() != log_h.size()) fail("density row length mismatch with log_h");
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (!std::isfinite(row[i]) || (i > 0 && row[i] < row[i - 1])) fail("density rows must be finite and not fall with exposure");
        }
    }
    if (!std::isfinite(base_fog) || base_fog < 0.0F) fail("base_fog must be finite and non-negative");
    if (!finite_positive(normal_minutes)) fail("normal_minutes must be positive");
    if (!finite_positive(speed_iso)) fail("speed_iso must be positive");
    for (std::size_t i = 0; i < push_minutes.size(); ++i) {
        if (!finite_positive(push_minutes[i]) || (i > 0 && push_minutes[i] < push_minutes[i - 1]))
            fail("push_minutes must be positive and not fall with push");
    }
    BwNegativeTables t;
    t.log_h = std::move(log_h);
    t.minutes = std::move(minutes);
    t.density = std::move(density);
    t.base_fog = base_fog;
    t.normal_minutes = normal_minutes;
    t.push_minutes = push_minutes;
    t.speed_iso = speed_iso;
    return t;
}

std::optional<BwNegativeTables> load_bw_negative_tables(const FilmStockProfile& profile) {
    if (!has_block_key(profile.numeric_arrays) && !has_block_key(profile.numeric_values) &&
        !has_block_key(profile.string_values)) {
        return std::nullopt;
    }
    auto log_h = read_array(profile, "log_h");
    auto minutes = read_array(profile, "development_minutes");
    const auto flat = read_array(profile, "density");
    const auto push = read_array(profile, "push_minutes");
    if (push.size() != 5) fail("push_minutes must have 5 values (stops -2..+2), has " + std::to_string(push.size()));
    if (flat.size() != minutes.size() * log_h.size()) {
        fail("density has " + std::to_string(flat.size()) + " values, expected development_minutes x log_h = " +
             std::to_string(minutes.size() * log_h.size()));
    }
    std::vector<std::vector<float>> density(minutes.size());
    for (std::size_t r = 0; r < minutes.size(); ++r) {
        const auto first = flat.begin() + static_cast<std::ptrdiff_t>(r * log_h.size());
        density[r].assign(first, first + static_cast<std::ptrdiff_t>(log_h.size()));
    }
    std::array<float, 5> push_minutes{};
    std::copy(push.begin(), push.end(), push_minutes.begin());
    return build_bw_negative_tables(std::move(log_h), std::move(minutes), std::move(density), read_value(profile, "base_fog"),
                                    read_value(profile, "normal_minutes"), push_minutes, read_value(profile, "speed_iso"));
}

float bw_development_minutes(const BwNegativeTables& t, float push_stops) {
    const float s = std::isfinite(push_stops) ? std::clamp(push_stops, -2.0F, 2.0F) : 0.0F;
    const float f = s + 2.0F;
    const std::size_t i = std::min(static_cast<std::size_t>(f), std::size_t{3});
    const float frac = f - static_cast<float>(i);
    return t.push_minutes[i] + (t.push_minutes[i + 1] - t.push_minutes[i]) * frac;
}

float bw_density_at(const BwNegativeTables& t, float minutes, float log_h) { return develop(t, minutes)(log_h); }

float bw_contrast_index(const BwNegativeTables& t, float minutes) { return window_gradient(develop(t, minutes), t); }

float bw_grey_log_h(const BwNegativeTables& t) { return std::log10(0.8F / t.speed_iso) + kGreyAboveSpeedPoint; }

BwDevelopedCurve bw_develop(const BwNegativeTables& t, const BwScanSettings& s) {
    BwDevelopedCurve c;
    c.grey_log_h = bw_grey_log_h(t);
    const auto finite_or_zero = [](float v) { return std::isfinite(v) ? v : 0.0F; };
    c.grade = kBwScanGrade * (1.0F + kScanContrastRange * std::clamp(finite_or_zero(s.contrast), -1.0F, 1.0F));
    c.highlight_rolloff = std::clamp(finite_or_zero(s.highlight_rolloff), -1.0F, 1.0F);
    // The development time is fixed per plan: build the developed curve once (the CI solve and
    // bisection run here, not per sample) and sample it on a uniform log H grid.
    const Developed curve = develop(t, bw_development_minutes(t, finite_or_zero(s.push_stops)));
    const float lo = c.grey_log_h - kSampleBelowGrey;
    const int n = static_cast<int>(std::lround((kSampleBelowGrey + kSampleAboveGrey) / kSampleStep)) + 1;
    c.log_h.resize(static_cast<std::size_t>(n));
    c.density.resize(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const float x = lo + kSampleStep * static_cast<float>(i);
        c.log_h[static_cast<std::size_t>(i)] = x;
        c.density[static_cast<std::size_t>(i)] = curve(x);
    }
    c.pin_density = bw_curve_density(c, c.grey_log_h + kLog10Two * finite_or_zero(s.recentre_ev));
    return c;
}

float bw_curve_density(const BwDevelopedCurve& c, float log_h) {
    if (c.log_h.empty()) return 0.0F;
    if (!(log_h > c.log_h.front())) return c.density.front();   // also NaN: the unexposed end
    if (log_h >= c.log_h.back()) return c.density.back();
    const auto it = std::upper_bound(c.log_h.begin(), c.log_h.end(), log_h);
    const std::size_t i = static_cast<std::size_t>(it - c.log_h.begin()) - 1U;
    const float f = (log_h - c.log_h[i]) / (c.log_h[i + 1] - c.log_h[i]);
    return c.density[i] + f * (c.density[i + 1] - c.density[i]);
}

float bw_scan_pixel(const BwDevelopedCurve& c, float grey_linear_rel_mid) {
    if (c.density.empty()) return 0.0F;
    const float rel = grey_linear_rel_mid > kMinRelative ? grey_linear_rel_mid : kMinRelative;
    const float d = bw_curve_density(c, c.grey_log_h + std::log10(rel));
    // A denser negative passes less light to the paper, which then prints lighter.
    float log_display = c.grade * (d - c.pin_density);
    if (log_display > 0.0F) log_display /= 1.0F + kRolloffRange * c.highlight_rolloff;
    float display = kMidGrey * std::pow(10.0F, log_display);
    // Unexposed film (the curve's lowest density, base + fog) prints black: no floor.
    const float toe = (d - c.density.front()) / kBwBlackToeDensity;
    if (toe < 1.0F) display *= std::max(toe, 0.0F) * (2.0F - std::max(toe, 0.0F));
    // The paper's highlight toe: above kBwPaperToeStart the print approaches paper white
    // exponentially (C1 at the start, slope -> 0, never past 1).
    if (display > kBwPaperToeStart) {
        constexpr float kSpan = 1.0F - kBwPaperToeStart;
        display = kBwPaperToeStart + kSpan * (1.0F - std::exp(-(display - kBwPaperToeStart) / kSpan));
    }
    return std::clamp(display, 0.0F, 1.0F);
}

}  // namespace dfee
