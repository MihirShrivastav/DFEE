#include "dfee/export_container.hpp"

#include <lcms2.h>
#include <tiffio.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>

namespace dfee {

namespace {

constexpr cmsCIExyY kD65{0.3127, 0.3290, 1.0};

void set_text_tag(cmsHPROFILE profile, cmsTagSignature tag, const char* text) {
    cmsMLU* mlu = cmsMLUalloc(nullptr, 1);
    if (mlu == nullptr) return;
    cmsMLUsetASCII(mlu, "en", "US", text);
    cmsWriteTag(profile, tag, mlu);
    cmsMLUfree(mlu);
}

cmsHPROFILE create_profile(const ExportColorSpace space) {
    if (space == ExportColorSpace::SRGB) return cmsCreate_sRGBProfile();
    cmsToneCurve* curve = nullptr;
    cmsCIExyYTRIPLE primaries{};
    if (space == ExportColorSpace::DisplayP3) {
        // Display P3: DCI-P3 primaries, D65 white, the sRGB transfer curve (IEC 61966-2-1).
        const cmsFloat64Number srgb[5] = {2.4, 1.0 / 1.055, 0.055 / 1.055, 1.0 / 12.92, 0.04045};
        curve = cmsBuildParametricToneCurve(nullptr, 4, srgb);
        primaries = {{0.680, 0.320, 1.0}, {0.265, 0.690, 1.0}, {0.150, 0.060, 1.0}};
    } else {
        // Adobe RGB (1998): its primaries, D65 white, gamma 563/256.
        const cmsFloat64Number gamma[1] = {563.0 / 256.0};
        curve = cmsBuildParametricToneCurve(nullptr, 1, gamma);
        primaries = {{0.6400, 0.3300, 1.0}, {0.2100, 0.7100, 1.0}, {0.1500, 0.0600, 1.0}};
    }
    if (curve == nullptr) return nullptr;
    cmsToneCurve* curves[3] = {curve, curve, curve};
    cmsHPROFILE profile = cmsCreateRGBProfile(&kD65, &primaries, curves);
    cmsFreeToneCurve(curve);
    return profile;
}

std::vector<std::uint8_t> build_profile(const ExportColorSpace space) {
    cmsHPROFILE profile = create_profile(space);
    if (profile == nullptr) return {};
    const char* name = space == ExportColorSpace::SRGB        ? "sRGB IEC61966-2.1"
                       : space == ExportColorSpace::DisplayP3 ? "Display P3"
                                                              : "Adobe RGB (1998) compatible";
    set_text_tag(profile, cmsSigProfileDescriptionTag, name);
    set_text_tag(profile, cmsSigCopyrightTag, "No copyright, use freely");
    // Version 2 profiles are read by every viewer, including older browsers and apps.
    cmsSetProfileVersion(profile, 2.1);
    cmsUInt32Number size = 0;
    std::vector<std::uint8_t> bytes;
    if (cmsSaveProfileToMem(profile, nullptr, &size) && size > 0) {
        bytes.resize(size);
        if (!cmsSaveProfileToMem(profile, bytes.data(), &size)) bytes.clear();
    }
    cmsCloseProfile(profile);
    return bytes;
}

void put_be16(std::vector<std::uint8_t>& out, std::size_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
}

void put_be32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>((v >> shift) & 0xFF));
}

std::uint32_t read_be32(const std::vector<std::uint8_t>& b, std::size_t i) {
    return (std::uint32_t{b[i]} << 24) | (std::uint32_t{b[i + 1]} << 16) | (std::uint32_t{b[i + 2]} << 8) | b[i + 3];
}

void append_png_chunk(std::vector<std::uint8_t>& out, const char type[4], const std::vector<std::uint8_t>& data) {
    put_be32(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t type_at = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, out.data() + type_at, static_cast<uInt>(4 + data.size()));
    put_be32(out, static_cast<std::uint32_t>(crc));
}

}  // namespace

ExportColorSpace parse_export_color_space(const std::string& name) {
    if (name == "display_p3") return ExportColorSpace::DisplayP3;
    if (name == "adobe_rgb") return ExportColorSpace::AdobeRGB;
    return ExportColorSpace::SRGB;
}

