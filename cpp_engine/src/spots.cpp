#include "dfee/spots.hpp"

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/photo.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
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

// Fills the kUnknown pixels of field (CV_32F, 1 to 4 channels, continuous) with the
// harmonic (Laplace) solution whose Dirichlet data are the kKnown pixels; kIgnore
// pixels and the frame edge are natural (Neumann) boundaries. Coarse-to-fine: a
// half-size solve seeds red-black SOR sweeps at each level. The coarsest level
// converges fully; finer levels only need a few dozen sweeps to remove the
// high-frequency error the coarse solution leaves.
void solve_membrane(cv::Mat& field, const cv::Mat& state) {
    CV_Assert(field.depth() == CV_32F && field.isContinuous() && field.channels() <= 4);
    CV_Assert(state.type() == CV_8U && state.isContinuous() && state.size() == field.size());
    const int rows = field.rows;
    const int cols = field.cols;
    const int k = field.channels();
    float* f = field.ptr<float>();
    const std::uint8_t* st = state.ptr<std::uint8_t>();
    bool any_unknown = false;
    std::array<double, 4> known_sum{};
    int known_n = 0;
    for (int i = 0; i < rows * cols; ++i) {
        if (st[i] == kUnknown) any_unknown = true;
        if (st[i] == kKnown) {
            for (int c = 0; c < k; ++c) known_sum[static_cast<std::size_t>(c)] += f[i * k + c];
            ++known_n;
        }
    }
    if (!any_unknown) return;
    std::array<float, 4> known_mean{};
    for (int c = 0; c < k; ++c)
        known_mean[static_cast<std::size_t>(c)] = known_n > 0 ? static_cast<float>(known_sum[static_cast<std::size_t>(c)] / known_n) : 0.0F;

    const bool coarsest = std::min(rows, cols) <= 12;
    if (!coarsest) {
        const int crow = (rows + 1) / 2;
        const int ccol = (cols + 1) / 2;
        cv::Mat cf(crow, ccol, CV_32FC(k), cv::Scalar::all(0));
        cv::Mat cs(crow, ccol, CV_8U, cv::Scalar(kIgnore));
        float* cfp = cf.ptr<float>();
        std::uint8_t* csp = cs.ptr<std::uint8_t>();
        for (int y = 0; y < crow; ++y) {
            for (int x = 0; x < ccol; ++x) {
                std::array<float, 4> sum{};
                int n_known = 0;
                bool unknown = false;
                for (int dy = 0; dy < 2; ++dy) {
                    for (int dx = 0; dx < 2; ++dx) {
                        const int fy = 2 * y + dy;
                        const int fx = 2 * x + dx;
                        if (fy >= rows || fx >= cols) continue;
                        const int i = fy * cols + fx;
                        if (st[i] == kKnown) {
                            for (int c = 0; c < k; ++c) sum[static_cast<std::size_t>(c)] += f[i * k + c];
                            ++n_known;
                        }
                        if (st[i] == kUnknown) unknown = true;
                    }
                }
                const int ci = y * ccol + x;
                if (n_known > 0) {
                    csp[ci] = kKnown;
                    for (int c = 0; c < k; ++c) cfp[ci * k + c] = sum[static_cast<std::size_t>(c)] / static_cast<float>(n_known);
                } else if (unknown) {
                    csp[ci] = kUnknown;
                }
            }
        }
        solve_membrane(cf, cs);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                const int i = y * cols + x;
                if (st[i] != kUnknown) continue;
                const int ci = (y / 2) * ccol + x / 2;
                for (int c = 0; c < k; ++c)
                    f[i * k + c] = csp[ci] == kIgnore ? known_mean[static_cast<std::size_t>(c)] : cfp[ci * k + c];
            }
        }
    } else {
        for (int i = 0; i < rows * cols; ++i)
            if (st[i] == kUnknown)
                for (int c = 0; c < k; ++c) f[i * k + c] = known_mean[static_cast<std::size_t>(c)];
    }

    // Red-black ordering: a colour's cells only read the other colour, so updates
    // within a sweep carry no dependency chain.
    struct Cell {
        int index;
        int n;
        float inv_n;
        std::array<int, 4> nb;
    };
    std::array<std::vector<Cell>, 2> colours;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const int i = y * cols + x;
            if (st[i] != kUnknown) continue;
            Cell cell{i, 0, 0.0F, {}};
            const int ny[4] = {y - 1, y + 1, y, y};
            const int nx[4] = {x, x, x - 1, x + 1};
            for (int j = 0; j < 4; ++j) {
                if (ny[j] < 0 || ny[j] >= rows || nx[j] < 0 || nx[j] >= cols) continue;
                const int ni = ny[j] * cols + nx[j];
                if (st[ni] == kIgnore) continue;
                cell.nb[static_cast<std::size_t>(cell.n++)] = ni * k;
            }
            if (cell.n == 0) continue;
            cell.inv_n = 1.0F / static_cast<float>(cell.n);
            cell.index = i * k;
            colours[static_cast<std::size_t>((x + y) & 1)].push_back(cell);
        }
    }
    constexpr float omega = 1.8F;
    // Levels above 256 x 256 start from an already accurate coarse solution; their
    // sweeps only remove boundary-adjacent high-frequency error, which decays fast.
    const int max_sweeps = coarsest ? 400 : (rows * cols > 65536 ? 12 : 40);
    for (int sweep = 0; sweep < max_sweeps; ++sweep) {
        float max_delta = 0.0F;
        for (const auto& cells : colours) {
            for (const Cell& cell : cells) {
                for (int c = 0; c < k; ++c) {
                    float sum = 0.0F;
                    for (int j = 0; j < cell.n; ++j) sum += f[cell.nb[static_cast<std::size_t>(j)] + c];
                    float& v = f[cell.index + c];
                    const float step = omega * (sum * cell.inv_n - v);
                    max_delta = std::max(max_delta, std::fabs(step));
                    v += step;
                }
            }
        }
        if (max_delta < 1.0e-6F) break;
    }
}

}  // namespace detail

