#pragma once

// Export finishing: resampling to the output size, output sharpening for the medium,
// and fitting a JPEG under a file-size limit.
#include "dfee/image.hpp"

#include <opencv2/core.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dfee {

enum class SharpenMedium { None, Screen, Matte, Glossy };
enum class SharpenAmount { Low, Standard, High };

struct OutputSharpening {
    SharpenMedium medium = SharpenMedium::None;
    SharpenAmount amount = SharpenAmount::Standard;
};

// Area averaging when shrinking, Lanczos when enlarging; float in, float out.
Image resample_linear(const Image& src, int width, int height);

// Unsharp mask on the sRGB-encoded luminance; each pixel's RGB is scaled by the luminance
// gain so hue holds. Screen radius is set at the output size, print radius at the effective ppi.
void apply_output_sharpening(Image& linear_rgb, const OutputSharpening& sharpening, int output_long_edge,
                             int effective_ppi);

struct JpegFit {
    std::vector<std::uint8_t> bytes;
    int quality = 0;
    bool fit = false;
};

// Highest quality in [floor_quality, start_quality] whose bytes plus overhead_bytes fit in
// max_bytes, found in at most 7 encodes. When nothing fits, the floor encode with fit = false.
JpegFit encode_jpeg_within(const cv::Mat& bgr8, std::size_t max_bytes, int start_quality, int floor_quality,
                           std::size_t overhead_bytes);

}  // namespace dfee
