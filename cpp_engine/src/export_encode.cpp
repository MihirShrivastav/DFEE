#include "dfee/export_encode.hpp"

#include "dfee/parallel.hpp"

#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace dfee {

float linear_to_srgb_channel(const float value) {
    const float clamped = clamp01(value);
    if (clamped <= 0.0031308F) {
        return 12.92F * clamped;
    }
    return 1.055F * std::pow(clamped, 1.0F / 2.4F) - 0.055F;
}

cv::Mat quantize_srgb_bgr(const Image& rendered, const bool eight_bit_output) {
    cv::Mat output_mat(rendered.height, rendered.width, eight_bit_output ? CV_8UC3 : CV_16UC3);
    parallel_for_rows(rendered.height, [&](int y) {
        for (int x = 0; x < rendered.width; ++x) {
            const float r = linear_to_srgb_channel(rendered.at(x, y, 0));
            const float g = linear_to_srgb_channel(rendered.at(x, y, 1));
            const float b = linear_to_srgb_channel(rendered.at(x, y, 2));
            if (eight_bit_output) {
                auto& pixel = output_mat.at<cv::Vec3b>(y, x);
                pixel[0] = static_cast<std::uint8_t>(std::clamp(b * 255.0F, 0.0F, 255.0F));
                pixel[1] = static_cast<std::uint8_t>(std::clamp(g * 255.0F, 0.0F, 255.0F));
                pixel[2] = static_cast<std::uint8_t>(std::clamp(r * 255.0F, 0.0F, 255.0F));
            } else {
                auto& pixel = output_mat.at<cv::Vec<uint16_t, 3>>(y, x);
                pixel[0] = static_cast<std::uint16_t>(std::clamp(b * 65535.0F, 0.0F, 65535.0F));
                pixel[1] = static_cast<std::uint16_t>(std::clamp(g * 65535.0F, 0.0F, 65535.0F));
                pixel[2] = static_cast<std::uint16_t>(std::clamp(r * 65535.0F, 0.0F, 65535.0F));
            }
        }
    });
    return output_mat;
}

std::vector<std::uint8_t> encode_jpeg(const cv::Mat& bgr8, const int quality) {
    std::vector<std::uint8_t> bytes;
    if (!cv::imencode(".jpg", bgr8, bytes, {cv::IMWRITE_JPEG_QUALITY, std::clamp(quality, 1, 100)})) bytes.clear();
    return bytes;
}

std::vector<std::uint8_t> encode_png(const cv::Mat& bgr) {
    std::vector<std::uint8_t> bytes;
    if (!cv::imencode(".png", bgr, bytes)) bytes.clear();
    return bytes;
}

bool write_bytes_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    if (bytes.empty()) return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return static_cast<bool>(out);
}

}  // namespace dfee
