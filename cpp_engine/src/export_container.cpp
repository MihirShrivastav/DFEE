#include "dfee/export_container.hpp"

#include "dfee/export_exif.hpp"

#include <lcms2.h>
#include <tiffio.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cmath>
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

void set_tiff_string(TIFF* tif, std::uint32_t tag, const std::string& text) {
    if (!text.empty()) TIFFSetField(tif, tag, text.c_str());
}

// Array rationals are passed as float or double depending on the field's storage size.
bool set_tiff_rational_array(TIFF* tif, std::uint32_t tag, const std::array<double, 3>& values) {
    const TIFFField* field = TIFFFieldWithTag(tif, tag);
    if (field == nullptr) return false;
    if (TIFFFieldSetGetSize(field) == 8) return TIFFSetField(tif, tag, values.data()) == 1;
    const std::array<float, 3> narrow = {static_cast<float>(values[0]), static_cast<float>(values[1]),
                                         static_cast<float>(values[2])};
    return TIFFSetField(tif, tag, narrow.data()) == 1;
}

std::array<double, 3> dms(double value) {
    const double a = std::fabs(value);
    const double degrees = std::floor(a);
    const double minutes = std::floor((a - degrees) * 60.0);
    return {degrees, minutes, ((a - degrees) * 60.0 - minutes) * 60.0};
}

bool has_exif_ifd(const ExportExifFields& f) {
    return f.exposure_time || f.f_number || f.focal_length || f.iso || !f.date_time_original.empty() || !f.lens.empty();
}

// libtiff's custom-directory sequence: IFD0 is written with placeholder pointers, the
// EXIF and GPS directories follow, then IFD0 is reloaded and the real offsets patched in.
bool write_tiff_exif_directories(TIFF* tif, const ExportExifFields& f) {
    const bool want_exif = has_exif_ifd(f);
    const bool want_gps = f.gps_lat.has_value() && f.gps_lon.has_value();
    if (!want_exif && !want_gps) return TIFFWriteDirectory(tif) != 0;
    if (want_exif) TIFFSetField(tif, TIFFTAG_EXIFIFD, std::uint64_t{0});
    if (want_gps) TIFFSetField(tif, TIFFTAG_GPSIFD, std::uint64_t{0});
    if (!TIFFWriteDirectory(tif)) return false;

    std::uint64_t exif_offset = 0;
    if (want_exif) {
        // The create functions return 0 on success (unlike most of libtiff).
        if (TIFFCreateEXIFDirectory(tif) != 0) return false;
        if (f.exposure_time) TIFFSetField(tif, EXIFTAG_EXPOSURETIME, *f.exposure_time);
        if (f.f_number) TIFFSetField(tif, EXIFTAG_FNUMBER, *f.f_number);
        if (f.iso) {
            const std::uint16_t iso = static_cast<std::uint16_t>(std::clamp(*f.iso, 1, 65535));
            TIFFSetField(tif, EXIFTAG_ISOSPEEDRATINGS, std::uint16_t{1}, &iso);
        }
        set_tiff_string(tif, EXIFTAG_DATETIMEORIGINAL, f.date_time_original);
        if (f.focal_length) TIFFSetField(tif, EXIFTAG_FOCALLENGTH, *f.focal_length);
        set_tiff_string(tif, EXIFTAG_LENSMODEL, f.lens);
        const char version[4] = {'0', '2', '3', '2'};
        TIFFSetField(tif, EXIFTAG_EXIFVERSION, version);
        if (!TIFFWriteCustomDirectory(tif, &exif_offset)) return false;
    }
    std::uint64_t gps_offset = 0;
    if (want_gps) {
        if (TIFFCreateGPSDirectory(tif) != 0) return false;
        const std::uint8_t version[4] = {2, 3, 0, 0};
        TIFFSetField(tif, GPSTAG_VERSIONID, version);
        TIFFSetField(tif, GPSTAG_LATITUDEREF, *f.gps_lat >= 0.0 ? "N" : "S");
        set_tiff_rational_array(tif, GPSTAG_LATITUDE, dms(*f.gps_lat));
        TIFFSetField(tif, GPSTAG_LONGITUDEREF, *f.gps_lon >= 0.0 ? "E" : "W");
        set_tiff_rational_array(tif, GPSTAG_LONGITUDE, dms(*f.gps_lon));
        if (f.gps_alt) {
            TIFFSetField(tif, GPSTAG_ALTITUDEREF, *f.gps_alt < 0.0 ? 1 : 0);
            TIFFSetField(tif, GPSTAG_ALTITUDE, std::fabs(*f.gps_alt));
        }
        if (!TIFFWriteCustomDirectory(tif, &gps_offset)) return false;
    }
    // Exports hold one image, so IFD0 is directory 0.
    if (!TIFFSetDirectory(tif, 0)) return false;
    if (want_exif) TIFFSetField(tif, TIFFTAG_EXIFIFD, exif_offset);
    if (want_gps) TIFFSetField(tif, TIFFTAG_GPSIFD, gps_offset);
    return TIFFWriteDirectory(tif) != 0;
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
    if (options.exif != nullptr) {
        set_tiff_string(tif, TIFFTAG_IMAGEDESCRIPTION, options.exif->description);
        set_tiff_string(tif, TIFFTAG_MAKE, options.exif->make);
        set_tiff_string(tif, TIFFTAG_MODEL, options.exif->model);
        set_tiff_string(tif, TIFFTAG_SOFTWARE, options.exif->software);
        set_tiff_string(tif, TIFFTAG_ARTIST, options.exif->artist);
        set_tiff_string(tif, TIFFTAG_COPYRIGHT, options.exif->copyright);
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
    if (ok) ok = options.exif != nullptr ? write_tiff_exif_directories(tif, *options.exif) : TIFFWriteDirectory(tif) != 0;
    TIFFClose(tif);
    if (!ok) error = "libtiff failed while writing " + path.string();
    return ok;
}

}  // namespace dfee
