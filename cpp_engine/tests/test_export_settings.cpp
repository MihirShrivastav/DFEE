// Export settings: output size, encoding, colour profile, metadata, finishing and the
// reduced-size render plan (docs/superpowers/specs/2026-12-09-export-settings-design.md).
#include "dfee/bridge_types.hpp"
#include "dfee/export_container.hpp"
#include "dfee/export_encode.hpp"
#include "dfee/export_exif.hpp"
#include "dfee/export_finish.hpp"
#include "dfee/export_size.hpp"
#include "dfee/image.hpp"
#include "dfee/renderer.hpp"

#include <lcms2.h>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <tiffio.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <map>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void check(const bool condition, const std::string& what) {
    if (!condition) throw std::runtime_error("check failed: " + what);
}

using dfee::ExportSizeMode;
using dfee::ExportSizeSettings;

dfee::ExportSize size_of(int w, int h, ExportSizeSettings s) { return dfee::resolve_export_size(w, h, s); }

bool is(const dfee::ExportSize& r, int w, int h) { return r.width == w && r.height == h; }

void test_resolve_export_size() {
    ExportSizeSettings s;
    check(is(size_of(6000, 4000, s), 6000, 4000), "original keeps the source size");

    s.mode = ExportSizeMode::LongEdge; s.pixels = 2048;
    check(is(size_of(6000, 4000, s), 2048, 1365), "long edge 2048");
    s.mode = ExportSizeMode::ShortEdge; s.pixels = 1080;
    check(is(size_of(6000, 4000, s), 1620, 1080), "short edge 1080");
    s.mode = ExportSizeMode::Width; s.pixels = 1080;
    check(is(size_of(6000, 4000, s), 1080, 720), "width 1080, landscape");
    check(is(size_of(4000, 6000, s), 1080, 1620), "width 1080, portrait");
    s.mode = ExportSizeMode::Height; s.pixels = 1350;
    check(is(size_of(6000, 4000, s), 2025, 1350), "height 1350");
    s.mode = ExportSizeMode::Fit; s.fit_width = 2048; s.fit_height = 2048;
    check(is(size_of(6000, 4000, s), 2048, 1365), "fit within 2048 x 2048");
    s.mode = ExportSizeMode::Megapixels; s.megapixels = 12.0;
    check(is(size_of(6000, 4000, s), 4243, 2828), "12 megapixels");
    s.mode = ExportSizeMode::Percent; s.percent = 50.0;
    check(is(size_of(6000, 4000, s), 3000, 2000), "50 percent");

    s.mode = ExportSizeMode::LongEdge; s.pixels = 8000; s.dont_enlarge = true;
    const auto capped = size_of(6000, 4000, s);
    check(is(capped, 6000, 4000) && capped.limited_by_source, "don't enlarge caps at the source");
    s.dont_enlarge = false;
    check(is(size_of(6000, 4000, s), 8000, 5333), "enlarging when allowed");

    s = {};
    s.mode = ExportSizeMode::Print; s.print_width = 8.0; s.print_height = 10.0; s.dpi = 300;
    const auto print = size_of(6000, 4000, s);
    check(is(print, 3000, 2000) && print.effective_dpi == 300 && !print.limited_by_source,
          "8 x 10 in at 300 dpi turns with the photo and fits within");
    s.print_width = 20.0; s.print_height = 30.0; s.dont_enlarge = true;
    const auto big = size_of(6000, 4000, s);
    check(is(big, 6000, 4000) && big.limited_by_source && big.effective_dpi == 200,
          "20 x 30 in without enlarging prints at 200 ppi");
    s.print_width = 20.32; s.print_height = 25.4; s.print_unit = dfee::PrintUnit::Centimetres; s.dont_enlarge = true;
    check(is(size_of(6000, 4000, s), 3000, 2000), "centimetres match inches");

    s = {};
    s.mode = ExportSizeMode::Percent; s.percent = 0.001;
    check(is(size_of(10, 10, s), 1, 1), "never below one pixel");
    std::printf("test_resolve_export_size passed\n");
}

// A verbatim copy of the export quantiser as it stood before extraction.
float legacy_srgb(float value) {
    const float clamped = dfee::clamp01(value);
    if (clamped <= 0.0031308F) return 12.92F * clamped;
    return 1.055F * std::pow(clamped, 1.0F / 2.4F) - 0.055F;
}

cv::Mat legacy_quantize(const dfee::Image& rendered, bool eight_bit_output) {
    cv::Mat output_mat(rendered.height, rendered.width, eight_bit_output ? CV_8UC3 : CV_16UC3);
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const float r = legacy_srgb(rendered.at(x, y, 0));
            const float g = legacy_srgb(rendered.at(x, y, 1));
            const float b = legacy_srgb(rendered.at(x, y, 2));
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
    }
    return output_mat;
}

bool same_bytes(const cv::Mat& a, const cv::Mat& b) {
    if (a.size() != b.size() || a.type() != b.type()) return false;
    for (int y = 0; y < a.rows; ++y) {
        if (std::memcmp(a.ptr(y), b.ptr(y), a.cols * a.elemSize()) != 0) return false;
    }
    return true;
}

