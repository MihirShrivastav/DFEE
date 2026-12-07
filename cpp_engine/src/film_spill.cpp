#include "dfee/film_spill.hpp"

#include "dfee/parallel.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace dfee {
namespace {

// A 2D radial exponential exp(-r/lambda) approximated by a Gaussian mixture, sigma = lambda * s_i.
// Weights from a relative-error non-negative least-squares fit of the radial profile over
// 0.25..8 lambda (max error about 13% between 0.5 and 8 lambda), normalised to 1.
constexpr std::array<float, 3> kMixSigma{0.5F, 1.2F, 2.5F};
constexpr std::array<float, 3> kMixWeight{0.06821F, 0.62075F, 0.31103F};

// Long-component proxy: blur on an area-downsampled copy whose short edge is at most this.
constexpr int kProxyShortEdge = 512;

cv::Mat exponential_blur(const cv::Mat& src, const float lambda_px) {
    cv::Mat acc = cv::Mat::zeros(src.size(), src.type());
    cv::Mat blurred;
    for (std::size_t i = 0; i < kMixSigma.size(); ++i) {
        const double sigma = static_cast<double>(kMixSigma[i] * lambda_px);
        if (sigma < 0.5) {
            cv::scaleAdd(src, kMixWeight[i], acc, acc);   // sub-pixel Gaussian: identity
            continue;
        }
        cv::GaussianBlur(src, blurred, cv::Size(0, 0), sigma, sigma, cv::BORDER_REFLECT);
        cv::scaleAdd(blurred, kMixWeight[i], acc, acc);
    }
    return acc;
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

Image apply_film_spill(const Image& rgb_linear, const FilmSpillParams& params, const int frame_short_edge) {
    if (rgb_linear.channels != 3 || rgb_linear.empty() || params.weight <= 0.0F) return rgb_linear;
    const int w = rgb_linear.width;
    const int h = rgb_linear.height;
    const int image_short = std::min(w, h);
    const float short_edge = static_cast<float>(frame_short_edge > 0 ? frame_short_edge : image_short);
    const float weight = std::clamp(params.weight, 0.0F, 0.45F);
    const float long_share = std::clamp(params.long_share, 0.0F, 1.0F);

    // Light that scatters is non-negative and finite; NaN and negative values do not emit.
    Image emit(w, h, 3);
    for (std::size_t i = 0; i < emit.pixels.size(); ++i) {
        const float v = rgb_linear.pixels[i];
        emit.pixels[i] = std::isfinite(v) ? std::max(v, 0.0F) : 0.0F;
    }
    const cv::Mat src(h, w, CV_32FC3, emit.pixels.data());

    cv::Mat kernel_short = exponential_blur(src, params.short_scale * short_edge);
    cv::Mat kernel_long;
    const float proxy_factor = std::min(1.0F, static_cast<float>(kProxyShortEdge) / static_cast<float>(image_short));
    if (proxy_factor < 1.0F) {
        const cv::Size proxy_size(std::max(1, static_cast<int>(std::lround(w * proxy_factor))),
                                  std::max(1, static_cast<int>(std::lround(h * proxy_factor))));
        cv::Mat proxy;
        cv::resize(src, proxy, proxy_size, 0, 0, cv::INTER_AREA);
        const cv::Mat proxy_blur = exponential_blur(proxy, params.long_scale * short_edge * proxy_factor);
        cv::resize(proxy_blur, kernel_long, src.size(), 0, 0, cv::INTER_LINEAR);
    } else {
        kernel_long = exponential_blur(src, params.long_scale * short_edge);
    }
    cv::Mat scattered;
    cv::addWeighted(kernel_short, 1.0 - long_share, kernel_long, long_share, 0.0, scattered);

    // Borders and the proxy resample are not exactly energy-preserving: restore each channel's
    // total so the stage only moves light.
    const cv::Scalar sum_src = cv::sum(src);
    const cv::Scalar sum_scattered = cv::sum(scattered);
    std::array<float, 3> gain{1.0F, 1.0F, 1.0F};
    for (int c = 0; c < 3; ++c)
        if (sum_scattered[c] > 0.0) gain[c] = static_cast<float>(sum_src[c] / sum_scattered[c]);

    Image out(w, h, 3);
    parallel_for_rows(h, [&](const int y) {
        const cv::Vec3f* row = scattered.ptr<cv::Vec3f>(y);
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < 3; ++c) {
                const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                         static_cast<std::size_t>(x)) * 3U + static_cast<std::size_t>(c);
                const float v = rgb_linear.pixels[idx];
                const float own = std::isfinite(v) ? v : 0.0F;
                out.pixels[idx] = (1.0F - weight) * own + weight * row[x][c] * gain[static_cast<std::size_t>(c)];
            }
        }
    });
    return out;
}

}  // namespace dfee
