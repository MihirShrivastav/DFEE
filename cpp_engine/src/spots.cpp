#include "dfee/spots.hpp"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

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

namespace detail {

// Pixel roles for solve_membrane.
enum : std::uint8_t { kIgnore = 0, kKnown = 1, kUnknown = 2 };

// Fills the kUnknown pixels of field (CV_32F) with the harmonic (Laplace) solution
// whose Dirichlet data are the kKnown pixels; kIgnore pixels and the frame edge are
// natural (Neumann) boundaries. Coarse-to-fine: a half-size solve seeds the
// Gauss-Seidel/SOR sweeps at each level.
void solve_membrane(cv::Mat& field, const cv::Mat& state) {
    const int rows = field.rows;
    const int cols = field.cols;
    bool any_unknown = false;
    double known_sum = 0.0;
    int known_n = 0;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const auto s = state.at<std::uint8_t>(y, x);
            if (s == kUnknown) any_unknown = true;
            if (s == kKnown) { known_sum += field.at<float>(y, x); ++known_n; }
        }
    }
    if (!any_unknown) return;
    const float known_mean = known_n > 0 ? static_cast<float>(known_sum / known_n) : 0.0F;

    if (std::min(rows, cols) > 12) {
        const int crow = (rows + 1) / 2;
        const int ccol = (cols + 1) / 2;
        cv::Mat cf(crow, ccol, CV_32F, cv::Scalar(0));
        cv::Mat cs(crow, ccol, CV_8U, cv::Scalar(kIgnore));
        for (int y = 0; y < crow; ++y) {
            for (int x = 0; x < ccol; ++x) {
                float sum = 0.0F;
                int n_known = 0;
                bool unknown = false;
                for (int dy = 0; dy < 2; ++dy) {
                    for (int dx = 0; dx < 2; ++dx) {
                        const int fy = 2 * y + dy;
                        const int fx = 2 * x + dx;
                        if (fy >= rows || fx >= cols) continue;
                        const auto s = state.at<std::uint8_t>(fy, fx);
                        if (s == kKnown) { sum += field.at<float>(fy, fx); ++n_known; }
                        if (s == kUnknown) unknown = true;
                    }
                }
                if (n_known > 0) {
                    cs.at<std::uint8_t>(y, x) = kKnown;
                    cf.at<float>(y, x) = sum / static_cast<float>(n_known);
                } else if (unknown) {
                    cs.at<std::uint8_t>(y, x) = kUnknown;
                }
            }
        }
        solve_membrane(cf, cs);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                if (state.at<std::uint8_t>(y, x) != kUnknown) continue;
                field.at<float>(y, x) = cs.at<std::uint8_t>(y / 2, x / 2) == kIgnore ? known_mean : cf.at<float>(y / 2, x / 2);
            }
        }
    } else {
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < cols; ++x)
                if (state.at<std::uint8_t>(y, x) == kUnknown) field.at<float>(y, x) = known_mean;
    }

    constexpr float omega = 1.8F;
    const int max_sweeps = 40 + 2 * std::max(rows, cols);
    for (int sweep = 0; sweep < max_sweeps; ++sweep) {
        float max_delta = 0.0F;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                if (state.at<std::uint8_t>(y, x) != kUnknown) continue;
                float sum = 0.0F;
                int n = 0;
                const int ny[4] = {y - 1, y + 1, y, y};
                const int nx[4] = {x, x, x - 1, x + 1};
                for (int k = 0; k < 4; ++k) {
                    if (ny[k] < 0 || ny[k] >= rows || nx[k] < 0 || nx[k] >= cols) continue;
                    if (state.at<std::uint8_t>(ny[k], nx[k]) == kIgnore) continue;
                    sum += field.at<float>(ny[k], nx[k]);
                    ++n;
                }
                if (n == 0) continue;
                float& v = field.at<float>(y, x);
                const float next = v + omega * (sum / static_cast<float>(n) - v);
                max_delta = std::max(max_delta, std::fabs(next - v));
                v = next;
            }
        }
        if (max_delta < 1.0e-6F) break;
    }
}

}  // namespace detail

