#include "dfee/film_spill.hpp"

#include "dfee/parallel.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace dfee {
namespace {

// A 2D radial exponential exp(-r/lambda) approximated by a Gaussian mixture, sigma = lambda * s_i.
// Weights from a relative-error non-negative least-squares fit of the radial profile over
// 0.25..8 lambda (max error about 13% between 0.5 and 8 lambda), normalised to 1.
constexpr std::array<float, 3> kMixSigma{0.5F, 1.2F, 2.5F};
constexpr std::array<float, 3> kMixWeight{0.06821F, 0.62075F, 0.31103F};

// Gaussian cost grows with sigma. Components up to this sigma run at full resolution; wider
// ones run on a cascade of area-downsampled levels (each made from the previous one) where
// their sigma is about this many pixels, accumulated coarse to fine, so a full-resolution frame
// pays for one downsample and one upsample whatever the spread. Smooth Gaussians survive the
// bilinear upsampling; the energy renormalisation absorbs the small resampling drift.
constexpr double kProxySigmaPx = 1.5;

struct Component {
    double sigma;    // full-resolution pixels
    double weight;
};

// Sum over components of weight * (Gaussian(sigma) * src).
cv::Mat scatter(const cv::Mat& src, std::vector<Component> components) {
    cv::Mat full = cv::Mat::zeros(src.size(), src.type());
    cv::Mat blurred;
    std::vector<Component> wide;
    for (const auto& c : components) {
        if (c.sigma < 0.5) {
            cv::scaleAdd(src, c.weight, full, full);   // sub-pixel Gaussian: identity
        } else if (c.sigma <= kProxySigmaPx) {
            cv::GaussianBlur(src, blurred, cv::Size(0, 0), c.sigma, c.sigma, cv::BORDER_REFLECT);
            cv::scaleAdd(blurred, c.weight, full, full);
        } else {
            wide.push_back(c);
        }
    }
    if (wide.empty()) return full;
    std::sort(wide.begin(), wide.end(), [](const Component& a, const Component& b) { return a.sigma < b.sigma; });

    std::vector<cv::Mat> levels;
    cv::Mat previous = src;
    for (const auto& c : wide) {
        const double factor = kProxySigmaPx / c.sigma;
        const cv::Size size(static_cast<int>(std::lround(src.cols * factor)), static_cast<int>(std::lround(src.rows * factor)));
        if (size.width >= 4 && size.height >= 4 && size.width < previous.cols && size.height < previous.rows) {
            cv::Mat level;
            cv::resize(previous, level, size, 0, 0, cv::INTER_AREA);
            previous = level;
        }
        levels.push_back(previous);
    }
    cv::Mat acc;
    for (std::size_t i = wide.size(); i-- > 0;) {
        const cv::Mat& level = levels[i];
        const double sigma = wide[i].sigma * static_cast<double>(level.cols) / static_cast<double>(src.cols);
        cv::GaussianBlur(level, blurred, cv::Size(0, 0), sigma, sigma, cv::BORDER_REFLECT);
        if (acc.empty()) {
            acc = blurred * wide[i].weight;
        } else {
            if (acc.size() != level.size()) cv::resize(acc, acc, level.size(), 0, 0, cv::INTER_LINEAR);
            cv::scaleAdd(blurred, wide[i].weight, acc, acc);
        }
    }
    if (acc.size() != src.size()) {
        cv::resize(acc, blurred, src.size(), 0, 0, cv::INTER_LINEAR);   // reuse the full-size buffer
        full += blurred;
    } else {
        full += acc;
    }
    return full;
}

}  // namespace

FilmSpillParams film_spill_params(const float glow) {
    const float g = std::clamp(glow, 0.0F, 100.0F) / 100.0F;
    // Perceptual (exponential) amount: Glow 50 moves about 4.5% of the light, the scale of lens
    // veiling glare, which the film's log response already shows as a clear edge spill; Glow 100
    // reaches the 0.45 cap (a strong diffusion filter). weight = 0.45 * (81^g - 1) / 80.
    return {
        .weight = 0.45F * (std::pow(81.0F, g) - 1.0F) / 80.0F,
        .short_scale = 0.0015F,
        .long_scale = 0.008F * (1.0F + 1.5F * g),
        .long_share = 0.15F,
    };
}