std::vector<std::uint8_t> icc_profile_bytes(const ExportColorSpace space) {
    static std::mutex mutex;
    static std::array<std::vector<std::uint8_t>, 3> cache;
    const auto index = static_cast<std::size_t>(space);
    std::lock_guard<std::mutex> lock(mutex);
    if (cache[index].empty()) cache[index] = build_profile(space);
    return cache[index];
}

bool splice_jpeg(std::vector<std::uint8_t>& jpeg, const std::vector<std::uint8_t>& exif_tiff,
                 const std::vector<std::uint8_t>& icc) {
    if (jpeg.size() < 4 || jpeg[0] != 0xFF || jpeg[1] != 0xD8) return false;
    // After SOI and any APP0 (JFIF) segments.
    std::size_t insert_at = 2;
    while (insert_at + 4 <= jpeg.size() && jpeg[insert_at] == 0xFF && jpeg[insert_at + 1] == 0xE0) {
        insert_at += 2 + ((static_cast<std::size_t>(jpeg[insert_at + 2]) << 8) | jpeg[insert_at + 3]);
    }
    if (insert_at > jpeg.size()) return false;

    std::vector<std::uint8_t> segments;
    if (!exif_tiff.empty()) {
        constexpr std::size_t kExifHeader = 6;  // "Exif\0\0"
        if (exif_tiff.size() + kExifHeader + 2 > 0xFFFF) return false;
        segments.push_back(0xFF);
        segments.push_back(0xE1);
        put_be16(segments, exif_tiff.size() + kExifHeader + 2);
        const char header[kExifHeader] = {'E', 'x', 'i', 'f', 0, 0};
        segments.insert(segments.end(), header, header + kExifHeader);
        segments.insert(segments.end(), exif_tiff.begin(), exif_tiff.end());
    }
    if (!icc.empty()) {
        // ICC.1 Annex B: "ICC_PROFILE\0", sequence number, chunk count; at most 65519 bytes per chunk.
        constexpr std::size_t kMaxChunk = 65519;
        const std::size_t count = (icc.size() + kMaxChunk - 1) / kMaxChunk;
        if (count > 255) return false;
        const char tag[12] = {'I', 'C', 'C', '_', 'P', 'R', 'O', 'F', 'I', 'L', 'E', 0};
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t begin = i * kMaxChunk;
            const std::size_t length = std::min(kMaxChunk, icc.size() - begin);
            segments.push_back(0xFF);
            segments.push_back(0xE2);
            put_be16(segments, 2 + 12 + 2 + length);
            segments.insert(segments.end(), tag, tag + 12);
            segments.push_back(static_cast<std::uint8_t>(i + 1));
            segments.push_back(static_cast<std::uint8_t>(count));
            segments.insert(segments.end(), icc.begin() + static_cast<std::ptrdiff_t>(begin),
                            icc.begin() + static_cast<std::ptrdiff_t>(begin + length));
        }
    }
    jpeg.insert(jpeg.begin() + static_cast<std::ptrdiff_t>(insert_at), segments.begin(), segments.end());
    return true;
}

bool splice_png(std::vector<std::uint8_t>& png, const std::vector<std::uint8_t>& exif_tiff,
                const std::vector<std::uint8_t>& icc) {
    static const std::uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (png.size() < 8 + 25 || std::memcmp(png.data(), kSignature, 8) != 0) return false;
    if (std::memcmp(png.data() + 12, "IHDR", 4) != 0) return false;
    const std::size_t insert_at = 8 + 12 + read_be32(png, 8);  // after IHDR
    if (insert_at > png.size()) return false;

    std::vector<std::uint8_t> chunks;
    if (!icc.empty()) {
        uLongf compressed_size = compressBound(static_cast<uLong>(icc.size()));
        std::vector<std::uint8_t> data = {'I', 'C', 'C', ' ', 'P', 'r', 'o', 'f', 'i', 'l', 'e', 0, 0};
        const std::size_t header = data.size();
        data.resize(header + compressed_size);
        if (compress2(data.data() + header, &compressed_size, icc.data(), static_cast<uLong>(icc.size()), 9) != Z_OK) {
            return false;
        }
        data.resize(header + compressed_size);
        append_png_chunk(chunks, "iCCP", data);
    }
    if (!exif_tiff.empty()) append_png_chunk(chunks, "eXIf", exif_tiff);
    png.insert(png.begin() + static_cast<std::ptrdiff_t>(insert_at), chunks.begin(), chunks.end());
    return true;
}

