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

// Bounds of the shape's centre line: the stroke's points (or the centre), in pixels.
struct Extent { float x0, y0, x1, y1; };
Extent shape_extent(const SpotPx& s) {
    Extent e{s.cx, s.cy, s.cx, s.cy};
    for (const Point2& p : s.path) {
        e.x0 = std::min(e.x0, s.cx + p.x); e.x1 = std::max(e.x1, s.cx + p.x);
        e.y0 = std::min(e.y0, s.cy + p.y); e.y1 = std::max(e.y1, s.cy + p.y);
    }
    return e;
}

// The box holding everything within `margin` of the shape's centre line.
Box shape_box(const SpotPx& s, const float margin, const int width, const int height) {
    const Extent e = shape_extent(s);
    Box b;
    b.x0 = std::clamp(static_cast<int>(std::floor(e.x0 - margin)), 0, width);
    b.y0 = std::clamp(static_cast<int>(std::floor(e.y0 - margin)), 0, height);
    b.x1 = std::clamp(static_cast<int>(std::ceil(e.x1 + margin)) + 1, 0, width);
    b.y1 = std::clamp(static_cast<int>(std::ceil(e.y1 + margin)) + 1, 0, height);
    return b;
}

// Half the diagonal of the shape's bounds plus its radius: a shift of twice this
// carries the shape clear of itself.
float shape_reach(const SpotPx& s) {
    const Extent e = shape_extent(s);
    return 0.5F * std::hypot(e.x1 - e.x0, e.y1 - e.y0) + s.r;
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
    SpotPx px{spot.x * static_cast<float>(width) - 0.5F, spot.y * static_cast<float>(height) - 0.5F,
              std::min(spot.radius, kMaxSpotRadius) * long_edge, spot.feather, {}};
    px.path.reserve(spot.path.size());
    for (const Point2& p : spot.path) px.path.push_back({p.x * long_edge, p.y * long_edge});
    return px;
}

float spot_shape_distance(const SpotPx& spot, const float x, const float y) {
    const float px = x - spot.cx, py = y - spot.cy;
    if (spot.path.empty()) return std::hypot(px, py);
    if (spot.path.size() == 1) return std::hypot(px - spot.path[0].x, py - spot.path[0].y);
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i + 1 < spot.path.size(); ++i) {
        const Point2 a = spot.path[i], b = spot.path[i + 1];
        const float vx = b.x - a.x, vy = b.y - a.y;
        const float len2 = vx * vx + vy * vy;
        const float t = len2 > 0.0F ? std::clamp(((px - a.x) * vx + (py - a.y) * vy) / len2, 0.0F, 1.0F) : 0.0F;
        best = std::min(best, std::hypot(px - a.x - t * vx, py - a.y - t * vy));
    }
    return best;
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