namespace {

constexpr float kLuma[3] = {0.2126F, 0.7152F, 0.0722F};
constexpr int kAngularBins = 16;

// Zero-copy OpenCV view of an interleaved RGB float image.
cv::Mat image_view(const Image& img) {
    return cv::Mat(img.height, img.width, CV_32FC3, const_cast<float*>(img.pixels.data()));
}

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
            std::min(spot.radius, kMaxSpotRadius) * long_edge, spot.feather};
}

namespace {

// Quantile of a float Mat (0..1), by nth_element on a copy.
float mat_quantile(const cv::Mat& m, const double q) {
    std::vector<float> v(m.begin<float>(), m.end<float>());
    if (v.empty()) return 0.0F;
    const auto k = static_cast<std::size_t>(std::clamp(q, 0.0, 1.0) * static_cast<double>(v.size() - 1));
    std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(k), v.end());
    return v[k];
}

// One detection pass on a luma patch whose search circle is (cx, cy, r) in patch pixels.
SpeckFit find_speck_in(const cv::Mat& log_luma, const float cx, const float cy, const float r) {
    SpeckFit fit;
    // The structuring element is the size of the search disk, so anything the
    // search disk could hold shows up in the top-hat; a rectangle keeps it fast.
    const int rho = std::max(2, static_cast<int>(std::ceil(r)));
    const cv::Mat element = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(2 * rho + 1, 2 * rho + 1));
    cv::Mat smooth;
    cv::GaussianBlur(log_luma, smooth, cv::Size(0, 0), 0.7);
    cv::Mat closed, opened;
    cv::morphologyEx(smooth, closed, cv::MORPH_CLOSE, element, cv::Point(-1, -1), 1, cv::BORDER_REPLICATE);
    cv::morphologyEx(smooth, opened, cv::MORPH_OPEN, element, cv::Point(-1, -1), 1, cv::BORDER_REPLICATE);
    const cv::Mat responses[2] = {closed - smooth, smooth - opened};   // dark, bright

    float best_score = 0.0F;
    for (int polarity = 0; polarity < 2; ++polarity) {
        const cv::Mat& d = responses[polarity];
        // The surroundings set the bar: a speck stands clear of what the texture and
        // noise around it reach (their 95th percentile), and of a 4% floor.
        const float q95 = mat_quantile(d, 0.95);
        const float high = std::max(0.04F, 1.35F * q95);
        const float low = std::max(0.02F, 0.5F * high);
        cv::Mat strong = d > high;
        cv::Mat weak = d > low;
        cv::Mat labels;
        const int n = cv::connectedComponents(weak, labels, 8, CV_32S);
        // Score each weak component holding a strong pixel inside the search disk:
        // its peak response, discounted by distance from the click.
        std::vector<float> peak(static_cast<std::size_t>(n), 0.0F);
        std::vector<float> near(static_cast<std::size_t>(n), std::numeric_limits<float>::max());
        std::vector<int> area(static_cast<std::size_t>(n), 0);
        for (int y = 0; y < d.rows; ++y) {
            for (int x = 0; x < d.cols; ++x) {
                const int l = labels.at<int>(y, x);
                if (l <= 0) continue;
                ++area[static_cast<std::size_t>(l)];
                const float dist = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
                if (!strong.at<std::uint8_t>(y, x) || dist > r) continue;
                peak[static_cast<std::size_t>(l)] = std::max(peak[static_cast<std::size_t>(l)], d.at<float>(y, x));
                near[static_cast<std::size_t>(l)] = std::min(near[static_cast<std::size_t>(l)], dist);
            }
        }
        for (int l = 1; l < n; ++l) {
            const auto k = static_cast<std::size_t>(l);
            if (peak[k] <= 0.0F || area[k] < 3) continue;
            const float score = peak[k] / (1.0F + near[k] / std::max(1.0F, r));
            if (score <= best_score) continue;
            // Fit on the strong core (the weak edge can merge with neighbouring
            // texture): response-weighted centroid, radius to the farthest core pixel.
            double sw = 0.0, sx = 0.0, sy = 0.0;
            for (int y = 0; y < d.rows; ++y)
                for (int x = 0; x < d.cols; ++x)
                    if (labels.at<int>(y, x) == l && strong.at<std::uint8_t>(y, x)) {
                        const double w = d.at<float>(y, x) - low;
                        sw += w; sx += w * x; sy += w * y;
                    }
            if (sw <= 0.0) continue;
            const float fx = static_cast<float>(sx / sw), fy = static_cast<float>(sy / sw);
            float reach = 0.0F;
            for (int y = 0; y < d.rows; ++y)
                for (int x = 0; x < d.cols; ++x)
                    if (labels.at<int>(y, x) == l && strong.at<std::uint8_t>(y, x))
                        reach = std::max(reach, std::hypot(static_cast<float>(x) - fx, static_cast<float>(y) - fy));
            best_score = score;
            fit.found = true;
            fit.dark = polarity == 0;
            fit.cx = fx;
            fit.cy = fy;
            // The core misses the speck's soft rim: cover it with a margin.
            fit.r = std::min(r, reach * 1.3F + 1.5F);
        }
    }
    return fit;
}