void test_quantize_matches_legacy() {
    dfee::Image image(64, 16, 3);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 64; ++x) {
            for (int c = 0; c < 3; ++c) {
                image.at(x, y, c) = -0.1F + 1.3F * static_cast<float>((x * 3 + c) + 64 * 3 * y) / (64.0F * 3.0F * 16.0F);
            }
        }
    }
    const cv::Mat q8 = dfee::quantize_srgb_bgr(image, true);
    const cv::Mat q16 = dfee::quantize_srgb_bgr(image, false);
    check(same_bytes(q8, legacy_quantize(image, true)), "8-bit quantise matches the legacy loop");
    check(same_bytes(q16, legacy_quantize(image, false)), "16-bit quantise matches the legacy loop");
    const std::vector<std::uint8_t> jpeg = dfee::encode_jpeg(q8, 92);
    const cv::Mat decoded = cv::imdecode(jpeg, cv::IMREAD_COLOR);
    check(decoded.cols == 64 && decoded.rows == 16, "JPEG bytes decode to the same size");
    const std::vector<std::uint8_t> png = dfee::encode_png(q16);
    const cv::Mat png_decoded = cv::imdecode(png, cv::IMREAD_UNCHANGED);
    check(same_bytes(png_decoded, q16), "16-bit PNG round-trips losslessly");
    std::printf("test_quantize_matches_legacy passed\n");
}

cv::Mat gradient_bgr(int w, int h, bool eight_bit) {
    cv::Mat m(h, w, eight_bit ? CV_8UC3 : CV_16UC3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < 3; ++c) {
                const int v = (x * 7 + y * 13 + c * 61) % 256;
                if (eight_bit) m.at<cv::Vec3b>(y, x)[c] = static_cast<std::uint8_t>(v);
                else m.at<cv::Vec<std::uint16_t, 3>>(y, x)[c] = static_cast<std::uint16_t>(v * 257 + c);
            }
        }
    }
    return m;
}

bool contains(const std::vector<std::uint8_t>& bytes, const std::string& needle) {
    return std::search(bytes.begin(), bytes.end(), needle.begin(), needle.end()) != bytes.end();
}

// Marker positions in a JPEG header, stopping at SOS.
std::vector<std::pair<int, std::size_t>> jpeg_markers(const std::vector<std::uint8_t>& j) {
    std::vector<std::pair<int, std::size_t>> out;
    std::size_t i = 2;
    while (i + 4 <= j.size() && j[i] == 0xFF) {
        const int marker = j[i + 1];
        out.emplace_back(marker, i);
        if (marker == 0xDA) break;
        i += 2 + ((static_cast<std::size_t>(j[i + 2]) << 8) | j[i + 3]);
    }
    return out;
}

void test_icc_profiles() {
    using dfee::ExportColorSpace;
    const auto srgb = dfee::icc_profile_bytes(ExportColorSpace::SRGB);
    const auto p3 = dfee::icc_profile_bytes(ExportColorSpace::DisplayP3);
    const auto adobe = dfee::icc_profile_bytes(ExportColorSpace::AdobeRGB);
    for (const auto* bytes : {&srgb, &p3, &adobe}) {
        check(!bytes->empty(), "profile bytes are produced");
        cmsHPROFILE h = cmsOpenProfileFromMem(bytes->data(), static_cast<cmsUInt32Number>(bytes->size()));
        check(h != nullptr, "profile parses");
        check(cmsGetColorSpace(h) == cmsSigRgbData, "profile is RGB");
        cmsCloseProfile(h);
    }
    check(p3 != srgb && adobe != srgb && p3 != adobe, "the three profiles differ");
    check(dfee::parse_export_color_space("display_p3") == ExportColorSpace::DisplayP3, "parse p3");
    check(dfee::parse_export_color_space("adobe_rgb") == ExportColorSpace::AdobeRGB, "parse adobe");
    check(dfee::parse_export_color_space("nonsense") == ExportColorSpace::SRGB, "unknown is sRGB");
    std::printf("test_icc_profiles passed\n");
}

void test_splice_jpeg() {
    const cv::Mat m = gradient_bgr(32, 32, true);
    std::vector<std::uint8_t> jpeg = dfee::encode_jpeg(m, 90);
    const cv::Mat plain = cv::imdecode(jpeg, cv::IMREAD_COLOR);
    const auto icc = dfee::icc_profile_bytes(dfee::ExportColorSpace::AdobeRGB);
    const std::vector<std::uint8_t> exif(16, 0x2A);
    check(dfee::splice_jpeg(jpeg, exif, icc), "splice succeeds");
    check(same_bytes(cv::imdecode(jpeg, cv::IMREAD_COLOR), plain), "spliced JPEG decodes to the same pixels");
    bool app1 = false, app2 = false;
    for (const auto& [marker, at] : jpeg_markers(jpeg)) {
        if (marker == 0xE1 && std::memcmp(&jpeg[at + 4], "Exif\0\0", 6) == 0) app1 = true;
        if (marker == 0xE2 && std::memcmp(&jpeg[at + 4], "ICC_PROFILE\0", 12) == 0) {
            app2 = true;
            check(jpeg[at + 16] == 1 && jpeg[at + 17] == 1, "single ICC chunk is 1 of 1");
        }
    }
    check(app1 && app2, "APP1 Exif and APP2 ICC_PROFILE present");

    // A large profile is split into numbered chunks that reassemble to the original.
    std::vector<std::uint8_t> big_icc(150000);
    for (std::size_t i = 0; i < big_icc.size(); ++i) big_icc[i] = static_cast<std::uint8_t>(i * 31);
    std::vector<std::uint8_t> jpeg2 = dfee::encode_jpeg(m, 90);
    check(dfee::splice_jpeg(jpeg2, {}, big_icc), "large splice succeeds");
    std::vector<std::uint8_t> rebuilt;
    int chunks = 0;
    for (const auto& [marker, at] : jpeg_markers(jpeg2)) {
        check(marker != 0xE1, "no APP1 when EXIF is empty");
        if (marker != 0xE2) continue;
        const std::size_t len = (static_cast<std::size_t>(jpeg2[at + 2]) << 8) | jpeg2[at + 3];
        ++chunks;
        check(jpeg2[at + 16] == chunks && jpeg2[at + 17] == 3, "chunk sequence and count");
        rebuilt.insert(rebuilt.end(), jpeg2.begin() + at + 18, jpeg2.begin() + at + 2 + len);
    }
    check(chunks == 3 && rebuilt == big_icc, "ICC chunks reassemble");
    check(same_bytes(cv::imdecode(jpeg2, cv::IMREAD_COLOR), plain), "chunked JPEG decodes to the same pixels");
    std::printf("test_splice_jpeg passed\n");
}

