#pragma once

// Export quantisation and in-memory encoding. Pixels are produced exactly as the
// export path always has; encoders return bytes so metadata can be added before the write.
#include "dfee/image.hpp"

#include <opencv2/core.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace dfee {

// Linear-light value to the sRGB transfer curve, clamped to [0, 1].
float linear_to_srgb_channel(float value);

// linear_to_srgb_channel, then clamp(v * 255 | 65535) and truncate; BGR channel order.
cv::Mat quantize_srgb_bgr(const Image& linear_rgb, bool eight_bit);

std::vector<std::uint8_t> encode_jpeg(const cv::Mat& bgr8, int quality);
std::vector<std::uint8_t> encode_png(const cv::Mat& bgr);
bool write_bytes_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes);

}  // namespace dfee