namespace {

constexpr float kLuma[3] = {0.2126F, 0.7152F, 0.0722F};
constexpr int kAngularBins = 16;

struct Box {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // inclusive-exclusive [x0, x1)
    [[nodiscard]] int w() const { return x1 - x0; }
    [[nodiscard]] int h() const { return y1 - y0; }
};

Box box_around(const SpotPx& s, const float extent, const int width, const int height) {
    Box b;
    b.x0 = std::clamp(static_cast<int>(std::floor(s.cx - extent)), 0, width);
    b.y0 = std::clamp(static_cast<int>(std::floor(s.cy - extent)), 0, height);
    b.x1 = std::clamp(static_cast<int>(std::ceil(s.cx + extent)) + 1, 0, width);
    b.y1 = std::clamp(static_cast<int>(std::ceil(s.cy + extent)) + 1, 0, height);
    return b;
}

// Mask-normalised Gaussian blur: the average of src over mask, weighted by the kernel.
cv::Mat masked_blur(const cv::Mat& src, const cv::Mat& mask, const double sigma) {
    cv::Mat num;
    cv::Mat den;
    cv::GaussianBlur(src.mul(mask), num, cv::Size(0, 0), sigma, sigma, cv::BORDER_CONSTANT);
    cv::GaussianBlur(mask, den, cv::Size(0, 0), sigma, sigma, cv::BORDER_CONSTANT);
    cv::Mat out;
    cv::divide(num, cv::max(den, 1.0e-6), out);
    return out;
}

// Weighted pool-adjacent-violators: the closest non-decreasing sequence.
std::vector<float> isotonic_increasing(const std::vector<float>& v, const std::vector<float>& w) {
    struct Block { double sum; double weight; int count; };
    std::vector<Block> blocks;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const double wi = std::max(1.0e-6, static_cast<double>(w[i]));
        blocks.push_back({v[i] * wi, wi, 1});
        while (blocks.size() > 1) {
            const Block& b = blocks.back();
            const Block& a = blocks[blocks.size() - 2];
            if (a.sum / a.weight <= b.sum / b.weight) break;
            const Block merged{a.sum + b.sum, a.weight + b.weight, a.count + b.count};
            blocks.pop_back();
            blocks.back() = merged;
        }
    }
    std::vector<float> out;
    out.reserve(v.size());
    for (const Block& b : blocks) out.insert(out.end(), static_cast<std::size_t>(b.count), static_cast<float>(b.sum / b.weight));
    return out;
}

// Radial profile of a per-pixel map inside the disk: for each 1 px radius step the
// median over 16 angular bins (bin = mean), then a monotone non-decreasing fit
// outward, clamped to [0.05, 1]. Steps with no pixels take their neighbour's value.
std::vector<float> radial_profile(const cv::Mat& map, const cv::Mat& dist, const cv::Mat& angle, const float r) {
    const int steps = std::max(1, static_cast<int>(std::ceil(r)));
    std::vector<std::array<double, kAngularBins>> sum(steps);
    std::vector<std::array<int, kAngularBins>> cnt(steps);
    for (auto& s : sum) s.fill(0.0);
    for (auto& c : cnt) c.fill(0);
    for (int y = 0; y < map.rows; ++y) {
        for (int x = 0; x < map.cols; ++x) {
            const float d = dist.at<float>(y, x);
            if (d >= r) continue;
            const int k = std::min(steps - 1, static_cast<int>(d));
            const int bin = std::clamp(static_cast<int>(angle.at<float>(y, x) / 360.0F * kAngularBins), 0, kAngularBins - 1);
            sum[k][bin] += map.at<float>(y, x);
            ++cnt[k][bin];
        }
    }
    std::vector<float> med(steps, -1.0F);
    std::vector<float> weight(steps, 0.0F);
    for (int k = 0; k < steps; ++k) {
        std::vector<float> bins;
        for (int b = 0; b < kAngularBins; ++b)
            if (cnt[k][b] > 0) bins.push_back(static_cast<float>(sum[k][b] / cnt[k][b]));
        if (bins.empty()) continue;
        std::nth_element(bins.begin(), bins.begin() + static_cast<std::ptrdiff_t>(bins.size() / 2), bins.end());
        med[k] = bins[bins.size() / 2];
        weight[k] = static_cast<float>(bins.size());
    }
    for (int k = 0; k < steps; ++k) {
        if (med[k] >= 0.0F) continue;
        for (int j = 1; j < steps; ++j) {
            if (k - j >= 0 && med[k - j] >= 0.0F) { med[k] = med[k - j]; break; }
            if (k + j < steps && med[k + j] >= 0.0F) { med[k] = med[k + j]; break; }
        }
        if (med[k] < 0.0F) med[k] = 1.0F;
    }
    std::vector<float> fit = isotonic_increasing(med, weight);
    for (float& v : fit) v = std::clamp(v, 0.05F, 1.0F);
    return fit;
}