std::uint32_t be32(const std::vector<std::uint8_t>& b, std::size_t i) {
    return (std::uint32_t{b[i]} << 24) | (std::uint32_t{b[i + 1]} << 16) | (std::uint32_t{b[i + 2]} << 8) | b[i + 3];
}

std::uint32_t crc32_of(const std::uint8_t* p, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c ^ 0xFFFFFFFFu;
}

void test_splice_png() {
    const cv::Mat m = gradient_bgr(32, 32, false);
    std::vector<std::uint8_t> png = dfee::encode_png(m);
    const auto icc = dfee::icc_profile_bytes(dfee::ExportColorSpace::DisplayP3);
    const std::vector<std::uint8_t> exif = {'M', 'M', 0, 42, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0};
    check(dfee::splice_png(png, exif, icc), "splice succeeds");
    std::vector<std::string> order;
    std::size_t i = 8;
    while (i + 12 <= png.size()) {
        const std::uint32_t len = be32(png, i);
        const std::string type(png.begin() + i + 4, png.begin() + i + 8);
        check(crc32_of(&png[i + 4], len + 4) == be32(png, i + 8 + len), "CRC of " + type);
        if (order.empty() || order.back() != type) order.push_back(type);
        i += 12 + len;
    }
    const auto at = [&](const std::string& t) { return std::find(order.begin(), order.end(), t) - order.begin(); };
    check(order.front() == "IHDR", "IHDR first");
    check(at("iCCP") < at("IDAT") && at("eXIf") < at("IDAT"), "iCCP and eXIf precede IDAT");
    check(at("iCCP") < static_cast<long long>(order.size()) && at("eXIf") < static_cast<long long>(order.size()), "both chunks present");
    check(same_bytes(cv::imdecode(png, cv::IMREAD_UNCHANGED), m), "spliced PNG decodes to the same pixels");
    std::printf("test_splice_png passed\n");
}

void test_write_tiff() {
    const auto dir = std::filesystem::temp_directory_path() / "dfee_export_settings_tests";
    std::filesystem::create_directories(dir);
    const auto icc = dfee::icc_profile_bytes(dfee::ExportColorSpace::SRGB);
    for (const bool eight : {true, false}) {
        for (const std::string compression : {"none", "lzw", "zip"}) {
            const cv::Mat m = gradient_bgr(40, 24, eight);
            const auto path = dir / ("t_" + std::to_string(eight ? 8 : 16) + "_" + compression + ".tif");
            dfee::TiffWriteOptions o;
            o.dpi = 240;
            o.compression = compression;
            o.icc = icc;
            std::string error;
            const bool written = dfee::write_tiff(path, m, o, error);
            check(written, "write_tiff " + compression + ": " + error);
            TIFF* t = TIFFOpen(path.string().c_str(), "r");
            check(t != nullptr, "libtiff opens the file");
            std::uint16_t bps = 0, spp = 0, comp = 0, photometric = 0, unit = 0;
            float xres = 0;
            std::uint32_t icc_len = 0;
            void* icc_data = nullptr;
            TIFFGetField(t, TIFFTAG_BITSPERSAMPLE, &bps);
            TIFFGetField(t, TIFFTAG_SAMPLESPERPIXEL, &spp);
            TIFFGetField(t, TIFFTAG_COMPRESSION, &comp);
            TIFFGetField(t, TIFFTAG_PHOTOMETRIC, &photometric);
            TIFFGetField(t, TIFFTAG_RESOLUTIONUNIT, &unit);
            TIFFGetField(t, TIFFTAG_XRESOLUTION, &xres);
            check(TIFFGetField(t, TIFFTAG_ICCPROFILE, &icc_len, &icc_data) == 1 && icc_len == icc.size(), "ICC embedded");
            TIFFClose(t);
            check(bps == (eight ? 8 : 16) && spp == 3 && photometric == PHOTOMETRIC_RGB, "RGB layout");
            const std::uint16_t want = compression == "lzw" ? COMPRESSION_LZW : compression == "zip" ? COMPRESSION_ADOBE_DEFLATE : COMPRESSION_NONE;
            check(comp == want, "compression tag " + compression);
            check(unit == RESUNIT_INCH && std::fabs(xres - 240.0F) < 0.01F, "resolution");
            check(same_bytes(cv::imread(path.string(), cv::IMREAD_UNCHANGED), m), "pixels round-trip " + compression);
        }
    }
    std::filesystem::remove_all(dir);
    std::printf("test_write_tiff passed\n");
}

// Minimal little-endian TIFF/EXIF reader: tag -> raw value bytes, per IFD.
struct ExifEntry { std::uint16_t type = 0; std::uint32_t count = 0; std::vector<std::uint8_t> value; };
using ExifIfd = std::map<std::uint16_t, ExifEntry>;

std::uint32_t le32(const std::vector<std::uint8_t>& b, std::size_t i) {
    return std::uint32_t{b[i]} | (std::uint32_t{b[i + 1]} << 8) | (std::uint32_t{b[i + 2]} << 16) | (std::uint32_t{b[i + 3]} << 24);
}
std::uint16_t le16(const std::vector<std::uint8_t>& b, std::size_t i) {
    return static_cast<std::uint16_t>(b[i] | (b[i + 1] << 8));
}

