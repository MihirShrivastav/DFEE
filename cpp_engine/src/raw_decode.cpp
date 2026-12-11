#include "dfee/raw_decode.hpp"

#include "dfee/bridge_utils.hpp"
#include "dfee/parallel.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#if DFEE_HAS_OPENCV
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#endif

#if DFEE_HAS_OPENCV && DFEE_HAS_LIBRAW
#include "dfee/dcp_developer.hpp"
#endif

#if DFEE_HAS_LIBRAW
#if __has_include(<libraw/libraw.h>)
#include <libraw/libraw.h>
#else
#include <libraw.h>
#endif
#include "dfee/libraw_capture_facts.hpp"
#endif

namespace dfee {
namespace {

[[nodiscard]] std::string format_shutter_speed(const double shutter_speed) {
    if (shutter_speed <= 0.0) {
        return {};
    }
    if (shutter_speed < 1.0) {
        const auto denominator = static_cast<int>(std::round(1.0 / shutter_speed));
        if (denominator > 0) {
            return "1/" + std::to_string(denominator);
        }
    }

    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(shutter_speed < 10.0 ? 3 : 2);
    out << shutter_speed << "s";
    return out.str();
}

[[nodiscard]] std::string safe_cstr(const char* value) {
    return (value != nullptr && value[0] != '\0') ? std::string(value) : std::string{};
}

#if DFEE_HAS_LIBRAW
NativeError make_libraw_decode_error(
    const int err,
    const std::string& filename,
    const std::string& fallback_code,
    const std::string& fallback_user_message,
    const std::string& fallback_detail_prefix) {
    const std::string error_text = libraw_strerror(err);
    if (err == LIBRAW_FILE_UNSUPPORTED) {
        return {
            .code = "LIBRAW_UNSUPPORTED_RAW",
            .user_message = "The selected file is not a supported RAW format.",
            .detail = "LibRaw reported an unsupported RAW file for " + filename + ": " + error_text,
        };
    }

    if (fallback_code == "LIBRAW_UNPACK_FAILED" || fallback_code == "LIBRAW_PROCESS_FAILED" || fallback_code == "LIBRAW_MEM_IMAGE_FAILED") {
        return {
            .code = "LIBRAW_CORRUPT_RAW",
            .user_message = "The RAW file appears to be corrupt or incomplete.",
            .detail = fallback_detail_prefix + " for " + filename + ": " + error_text,
        };
    }

    return {
        .code = fallback_code,
        .user_message = fallback_user_message,
        .detail = fallback_detail_prefix + " for " + filename + ": " + error_text,
    };
}

// Nikon High Efficiency RAWs (HE / HE*, TicoRAW-compressed) open but cannot be unpacked
// by LibRaw 0.22. NEFCompression values follow ExifTool tag 0x0093 (see libraw_types.h):
// 13 = HE, 14 = HE*. Returns an explanatory error for them, else nullopt.
[[nodiscard]] std::optional<NativeError> unsupported_compression_error(const LibRaw& raw_processor,
                                                                      const std::string& filename) {
#if LIBRAW_VERSION >= LIBRAW_MAKE_VERSION(0, 23, 0)
    (void)raw_processor;
    (void)filename;
    return std::nullopt;
#else
    const unsigned compression = raw_processor.imgdata.makernotes.nikon.NEFCompression;
    if (compression != 13 && compression != 14) {
        return std::nullopt;
    }
    return NativeError{
        .code = "RAW_NIKON_HE_UNSUPPORTED",
        .user_message = std::string("This photo was shot as Nikon High Efficiency") + (compression == 14 ? "*" : "") +
                        " RAW, which Film Lab cannot open directly yet. Open it from Lightroom "
                        "(Photo > Edit In > Film Lab), or shoot Lossless compressed RAW.",
        .detail = "NEFCompression=" + std::to_string(compression) + " (TicoRAW) is not decodable by LibRaw for " + filename,
    };
#endif
}

void fill_metadata_from_raw_processor(NativeRawMetadata& metadata, const LibRaw& raw_processor) {
    const auto& idata = raw_processor.imgdata.idata;
    const auto& lens = raw_processor.imgdata.lens;
    const auto& other = raw_processor.imgdata.other;
    const auto& color = raw_processor.imgdata.color;
    const auto& sizes = raw_processor.imgdata.sizes;

    metadata.camera_make = safe_cstr(idata.make);
    metadata.camera_model = safe_cstr(idata.model);
    metadata.lens_model = safe_cstr(lens.Lens);
    metadata.iso = other.iso_speed > 0.0F ? static_cast<int>(std::lround(other.iso_speed)) : 100;
    metadata.shutter_speed = other.shutter > 0.0F ? other.shutter : (1.0 / 125.0);
    metadata.shutter_speed_str = format_shutter_speed(metadata.shutter_speed);
    metadata.aperture = other.aperture > 0.0F ? other.aperture : 4.0;
    metadata.focal_length = other.focal_len > 0.0F ? other.focal_len : 0.0;
    metadata.capture_timestamp = other.timestamp > 0 ? static_cast<std::int64_t>(other.timestamp) : 0;
    apply_raw_capture_facts(metadata, capture_facts_from_libraw(other));
    metadata.white_balance_multipliers = {
        static_cast<double>(color.cam_mul[0] > 0.0F ? color.cam_mul[0] : 1.0F),
        static_cast<double>(color.cam_mul[1] > 0.0F ? color.cam_mul[1] : 1.0F),
        static_cast<double>(color.cam_mul[2] > 0.0F ? color.cam_mul[2] : 1.0F),
        static_cast<double>(color.cam_mul[3] > 0.0F ? color.cam_mul[3] : 1.0F),
    };
    metadata.black_level = color.cblack[0] > 0 ? static_cast<int>(color.cblack[0]) : static_cast<int>(color.black);
    metadata.white_level = static_cast<int>(color.maximum);
    metadata.image_height = static_cast<int>(sizes.height);
    metadata.image_width = static_cast<int>(sizes.width);
    metadata.axes_swapped = (sizes.flip & 4) != 0;
    metadata.raw_height = static_cast<int>(sizes.raw_height);
    metadata.raw_width = static_cast<int>(sizes.raw_width);
    metadata.metadata_json = serialize_native_raw_metadata_json(metadata);
}

void fill_source_extent(DecodedRawImage& decoded, const LibRaw& processor) {
    const auto& sizes = processor.imgdata.sizes;
    int width = sizes.width;
    int height = sizes.height;
    const auto& inset = sizes.raw_inset_crops[0];
    if (inset.cwidth > 0 && inset.cheight > 0) {
        const int left = std::clamp(int(inset.cleft)-int(sizes.left_margin), 0, std::max(0,width-1));
        const int top = std::clamp(int(inset.ctop)-int(sizes.top_margin), 0, std::max(0,height-1));
        width = std::min(int(inset.cwidth), width-left);
        height = std::min(int(inset.cheight), height-top);
    }
    if (sizes.flip & 4) std::swap(width,height);
    decoded.source_width = width;
    decoded.source_height = height;
}
#endif

void fill_decoded_image_from_float_rgb(
    DecodedRawImage& decoded,
    std::vector<float> pixels,
    const int width,
    const int height,
    const int channels) {
    decoded.rgb_linear = Image(width, height, channels);
    // Move the caller's buffer straight in — avoids a full-image copy (and the peak
    // second buffer) on every decode. Derived data is read back from the Image.
    decoded.rgb_linear.pixels = std::move(pixels);
    const std::vector<float>& image_pixels = decoded.rgb_linear.pixels;
    decoded.luminance = compute_luminance(decoded.rgb_linear);
    decoded.clipping_masks.red.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    decoded.clipping_masks.green.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    decoded.clipping_masks.blue.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);

