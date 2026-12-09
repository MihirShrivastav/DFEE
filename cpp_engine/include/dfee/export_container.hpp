#pragma once

// Export containers: ICC profiles generated with LittleCMS, metadata spliced into
// already-encoded JPEG and PNG bytes (pixels untouched), and the libtiff writer.
#include <opencv2/core.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace dfee {

struct ExportExifFields;

enum class ExportColorSpace { SRGB, DisplayP3, AdobeRGB };

// "srgb" | "display_p3" | "adobe_rgb"; anything else is sRGB.
ExportColorSpace parse_export_color_space(const std::string& name);

// An ICC v2 profile for the space, generated once and cached.
std::vector<std::uint8_t> icc_profile_bytes(ExportColorSpace space);

// Inserts APP1 "Exif\0\0" and APP2 "ICC_PROFILE\0" segments after SOI and any APP0.
// An empty argument writes no segment. Large profiles are split into numbered chunks.
bool splice_jpeg(std::vector<std::uint8_t>& jpeg, const std::vector<std::uint8_t>& exif_tiff,
                 const std::vector<std::uint8_t>& icc);

// Inserts iCCP (zlib-compressed) and eXIf chunks after IHDR, before the image data.
bool splice_png(std::vector<std::uint8_t>& png, const std::vector<std::uint8_t>& exif_tiff,
                const std::vector<std::uint8_t>& icc);

struct TiffWriteOptions {
    int dpi = 300;
    std::string compression = "none";  // none | lzw | zip
    std::vector<std::uint8_t> icc;
    const ExportExifFields* exif = nullptr;
};

// Writes an RGB TIFF from a BGR 8- or 16-bit image.
bool write_tiff(const std::filesystem::path& path, const cv::Mat& bgr, const TiffWriteOptions& options,
                std::string& error);

}  // namespace dfee