ExifIfd read_ifd(const std::vector<std::uint8_t>& b, std::uint32_t at) {
    static const int kSize[] = {0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8};
    ExifIfd ifd;
    const std::uint16_t n = le16(b, at);
    for (std::uint16_t i = 0; i < n; ++i) {
        const std::size_t e = at + 2 + 12u * i;
        ExifEntry entry;
        entry.type = le16(b, e + 2);
        entry.count = le32(b, e + 4);
        const std::size_t bytes = static_cast<std::size_t>(kSize[entry.type]) * entry.count;
        const std::size_t from = bytes <= 4 ? e + 8 : le32(b, e + 8);
        check(from + bytes <= b.size(), "EXIF value inside the buffer");
        entry.value.assign(b.begin() + from, b.begin() + from + bytes);
        ifd[le16(b, e)] = entry;
    }
    return ifd;
}

struct ParsedExif { ExifIfd ifd0, exif, gps; };

ParsedExif parse_exif(const std::vector<std::uint8_t>& b) {
    check(b.size() >= 8 && b[0] == 'I' && b[1] == 'I' && le16(b, 2) == 42, "little-endian TIFF header");
    ParsedExif p;
    p.ifd0 = read_ifd(b, le32(b, 4));
    if (p.ifd0.count(0x8769)) p.exif = read_ifd(b, le32(p.ifd0[0x8769].value, 0));
    if (p.ifd0.count(0x8825)) p.gps = read_ifd(b, le32(p.ifd0[0x8825].value, 0));
    return p;
}

std::string ascii(const ExifEntry& e) {
    check(e.type == 2 && !e.value.empty() && e.value.back() == 0, "ASCII value is NUL-terminated");
    return std::string(e.value.begin(), e.value.end() - 1);
}

std::pair<std::uint32_t, std::uint32_t> rational(const ExifEntry& e, std::size_t index = 0) {
    check(e.type == 5, "RATIONAL type");
    return {le32(e.value, index * 8), le32(e.value, index * 8 + 4)};
}

dfee::NativeRawMetadata sample_source() {
    dfee::NativeRawMetadata m;
    m.camera_make = "Fujifilm";
    m.camera_model = "X-T5";
    m.lens_model = "XF35mmF1.4 R";
    m.iso = 400; m.iso_known = true;
    m.shutter_speed = 1.0 / 250.0; m.shutter_known = true;
    m.aperture = 2.8; m.aperture_known = true;
    m.focal_length = 35.0; m.focal_known = true;
    std::tm t{};
    t.tm_year = 2024 - 1900; t.tm_mon = 4; t.tm_mday = 17; t.tm_hour = 18; t.tm_min = 5; t.tm_sec = 9; t.tm_isdst = -1;
    m.capture_timestamp = static_cast<std::int64_t>(std::mktime(&t));
    m.has_gps = true; m.gps_latitude = 48.8584; m.gps_longitude = -2.2945; m.gps_altitude = 35.0;
    return m;
}

void test_exif_round_trip() {
    dfee::ExportMetadataSettings settings;
    settings.artist = "\xC2\xA9 Zo\xC3\xAB M\xC3\xBCller";
    settings.copyright = "\xC2\xA9 2024 Zo\xC3\xAB M\xC3\xBCller";
    const auto fields = dfee::exif_fields_for(sample_source(), settings, "Kodak Portra 400", "FilmLab 0.1.0", 300);
    const ParsedExif p = parse_exif(dfee::build_exif_tiff(fields));
    check(ascii(p.ifd0.at(0x010F)) == "Fujifilm" && ascii(p.ifd0.at(0x0110)) == "X-T5", "make and model");
    check(ascii(p.ifd0.at(0x010E)) == "Kodak Portra 400", "description is the film");
    check(ascii(p.ifd0.at(0x0131)) == "FilmLab 0.1.0", "software");
    check(ascii(p.ifd0.at(0x013B)) == settings.artist, "UTF-8 artist byte-exact");
    check(ascii(p.ifd0.at(0x8298)) == settings.copyright, "UTF-8 copyright byte-exact");
    check(rational(p.ifd0.at(0x011A)) == std::make_pair(300u, 1u) && le16(p.ifd0.at(0x0128).value, 0) == 2, "300 dpi, inches");
    check(le16(p.exif.at(0x8827).value, 0) == 400, "ISO 400");
    check(rational(p.exif.at(0x829A)) == std::make_pair(1u, 250u), "1/250 s");
    check(rational(p.exif.at(0x829D)) == std::make_pair(28u, 10u), "f/2.8");
    check(rational(p.exif.at(0x920A)) == std::make_pair(350u, 10u), "35 mm");
    check(ascii(p.exif.at(0x9003)) == "2024:05:17 18:05:09", "date taken");
    check(ascii(p.exif.at(0xA434)) == "XF35mmF1.4 R", "lens");
    std::printf("test_exif_round_trip passed\n");
}

void test_exif_no_invented_values() {
    dfee::NativeRawMetadata src;  // defaults: iso 100, 1/125, f/4, but nothing known
    src.camera_make = "Unknown";
    const auto fields = dfee::exif_fields_for(src, {}, "", "FilmLab", 300);
    const ParsedExif p = parse_exif(dfee::build_exif_tiff(fields));
    for (const std::uint16_t tag : {0x8827, 0x829A, 0x829D, 0x920A, 0x9003}) {
        check(p.exif.count(tag) == 0, "no invented capture value");
    }
    check(p.ifd0.count(0x010E) == 0, "no description without a film");
    std::printf("test_exif_no_invented_values passed\n");
}

void test_exif_location_default_off() {
    const auto src = sample_source();
    check(parse_exif(dfee::build_exif_tiff(dfee::exif_fields_for(src, {}, "", "FilmLab", 300))).ifd0.count(0x8825) == 0,
          "location is off by default");
    dfee::ExportMetadataSettings with_location;
    with_location.include_location = true;
    const ParsedExif p = parse_exif(dfee::build_exif_tiff(dfee::exif_fields_for(src, with_location, "", "FilmLab", 300)));
    check(ascii(p.gps.at(0x0001)) == "N" && ascii(p.gps.at(0x0003)) == "W", "hemisphere refs");
    check(rational(p.gps.at(0x0002), 0).first == 48 && rational(p.gps.at(0x0004), 0).first == 2, "degrees");
    std::printf("test_exif_location_default_off passed\n");
}