// Log luma of linear over box, resampled by scale.
cv::Mat log_luma_patch(const Image& linear, const Box& box, const float scale) {
    cv::Mat luma(box.h(), box.w(), CV_32F);
    for (int y = 0; y < box.h(); ++y)
        for (int x = 0; x < box.w(); ++x) {
            float v = 0.0F;
            for (int c = 0; c < 3; ++c) v += kLuma[c] * linear.at(box.x0 + x, box.y0 + y, c);
            luma.at<float>(y, x) = v;
        }
    if (scale < 1.0F) {
        cv::Mat small;
        cv::resize(luma, small, cv::Size(std::max(1, static_cast<int>(std::lround(box.w() * scale))),
                                         std::max(1, static_cast<int>(std::lround(box.h() * scale)))),
                   0, 0, cv::INTER_AREA);
        luma = small;
    }
    cv::Mat out;
    cv::log(cv::max(luma, 1.0e-4F), out);
    return out;
}

// Search (cx, cy, r) in full pixels; patch at the given scale (<= 1).
SpeckFit find_speck_scaled(const Image& linear, const SpotPx& search, const float scale) {
    const Box box = box_around(search, 2.0F * search.r + 2.0F, linear.width, linear.height);
    if (box.w() < 3 || box.h() < 3) return {};
    const cv::Mat patch = log_luma_patch(linear, box, scale);
    const float sx = static_cast<float>(patch.cols) / static_cast<float>(box.w());
    const float sy = static_cast<float>(patch.rows) / static_cast<float>(box.h());
    SpeckFit fit = find_speck_in(patch, (search.cx - static_cast<float>(box.x0) + 0.5F) * sx - 0.5F,
                                 (search.cy - static_cast<float>(box.y0) + 0.5F) * sy - 0.5F, search.r * sx);
    if (!fit.found) return fit;
    fit.cx = (fit.cx + 0.5F) / sx - 0.5F + static_cast<float>(box.x0);
    fit.cy = (fit.cy + 0.5F) / sy - 0.5F + static_cast<float>(box.y0);
    fit.r /= sx;
    return fit;
}

}  // namespace

SpeckFit find_speck(const Image& linear, const SpotPx& search) {
    if (linear.empty() || linear.channels != 3 || search.r < 1.5F) return {};
    // Large search circles are scanned at a scale where the radius is 64 px, then
    // the speck is refined at full scale in a circle around what was found.
    constexpr float kScanRadius = 64.0F;
    if (search.r <= kScanRadius) return find_speck_scaled(linear, search, 1.0F);
    const SpeckFit coarse = find_speck_scaled(linear, search, kScanRadius / search.r);
    if (!coarse.found) return coarse;
    const SpotPx refine{coarse.cx, coarse.cy, std::min(search.r, std::max(6.0F, 2.0F * coarse.r)), search.feather};
    const SpeckFit fine = find_speck_scaled(linear, refine, std::min(1.0F, kScanRadius / refine.r));
    return fine.found ? fine : coarse;
}