    decoded.summary.image_width = width;
    decoded.summary.image_height = height;
    decoded.summary.channels = channels;

    const std::size_t pixel_count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    // Rows run in parallel; min, max and integer counts combine to exactly the serial
    // result (a NaN is never selected, as before: each row starts from the same limit).
    struct RowStats {
        float min_value = std::numeric_limits<float>::max();
        float max_value = std::numeric_limits<float>::lowest();
        std::size_t clip_r = 0, clip_g = 0, clip_b = 0;
    };
    std::vector<RowStats> rows(static_cast<std::size_t>(height));
    parallel_for_rows(height, [&](const int y) {
        RowStats& row = rows[static_cast<std::size_t>(y)];
        const std::size_t begin = static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        for (std::size_t i = begin; i < begin + static_cast<std::size_t>(width); ++i) {
            const float r = image_pixels[i * 3 + 0];
            const float g = image_pixels[i * 3 + 1];
            const float b = image_pixels[i * 3 + 2];
            row.min_value = std::min({row.min_value, r, g, b});
            row.max_value = std::max({row.max_value, r, g, b});
            const std::uint8_t is_clip_r = r >= 0.99F ? 1 : 0;
            const std::uint8_t is_clip_g = g >= 0.99F ? 1 : 0;
            const std::uint8_t is_clip_b = b >= 0.99F ? 1 : 0;
            decoded.clipping_masks.red[i] = is_clip_r;
            decoded.clipping_masks.green[i] = is_clip_g;
            decoded.clipping_masks.blue[i] = is_clip_b;
            row.clip_r += is_clip_r;
            row.clip_g += is_clip_g;
            row.clip_b += is_clip_b;
        }
    });
    float min_value = std::numeric_limits<float>::max();
    float max_value = std::numeric_limits<float>::lowest();
    std::size_t clip_r = 0;
    std::size_t clip_g = 0;
    std::size_t clip_b = 0;
    for (const RowStats& row : rows) {
        min_value = std::min(min_value, row.min_value);
        max_value = std::max(max_value, row.max_value);
        clip_r += row.clip_r;
        clip_g += row.clip_g;
        clip_b += row.clip_b;
    }