void test_exif_strip_all() {
    dfee::ExportMetadataSettings settings;
    settings.strip_all = true;
    settings.include_location = true;
    settings.artist = "Someone";
    const ParsedExif p = parse_exif(dfee::build_exif_tiff(dfee::exif_fields_for(sample_source(), settings, "Kodak Gold 200", "FilmLab", 240)));
    for (const auto& [tag, entry] : p.ifd0) {
        check(tag == 0x011A || tag == 0x011B || tag == 0x0128, "strip all keeps only resolution");
    }
    check(p.ifd0.size() == 3 && p.exif.empty() && p.gps.empty(), "nothing else is written");
    std::printf("test_exif_strip_all passed\n");
}

void test_exif_rendered_source_has_no_camera() {
    // The rendered-TIFF decoder labels its metadata "Rendered"/"TIFF"; that is not a camera.
    dfee::NativeRawMetadata src;
    src.camera_make = "Rendered";
    src.camera_model = "TIFF";
    src.input_kind = "rendered";
    const auto fields = dfee::exif_fields_for(src, {}, "", "FilmLab", 300);
    check(fields.make.empty() && fields.model.empty(), "no invented Make/Model for a rendered source");
    std::printf("test_exif_rendered_source_has_no_camera passed\n");
}

void test_exif_slow_shutter_and_gps_rounding() {
    dfee::ExportExifFields f;
    for (const double s : {0.8, 0.6, 0.3, 1.0 / 125.0, 1.0 / 3.0, 2.5}) {
        f.exposure_time = s;
        const ParsedExif p = parse_exif(dfee::build_exif_tiff(f));
        const auto [num, den] = rational(p.exif.at(0x829A));
        check(den != 0 && std::fabs(static_cast<double>(num) / den - s) / s < 0.02,
              "exposure time " + std::to_string(s) + " written as " + std::to_string(num) + "/" + std::to_string(den));
    }
    f.exposure_time.reset();
    f.gps_lat = 10.0 + 59.0 / 60.0 + 59.99999 / 3600.0;  // rounds to 60.000 seconds
    f.gps_lon = 20.0;
    const ParsedExif p = parse_exif(dfee::build_exif_tiff(f));
    const ExifEntry& lat = p.gps.at(0x0002);
    const auto [d, dd] = rational(lat, 0);
    const auto [m, md] = rational(lat, 1);
    const auto [sec, sd] = rational(lat, 2);
    check(static_cast<double>(sec) / sd < 60.0, "GPS seconds below 60");
    check(static_cast<double>(m) / md < 60.0, "GPS minutes below 60");
    const double value = static_cast<double>(d) / dd + static_cast<double>(m) / md / 60.0 + static_cast<double>(sec) / sd / 3600.0;
    check(std::fabs(value - *f.gps_lat) < 1e-5, "GPS value preserved");
    std::printf("test_exif_slow_shutter_and_gps_rounding passed\n");
}

void test_tiff_zip_icc_exif_multistrip() {
    // The Print preset's combination: ZIP, ICC, EXIF + GPS, many strips.
    const auto dir = std::filesystem::temp_directory_path() / "dfee_export_settings_tests_zip";
    std::filesystem::create_directories(dir);
    dfee::ExportMetadataSettings settings;
    settings.include_location = true;
    const auto fields = dfee::exif_fields_for(sample_source(), settings, "Kodak Portra 400", "FilmLab", 300);
    dfee::TiffWriteOptions o;
    o.compression = "zip";
    o.icc = dfee::icc_profile_bytes(dfee::ExportColorSpace::SRGB);
    o.exif = &fields;
    std::string error;
    const auto path = dir / "print.tif";
    const cv::Mat m = gradient_bgr(640, 2400, true);
    const bool written = dfee::write_tiff(path, m, o, error);
    check(written, "write_tiff zip+icc+exif: " + error);
    TIFF* t = TIFFOpen(path.string().c_str(), "r");
    check(t != nullptr, "open");
    std::uint32_t icc_size = 0;
    void* icc = nullptr;
    check(TIFFGetField(t, TIFFTAG_ICCPROFILE, &icc_size, &icc) == 1 && icc_size == o.icc.size(), "ICC kept");
    std::uint16_t compression = 0;
    check(TIFFGetField(t, TIFFTAG_COMPRESSION, &compression) == 1 && compression == COMPRESSION_ADOBE_DEFLATE, "ZIP");
    check(TIFFNumberOfStrips(t) > 1, "several strips");
    toff_t gps_offset = 0;
    check(TIFFGetField(t, TIFFTAG_GPSIFD, &gps_offset) == 1 && gps_offset != 0, "GPS IFD pointer");
    TIFFClose(t);
    check(same_bytes(cv::imread(path.string(), cv::IMREAD_UNCHANGED), m), "pixels intact");
    std::filesystem::remove_all(dir);
    std::printf("test_tiff_zip_icc_exif_multistrip passed\n");
}