DustEstimate estimate_dust(const Image& linear, const SpotPx& spot, const float clip_level) {
    DustEstimate est;
    const float r = spot.r;
    if (r < 1.0F || linear.channels != 3 || linear.empty()) return est;
    const float outer = 1.6F * r;

    // Validity at full resolution: enough in-frame ring, nothing clipped, not too busy.
    {
        const Box ring_box = box_around(spot, outer, linear.width, linear.height);
        int ring_n = 0;
        double ring_sum = 0.0;
        double ring_sq = 0.0;
        for (int y = ring_box.y0; y < ring_box.y1; ++y) {
            for (int x = ring_box.x0; x < ring_box.x1; ++x) {
                const float d = std::hypot(static_cast<float>(x) - spot.cx, static_cast<float>(y) - spot.cy);
                if (d < r || d > outer) continue;
                float luma = 0.0F;
                for (int c = 0; c < 3; ++c) {
                    const float v = linear.at(x, y, c);
                    if (v >= clip_level) return est;
                    luma += kLuma[c] * v;
                }
                ++ring_n;
                ring_sum += luma;
                ring_sq += static_cast<double>(luma) * luma;
            }
        }
        if (ring_n < 12) return est;
        const double ring_mean = ring_sum / ring_n;
        const double ring_var = std::max(0.0, ring_sq / ring_n - ring_mean * ring_mean);
        if (ring_mean <= 1.0e-6 || std::sqrt(ring_var) / ring_mean > 0.6) return est;
    }

    // The attenuation is smooth, so large spots are estimated at a reduced scale
    // where the radius is about 32 px.
    const float scale = r > 32.0F ? 32.0F / r : 1.0F;
    const double full_sigma = std::max(1.0, static_cast<double>(r) / 4.0);
    const Box box = box_around(spot, outer + static_cast<float>(2.0 * full_sigma) + 1.0F, linear.width, linear.height);
    if (box.w() <= 0 || box.h() <= 0) return est;
    const cv::Mat full = image_view(linear)(cv::Rect(box.x0, box.y0, box.w(), box.h()));
    cv::Mat local;
    if (scale < 1.0F) {
        const cv::Size size(std::max(1, static_cast<int>(std::lround(box.w() * scale))),
                            std::max(1, static_cast<int>(std::lround(box.h() * scale))));
        cv::resize(full, local, size, 0, 0, cv::INTER_AREA);
    } else {
        local = full.clone();
    }
    std::array<cv::Mat, 3> chan;
    cv::split(local, chan.data());
    const int lw = chan[0].cols;
    const int lh = chan[0].rows;
    const float sx = static_cast<float>(lw) / static_cast<float>(box.w());
    const float sy = static_cast<float>(lh) / static_cast<float>(box.h());
    const float lcx = (spot.cx - static_cast<float>(box.x0) + 0.5F) * sx - 0.5F;
    const float lcy = (spot.cy - static_cast<float>(box.y0) + 0.5F) * sy - 0.5F;
    const float lr = r * scale;
    const float louter = 1.6F * lr;
    const double sigma = std::max(1.0, static_cast<double>(lr) / 4.0);
    const double disk_sigma = std::max(1.0, static_cast<double>(lr) / 12.0);

    cv::Mat dist(lh, lw, CV_32F);
    cv::Mat angle(lh, lw, CV_32F);
    cv::Mat disk(lh, lw, CV_32F, cv::Scalar(0));
    cv::Mat ring(lh, lw, CV_32F, cv::Scalar(0));
    cv::Mat state(lh, lw, CV_8U, cv::Scalar(detail::kIgnore));
    for (int y = 0; y < lh; ++y) {
        for (int x = 0; x < lw; ++x) {
            const float dx = static_cast<float>(x) - lcx;
            const float dy = static_cast<float>(y) - lcy;
            const float d = std::hypot(dx, dy);
            dist.at<float>(y, x) = d;
            float a = std::atan2(dy, dx) * 57.29578F;
            if (a < 0.0F) a += 360.0F;
            angle.at<float>(y, x) = a;
            if (d < lr) {
                disk.at<float>(y, x) = 1.0F;
                state.at<std::uint8_t>(y, x) = detail::kUnknown;
            } else if (d <= louter) {
                ring.at<float>(y, x) = 1.0F;
                state.at<std::uint8_t>(y, x) = detail::kKnown;
            }
        }
    }

    // The background is a low-pass of the ring, carried inward by the membrane. Inside
    // the disk only a light low-pass (r / 12) steadies the few-pixel innermost rings;
    // the radial profile's per-ring averages and median reject the rest of the noise
    // and texture. A wider low-pass smears the steep rim of the attenuation (review
    // 01: a ring after repair).
    std::array<cv::Mat, 3> alpha_c;
    cv::Mat low_luma(lh, lw, CV_32F, cv::Scalar(0));
    cv::Mat back_luma(lh, lw, CV_32F, cv::Scalar(0));
    for (int c = 0; c < 3; ++c) {
        const cv::Mat low_disk = masked_blur(chan[static_cast<std::size_t>(c)], disk, disk_sigma);
        cv::Mat background = masked_blur(chan[static_cast<std::size_t>(c)], ring, sigma);
        detail::solve_membrane(background, state);
        cv::Mat a(lh, lw, CV_32F, cv::Scalar(1));
        for (int y = 0; y < lh; ++y) {
            for (int x = 0; x < lw; ++x) {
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
    cv::Mat alpha_luma(lh, lw, CV_32F, cv::Scalar(1));
    for (int y = 0; y < lh; ++y) {
        for (int x = 0; x < lw; ++x) {
            if (disk.at<float>(y, x) <= 0.0F) continue;
            const float b = back_luma.at<float>(y, x);
            alpha_luma.at<float>(y, x) = std::clamp(b > 1.0e-6F ? low_luma.at<float>(y, x) / b : 1.0F, 0.05F, 1.2F);
        }
    }

    const std::vector<float> profile = radial_profile(alpha_luma, dist, angle, lr);
    std::array<std::vector<float>, 3> channel_profiles;
    for (int c = 0; c < 3; ++c)
        channel_profiles[static_cast<std::size_t>(c)] = radial_profile(alpha_c[static_cast<std::size_t>(c)], dist, angle, lr);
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
            est.alpha[static_cast<std::size_t>(y * abox.w() + x)] = profile_at(profile, d * scale, lr);
        }
    }
    return est;
}

void repair_dust(Image& linear, const SpotPx& spot, const DustEstimate& estimate, const float opacity) {
    if (!estimate.valid || linear.channels != 3) return;
    // No feather: the estimated attenuation already fades to 1 at the speck's rim,
    // and fading the correction instead would leave the rim of a speck drawn
    // smaller than the spot (review 01). Opacity still scales the whole repair.
    const float r = spot.r;
    const float strength = std::clamp(opacity, 0.0F, 1.0F);
    for (int y = 0; y < estimate.box_h; ++y) {
        for (int x = 0; x < estimate.box_w; ++x) {
            const int px = estimate.box_x + x;
            const int py = estimate.box_y + y;
            if (px < 0 || py < 0 || px >= linear.width || py >= linear.height) continue;
            const float d = std::hypot(static_cast<float>(px) - spot.cx, static_cast<float>(py) - spot.cy);
            if (d >= r) continue;
            const float w = strength;
            const float a = std::max(0.05F, estimate.alpha[static_cast<std::size_t>(y * estimate.box_w + x)]);
            for (int c = 0; c < 3; ++c) {
                float& v = linear.at(px, py, c);
                v += w * (v / a - v);
            }
        }
    }
}

namespace {

// Feather weight: 1 inside r * (1 - feather / 2), smoothstep to 0 at r.
float feather_weight(const SpotPx& spot, const float d) {
    const float inner = spot.r * (1.0F - std::clamp(spot.feather, 0.0F, 1.0F) * 0.5F);
    return 1.0F - smoothstep(inner, spot.r, d);
}

// Copies the source patch (optionally plus the Poisson membrane of the boundary
// difference) into the disk. The feathered edge blends low frequencies linearly
// and high frequencies with variance-preserving weights, so grain keeps its
// strength across the transition (Heitz & Neyret 2018).
void patch_spot(Image& linear, const SpotPx& spot, const Point2 offset_px, const float opacity, const bool poisson) {
    if (linear.channels != 3 || linear.empty() || spot.r < 0.5F) return;
    const float strength = std::clamp(opacity, 0.0F, 1.0F);
    if (strength <= 0.0F) return;
    const Box box = box_around(spot, spot.r + 2.0F, linear.width, linear.height);
    if (box.w() <= 0 || box.h() <= 0) return;
    // A source dragged partly off the frame would repeat the edge pixels into the
    // spot: pull it back so its disk (and boundary band) lies in frame.
    const auto pull_in = [&](const float offset, const float centre, const int extent) {
        const float margin = spot.r + 2.0F;
        const float lo = margin - centre;
        const float hi = static_cast<float>(extent - 1) - margin - centre;
        return lo <= hi ? std::clamp(offset, lo, hi) : offset;
    };
    const int ox = static_cast<int>(std::lround(pull_in(offset_px.x, spot.cx, linear.width)));
    const int oy = static_cast<int>(std::lround(pull_in(offset_px.y, spot.cy, linear.height)));

    const cv::Mat target = image_view(linear)(cv::Rect(box.x0, box.y0, box.w(), box.h())).clone();
    cv::Mat source(box.h(), box.w(), CV_32FC3);
    cv::Mat dist(box.h(), box.w(), CV_32F);
    cv::Mat state(box.h(), box.w(), CV_8U, cv::Scalar(detail::kIgnore));
    for (int y = 0; y < box.h(); ++y) {
        // Out-of-frame source pixels repeat the frame edge.
        const int sy = std::clamp(box.y0 + y + oy, 0, linear.height - 1);
        for (int x = 0; x < box.w(); ++x) {
            const int sx = std::clamp(box.x0 + x + ox, 0, linear.width - 1);
            const float* sp = &linear.pixels[(static_cast<std::size_t>(sy) * linear.width + sx) * 3];
            auto& out = source.at<cv::Vec3f>(y, x);
            out = cv::Vec3f(sp[0], sp[1], sp[2]);
            const float d = std::hypot(static_cast<float>(box.x0 + x) - spot.cx, static_cast<float>(box.y0 + y) - spot.cy);
            dist.at<float>(y, x) = d;
            if (d < spot.r) state.at<std::uint8_t>(y, x) = detail::kUnknown;
            else if (d < spot.r + 1.5F) state.at<std::uint8_t>(y, x) = detail::kKnown;
        }
    }

    cv::Mat healed = target.clone();
    if (poisson) {
        cv::Mat membrane(box.h(), box.w(), CV_32FC3, cv::Scalar::all(0));
        for (int y = 0; y < box.h(); ++y)
            for (int x = 0; x < box.w(); ++x)
                if (state.at<std::uint8_t>(y, x) == detail::kKnown)
                    membrane.at<cv::Vec3f>(y, x) = target.at<cv::Vec3f>(y, x) - source.at<cv::Vec3f>(y, x);
        detail::solve_membrane(membrane, state);
        for (int y = 0; y < box.h(); ++y)
            for (int x = 0; x < box.w(); ++x)
                if (dist.at<float>(y, x) < spot.r) healed.at<cv::Vec3f>(y, x) = source.at<cv::Vec3f>(y, x) + membrane.at<cv::Vec3f>(y, x);
    } else {
        for (int y = 0; y < box.h(); ++y)
            for (int x = 0; x < box.w(); ++x)
                if (dist.at<float>(y, x) < spot.r) healed.at<cv::Vec3f>(y, x) = source.at<cv::Vec3f>(y, x);
    }

    // The feathered edge blends low frequencies linearly and high frequencies with
    // variance-preserving weights, so grain keeps its strength across the
    // transition (Heitz & Neyret 2018).
    cv::Mat low_t;
    cv::Mat low_h;
    cv::GaussianBlur(target, low_t, cv::Size(0, 0), 2.0, 2.0, cv::BORDER_REPLICATE);
    cv::GaussianBlur(healed, low_h, cv::Size(0, 0), 2.0, 2.0, cv::BORDER_REPLICATE);
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            const float d = dist.at<float>(y, x);
            if (d >= spot.r) continue;
            const float w = strength * feather_weight(spot, d);
            if (w <= 0.0F) continue;
            const cv::Vec3f h = healed.at<cv::Vec3f>(y, x);
            cv::Vec3f out = h;
            if (w < 0.999F) {
                const cv::Vec3f t = target.at<cv::Vec3f>(y, x);
                const cv::Vec3f lt = low_t.at<cv::Vec3f>(y, x);
                const cv::Vec3f lh = low_h.at<cv::Vec3f>(y, x);
                const float norm = 1.0F / std::sqrt(w * w + (1.0F - w) * (1.0F - w));
                out = (1.0F - w) * lt + w * lh + norm * (w * (h - lh) + (1.0F - w) * (t - lt));
            }
            float* dst = &linear.pixels[(static_cast<std::size_t>(box.y0 + y) * linear.width + box.x0 + x) * 3];
            dst[0] = out[0];
            dst[1] = out[1];
            dst[2] = out[2];
        }
    }
}