    decoded.summary.min_value = std::isfinite(min_value) ? min_value : 0.0F;
    decoded.summary.max_value = std::isfinite(max_value) ? max_value : 0.0F;
    decoded.summary.clipping_ratio_r = pixel_count > 0 ? static_cast<float>(clip_r) / static_cast<float>(pixel_count) : 0.0F;
    decoded.summary.clipping_ratio_g = pixel_count > 0 ? static_cast<float>(clip_g) / static_cast<float>(pixel_count) : 0.0F;
    decoded.summary.clipping_ratio_b = pixel_count > 0 ? static_cast<float>(clip_b) / static_cast<float>(pixel_count) : 0.0F;
    decoded.summary.raw_clipping_ratio = std::max({
        decoded.summary.clipping_ratio_r,
        decoded.summary.clipping_ratio_g,
        decoded.summary.clipping_ratio_b,
    });
    decoded.summary.summary_json = serialize_native_raw_decode_summary_json(decoded.summary);
}

#if DFEE_HAS_OPENCV
// ---- Colour handling for rendered (TIFF) inputs -> linear sRGB [0,1] ----
using Mat3 = std::array<std::array<float, 3>, 3>;

[[nodiscard]] Mat3 mat_mul(const Mat3& a, const Mat3& b) {
    Mat3 r{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            float s = 0.0F;
            for (int k = 0; k < 3; ++k) { s += a[i][k] * b[k][j]; }
            r[i][j] = s;
        }
    }
    return r;
}

[[nodiscard]] float srgb_eotf(float v) { return v <= 0.04045F ? v / 12.92F : std::pow((v + 0.055F) / 1.055F, 2.4F); }
[[nodiscard]] float adobe_eotf(float v) { return std::pow(std::max(v, 0.0F), 2.19921875F); }
[[nodiscard]] float prophoto_eotf(float v) { return v < 0.03125F ? v / 16.0F : std::pow(std::max(v, 0.0F), 1.8F); }

// Linear-primaries -> linear sRGB(D65) matrix for the named space (identity for sRGB).
[[nodiscard]] Mat3 primaries_to_srgb(const std::string& space) {
    static const Mat3 xyz_to_srgb = {{
        {{3.2404542F, -1.5371385F, -0.4985314F}},
        {{-0.9692660F, 1.8760108F, 0.0415560F}},
        {{0.0556434F, -0.2040259F, 1.0572252F}},
    }};
    if (space == "adobe_rgb") {
        static const Mat3 adobe_to_xyz = {{
            {{0.5767309F, 0.1855540F, 0.1881852F}},
            {{0.2973769F, 0.6273491F, 0.0752741F}},
            {{0.0270343F, 0.0706872F, 0.9911085F}},
        }};
        return mat_mul(xyz_to_srgb, adobe_to_xyz);
    }
    if (space == "prophoto") {
        static const Mat3 prophoto_to_xyz_d50 = {{
            {{0.7976749F, 0.1351917F, 0.0313534F}},
            {{0.2880402F, 0.7118741F, 0.0000857F}},
            {{0.0000000F, 0.0000000F, 0.8252100F}},
        }};
        static const Mat3 bradford_d50_to_d65 = {{
            {{0.9555766F, -0.0230393F, 0.0631636F}},
            {{-0.0282895F, 1.0099416F, 0.0210077F}},
            {{0.0122982F, -0.0204830F, 1.3299098F}},
        }};
        return mat_mul(xyz_to_srgb, mat_mul(bradford_d50_to_d65, prophoto_to_xyz_d50));
    }
    return {{{{1.0F, 0.0F, 0.0F}}, {{0.0F, 1.0F, 0.0F}}, {{0.0F, 0.0F, 1.0F}}}};
}

