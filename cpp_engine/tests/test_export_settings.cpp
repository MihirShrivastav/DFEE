// Export settings: output size, encoding, colour profile, metadata, finishing and the
// reduced-size render plan (docs/superpowers/specs/2026-12-09-export-settings-design.md).
#include "dfee/export_encode.hpp"
#include "dfee/export_size.hpp"
#include "dfee/image.hpp"

#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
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

}  // namespace

int main() {
    try {
        test_resolve_export_size();
        test_quantize_matches_legacy();
    } catch (const std::exception& ex) {
        std::cerr << "dfee_export_settings_tests exception: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