// Telea inpainting for spots too small to carry a ring or a source patch.
void inpaint_small_spot(Image& linear, const SpotPx& spot) {
    const Box box = box_around(spot, spot.r + 4.0F, linear.width, linear.height);
    if (box.w() < 2 || box.h() < 2) return;
    cv::Mat mask(box.h(), box.w(), CV_8U, cv::Scalar(0));
    bool any = false;
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            const float d = std::hypot(static_cast<float>(box.x0 + x) - spot.cx, static_cast<float>(box.y0 + y) - spot.cy);
            if (d < spot.r + 0.5F) { mask.at<std::uint8_t>(y, x) = 255; any = true; }
        }
    }
    if (!any) return;
    // Telea through a 16-bit round trip, scaled to the box's own range (OpenCV's
    // float path is not reliable here).
    for (int c = 0; c < 3; ++c) {
        cv::Mat src(box.h(), box.w(), CV_32F);
        for (int y = 0; y < box.h(); ++y)
            for (int x = 0; x < box.w(); ++x) src.at<float>(y, x) = linear.at(box.x0 + x, box.y0 + y, c);
        double lo = 0.0;
        double hi = 0.0;
        cv::minMaxLoc(src, &lo, &hi);
        const double span = std::max(1.0e-6, hi - lo);
        cv::Mat src16;
        src.convertTo(src16, CV_16U, 65535.0 / span, -lo * 65535.0 / span);
        cv::Mat dst16;
        cv::inpaint(src16, mask, dst16, 3.0, cv::INPAINT_TELEA);
        cv::Mat dst;
        dst16.convertTo(dst, CV_32F, span / 65535.0, lo);
        for (int y = 0; y < box.h(); ++y)
            for (int x = 0; x < box.w(); ++x)
                if (mask.at<std::uint8_t>(y, x) != 0) linear.at(box.x0 + x, box.y0 + y, c) = dst.at<float>(y, x);
    }
}

}  // namespace