// Shared tail of every display-referred decode (TIFF, developed RAW): optional draft
// downscale, then the encoded RGB -> linear sRGB [0,1] working image. `space` names the
// encoding of `bgr` (srgb | adobe_rgb | prophoto).
void fill_from_rendered_bgr(cv::Mat bgr, const std::string& space, const bool draft_mode,
                            DecodedRawImageResponse& response) {
    response.decoded.source_width = bgr.cols;
    response.decoded.source_height = bgr.rows;
    if (draft_mode) {
        const int longer = std::max(bgr.cols, bgr.rows);
        constexpr int kDraftMaxEdge = 2048;
        if (longer > kDraftMaxEdge) {
            const double s = static_cast<double>(kDraftMaxEdge) / static_cast<double>(longer);
            cv::resize(bgr, bgr, cv::Size(), s, s, cv::INTER_AREA);
        }
    }

    const int width = bgr.cols;
    const int height = bgr.rows;
    const bool is_adobe = space == "adobe_rgb";
    const bool is_prophoto = space == "prophoto";
    const Mat3 m = primaries_to_srgb(space);
    const bool identity = !is_adobe && !is_prophoto;

    std::vector<float> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U, 0.0F);
    parallel_for_rows(height, [&](int y) {
        const cv::Vec3f* srow = bgr.ptr<cv::Vec3f>(y);
        for (int x = 0; x < width; ++x) {
            float b = std::clamp(srow[x][0], 0.0F, 1.0F);
            float g = std::clamp(srow[x][1], 0.0F, 1.0F);
            float r = std::clamp(srow[x][2], 0.0F, 1.0F); // OpenCV is BGR
            if (is_adobe) { r = adobe_eotf(r); g = adobe_eotf(g); b = adobe_eotf(b); }
            else if (is_prophoto) { r = prophoto_eotf(r); g = prophoto_eotf(g); b = prophoto_eotf(b); }
            else { r = srgb_eotf(r); g = srgb_eotf(g); b = srgb_eotf(b); }
            float lr = r, lg = g, lb = b;
            if (!identity) {
                lr = m[0][0] * r + m[0][1] * g + m[0][2] * b;
                lg = m[1][0] * r + m[1][1] * g + m[1][2] * b;
                lb = m[2][0] * r + m[2][1] * g + m[2][2] * b;
            }
            const std::size_t base = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3U;
            pixels[base + 0] = std::clamp(lr, 0.0F, 1.0F);
            pixels[base + 1] = std::clamp(lg, 0.0F, 1.0F);
            pixels[base + 2] = std::clamp(lb, 0.0F, 1.0F);
        }
    });

    bgr.release();  // source consumed; free before computing derived data
    response.ok = true;
    response.status = "loaded";
    fill_decoded_image_from_float_rgb(response.decoded, std::move(pixels), width, height, 3);
}

[[nodiscard]] DecodedRawImageResponse decode_tiff_image_from_file(const NativeRawDecodeRequest& request) {
    DecodedRawImageResponse response;
    response.filename = request.filename;

    cv::Mat raw;
    try {
        raw = cv::imread(request.filename, cv::IMREAD_UNCHANGED);
    } catch (const std::exception&) {
        raw = cv::Mat();
    }
    if (raw.empty()) {
        response.status = "error";
        response.error = {
            .code = "TIFF_DECODE_FAILED",
            .user_message = "The image could not be read.",
            .detail = "OpenCV could not decode " + request.filename,
        };
        return response;
    }

    double scale = 1.0;
    switch (raw.depth()) {
        case CV_8U: scale = 1.0 / 255.0; break;
        case CV_16U: scale = 1.0 / 65535.0; break;
        case CV_32F: scale = 1.0; break;
        default:
            response.status = "error";
            response.error = {
                .code = "TIFF_UNSUPPORTED_DEPTH",
                .user_message = "Unsupported image bit depth (use 8/16-bit or 32-bit float).",
                .detail = "Unsupported OpenCV depth for " + request.filename,
            };
            return response;
    }
    cv::Mat f;
    raw.convertTo(f, CV_32F, scale);
    raw.release();  // native-depth buffer no longer needed

    cv::Mat bgr;
    if (f.channels() == 1) {
        cv::cvtColor(f, bgr, cv::COLOR_GRAY2BGR);
    } else if (f.channels() == 4) {
        cv::cvtColor(f, bgr, cv::COLOR_BGRA2BGR);
    } else if (f.channels() == 3) {
        bgr = f;
    } else {
        response.status = "error";
        response.error = {
            .code = "TIFF_UNSUPPORTED_CHANNELS",
            .user_message = "Unsupported channel count (expected grayscale, RGB, or RGBA).",
            .detail = "Unsupported channel count for " + request.filename,
        };
        return response;
    }
    f.release();  // for 1/4-ch this frees the pre-convert buffer; for 3-ch bgr keeps the data

    fill_from_rendered_bgr(std::move(bgr), request.color_space, request.draft_mode, response);
    const int width = response.decoded.rgb_linear.width;
    const int height = response.decoded.rgb_linear.height;
    auto& md = response.decoded.metadata;
    md = NativeRawMetadata{};
    md.image_width = width;
    md.image_height = height;
    md.raw_width = width;
    md.raw_height = height;
    md.camera_make = "Rendered";
    md.camera_model = "TIFF";
    md.input_kind = "rendered";
    // A rendered (already-developed) TIFF has no meaningful capture ISO. Leave it
    // unknown (0) so the solver's Auto-grain ISO push/pull does NOT fire: raw_iso is
    // used for nothing else, and a fabricated ISO 100 made every TIFF look 2-3 stops
    // below box speed, cutting grain to ~0.35-0.56x on the Lightroom path (grain
    // barely visible). Unknown ISO -> Auto grain uses the stock's authored strength.
    md.iso = 0;
    md.metadata_json = serialize_native_raw_metadata_json(md);
    return response;
}