Image apply_film_spill(Image rgb_linear, const FilmSpillParams& params, const int frame_short_edge) {
    if (rgb_linear.channels != 3 || rgb_linear.empty() || params.weight <= 0.0F) return rgb_linear;
    const int w = rgb_linear.width;
    const int h = rgb_linear.height;
    const float short_edge = static_cast<float>(frame_short_edge > 0 ? frame_short_edge : std::min(w, h));
    const float weight = std::clamp(params.weight, 0.0F, 0.45F);
    const float long_share = std::clamp(params.long_share, 0.0F, 1.0F);
    const std::size_t row_values = static_cast<std::size_t>(w) * 3U;

    // Light that scatters is non-negative and finite; NaN and negative values do not emit. The
    // image itself is the emitter unless it holds such values (then a sanitised copy is made), so
    // the usual peak is three full images: this one, the scatter accumulator and one blur buffer.
    std::vector<unsigned char> row_dirty(static_cast<std::size_t>(h), 0);
    parallel_for_rows(h, [&](const int y) {
        const std::size_t base = static_cast<std::size_t>(y) * row_values;
        for (std::size_t i = base; i < base + row_values; ++i) {
            const float v = rgb_linear.pixels[i];
            if (!std::isfinite(v) || v < 0.0F) { row_dirty[static_cast<std::size_t>(y)] = 1; return; }
        }
    });
    const bool clean = std::none_of(row_dirty.begin(), row_dirty.end(), [](unsigned char d) { return d != 0; });
    Image emit;
    if (!clean) {
        emit = Image(w, h, 3);
        parallel_for_rows(h, [&](const int y) {
            const std::size_t base = static_cast<std::size_t>(y) * row_values;
            for (std::size_t i = base; i < base + row_values; ++i) {
                const float v = rgb_linear.pixels[i];
                emit.pixels[i] = std::isfinite(v) ? std::max(v, 0.0F) : 0.0F;
            }
        });
    }
    const cv::Mat src(h, w, CV_32FC3, clean ? rgb_linear.pixels.data() : emit.pixels.data());

    // K = (1 - long_share) * Exp(short) + long_share * Exp(long), each exponential a Gaussian mixture.
    std::vector<Component> components;
    for (std::size_t i = 0; i < kMixSigma.size(); ++i) {
        components.push_back({static_cast<double>(kMixSigma[i] * params.short_scale * short_edge),
                              static_cast<double>((1.0F - long_share) * kMixWeight[i])});
        components.push_back({static_cast<double>(kMixSigma[i] * params.long_scale * short_edge),
                              static_cast<double>(long_share * kMixWeight[i])});
    }
    const cv::Mat scattered = scatter(src, components);

    // Borders and the proxy resample are not exactly energy-preserving: restore each channel's
    // total so the stage only moves light.
    const cv::Scalar sum_src = cv::sum(src);
    const cv::Scalar sum_scattered = cv::sum(scattered);
    std::array<float, 3> gain{1.0F, 1.0F, 1.0F};
    for (int c = 0; c < 3; ++c)
        if (sum_scattered[c] > 0.0) gain[c] = static_cast<float>(sum_src[c] / sum_scattered[c]);
    emit = Image();

    // Mix in place: E' = (1 - w) * E + w * (K * E).
    parallel_for_rows(h, [&](const int y) {
        const cv::Vec3f* row = scattered.ptr<cv::Vec3f>(y);
        float* px = rgb_linear.pixels.data() + static_cast<std::size_t>(y) * row_values;
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < 3; ++c) {
                float& v = px[static_cast<std::size_t>(x) * 3U + static_cast<std::size_t>(c)];
                const float own = std::isfinite(v) ? v : 0.0F;
                v = (1.0F - weight) * own + weight * row[x][c] * gain[static_cast<std::size_t>(c)];
            }
        }
    });
    return rgb_linear;
}

}  // namespace dfee