// Out-of-focus dust is a soft shadow whose faint outer part the top-hat core misses
// (on real sky frames the shadow fades out at about three times the core's reach).
// The radial profile of log luma, against a plane fitted to a background annulus,
// is walked outward until the shadow falls below a fraction of its depth or into
// the background noise. Returns the shadow's extent in pixels, or 0 when the
// surroundings are too busy to judge (the core fit is kept then).
float soft_extent(const Image& linear, const SpeckFit& core, const float max_r) {
    const float r_out = max_r;
    const float r_bg = 0.8F * r_out;
    const int x0 = std::max(0, static_cast<int>(std::floor(core.cx - r_out)));
    const int y0 = std::max(0, static_cast<int>(std::floor(core.cy - r_out)));
    const int x1 = std::min(linear.width - 1, static_cast<int>(std::ceil(core.cx + r_out)));
    const int y1 = std::min(linear.height - 1, static_cast<int>(std::ceil(core.cy + r_out)));
    const int step = std::max(1, static_cast<int>(std::ceil(r_out / 160.0F)));
    const int bins = static_cast<int>(std::ceil(r_out / static_cast<float>(step)));
    if (bins < 8) return 0.0F;
    // Plane fit z = a + b*dx + c*dy over the background annulus (least squares).
    struct Sample { float d; float dx; float dy; float z; };
    std::vector<Sample> samples;
    samples.reserve(static_cast<std::size_t>((x1 - x0) / step + 1) * static_cast<std::size_t>((y1 - y0) / step + 1));
    for (int y = y0; y <= y1; y += step)
        for (int x = x0; x <= x1; x += step) {
            const float dx = static_cast<float>(x) - core.cx, dy = static_cast<float>(y) - core.cy;
            const float d = std::hypot(dx, dy);
            if (d > r_out) continue;
            float v = 0.0F;
            for (int c = 0; c < 3; ++c) v += kLuma[c] * linear.at(x, y, c);
            samples.push_back({d, dx, dy, std::log(std::max(v, 1.0e-4F))});
        }
    cv::Mat A(0, 3, CV_64F), z(0, 1, CV_64F);
    for (const Sample& s : samples)
        if (s.d >= r_bg) {
            const double row[3] = {1.0, s.dx, s.dy};
            A.push_back(cv::Mat(1, 3, CV_64F, const_cast<double*>(row)).clone());
            z.push_back(static_cast<double>(s.z));
        }
    if (A.rows < 24) return 0.0F;
    cv::Mat plane;
    if (!cv::solve(A, z, plane, cv::DECOMP_SVD)) return 0.0F;
    const double pa = plane.at<double>(0), pb = plane.at<double>(1), pc = plane.at<double>(2);
    // Per-ring medians of the residual; the background's spread sets the noise.
    std::vector<std::vector<float>> rings(static_cast<std::size_t>(bins));
    std::vector<float> bg;
    for (const Sample& s : samples) {
        float res = s.z - static_cast<float>(pa + pb * s.dx + pc * s.dy);
        if (!core.dark) res = -res;
        const int k = std::min(bins - 1, static_cast<int>(s.d / static_cast<float>(step)));
        rings[static_cast<std::size_t>(k)].push_back(-res);   // shadow depth, positive
        if (s.d >= r_bg) bg.push_back(res);
    }
    auto median = [](std::vector<float> v) {
        if (v.empty()) return 0.0F;
        const auto m = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
        std::nth_element(v.begin(), m, v.end());
        return *m;
    };
    std::vector<float> absdev;
    absdev.reserve(bg.size());
    const float bg_med = median(bg);
    for (const float v : bg) absdev.push_back(std::fabs(v - bg_med));
    const float sigma = 1.4826F * median(absdev);
    std::vector<float> depth(static_cast<std::size_t>(bins), 0.0F);
    for (int k = 0; k < bins; ++k) depth[static_cast<std::size_t>(k)] = median(rings[static_cast<std::size_t>(k)]);
    const float peak = std::max(depth[0], bins > 1 ? depth[1] : 0.0F);
    // Too busy to read a profile: the shadow does not stand clear of the background.
    if (peak < 3.0F * sigma) return 0.0F;
    const float core_bin = core.r / static_cast<float>(step);
    int run = 0;
    for (int k = 0; k < bins; ++k) {
        const auto ku = static_cast<std::size_t>(k);
        const float floor_k = std::max(0.06F * peak, 2.5F * sigma / std::sqrt(static_cast<float>(std::max<std::size_t>(1, rings[ku].size()))));
        if (static_cast<float>(k) >= 0.5F * core_bin && depth[ku] < floor_k) {
            if (++run >= 3) return static_cast<float>((k - 2) * step);
        } else {
            run = 0;
        }
    }
    return 0.0F;   // never fell off before the background annulus: not a bounded shadow
}