bool write_tiff(const std::filesystem::path& path, const cv::Mat& bgr, const TiffWriteOptions& options,
                std::string& error) {
    const bool eight_bit = bgr.type() == CV_8UC3;
    if (!eight_bit && bgr.type() != CV_16UC3) {
        error = "write_tiff expects an 8- or 16-bit three-channel image";
        return false;
    }
    std::uint16_t compression = COMPRESSION_NONE;
    if (options.compression == "lzw") compression = COMPRESSION_LZW;
    else if (options.compression == "zip") compression = COMPRESSION_ADOBE_DEFLATE;
    else if (options.compression != "none") {
        error = "unknown TIFF compression: " + options.compression;
        return false;
    }
#ifdef _WIN32
    TIFF* tif = TIFFOpenW(path.wstring().c_str(), "w");
#else
    TIFF* tif = TIFFOpen(path.string().c_str(), "w");
#endif
    if (tif == nullptr) {
        error = "libtiff could not create " + path.string();
        return false;
    }
    const auto width = static_cast<std::uint32_t>(bgr.cols);
    const auto height = static_cast<std::uint32_t>(bgr.rows);
    const double dpi = std::clamp(options.dpi, 1, 65535);
    TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, width);
    TIFFSetField(tif, TIFFTAG_IMAGELENGTH, height);
    TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 3);
    TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, eight_bit ? 8 : 16);
    TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);
    TIFFSetField(tif, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
    TIFFSetField(tif, TIFFTAG_ORIENTATION, ORIENTATION_TOPLEFT);
    TIFFSetField(tif, TIFFTAG_COMPRESSION, compression);
    if (compression != COMPRESSION_NONE) TIFFSetField(tif, TIFFTAG_PREDICTOR, PREDICTOR_HORIZONTAL);
    TIFFSetField(tif, TIFFTAG_RESOLUTIONUNIT, RESUNIT_INCH);
    TIFFSetField(tif, TIFFTAG_XRESOLUTION, dpi);
    TIFFSetField(tif, TIFFTAG_YRESOLUTION, dpi);
    TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, TIFFDefaultStripSize(tif, 0));
    if (!options.icc.empty()) {
        TIFFSetField(tif, TIFFTAG_ICCPROFILE, static_cast<std::uint32_t>(options.icc.size()), options.icc.data());
    }

    const std::size_t row_bytes = static_cast<std::size_t>(width) * 3 * (eight_bit ? 1 : 2);
    std::vector<std::uint8_t> row(row_bytes);
    bool ok = true;
    for (std::uint32_t y = 0; y < height && ok; ++y) {
        if (eight_bit) {
            const auto* src = bgr.ptr<cv::Vec3b>(static_cast<int>(y));
            for (std::uint32_t x = 0; x < width; ++x) {
                row[x * 3 + 0] = src[x][2];
                row[x * 3 + 1] = src[x][1];
                row[x * 3 + 2] = src[x][0];
            }
        } else {
            const auto* src = bgr.ptr<cv::Vec<std::uint16_t, 3>>(static_cast<int>(y));
            auto* dst = reinterpret_cast<std::uint16_t*>(row.data());
            for (std::uint32_t x = 0; x < width; ++x) {
                dst[x * 3 + 0] = src[x][2];
                dst[x * 3 + 1] = src[x][1];
                dst[x * 3 + 2] = src[x][0];
            }
        }
        ok = TIFFWriteScanline(tif, row.data(), y, 0) >= 0;
    }
    if (ok) ok = TIFFWriteDirectory(tif) != 0;
    TIFFClose(tif);
    if (!ok) error = "libtiff failed while writing " + path.string();
    return ok;
}

}  // namespace dfee