#if DFEE_HAS_LIBRAW
// Native Adobe-parity develop: the RAW becomes the image Lightroom would export (Adobe
// Color, sRGB) and from there takes exactly the path a Lightroom TIFF takes.
[[nodiscard]] DecodedRawImageResponse decode_developed_raw(const NativeRawDecodeRequest& request) {
    DecodedRawImageResponse response;
    response.filename = request.filename;

    NativeRawMetadata md;
    int source_width = 0;
    int source_height = 0;
    {
        // Camera metadata only; the developer runs its own decode. Heap-allocated: a LibRaw
        // is ~750 KB, and the legacy path's stack instance shares this call chain.
        const auto header_owner = std::make_unique<LibRaw>();
        LibRaw& header = *header_owner;
        const int err = header.open_file(request.filename.c_str());
        if (err != LIBRAW_SUCCESS) {
            response.status = "error";
            response.error = make_libraw_decode_error(
                err,
                request.filename,
                "LIBRAW_OPEN_FAILED",
                "The RAW file could not be opened by LibRaw.",
                "LibRaw open_file failed");
            if (response.error.code == "LIBRAW_UNSUPPORTED_RAW") {
                response.status = "unsupported";
            }
            return response;
        }
        if (auto he = unsupported_compression_error(header, request.filename)) {
            response.status = "unsupported";
            response.error = std::move(*he);
            return response;
        }
        fill_metadata_from_raw_processor(md, header);
        fill_source_extent(response.decoded, header);
        source_width = response.decoded.source_width;
        source_height = response.decoded.source_height;
    }

    dcp::DeveloperSettings settings;
    if (!request.raw_profiles_dir.empty()) {
        settings.exposure_table = std::filesystem::path(request.raw_profiles_dir) / "baseline_exposure.yaml";
    }
    settings.cancel = request.cancel;
    std::string error;
    auto developed = dcp::develop_raw_file(request.filename, settings, request.draft_mode, error);
    if (!developed && error == dcp::kCancelledError) {
        response.status = "cancelled";
        response.error = {
            .code = "CANCELLED",
            .user_message = "Opening the photo was cancelled.",
            .detail = "decode cancelled (" + request.filename + ")",
        };
        return response;
    }
    if (!developed) {
        response.status = "error";
        response.error = {
            .code = "RAW_DEVELOP_FAILED",
            .user_message = error.rfind("no colour profile for ", 0) == 0
                ? "No camera color profile is available for this RAW file."
                : "The RAW file could not be developed.",
            .detail = error + " (" + request.filename + ")",
        };
        return response;
    }

    fill_from_rendered_bgr(std::move(developed->srgb), "srgb", request.draft_mode, response);
    if (request.draft_mode) {
        response.decoded.source_width = source_width;
        response.decoded.source_height = source_height;
    }
    md.input_kind = "developed_raw";
    md.developer_profile = developed->profile_source;
    md.scene_cct_k = developed->scene_cct_k;
    md.scene_tint = developed->scene_tint;
    md.metadata_json = serialize_native_raw_metadata_json(md);
    response.decoded.metadata = std::move(md);
    return response;
}
#endif  // DFEE_HAS_LIBRAW
#endif  // DFEE_HAS_OPENCV

}  // namespace

bool is_rendered_input(const NativeRawMetadata& metadata) {
    return metadata.input_kind == "rendered" || metadata.input_kind == "developed_raw";
}