// Grows a core fit to the whole soft shadow around it, capped at cap_r.
SpeckFit cover_soft_shadow(const Image& linear, SpeckFit fit, const float search_r, const float cap_r) {
    if (!fit.found) return fit;
    const float reach = std::max(1.0F, (fit.r - 1.5F) / 1.3F);
    const float max_r = std::min(cap_r, std::max(6.0F * reach + 8.0F, 1.5F * search_r));
    const float extent = soft_extent(linear, fit, max_r);
    if (extent > 0.0F) fit.r = std::clamp(extent * 1.08F + 1.5F, fit.r, cap_r);
    return fit;
}

}  // namespace

SpeckFit find_speck(const Image& linear, const SpotPx& search) {
    if (linear.empty() || linear.channels != 3 || search.r < 1.5F) return {};
    const float cap_r = kMaxSpotRadius * static_cast<float>(std::max(linear.width, linear.height));
    // Large search circles are scanned at a scale where the radius is 64 px, then
    // the speck is refined at full scale in a circle around what was found.
    constexpr float kScanRadius = 64.0F;
    if (search.r <= kScanRadius) return cover_soft_shadow(linear, find_speck_scaled(linear, search, 1.0F), search.r, cap_r);
    const SpeckFit coarse = find_speck_scaled(linear, search, kScanRadius / search.r);
    if (!coarse.found) return coarse;
    const SpotPx refine{coarse.cx, coarse.cy, std::min(search.r, std::max(6.0F, 2.0F * coarse.r)), search.feather};
    const SpeckFit fine = find_speck_scaled(linear, refine, std::min(1.0F, kScanRadius / refine.r));
    return cover_soft_shadow(linear, fine.found ? fine : coarse, search.r, cap_r);
}