void test_tiff_exif() {
    const auto dir = std::filesystem::temp_directory_path() / "dfee_export_settings_tests_exif";
    std::filesystem::create_directories(dir);
    dfee::ExportMetadataSettings settings;
    settings.include_location = true;
    settings.copyright = "\xC2\xA9 2024 Zo\xC3\xAB";
    const auto fields = dfee::exif_fields_for(sample_source(), settings, "Kodak Portra 400", "FilmLab", 300);
    dfee::TiffWriteOptions o;
    o.exif = &fields;
    std::string error;
    const auto path = dir / "exif.tif";
    const cv::Mat m = gradient_bgr(16, 8, false);
    const bool written = dfee::write_tiff(path, m, o, error);
    check(written, "write_tiff with EXIF: " + error);
    TIFF* t = TIFFOpen(path.string().c_str(), "r");
    check(t != nullptr, "open");
    char* make = nullptr;
    char* copyright = nullptr;
    check(TIFFGetField(t, TIFFTAG_MAKE, &make) == 1 && std::string(make) == "Fujifilm", "TIFF Make");
    check(TIFFGetField(t, TIFFTAG_COPYRIGHT, &copyright) == 1 && std::string(copyright) == settings.copyright, "TIFF Copyright");
    toff_t exif_offset = 0;
    toff_t gps_offset = 0;
    check(TIFFGetField(t, TIFFTAG_EXIFIFD, &exif_offset) == 1 && exif_offset != 0, "EXIF IFD pointer");
    check(TIFFGetField(t, TIFFTAG_GPSIFD, &gps_offset) == 1 && gps_offset != 0, "GPS IFD pointer");
    check(TIFFReadEXIFDirectory(t, exif_offset) == 1, "read EXIF IFD");
    // EXIF rationals are stored as float or double depending on the libtiff build.
    const auto get_real = [&](std::uint32_t tag) {
        const TIFFField* field = TIFFFieldWithTag(t, tag);
        check(field != nullptr, "EXIF field known");
        if (TIFFFieldSetGetSize(field) == 4) {
            float v = 0;
            return TIFFGetField(t, tag, &v) == 1 ? static_cast<double>(v) : -1.0;
        }
        double v = 0;
        return TIFFGetField(t, tag, &v) == 1 ? v : -1.0;
    };
    const double exposure = get_real(EXIFTAG_EXPOSURETIME);
    const double fnumber = get_real(EXIFTAG_FNUMBER);
    std::uint16_t iso_count = 0;
    std::uint16_t* iso = nullptr;
    check(std::fabs(exposure - 1.0 / 250.0) < 1e-6, "TIFF exposure");
    check(std::fabs(fnumber - 2.8) < 1e-4, "TIFF f-number");
    check(TIFFGetField(t, EXIFTAG_ISOSPEEDRATINGS, &iso_count, &iso) == 1 && iso_count == 1 && iso[0] == 400, "TIFF ISO");
    check(TIFFReadGPSDirectory(t, gps_offset) == 1, "read GPS IFD");
    char* lat_ref = nullptr;
    check(TIFFGetField(t, GPSTAG_LATITUDEREF, &lat_ref) == 1 && std::string(lat_ref) == "N", "TIFF GPS ref");
    TIFFSetDirectory(t, 0);
    check(same_bytes(cv::imread(path.string(), cv::IMREAD_UNCHANGED), m), "pixels intact with EXIF");
    TIFFClose(t);
    std::filesystem::remove_all(dir);
    std::printf("test_tiff_exif passed\n");
}

void test_capture_facts() {
    dfee::RawCaptureFacts facts;
    facts.iso = 0.0F;  // not recorded
    facts.shutter = 0.004F;
    facts.aperture = 0.0F;
    facts.focal_length = 23.0F;
    dfee::NativeRawMetadata m;
    dfee::apply_raw_capture_facts(m, facts);
    check(!m.iso_known && m.iso == 100, "unrecorded ISO keeps its default and is not known");
    check(m.shutter_known && std::fabs(m.shutter_speed - 0.004) < 1e-9, "recorded shutter is known");
    check(!m.aperture_known && m.focal_known, "aperture unknown, focal known");
    check(!m.has_gps, "no GPS unless parsed");

    facts.gps_parsed = true;
    facts.latitude = {33.0F, 52.0F, 4.8F};
    facts.latitude_ref = 'S';
    facts.longitude = {151.0F, 12.0F, 36.0F};
    facts.longitude_ref = 'E';
    facts.altitude = 12.0F;
    facts.altitude_ref = 1;
    dfee::apply_raw_capture_facts(m, facts);
    check(m.has_gps, "GPS parsed");
    check(std::fabs(m.gps_latitude - (-(33.0 + 52.0 / 60.0 + 4.8 / 3600.0))) < 1e-5, "south is negative");
    check(std::fabs(m.gps_longitude - (151.0 + 12.0 / 60.0 + 36.0 / 3600.0)) < 1e-5, "east is positive");
    check(std::fabs(m.gps_altitude + 12.0) < 1e-6, "below sea level is negative");

    facts.latitude = {0.0F, 0.0F, 0.0F};
    facts.longitude = {0.0F, 0.0F, 0.0F};
    dfee::NativeRawMetadata empty;
    dfee::apply_raw_capture_facts(empty, facts);
    check(!empty.has_gps, "an all-zero position is treated as missing");
    std::printf("test_capture_facts passed\n");
}

void test_gamut_excess_fraction() {
    dfee::Image in_gamut(8, 8, 3);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            in_gamut.at(x, y, 0) = static_cast<float>(x) / 7.0F;
            in_gamut.at(x, y, 1) = static_cast<float>(y) / 7.0F;
            in_gamut.at(x, y, 2) = 0.5F;
        }
    }
    check(dfee::gamut_excess_fraction(in_gamut) == 0.0F, "in-gamut image has no excess");

    dfee::Image half(8, 8, 3);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const bool outside = x < 4;
            half.at(x, y, 0) = outside ? 1.4F : 0.6F;
            half.at(x, y, 1) = outside ? -0.2F : 0.3F;
            half.at(x, y, 2) = outside ? -0.2F : 0.3F;
        }
    }
    check(std::fabs(dfee::gamut_excess_fraction(half) - 0.5F) < 1e-6F, "half the pixels far outside sRGB");

    dfee::Image barely(1, 1, 3);
    barely.at(0, 0, 0) = 1.001F;
    barely.at(0, 0, 1) = 1.0F;
    barely.at(0, 0, 2) = 1.0F;
    check(dfee::gamut_excess_fraction(barely) == 0.0F, "a sliver past white is under dE00 2");
    std::printf("test_gamut_excess_fraction passed\n");
}