bool is_tiff_filename(const std::string& filename) {
    auto pos = filename.find_last_of('.');
    if (pos == std::string::npos) { return false; }
    std::string ext = filename.substr(pos + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == "tif" || ext == "tiff";
}

DecodedRawImageResponse decode_raw_image_from_file(const NativeRawDecodeRequest& request) {
    if (is_tiff_filename(request.filename)) {
#if DFEE_HAS_OPENCV
        return decode_tiff_image_from_file(request);
#else
        DecodedRawImageResponse response;
        response.filename = request.filename;
        response.status = "unavailable";
        response.error = {
            .code = "OPENCV_UNAVAILABLE",
            .user_message = "TIFF decoding requires an OpenCV-enabled build.",
            .detail = "DFEE was built without OpenCV.",
        };
        return response;
#endif
    }
    DecodedRawImageResponse response;
    response.filename = request.filename;

    if (request.filename.empty()) {
        response.status = "error";
        response.error = {
            .code = "RAW_FILENAME_MISSING",
            .user_message = "Select a RAW file before continuing.",
            .detail = "decode_raw_from_file received an empty filename.",
        };
        return response;
    }

#if DFEE_HAS_LIBRAW
    if (!std::filesystem::is_regular_file(request.filename)) {
        response.status = "not_found";
        response.error = {
            .code = "RAW_FILE_NOT_FOUND",
            .user_message = "The requested RAW file was not found.",
            .detail = "Expected RAW file at: " + request.filename,
        };
        return response;
    }

#if DFEE_HAS_OPENCV
    if (request.raw_developer != "legacy") {
        return decode_developed_raw(request);
    }
#endif

    // Heap-allocated: a LibRaw is ~750 KB, and on the stack it made this frame most of
    // a 1 MB thread stack (MSVC reserves it on entry, even for TIFFs).
    const auto raw_processor_owner = std::make_unique<LibRaw>();
    LibRaw& raw_processor = *raw_processor_owner;
    int err = raw_processor.open_file(request.filename.c_str());
    if (err != LIBRAW_SUCCESS) {
        response.status = "error";
        response.error = make_libraw_decode_error(
            err,
            request.filename,
            "LIBRAW_OPEN_FAILED",
            "The RAW file could not be opened by LibRaw.",
            "LibRaw open_file failed");
        if (response.error.code == "LIBRAW_UNSUPPORTED_RAW") {
            response.status = "unsupported";
        }
        return response;
    }
    if (auto he = unsupported_compression_error(raw_processor, request.filename)) {
        response.status = "unsupported";
        response.error = std::move(*he);
        return response;
    }
    fill_metadata_from_raw_processor(response.decoded.metadata, raw_processor);
    fill_source_extent(response.decoded, raw_processor);

    auto* params = raw_processor.output_params_ptr();
    params->half_size = request.draft_mode ? 1 : 0;
    params->no_auto_bright = 1;
    params->use_camera_wb = 1;
    params->output_color = LIBRAW_COLORSPACE_sRGB;
    params->output_bps = 16;
    params->gamm[0] = 1.0;
    params->gamm[1] = 1.0;
    // Clip highlights at decode (mode 0). LibRaw's blend/reconstruct modes average
    // clipped and unclipped channels, which turns blown single-channel highlights
    // (a red car hood, a flower) into pale/pink patches. The baseline-develop shoulder
    // + the film shoulder handle graceful rolloff instead, hue-preservingly.
    params->highlight = 0;

    // Apply the DNG DefaultCrop (a.k.a. the sensor's intended visible frame). LibRaw
    // does NOT auto-apply it: for files whose ActiveArea covers the full sensor it
    // hands back the masked-border rows/cols, which demosaic into a gray-with-colored-
    // speckle strip along one edge (rotated onto the top/side by the EXIF flip). Photo
    // viewers and Lightroom honor DefaultCrop, which is why they look clean. LibRaw
    // exposes it as sizes.raw_inset_crops[0]; cropbox is relative to the visible area
    // (after top/left margin), so subtract the margins and clamp inside the frame. This
    // is a no-op for RAWs without a DefaultCrop (cwidth/cheight == 0).
    {
        const auto& sizes = raw_processor.imgdata.sizes;
        const auto& inset = sizes.raw_inset_crops[0];
        if (inset.cwidth > 0 && inset.cheight > 0) {
            const int vis_w = static_cast<int>(sizes.width);
            const int vis_h = static_cast<int>(sizes.height);
            int cl = static_cast<int>(inset.cleft) - static_cast<int>(sizes.left_margin);
            int ct = static_cast<int>(inset.ctop) - static_cast<int>(sizes.top_margin);
            cl = std::clamp(cl, 0, std::max(0, vis_w - 1));
            ct = std::clamp(ct, 0, std::max(0, vis_h - 1));
            int cw = std::min(static_cast<int>(inset.cwidth), vis_w - cl);
            int ch = std::min(static_cast<int>(inset.cheight), vis_h - ct);
            // Only engage when it actually trims something (avoids a pointless
            // full-frame crop that could interact with flip/aspect handling).
            if (cw > 0 && ch > 0 && (cl > 0 || ct > 0 || cw < vis_w || ch < vis_h)) {
                params->cropbox[0] = static_cast<unsigned>(cl);
                params->cropbox[1] = static_cast<unsigned>(ct);
                params->cropbox[2] = static_cast<unsigned>(cw);
                params->cropbox[3] = static_cast<unsigned>(ch);
            }
        }
    }

    err = raw_processor.unpack();
    if (err != LIBRAW_SUCCESS) {
        response.status = "error";
        response.error = make_libraw_decode_error(
            err,
            request.filename,
            "LIBRAW_UNPACK_FAILED",
            "The RAW file could not be unpacked by LibRaw.",
            "LibRaw unpack failed");
        return response;
    }

    err = raw_processor.dcraw_process();
    if (err != LIBRAW_SUCCESS) {
        response.status = "error";
        response.error = make_libraw_decode_error(
            err,
            request.filename,
            "LIBRAW_PROCESS_FAILED",
            "The RAW file could not be processed by LibRaw.",
            "LibRaw dcraw_process failed");
        return response;
    }

    libraw_processed_image_t* image = raw_processor.dcraw_make_mem_image(&err);
    if (image == nullptr || err != LIBRAW_SUCCESS) {
        response.status = "error";
        response.error = make_libraw_decode_error(
            err,
            request.filename,
            "LIBRAW_MEM_IMAGE_FAILED",
            "The RAW file could not be converted into an image buffer.",
            "LibRaw dcraw_make_mem_image failed");
        return response;
    }

    const int width = image->width;
    const int height = image->height;
    const int channels = image->colors;
    const int bits = image->bits;
    std::vector<float> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * static_cast<std::size_t>(channels), 0.0F);

    if (bits == 16) {
        const auto* source = reinterpret_cast<const std::uint16_t*>(image->data);
        const float scale = 1.0F / 65535.0F;
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = std::clamp(static_cast<float>(source[i]) * scale, 0.0F, 1.0F);
        }
    } else if (bits == 8) {
        const auto* source = reinterpret_cast<const std::uint8_t*>(image->data);
        const float scale = 1.0F / 255.0F;
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = std::clamp(static_cast<float>(source[i]) * scale, 0.0F, 1.0F);
        }
    } else {
        LibRaw::dcraw_clear_mem(image);
        response.status = "error";
        response.error = {
            .code = "LIBRAW_UNSUPPORTED_BPS",
            .user_message = "LibRaw returned an unsupported output bit depth.",
            .detail = "Expected 8-bit or 16-bit RGB output from LibRaw.",
        };
        return response;
    }

    response.ok = true;
    response.status = "loaded";
    fill_decoded_image_from_float_rgb(response.decoded, std::move(pixels), width, height, channels);
    if (!request.draft_mode) {
        response.decoded.source_width = width;
        response.decoded.source_height = height;
    }
    LibRaw::dcraw_clear_mem(image);
    return response;