std::vector<SpeckFit> find_dust(const Image& linear, const float sensitivity) {
    std::vector<SpeckFit> out;
    if (linear.empty() || linear.channels != 3 || linear.width < 16 || linear.height < 16) return out;
    const float sens = std::clamp(sensitivity, 0.0F, 1.0F);
    const int long_edge = std::max(linear.width, linear.height);
    const float scale = std::min(1.0F, 1600.0F / static_cast<float>(long_edge));
    const Box all{0, 0, linear.width, linear.height};
    const cv::Mat log_luma = log_luma_patch(linear, all, scale);
    const int W = log_luma.cols, H = log_luma.rows;
    // Sizes below are for a 1600 px long edge and scale with the scan.
    const float unit = static_cast<float>(std::max(W, H)) / 1600.0F;
    const auto odd = [](const float v) { const int i = std::max(3, static_cast<int>(std::lround(v))); return i | 1; };

    // Busy: fine texture energy well above the local noise floor, or a steep step.
    // The floor is the lower envelope of the energy over a wide window, so a noisier
    // part of the sky is not mistaken for texture; it is held within 4x of the
    // frame's mid-tone floor, so uniform texture (water, foliage) still counts.
    cv::Mat fine;
    cv::GaussianBlur(log_luma, fine, cv::Size(0, 0), 1.5);
    fine = log_luma - fine;
    cv::Mat energy;
    const int ewin = odd(21.0F * unit);
    cv::boxFilter(fine.mul(fine), energy, CV_32F, cv::Size(ewin, ewin));
    std::vector<float> mid_energy;
    for (int y = 0; y < H; y += 2)
        for (int x = 0; x < W; x += 2) {
            const float v = log_luma.at<float>(y, x);
            if (v > -4.6F && v < -0.1F) mid_energy.push_back(energy.at<float>(y, x));
        }
    float global_floor = 1.6e-5F;
    if (!mid_energy.empty()) {
        const auto q = mid_energy.begin() + static_cast<std::ptrdiff_t>(mid_energy.size() / 4);
        std::nth_element(mid_energy.begin(), q, mid_energy.end());
        global_floor = std::max(global_floor, *q);
    }
    cv::Mat floor_map;
    const int fwin = odd(121.0F * unit);
    cv::erode(energy, floor_map, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(fwin, fwin)));
    cv::GaussianBlur(floor_map, floor_map, cv::Size(0, 0), 40.0 * unit);
    floor_map = cv::min(cv::max(floor_map, global_floor), 4.0F * global_floor);
    cv::Mat busy = energy > 3.0F * floor_map;
    {
        cv::Mat soft, gx, gy, grad;
        cv::GaussianBlur(log_luma, soft, cv::Size(0, 0), 2.0);
        cv::Sobel(soft, gx, CV_32F, 1, 0, 3, 0.125);
        cv::Sobel(soft, gy, CV_32F, 0, 1, 3, 0.125);
        cv::magnitude(gx, gy, grad);
        busy |= grad > 0.06F;
    }
    cv::Mat quiet;
    cv::dilate(busy, quiet, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(odd(15.0F * unit), odd(15.0F * unit))));
    quiet = quiet == 0;

    // Dark round blobs: maxima of the scale-normalised Laplacian of Gaussian over
    // space and scale (Lindeberg 1998, "Feature detection with automatic scale
    // selection"). Positive at a dark blob; its scale gives its size.
    constexpr int kScales = 12;
    std::array<float, kScales> sigmas{};
    for (int i = 0; i < kScales; ++i) sigmas[static_cast<std::size_t>(i)] = 2.0F * unit * std::pow(1.25F, static_cast<float>(i));
    struct Blob { float v; int x; int y; float rad; };
    std::vector<Blob> blobs;
    const float floor_response = 0.012F - 0.006F * sens;
    std::array<cv::Mat, 3> resp, blur;     // scales i - 1, i, i + 1
    const auto level = [&](const int i, cv::Mat& r, cv::Mat& g) {
        const float s = sigmas[static_cast<std::size_t>(i)];
        cv::GaussianBlur(log_luma, g, cv::Size(0, 0), s);
        cv::Laplacian(g, r, CV_32F, 3);
        r *= s * s;
    };
    level(0, resp[1], blur[1]);
    level(1, resp[2], blur[2]);
    for (int i = 0; i < kScales; ++i) {
        // resp[1] is scale i, resp[0] the one below (empty at 0), resp[2] the one above.
        cv::Mat neighbourhood;
        cv::dilate(resp[1], neighbourhood, cv::Mat::ones(3, 3, CV_8U));
        for (int j : {0, 2}) {
            if (resp[static_cast<std::size_t>(j)].empty()) continue;
            cv::Mat d;
            cv::dilate(resp[static_cast<std::size_t>(j)], d, cv::Mat::ones(3, 3, CV_8U));
            neighbourhood = cv::max(neighbourhood, d);
        }
        // This scale's noise: the spread of the response over the quiet areas.
        std::vector<float> q;
        for (int y = 0; y < H; y += 3)
            for (int x = 0; x < W; x += 3)
                if (quiet.at<std::uint8_t>(y, x)) q.push_back(resp[1].at<float>(y, x));
        float thr = floor_response;
        if (q.size() > 64) {
            const auto m = q.begin() + static_cast<std::ptrdiff_t>(q.size() / 2);
            std::nth_element(q.begin(), m, q.end());
            const float med = *m;
            for (float& v : q) v = std::fabs(v - med);
            std::nth_element(q.begin(), q.begin() + static_cast<std::ptrdiff_t>(q.size() / 2), q.end());
            thr = std::max(thr, (7.0F - 3.0F * sens) * 1.4826F * q[q.size() / 2]);
        }
        const cv::Mat& r = resp[1];
        const cv::Mat& g = blur[1];
        const float rad = 1.414F * sigmas[static_cast<std::size_t>(i)];
        for (int y = 1; y < H - 1; ++y)
            for (int x = 1; x < W - 1; ++x) {
                const float v = r.at<float>(y, x);
                if (v <= thr || v < neighbourhood.at<float>(y, x)) continue;
                // A blob, not a ridge or an edge: the Hessian's eigenvalues within 3x
                // of each other (the test of Lowe 2004, section 4.1).
                const float dxx = g.at<float>(y, x + 1) - 2.0F * g.at<float>(y, x) + g.at<float>(y, x - 1);
                const float dyy = g.at<float>(y + 1, x) - 2.0F * g.at<float>(y, x) + g.at<float>(y - 1, x);
                const float dxy = 0.25F * (g.at<float>(y + 1, x + 1) - g.at<float>(y + 1, x - 1) -
                                           g.at<float>(y - 1, x + 1) + g.at<float>(y - 1, x - 1));
                const float tr = dxx + dyy, det = dxx * dyy - dxy * dxy;
                if (det <= 0.0F || tr * tr / det > 16.0F / 3.0F) continue;
                blobs.push_back({v, x, y, rad});
            }
        resp[0] = resp[1]; blur[0] = blur[1];
        resp[1] = resp[2]; blur[1] = blur[2];
        if (i + 2 < kScales) level(i + 2, resp[2], blur[2]);
        else { resp[2].release(); blur[2].release(); }
    }
    std::sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b) { return a.v > b.v; });

    const auto median_of = [](std::vector<float>& v) {
        if (v.empty()) return 0.0F;
        const auto m = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
        std::nth_element(v.begin(), m, v.end());
        return *m;
    };
    std::vector<Blob> kept;
    for (const Blob& b : blobs) {
        if (std::any_of(kept.begin(), kept.end(), [&](const Blob& k) {
                return std::hypot(static_cast<float>(k.x - b.x), static_cast<float>(k.y - b.y)) < 0.8F * std::max(k.rad, b.rad);
            })) continue;
        if (static_cast<float>(std::min({b.x, b.y, W - 1 - b.x, H - 1 - b.y})) < b.rad + 3.0F) continue;
        // Darker than its surroundings, which are not near black (dust there is invisible).
        std::vector<float> inner, outer;
        const int reach = static_cast<int>(std::ceil(3.0F * b.rad)) + 2;
        const int pad = static_cast<int>(std::max(6.0F, 1.5F * b.rad));
        // The blob's own extent is about twice its scale's radius; its steep rim may
        // itself look busy, so the rings below start outside it.
        const float ring_in = 2.0F * b.rad + 2.0F, ring_out = ring_in + static_cast<float>(pad);
        // Clear of texture and edges by more than its own size.
        const float clear_in = ring_in, clear_out = 3.0F * b.rad + 10.0F * unit;
        int ring_n = 0, ring_busy = 0, near_busy = 0;
        const int span = std::max({reach, static_cast<int>(ring_out), static_cast<int>(std::ceil(clear_out))});
        for (int dy = -span; dy <= span; ++dy)
            for (int dx = -span; dx <= span; ++dx) {
                const int x = b.x + dx, y = b.y + dy;
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                const float d = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                if (d <= 0.7F * b.rad) inner.push_back(log_luma.at<float>(y, x));
                else if (d > 2.0F * b.rad && d <= 3.0F * b.rad) outer.push_back(log_luma.at<float>(y, x));
                if (d > ring_in && d <= ring_out) { ++ring_n; ring_busy += busy.at<std::uint8_t>(y, x) ? 1 : 0; }
                if (d > clear_in && d <= clear_out && busy.at<std::uint8_t>(y, x)) ++near_busy;
            }
        if (near_busy > 0) continue;
        const float outer_level = median_of(outer);
        const float depth = inner.empty() ? 0.0F : outer_level - median_of(inner);
        if (inner.empty() || outer.empty() || depth <= 0.0F || outer_level < std::log(0.02F)) continue;
        // Dust lies on an even surround (its spread is the noise); a gap between cloud
        // wisps or other bright detail has an uneven one. Only the bright side counts:
        // a neighbouring speck darkens part of the surround and must not rule a speck out.
        std::vector<float> above;
        for (const float v : outer) if (v > outer_level) above.push_back(v - outer_level);
        const float spread = above.empty() ? 0.0F : median_of(above) / 0.674F;   // half-normal median
        const float noise = std::sqrt(floor_map.at<float>(b.y, b.x));
        if (spread > std::max(0.35F * depth, 3.0F * noise)) continue;
        // The ring around it is quiet (sky, a plain wall).
        if (ring_n == 0 || static_cast<float>(ring_busy) > 0.1F * static_cast<float>(ring_n)) continue;
        kept.push_back(b);
        if (kept.size() >= 400) break;
    }

    // Each blob is fitted at full resolution (find_speck, with its soft-shadow
    // extent), within bounds set by the blob's scale and its nearest neighbour.
    for (const Blob& b : kept) {
        float nearest = std::numeric_limits<float>::max();
        for (const Blob& o : kept)
            if (&o != &b) nearest = std::min(nearest, std::hypot(static_cast<float>(o.x - b.x), static_cast<float>(o.y - b.y)));
        const float fx = (static_cast<float>(b.x) + 0.5F) / scale - 0.5F;
        const float fy = (static_cast<float>(b.y) + 0.5F) / scale - 0.5F;
        const float own = (2.0F * b.rad + 2.0F) / scale;            // the blob's own extent
        const float hi = std::min((2.6F * b.rad + 2.0F) / scale, std::max(own, 0.9F * nearest / scale));
        const float lo = std::min(hi, b.rad / scale);
        SpeckFit fit = find_speck(linear, {fx, fy, std::max(3.0F, (1.5F * b.rad + 2.0F) / scale), 0.5F});
        if (!fit.found || !fit.dark || std::hypot(fit.cx - fx, fit.cy - fy) > own) {
            fit = SpeckFit{true, true, fx, fy, std::min(own, hi)};
        }
        fit.r = std::clamp(fit.r, std::max(1.5F, lo), std::max(1.5F, hi));
        const bool duplicate = std::any_of(out.begin(), out.end(), [&](const SpeckFit& o) {
            return std::hypot(o.cx - fit.cx, o.cy - fit.cy) < 0.6F * std::max(o.r, fit.r);
        });
        if (!duplicate) out.push_back(fit);
    }
    return out;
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
    const Box box = shape_box(spot, spot.r + 2.0F, linear.width, linear.height);
    if (box.w() <= 0 || box.h() <= 0) return;
    // A source dragged partly off the frame would repeat the edge pixels into the
    // spot: pull it back so its shape (and boundary band) lies in frame.
    const Extent ext = shape_extent(spot);
    const auto pull_in = [&](const float offset, const float lo_edge, const float hi_edge, const int extent) {
        const float margin = spot.r + 2.0F;
        const float lo = margin - lo_edge;
        const float hi = static_cast<float>(extent - 1) - margin - hi_edge;
        return lo <= hi ? std::clamp(offset, lo, hi) : offset;
    };
    const int ox = static_cast<int>(std::lround(pull_in(offset_px.x, ext.x0, ext.x1, linear.width)));
    const int oy = static_cast<int>(std::lround(pull_in(offset_px.y, ext.y0, ext.y1, linear.height)));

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
            const float d = spot_shape_distance(spot, static_cast<float>(box.x0 + x), static_cast<float>(box.y0 + y));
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
    const Box box = shape_box(spot, spot.r + 4.0F, linear.width, linear.height);
    if (box.w() < 2 || box.h() < 2) return;
    cv::Mat mask(box.h(), box.w(), CV_8U, cv::Scalar(0));
    bool any = false;
    for (int y = 0; y < box.h(); ++y) {
        for (int x = 0; x < box.w(); ++x) {
            const float d = spot_shape_distance(spot, static_cast<float>(box.x0 + x), static_cast<float>(box.y0 + y));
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
    const bool stroke = !spot.path.empty();
    // A round spot's reach is its radius; a stroke's covers its whole path.
    const float reach_px = stroke ? shape_reach(spot) : r;
    if (linear.channels != 3 || linear.empty()) return {2.2F * reach_px, 0.0F};
    // Matching is about texture and level around the spot, so large spots search
    // at a reduced scale where the radius is about 32 px (and a long stroke's
    // reach about 200 px).
    const float scale = std::min({1.0F, 32.0F / r, 200.0F / reach_px});
    const Box region = shape_box(spot, 4.5F * reach_px + 1.4F * r + 3.0F, linear.width, linear.height);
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
    const float lreach = stroke ? reach_px * scale : lr;
    // The shape in the local frame, centred on the spot's anchor.
    SpotPx lshape{lcx, lcy, lr, spot.feather, {}};
    for (const Point2& p : spot.path) lshape.path.push_back({p.x * sx_scale, p.y * sy_scale});
    const float band = stroke ? std::max(1.4F * lr, lr + 2.0F) : 1.4F * lr;
    const int stride = std::max(1, static_cast<int>(std::lround((stroke ? std::max(lr, lreach / 8.0F) : lr) / 16.0F)));
    std::vector<cv::Point> ring_samples;
    std::vector<cv::Point> disk_samples;
    {
        const Extent e = shape_extent(lshape);
        const int ax0 = static_cast<int>(std::floor(e.x0 - band - lcx)), ax1 = static_cast<int>(std::ceil(e.x1 + band - lcx));
        const int ay0 = static_cast<int>(std::floor(e.y0 - band - lcy)), ay1 = static_cast<int>(std::ceil(e.y1 + band - lcy));
        for (int oy = ay0; oy <= ay1; oy += stride) {
            for (int ox = ax0; ox <= ax1; ox += stride) {
                const float d = stroke ? spot_shape_distance(lshape, lcx + static_cast<float>(ox), lcy + static_cast<float>(oy))
                                       : std::hypot(static_cast<float>(ox), static_cast<float>(oy));
                if (d < lr) disk_samples.emplace_back(ox, oy);
                else if (d <= band) ring_samples.emplace_back(ox, oy);
            }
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
            const int dx = static_cast<int>(std::lround(distance * lreach * std::cos(theta)));
            const int dy = static_cast<int>(std::lround(distance * lreach * std::sin(theta)));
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
                const float on_blemish = stroke ? spot_shape_distance(lshape, static_cast<float>(sx), static_cast<float>(sy))
                                                : std::hypot(static_cast<float>(sx) - lcx, static_cast<float>(sy) - lcy);
                if (on_blemish < lr) continue;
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
        return {dir * 2.2F * reach_px, 0.0F};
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
        const Box box = shape_box(px, px.r + 2.0F, width, height);
        const auto area = static_cast<std::uint64_t>(std::max(0, box.w())) * static_cast<std::uint64_t>(std::max(0, box.h()));
        double length = 0.0;
        for (std::size_t i = 0; i + 1 < px.path.size(); ++i)
            length += std::hypot(px.path[i + 1].x - px.path[i].x, px.path[i + 1].y - px.path[i].y);
        const auto unknown = std::min(area, static_cast<std::uint64_t>(3.14159265 * static_cast<double>(px.r) * px.r + 2.0 * px.r * length));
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
        const Extent ext = shape_extent(px);
        const bool outside = ext.x1 + px.r < 0.0F || ext.y1 + px.r < 0.0F ||
                             ext.x0 - px.r > static_cast<float>(linear.width - 1) ||
                             ext.y0 - px.r > static_cast<float>(linear.height - 1);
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
        // Repair models a round dust shadow; a painted stroke is healed.
        if (!px.path.empty() && mode != SpotMode::Clone) mode = SpotMode::Heal;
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