void heal_spot(Image& linear, const SpotPx& spot, const Point2 offset_px, const float opacity) {
    patch_spot(linear, spot, offset_px, opacity, true);
}

void clone_spot(Image& linear, const SpotPx& spot, const Point2 offset_px, const float opacity) {
    patch_spot(linear, spot, offset_px, opacity, false);
}

Point2 find_spot_source(const Image& linear, const SpotPx& spot, const std::vector<Point2>& tried) {
    const float r = std::max(0.5F, spot.r);
    if (linear.channels != 3 || linear.empty()) return {2.2F * r, 0.0F};
    // Matching is about texture and level around the spot, so large spots search
    // at a reduced scale where the radius is about 32 px.
    const float scale = r > 32.0F ? 32.0F / r : 1.0F;
    const Box region = box_around(spot, 5.9F * r + 3.0F, linear.width, linear.height);
    const cv::Mat full = image_view(linear)(cv::Rect(region.x0, region.y0, region.w(), region.h()));
    cv::Mat local;
    if (scale < 1.0F) {
        const cv::Size size(std::max(1, static_cast<int>(std::lround(region.w() * scale))),
                            std::max(1, static_cast<int>(std::lround(region.h() * scale))));
        cv::resize(full, local, size, 0, 0, cv::INTER_AREA);
    } else {
        local = full;
    }
    const float sx_scale = static_cast<float>(local.cols) / static_cast<float>(region.w());
    const float sy_scale = static_cast<float>(local.rows) / static_cast<float>(region.h());
    cv::Mat luma;
    const cv::Matx13f weights(kLuma[0], kLuma[1], kLuma[2]);
    cv::transform(local, luma, weights);
    cv::Mat low;
    cv::GaussianBlur(luma, low, cv::Size(0, 0), 1.0, 1.0, cv::BORDER_REPLICATE);
    cv::Mat gx;
    cv::Mat gy;
    cv::Sobel(low, gx, CV_32F, 1, 0, 3, 0.125);
    cv::Sobel(low, gy, CV_32F, 0, 1, 3, 0.125);
    cv::Mat grad;
    cv::magnitude(gx, gy, grad);

    // Everything below is in the local (possibly scaled) frame.
    const float lcx = (spot.cx - static_cast<float>(region.x0) + 0.5F) * sx_scale - 0.5F;
    const float lcy = (spot.cy - static_cast<float>(region.y0) + 0.5F) * sy_scale - 0.5F;
    const float lr = std::max(0.5F, r * scale);
    const int stride = std::max(1, static_cast<int>(std::lround(lr / 16.0F)));
    const int reach = static_cast<int>(std::ceil(1.4F * lr));
    std::vector<cv::Point> ring_samples;
    std::vector<cv::Point> disk_samples;
    for (int oy = -reach; oy <= reach; oy += stride) {
        for (int ox = -reach; ox <= reach; ox += stride) {
            const float d = std::hypot(static_cast<float>(ox), static_cast<float>(oy));
            if (d < lr) disk_samples.emplace_back(ox, oy);
            else if (d <= 1.4F * lr) ring_samples.emplace_back(ox, oy);
        }
    }
    const int tcx = static_cast<int>(std::lround(lcx));
    const int tcy = static_cast<int>(std::lround(lcy));
    // The region is clipped only by the frame, so inside it means inside the frame.
    auto inside = [&](const int x, const int y) { return x >= 0 && y >= 0 && x < local.cols && y < local.rows; };

    constexpr float kOutPenalty = 1.0F;
    float best_score = std::numeric_limits<float>::infinity();
    cv::Point best_local(0, 0);
    for (const float distance : {2.2F, 3.0F, 4.5F}) {
        for (int step = 0; step < 24; ++step) {
            const float theta = static_cast<float>(step) * 6.2831853F / 24.0F;
            const int dx = static_cast<int>(std::lround(distance * lr * std::cos(theta)));
            const int dy = static_cast<int>(std::lround(distance * lr * std::sin(theta)));
            const int scx = tcx + dx;
            const int scy = tcy + dy;
            if (!inside(scx, scy)) continue;
            // Sources already tried (in full pixels) are skipped.
            const float fdx = static_cast<float>(dx) / sx_scale;
            const float fdy = static_cast<float>(dy) / sy_scale;
            if (std::any_of(tried.begin(), tried.end(), [&](const Point2& t) {
                    return std::hypot(fdx - t.x, fdy - t.y) < r;
                })) continue;
            int out = 0;
            for (const cv::Point& o : disk_samples)
                if (!inside(scx + o.x, scy + o.y)) ++out;
            const float out_frac = disk_samples.empty() ? 0.0F : static_cast<float>(out) / static_cast<float>(disk_samples.size());
            double ssd = 0.0;
            int n = 0;
            for (const cv::Point& o : ring_samples) {
                const int tx = tcx + o.x;
                const int ty = tcy + o.y;
                const int sx = scx + o.x;
                const int sy = scy + o.y;
                if (!inside(tx, ty) || !inside(sx, sy)) continue;
                // Source-ring pixels that fall on the blemish say nothing about a match.
                if (std::hypot(static_cast<float>(sx) - lcx, static_cast<float>(sy) - lcy) < lr) continue;
                const float dl = low.at<float>(ty, tx) - low.at<float>(sy, sx);
                const float dg = grad.at<float>(ty, tx) - grad.at<float>(sy, sx);
                ssd += static_cast<double>(dl) * dl + static_cast<double>(dg) * dg;
                ++n;
            }
            if (n < std::max(4, static_cast<int>(ring_samples.size() / 4))) continue;
            const float score = static_cast<float>(ssd / n) + kOutPenalty * out_frac;
            // Strictly better only: ties keep the nearer candidate (distances ascend).
            if (score < best_score) {
                best_score = score;
                best_local = {dx, dy};
            }
        }
    }
    if (!std::isfinite(best_score)) {
        // Nothing usable: step toward the frame centre.
        const float dir = spot.cx < 0.5F * static_cast<float>(linear.width) ? 1.0F : -1.0F;
        return {dir * 2.2F * r, 0.0F};
    }
    return {std::round(static_cast<float>(best_local.x) / sx_scale), std::round(static_cast<float>(best_local.y) / sy_scale)};
}