#else
    response.status = "unavailable";
    response.error = {
        .code = "LIBRAW_UNAVAILABLE",
        .user_message = "Native RAW decode is not available in this build.",
        .detail = "DFEE was built without LibRaw discovery; configure with the windows-msvc-vcpkg preset.",
    };
    return response;
#endif
}

NativeRawDecodeResponse decode_raw_from_file(const NativeRawDecodeRequest& request) {
    const auto decoded_response = decode_raw_image_from_file(request);
    NativeRawDecodeResponse response;
    response.ok = decoded_response.ok;
    response.filename = decoded_response.filename;
    response.status = decoded_response.status;
    response.summary = decoded_response.decoded.summary;
    response.metadata = decoded_response.decoded.metadata;
    response.error = decoded_response.error;
    return response;
}

#if DFEE_HAS_OPENCV
namespace {
// Downscale a BGR Mat so its long edge is ~max_edge and JPEG-encode it.
[[nodiscard]] ThumbnailResponse finalize_thumbnail(cv::Mat bgr, int max_edge) {
    ThumbnailResponse r;
    if (bgr.empty()) {
        r.error = "empty thumbnail";
        return r;
    }
    const int longer = std::max(bgr.cols, bgr.rows);
    if (longer > max_edge && longer > 0) {
        const double s = static_cast<double>(max_edge) / static_cast<double>(longer);
        cv::resize(bgr, bgr, cv::Size(), s, s, cv::INTER_AREA);
    }
    std::vector<std::uint8_t> bytes;
    const std::vector<int> params{cv::IMWRITE_JPEG_QUALITY, 82};
    if (!cv::imencode(".jpg", bgr, bytes, params)) {
        r.error = "jpeg encode failed";
        return r;
    }
    r.ok = true;
    r.width = bgr.cols;
    r.height = bgr.rows;
    r.jpeg_bytes = std::move(bytes);
    return r;
}

// Apply LibRaw's EXIF flip code to an oriented upright image.
[[nodiscard]] cv::Mat apply_libraw_flip(cv::Mat img, int flip) {
    switch (flip) {
        case 3: cv::rotate(img, img, cv::ROTATE_180); break;
        case 5: cv::rotate(img, img, cv::ROTATE_90_COUNTERCLOCKWISE); break;
        case 6: cv::rotate(img, img, cv::ROTATE_90_CLOCKWISE); break;
        default: break;  // 0/1 = already upright
    }
    return img;
}
}  // namespace