// Profile value at distance d: linear between step centres (k + 0.5), rising to 1 at d = r.
float profile_at(const std::vector<float>& profile, const float d, const float r) {
    const float last_centre = static_cast<float>(profile.size()) - 0.5F;
    if (d >= r) return 1.0F;
    if (d >= last_centre) {
        const float t = (d - last_centre) / std::max(1.0e-3F, r - last_centre);
        return profile.back() + t * (1.0F - profile.back());
    }
    const float u = std::max(0.0F, d - 0.5F);
    const auto k = static_cast<std::size_t>(u);
    const float t = u - static_cast<float>(k);
    const std::size_t k1 = std::min(k + 1, profile.size() - 1);
    return profile[k] + t * (profile[k1] - profile[k]);
}

float smoothstep(const float e0, const float e1, const float v) {
    if (e1 <= e0) return v < e0 ? 0.0F : 1.0F;
    const float t = std::clamp((v - e0) / (e1 - e0), 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

}  // namespace

SpotPx spot_to_pixels(const Spot& spot, const int width, const int height) {
    const float long_edge = static_cast<float>(std::max(width, height));
    return {spot.x * static_cast<float>(width) - 0.5F, spot.y * static_cast<float>(height) - 0.5F,
            spot.radius * long_edge, spot.feather};
}

DustEstimate estimate_dust(const Image& linear, const SpotPx& spot, const float clip_level) {
    DustEstimate est;
    const float r = spot.r;
    if (r < 1.0F || linear.channels != 3 || linear.empty()) return est;
    const float outer = 1.6F * r;
    const double sigma = std::max(1.0, static_cast<double>(r) / 4.0);
    const Box box = box_around(spot, outer + static_cast<float>(2.0 * sigma) + 1.0F, linear.width, linear.height);
    if (box.w() <= 0 || box.h() <= 0) return est;

    cv::Mat dist(box.h(), box.w(), CV_32F);
    cv::Mat angle(box.h(), box.w(), CV_32F);
    cv::Mat disk(box.h(), box.w(), CV_32F, cv::Scalar(0));
    cv::Mat ring(box.h(), box.w(), CV_32F, cv::Scalar(0));
    std::array<cv::Mat, 3> chan;
    for (auto& c : chan) c = cv::Mat(box.h(), box.w(), CV_32F);
    int ring_n = 0;
    double ring_sum = 0.0;
    double ring_sq = 0.0;
    bool ring_clipped = false;
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            const float px = static_cast<float>(box.x0 + x);
            const float py = static_cast<float>(box.y0 + y);
            const float dx = px - spot.cx;
            const float dy = py - spot.cy;
            const float d = std::hypot(dx, dy);
            dist.at<float>(y, x) = d;
            float a = std::atan2(dy, dx) * 57.29578F;
            if (a < 0.0F) a += 360.0F;
            angle.at<float>(y, x) = a;
            float luma = 0.0F;
            for (int c = 0; c < 3; ++c) {
                const float v = linear.at(box.x0 + x, box.y0 + y, c);
                chan[static_cast<std::size_t>(c)].at<float>(y, x) = v;
                luma += kLuma[c] * v;
            }
            if (d < r) disk.at<float>(y, x) = 1.0F;
            if (d >= r && d <= outer) {
                ring.at<float>(y, x) = 1.0F;
                ++ring_n;
                ring_sum += luma;
                ring_sq += static_cast<double>(luma) * luma;
                for (int c = 0; c < 3; ++c)
                    if (chan[static_cast<std::size_t>(c)].at<float>(y, x) >= clip_level) ring_clipped = true;
            }
        }
    }
    if (ring_n < 12 || ring_clipped) return est;
    const double ring_mean = ring_sum / ring_n;
    const double ring_var = std::max(0.0, ring_sq / ring_n - ring_mean * ring_mean);
    if (ring_mean <= 1.0e-6 || std::sqrt(ring_var) / ring_mean > 0.6) return est;

    // Low-pass inside the disk and on the ring separately, so neither leaks into the other.
    cv::Mat state(box.h(), box.w(), CV_8U, cv::Scalar(detail::kIgnore));
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            if (disk.at<float>(y, x) > 0.0F) state.at<std::uint8_t>(y, x) = detail::kUnknown;
            else if (ring.at<float>(y, x) > 0.0F) state.at<std::uint8_t>(y, x) = detail::kKnown;
        }
    }
    std::array<cv::Mat, 3> alpha_c;
    cv::Mat low_luma(box.h(), box.w(), CV_32F, cv::Scalar(0));
    cv::Mat back_luma(box.h(), box.w(), CV_32F, cv::Scalar(0));
    for (int c = 0; c < 3; ++c) {
        const cv::Mat low_disk = masked_blur(chan[static_cast<std::size_t>(c)], disk, sigma);
        cv::Mat background = masked_blur(chan[static_cast<std::size_t>(c)], ring, sigma);
        detail::solve_membrane(background, state);
        cv::Mat a(box.h(), box.w(), CV_32F, cv::Scalar(1));
        for (int y = 0; y < box.h(); ++y) {
            for (int x = 0; x < box.w(); ++x) {
                if (disk.at<float>(y, x) <= 0.0F) continue;
                const float b = background.at<float>(y, x);
                const float l = low_disk.at<float>(y, x);
                a.at<float>(y, x) = std::clamp(b > 1.0e-6F ? l / b : 1.0F, 0.05F, 1.2F);
                low_luma.at<float>(y, x) += kLuma[c] * l;
                back_luma.at<float>(y, x) += kLuma[c] * b;
            }
        }
        alpha_c[static_cast<std::size_t>(c)] = a;
    }
    cv::Mat alpha_luma(box.h(), box.w(), CV_32F, cv::Scalar(1));
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            if (disk.at<float>(y, x) <= 0.0F) continue;
            const float b = back_luma.at<float>(y, x);
            alpha_luma.at<float>(y, x) = std::clamp(b > 1.0e-6F ? low_luma.at<float>(y, x) / b : 1.0F, 0.05F, 1.2F);
        }
    }

    const std::vector<float> profile = radial_profile(alpha_luma, dist, angle, r);
    std::array<std::vector<float>, 3> channel_profiles;
    for (int c = 0; c < 3; ++c)
        channel_profiles[static_cast<std::size_t>(c)] = radial_profile(alpha_c[static_cast<std::size_t>(c)], dist, angle, r);
    std::vector<float> spreads(profile.size());
    for (std::size_t k = 0; k < profile.size(); ++k) {
        const float a0 = channel_profiles[0][k];
        const float a1 = channel_profiles[1][k];
        const float a2 = channel_profiles[2][k];
        spreads[k] = std::max({a0, a1, a2}) - std::min({a0, a1, a2});
    }
    const std::size_t p90 = std::min(spreads.size() - 1, static_cast<std::size_t>(0.9 * static_cast<double>(spreads.size())));
    std::nth_element(spreads.begin(), spreads.begin() + static_cast<std::ptrdiff_t>(p90), spreads.end());

    est.valid = true;
    est.alpha_min = *std::min_element(profile.begin(), profile.end());
    est.alpha_spread = spreads[p90];
    const Box abox = box_around(spot, r, linear.width, linear.height);
    est.box_x = abox.x0;
    est.box_y = abox.y0;
    est.box_w = abox.w();
    est.box_h = abox.h();
    est.alpha.assign(static_cast<std::size_t>(std::max(0, abox.w() * abox.h())), 1.0F);
    for (int y = 0; y < abox.h(); ++y) {
        for (int x = 0; x < abox.w(); ++x) {
            const float d = std::hypot(static_cast<float>(abox.x0 + x) - spot.cx, static_cast<float>(abox.y0 + y) - spot.cy);
            est.alpha[static_cast<std::size_t>(y * abox.w() + x)] = profile_at(profile, d, r);
        }
    }
    return est;
}

void repair_dust(Image& linear, const SpotPx& spot, const DustEstimate& estimate, const float opacity) {
    if (!estimate.valid || linear.channels != 3) return;
    const float r = spot.r;
    const float inner = r * (1.0F - std::clamp(spot.feather, 0.0F, 1.0F) * 0.5F);
    const float strength = std::clamp(opacity, 0.0F, 1.0F);
    for (int y = 0; y < estimate.box_h; ++y) {
        for (int x = 0; x < estimate.box_w; ++x) {
            const int px = estimate.box_x + x;
            const int py = estimate.box_y + y;
            if (px < 0 || py < 0 || px >= linear.width || py >= linear.height) continue;
            const float d = std::hypot(static_cast<float>(px) - spot.cx, static_cast<float>(py) - spot.cy);
            if (d >= r) continue;
            const float w = strength * (1.0F - smoothstep(inner, r, d));
            const float a = std::max(0.05F, estimate.alpha[static_cast<std::size_t>(y * estimate.box_w + x)]);
            for (int c = 0; c < 3; ++c) {
                float& v = linear.at(px, py, c);
                v += w * (v / a - v);
            }
        }
    }
}

}  // namespace dfee