std::uint64_t spot_heal_working_bytes(const std::vector<Spot>& spots, const int width, const int height) {
    // patch_spot holds about eight float images over the spot's box (target, source,
    // healed, membrane, distances, the blend and the solver pyramid) and one solver
    // cell per unknown pixel.
    constexpr std::uint64_t kBytesPerBoxPixel = 96;
    constexpr std::uint64_t kBytesPerUnknown = 32;
    std::uint64_t largest = 0;
    for (const Spot& spot : spots) {
        const SpotPx px = spot_to_pixels(spot, width, height);
        if (!(px.r > 0.0F)) continue;
        const Box box = box_around(px, px.r + 2.0F, width, height);
        const auto area = static_cast<std::uint64_t>(std::max(0, box.w())) * static_cast<std::uint64_t>(std::max(0, box.h()));
        const auto unknown = static_cast<std::uint64_t>(3.14159265 * static_cast<double>(px.r) * px.r);
        largest = std::max(largest, area * kBytesPerBoxPixel + unknown * kBytesPerUnknown);
    }
    return largest;
}

SpotApplyReport apply_spots(Image& linear, const std::vector<Spot>& spots, const float clip_level) {
    SpotApplyReport report;
    if (linear.channels != 3 || linear.empty()) {
        report.skipped = static_cast<int>(spots.size());
        report.modes.assign(spots.size(), "skipped");
        return report;
    }
    const float long_edge = static_cast<float>(std::max(linear.width, linear.height));
    for (const Spot& spot : spots) {
        const SpotPx px = spot_to_pixels(spot, linear.width, linear.height);
        const bool outside = px.cx + px.r < 0.0F || px.cy + px.r < 0.0F ||
                             px.cx - px.r > static_cast<float>(linear.width - 1) ||
                             px.cy - px.r > static_cast<float>(linear.height - 1);
        if (!(px.r >= 0.5F) || outside || !std::isfinite(px.cx) || !std::isfinite(px.cy)) {
            ++report.skipped;
            report.modes.emplace_back("skipped");
            continue;
        }
        if (px.r < 3.0F) {
            inpaint_small_spot(linear, px);
            ++report.healed;
            report.modes.emplace_back("heal");
            continue;
        }
        SpotMode mode = spot.mode;
        DustEstimate est;
        if (mode == SpotMode::Auto || mode == SpotMode::Repair) {
            est = estimate_dust(linear, px, clip_level);
            const bool repairable = est.valid && est.alpha_min >= 0.35F && est.alpha_spread <= 0.08F;
            if (mode == SpotMode::Auto) {
                // A spot with no measurable shadow has nothing to repair; heal it instead.
                mode = repairable && est.alpha_min < 0.98F ? SpotMode::Repair : SpotMode::Heal;
            } else if (!est.valid || est.alpha_min < 0.35F) {
                // Nothing to anchor a repair, or a nearly opaque speck that dividing
                // would blow out: heal it.
                mode = SpotMode::Heal;
            }
        }
        if (mode == SpotMode::Repair) {
            repair_dust(linear, px, est, spot.opacity);
            ++report.repaired;
            report.modes.emplace_back("repair");
            continue;
        }
        Point2 offset{spot.source_dx * long_edge, spot.source_dy * long_edge};
        if (offset.x == 0.0F && offset.y == 0.0F) offset = find_spot_source(linear, px);
        if (mode == SpotMode::Clone) {
            clone_spot(linear, px, offset, spot.opacity);
            ++report.cloned;
            report.modes.emplace_back("clone");
        } else {
            heal_spot(linear, px, offset, spot.opacity);
            ++report.healed;
            report.modes.emplace_back("heal");
        }
    }
    return report;
}

}  // namespace dfee