ThumbnailResponse extract_thumbnail_jpeg(const std::string& filename, int max_edge) {
    ThumbnailResponse r;
    if (filename.empty()) {
        r.error = "empty filename";
        return r;
    }
    if (max_edge < 16) {
        max_edge = 16;
    }

    if (is_tiff_filename(filename)) {
        cv::Mat img = cv::imread(filename, cv::IMREAD_COLOR);  // 8-bit BGR
        if (img.empty()) {
            r.error = "tiff read failed";
            return r;
        }
        return finalize_thumbnail(std::move(img), max_edge);
    }

    // RAW: use the embedded preview thumbnail (fast, no full decode).
    // Heap-allocated: a LibRaw is ~750 KB, and on the stack it made this frame most of
    // a 1 MB thread stack (MSVC reserves it on entry, even for TIFFs).
    const auto processor_owner = std::make_unique<LibRaw>();
    LibRaw& processor = *processor_owner;
    if (processor.open_file(filename.c_str()) != LIBRAW_SUCCESS) {
        r.error = "libraw open failed";
        return r;
    }
    if (processor.unpack_thumb() != LIBRAW_SUCCESS) {
        r.error = "no embedded thumbnail";
        return r;
    }
    int err = 0;
    libraw_processed_image_t* thumb = processor.dcraw_make_mem_thumb(&err);
    if (thumb == nullptr) {
        r.error = "thumbnail extract failed";
        return r;
    }
    cv::Mat bgr;
    if (thumb->type == LIBRAW_IMAGE_JPEG) {
        const cv::Mat buf(1, static_cast<int>(thumb->data_size), CV_8U, thumb->data);
        // LibRaw's flip below is the one rotation: imdecode must not also apply the
        // JPEG's own EXIF orientation (that turned portrait previews sideways).
        // Many cameras embed a full-size JPEG; let libjpeg decode it at 1/2, 1/4 or
        // 1/8 scale when that still covers max_edge.
        const int longer = std::max(processor.imgdata.thumbnail.twidth, processor.imgdata.thumbnail.theight);
        int flags = cv::IMREAD_COLOR;
        if (longer >= 8 * max_edge) flags = cv::IMREAD_REDUCED_COLOR_8;
        else if (longer >= 4 * max_edge) flags = cv::IMREAD_REDUCED_COLOR_4;
        else if (longer >= 2 * max_edge) flags = cv::IMREAD_REDUCED_COLOR_2;
        bgr = cv::imdecode(buf, flags | cv::IMREAD_IGNORE_ORIENTATION);
    } else if (thumb->type == LIBRAW_IMAGE_BITMAP && thumb->colors == 3) {
        const cv::Mat rgb(thumb->height, thumb->width, CV_8UC3, thumb->data);
        cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    }
    const int flip = processor.imgdata.sizes.flip;
    LibRaw::dcraw_clear_mem(thumb);
    if (bgr.empty()) {
        r.error = "thumbnail decode failed";
        return r;
    }
    return finalize_thumbnail(apply_libraw_flip(std::move(bgr), flip), max_edge);
}
#else
ThumbnailResponse extract_thumbnail_jpeg(const std::string&, int) {
    ThumbnailResponse r;
    r.error = "OpenCV not available";
    return r;
}
#endif  // DFEE_HAS_OPENCV

}  // namespace dfee
