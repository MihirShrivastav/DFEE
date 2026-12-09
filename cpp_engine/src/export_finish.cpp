#include "dfee/export_finish.hpp"

#include "dfee/export_encode.hpp"
#include "dfee/parallel.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace dfee {

namespace {

// Output sharpening values. Sources (researched 2026-12-09):
// - Fraser & Schewe, Real World Image Sharpening: output sharpening depends on the medium
//   (screen, matte, glossy) and is set at the final size and resolution. Lightroom's
//   Screen/Matte/Glossy x Low/Standard/High output sharpening derives from it (via
//   PixelGenius PhotoKit Sharpener; Laura Shoe, 2012).
// - photoworkout.com "Output Sharpening in Lightroom and Photoshop" (2026), Unsharp Mask
//   quick reference (amount / radius / threshold): web 60% / 0.8 / 3, print glossy
//   120% / 1.2 / 3, print matte 150% / 1.5 / 3. Print needs roughly 50-100% more than web;
//   matte more than glossy.
//
// | Medium | Radius                       | Standard amount | Threshold  |
// |--------|------------------------------|-----------------|------------|
// | Screen | 0.8 px at the output size    | 60%             | 3 levels   |
// | Glossy | 1.2 px at 300 ppi, x ppi/300 | 120%            | 3 levels   |
// | Matte  | 1.5 px at 300 ppi, x ppi/300 | 150%            | 3 levels   |
//
// Print radii scale with the effective ppi so the halo keeps the same size on paper.
// Low and High are 2/3 and 4/3 of Standard.
struct SharpenRecipe {
    double radius_px = 0.0;
    double amount = 0.0;
};

SharpenRecipe recipe_for(const OutputSharpening& s, const int effective_ppi) {
    SharpenRecipe r;
    const double ppi_scale = std::clamp(effective_ppi, 72, 1200) / 300.0;
    switch (s.medium) {
    case SharpenMedium::None: return r;
    case SharpenMedium::Screen: r = {0.8, 0.60}; break;
    case SharpenMedium::Glossy: r = {1.2 * ppi_scale, 1.20}; break;
    case SharpenMedium::Matte: r = {1.5 * ppi_scale, 1.50}; break;
    }
    if (s.amount == SharpenAmount::Low) r.amount *= 2.0 / 3.0;
    if (s.amount == SharpenAmount::High) r.amount *= 4.0 / 3.0;
    return r;
}

constexpr float kThreshold = 3.0F / 255.0F;
constexpr float kMinGain = 0.5F;
constexpr float kMaxGain = 2.0F;

float srgb_decode(const float v) {
    const float c = std::clamp(v, 0.0F, 1.0F);
    return c <= 0.04045F ? c / 12.92F : std::pow((c + 0.055F) / 1.055F, 2.4F);
}

}  // namespace

Image resample_linear(const Image& src, const int width, const int height) {
    if (src.width == width && src.height == height) return src;
    Image out(width, height, 3);
    const cv::Mat in(src.height, src.width, CV_32FC3, const_cast<float*>(src.pixels.data()));
    cv::Mat dst(height, width, CV_32FC3, out.pixels.data());
    const bool shrinking = static_cast<double>(width) * height < static_cast<double>(src.width) * src.height;
    cv::resize(in, dst, cv::Size(width, height), 0.0, 0.0, shrinking ? cv::INTER_AREA : cv::INTER_LANCZOS4);
    // Lanczos rings slightly below zero at hard edges; negative light is not meaningful.
    if (!shrinking) {
        for (float& v : out.pixels) v = std::max(v, 0.0F);
    }
    return out;
}

Image crop_center(const Image& src, const int width, const int height) {
    const int w = std::clamp(width, 1, src.width);
    const int h = std::clamp(height, 1, src.height);
    if (w == src.width && h == src.height) return src;
    const int x0 = (src.width - w) / 2;
    const int y0 = (src.height - h) / 2;
    Image out(w, h, src.channels);
    const std::size_t row = static_cast<std::size_t>(w) * src.channels;
    for (int y = 0; y < h; ++y) {
        const auto from = src.pixels.begin() + (static_cast<std::size_t>(y0 + y) * src.width + x0) * src.channels;
        std::copy(from, from + static_cast<std::ptrdiff_t>(row), out.pixels.begin() + static_cast<std::size_t>(y) * row);
    }
    return out;
}

void apply_output_sharpening(Image& image, const OutputSharpening& sharpening, const int output_long_edge,
                             const int effective_ppi) {
    (void)output_long_edge;  // the image is already at the output size
    const SharpenRecipe recipe = recipe_for(sharpening, effective_ppi);
    if (recipe.amount <= 0.0 || image.empty()) return;

    const int w = image.width;
    const int h = image.height;
    cv::Mat linear_y(h, w, CV_32F);
    cv::Mat encoded(h, w, CV_32F);
    parallel_for_rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const float lum = 0.2126F * image.at(x, y, 0) + 0.7152F * image.at(x, y, 1) + 0.0722F * image.at(x, y, 2);
            linear_y.at<float>(y, x) = lum;
            encoded.at<float>(y, x) = linear_to_srgb_channel(lum);
        }
    });
    cv::Mat blurred;
    cv::GaussianBlur(encoded, blurred, cv::Size(0, 0), recipe.radius_px, recipe.radius_px, cv::BORDER_REPLICATE);
    const auto amount = static_cast<float>(recipe.amount);
    parallel_for_rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const float e = encoded.at<float>(y, x);
            const float detail = e - blurred.at<float>(y, x);
            if (std::fabs(detail) < kThreshold) continue;
            const float lum = linear_y.at<float>(y, x);
            if (lum <= 1e-6F) continue;
            const float sharpened = srgb_decode(e + amount * detail);
            // One gain for all three channels keeps the pixel's chromaticity, so hue holds.
            // The gain is limited so a halo never crushes an edge to black or blows it out.
            const float gain = std::clamp(sharpened / lum, kMinGain, kMaxGain);
            for (int c = 0; c < 3; ++c) image.at(x, y, c) *= gain;
        }
    });
}

JpegFit encode_jpeg_within(const cv::Mat& bgr8, const std::size_t max_bytes, const int start_quality,
                           const int floor_quality, const std::size_t overhead_bytes) {
    const int top = std::clamp(start_quality, 1, 100);
    const int floor = std::clamp(floor_quality, 1, top);
    const auto fits = [&](const std::vector<std::uint8_t>& bytes) {
        return !bytes.empty() && bytes.size() + overhead_bytes <= max_bytes;
    };
    JpegFit best;
    // The user's quality first: most photos already fit.
    std::vector<std::uint8_t> bytes = encode_jpeg(bgr8, top);
    if (fits(bytes)) return {std::move(bytes), top, true};
    int lo = floor;
    int hi = top - 1;
    int encodes = 1;
    while (lo <= hi && encodes < 7) {
        const int mid = (lo + hi + 1) / 2;
        bytes = encode_jpeg(bgr8, mid);
        ++encodes;
        if (fits(bytes)) {
            best = {std::move(bytes), mid, true};
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (best.fit) return best;
    return {encode_jpeg(bgr8, floor), floor, false};
}

}  // namespace dfee