dfee::Image flat_image(int w, int h, float r, float g, float b) {
    dfee::Image image(w, h, 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            image.at(x, y, 0) = r;
            image.at(x, y, 1) = g;
            image.at(x, y, 2) = b;
        }
    }
    return image;
}

void test_exact_size_fills_and_crops() {
    ExportSizeSettings s;
    s.mode = ExportSizeMode::Exact;
    s.fit_width = 1080;
    s.fit_height = 1350;  // 4:5 from a 3:2 frame: fill the height, crop the width
    const auto r = size_of(6000, 4000, s);
    check(is(r, 1080, 1350), "exact 1080 x 1350");
    check(r.cover_width == 2025 && r.cover_height == 1350, "resampled to cover the box before the crop");
    check(!r.limited_by_source, "a reduction is not limited");
    s.fit_width = 8000;
    s.fit_height = 8000;  // larger than the source with Don't enlarge: keep the box shape at source scale
    const auto big = size_of(6000, 4000, s);
    check(is(big, 4000, 4000) && big.cover_width == 6000 && big.cover_height == 4000 && big.limited_by_source,
          "don't enlarge keeps the box shape at the source scale");
    s.mode = ExportSizeMode::LongEdge;
    const auto plain = size_of(6000, 4000, s);
    check(plain.cover_width == plain.width && plain.cover_height == plain.height, "other modes need no crop");
    std::printf("test_exact_size_fills_and_crops passed\n");
}

void test_crop_center() {
    dfee::Image image = flat_image(10, 4, 0.1F, 0.1F, 0.1F);
    image.at(3, 0, 0) = 0.9F;   // first column kept
    image.at(2, 0, 0) = 0.5F;   // cropped away
    const dfee::Image out = dfee::crop_center(image, 4, 4);
    check(out.width == 4 && out.height == 4, "crop size");
    check(out.at(0, 0, 0) == 0.9F, "crop is centred");
    std::printf("test_crop_center passed\n");
}

void test_resample_sizes() {
    const dfee::Image grey = flat_image(600, 400, 0.18F, 0.18F, 0.18F);
    const dfee::Image down = dfee::resample_linear(grey, 300, 200);
    const dfee::Image up = dfee::resample_linear(grey, 900, 600);
    check(down.width == 300 && down.height == 200, "shrink size");
    check(up.width == 900 && up.height == 600, "enlarge size");
    for (const dfee::Image* image : {&down, &up}) {
        for (const float v : image->pixels) check(std::fabs(v - 0.18F) < 1e-4F, "flat grey stays flat");
    }
    std::printf("test_resample_sizes passed\n");
}

void test_sharpen_none_is_identity() {
    dfee::Image image = flat_image(32, 32, 0.2F, 0.4F, 0.6F);
    image.at(5, 5, 0) = 0.9F;
    const std::vector<float> before = image.pixels;
    dfee::apply_output_sharpening(image, {}, 2048, 300);
    check(image.pixels == before, "None leaves the image untouched");
    std::printf("test_sharpen_none_is_identity passed\n");
}

float luminance(const dfee::Image& image, int x, int y) {
    return 0.2126F * image.at(x, y, 0) + 0.7152F * image.at(x, y, 1) + 0.0722F * image.at(x, y, 2);
}

// OKLab hue angle in degrees from linear sRGB (Ottosson 2020).
double oklab_hue(float r, float g, float b) {
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    const double a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const double bb = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    return std::atan2(bb, a) * 180.0 / 3.14159265358979323846;
}

void test_sharpen_raises_edge_contrast() {
    dfee::Image edge = flat_image(64, 16, 0.1F, 0.1F, 0.1F);
    for (int y = 0; y < 16; ++y) {
        for (int x = 32; x < 64; ++x) {
            for (int c = 0; c < 3; ++c) edge.at(x, y, c) = 0.5F;
        }
    }
    const float before = luminance(edge, 32, 8) - luminance(edge, 31, 8);
    dfee::OutputSharpening sharpen;
    sharpen.medium = dfee::SharpenMedium::Screen;
    dfee::apply_output_sharpening(edge, sharpen, 64, 300);
    const float after = luminance(edge, 32, 8) - luminance(edge, 31, 8);
    check(after > before * 1.02F, "edge contrast rises");

    dfee::Image flat = flat_image(32, 32, 0.3F, 0.2F, 0.1F);
    const std::vector<float> flat_before = flat.pixels;
    sharpen.medium = dfee::SharpenMedium::Glossy;
    dfee::apply_output_sharpening(flat, sharpen, 32, 300);
    for (std::size_t i = 0; i < flat.pixels.size(); ++i) {
        check(std::fabs(flat.pixels[i] - flat_before[i]) < 1e-5F, "flat field unchanged");
    }

    dfee::Image colour = flat_image(64, 16, 0.05F, 0.02F, 0.01F);
    for (int y = 0; y < 16; ++y) {
        for (int x = 32; x < 64; ++x) {
            colour.at(x, y, 0) = 0.6F;
            colour.at(x, y, 1) = 0.1F;
            colour.at(x, y, 2) = 0.05F;
        }
    }
    const dfee::Image colour_before = colour;
    sharpen.medium = dfee::SharpenMedium::Matte;
    sharpen.amount = dfee::SharpenAmount::High;
    dfee::apply_output_sharpening(colour, sharpen, 64, 300);
    for (int x = 28; x < 36; ++x) {
        const double h0 = oklab_hue(colour_before.at(x, 8, 0), colour_before.at(x, 8, 1), colour_before.at(x, 8, 2));
        const double h1 = oklab_hue(colour.at(x, 8, 0), colour.at(x, 8, 1), colour.at(x, 8, 2));
        check(std::fabs(h1 - h0) < 1.0, "sharpening keeps hue within 1 degree");
    }
    std::printf("test_sharpen_raises_edge_contrast passed\n");
}

cv::Mat noise_bgr8(int size, unsigned seed) {
    cv::Mat m(size, size, CV_8UC3);
    cv::RNG rng(seed);
    rng.fill(m, cv::RNG::UNIFORM, 0, 256);
    return m;
}

void test_jpeg_within_fits() {
    // Blurred noise: photo-like detail. Raw per-pixel noise is incompressible at any quality.
    cv::Mat m = noise_bgr8(512, 7);
    cv::GaussianBlur(m, m, cv::Size(0, 0), 2.0);
    constexpr std::size_t kLimit = 30 * 1024;
    const dfee::JpegFit fit = dfee::encode_jpeg_within(m, kLimit, 92, 40, 1000);
    check(fit.fit, "fits within 30 KB");
    check(fit.bytes.size() + 1000 <= kLimit, "bytes plus overhead under the limit");
    check(fit.quality >= 40 && fit.quality < 92, "the search lowered the quality");
    const auto one_higher = dfee::encode_jpeg(m, fit.quality + 1);
    check(one_higher.size() + 1000 > kLimit || fit.quality + 1 >= 92, "the highest fitting quality was chosen");
    std::printf("test_jpeg_within_fits passed (quality %d, %zu bytes)\n", fit.quality, fit.bytes.size());
}

void test_plan_export_render() {
    dfee::ExportSize web;
    web.width = 2048;
    web.height = 1365;
    const dfee::ExportRenderPlan reduced = dfee::plan_export_render(6000, 4000, web);
    check(reduced.reduced && std::fabs(reduced.scale - 0.512) < 1e-9, "2048 from 6000 renders reduced at 0.512");
    dfee::ExportSize big;
    big.width = 5000;
    big.height = 3333;
    const dfee::ExportRenderPlan full = dfee::plan_export_render(6000, 4000, big);
    check(!full.reduced && full.scale == 1.0, "5000 from 6000 renders full size");
    check(dfee::oriented_dims(6000, 4000, 90) == std::make_pair(4000, 6000), "90 degrees swaps");
    check(dfee::oriented_dims(6000, 4000, 180) == std::make_pair(6000, 4000), "180 degrees keeps");
    check(dfee::oriented_dims(6000, 4000, 270) == std::make_pair(4000, 6000), "270 degrees swaps");
    std::printf("test_plan_export_render passed\n");
}

void test_rotated_long_edge() {
    const auto [w, h] = dfee::oriented_dims(6000, 4000, 90);
    ExportSizeSettings s;
    s.mode = ExportSizeMode::LongEdge;
    s.pixels = 2048;
    check(is(size_of(w, h, s), 1365, 2048), "a rotated photo keeps its long edge on the long side");
    std::printf("test_rotated_long_edge passed\n");
}

void test_geometry_output_size_matches() {
    const dfee::Image image = flat_image(301, 197, 0.2F, 0.2F, 0.2F);
    std::vector<dfee::GeometryParams> cases(5);
    cases[1].rotate_quadrant = 1;
    cases[2].crop_x = 0.1F; cases[2].crop_y = 0.2F; cases[2].crop_w = 0.55F; cases[2].crop_h = 0.6F;
    cases[3].straighten_deg = 7.5F; cases[3].rotate_quadrant = 3;
    cases[4].straighten_deg = -12.0F; cases[4].crop_x = 0.05F; cases[4].crop_w = 0.9F; cases[4].flip_h = true;
    for (const auto& g : cases) {
        const dfee::Image out = dfee::apply_geometry(image, g);
        const auto predicted = dfee::geometry_output_size(image.width, image.height, g);
        check(predicted == std::make_pair(out.width, out.height), "predicted geometry size matches the real one");
    }
    std::printf("test_geometry_output_size_matches passed\n");
}

void test_jpeg_within_unreachable() {
    const cv::Mat m = noise_bgr8(2048, 11);
    const dfee::JpegFit fit = dfee::encode_jpeg_within(m, 10 * 1024, 92, 40, 0);
    check(!fit.fit && fit.quality == 40 && !fit.bytes.empty(), "unreachable limit returns the floor encode");
    std::printf("test_jpeg_within_unreachable passed\n");
}

}  // namespace

int main() {
    TIFFSetErrorHandler([](const char* module, const char* fmt, va_list ap) { std::fprintf(stderr, "libtiff %s: ", module ? module : ""); std::vfprintf(stderr, fmt, ap); std::fprintf(stderr, "\n"); });
    try {
        test_resolve_export_size();
        test_quantize_matches_legacy();
        test_icc_profiles();
        test_splice_jpeg();
        test_splice_png();
        test_write_tiff();
        test_exif_round_trip();
        test_exif_no_invented_values();
        test_exif_location_default_off();
        test_exif_strip_all();
        test_exif_rendered_source_has_no_camera();
        test_exif_slow_shutter_and_gps_rounding();
        test_tiff_zip_icc_exif_multistrip();
        test_tiff_exif();
        test_capture_facts();
        test_gamut_excess_fraction();
        test_resample_sizes();
        test_sharpen_none_is_identity();
        test_sharpen_raises_edge_contrast();
        test_jpeg_within_fits();
        test_jpeg_within_unreachable();
        test_plan_export_render();
        test_exact_size_fills_and_crops();
        test_crop_center();
        test_rotated_long_edge();
        test_geometry_output_size_matches();
    } catch (const std::exception& ex) {
        std::cerr << "dfee_export_settings_tests exception: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
