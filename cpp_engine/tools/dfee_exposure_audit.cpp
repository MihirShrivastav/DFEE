// Offline measurements only. Never changes production decode or material plans.
#include "dfee/dcp_developer.hpp"
#include "dfee/raw_decode.hpp"
#include "dfee/raw_development.hpp"
#include "dfee/renderer.hpp"
#include "research_storage.hpp"

#include <libraw/libraw.h>
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using Bounds = std::array<double, 4>;
using Weights = cv::Vec3d;
const Weights kSrgbY{.2126, .7152, .0722};
const Weights kProPhotoY{.2880, .7119, .0001};

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

cv::Rect region_rect(const Bounds& b, int width, int height) {
    require(width > 0 && height > 0, "empty image extent");
    for (double v : b) require(std::isfinite(v), "nonfinite region");
    require(b[0] >= 0 && b[1] >= 0 && b[0] < b[2] && b[1] < b[3] &&
        b[2] <= 1 && b[3] <= 1, "invalid normalized region");
    const int x0 = static_cast<int>(b[0] * width), y0 = static_cast<int>(b[1] * height);
    return {x0, y0, std::max(x0 + 1, static_cast<int>(b[2] * width)) - x0,
        std::max(y0 + 1, static_cast<int>(b[3] * height)) - y0};
}

struct ScalarStats {
    std::uint64_t count = 0, negative = 0, above_one = 0, at_one = 0, at_or_above_one = 0;
    double sum = 0, low = std::numeric_limits<double>::infinity();
    double high = -std::numeric_limits<double>::infinity();
    void add(double value) {
        require(std::isfinite(value), "nonfinite audit sample");
        ++count;
        sum += value;
        low = std::min(low, value);
        high = std::max(high, value);
        negative += value < 0;
        above_one += value > 1;
        at_one += value == 1;
        at_or_above_one += value >= 1;
    }
    Json json() const {
        if (!count) return nullptr;
        return {{"count", count}, {"min", low}, {"max", high}, {"mean", sum / count},
            {"sum", sum}, {"negative", negative}, {"above_one", above_one},
            {"exactly_one", at_one}, {"at_or_above_one", at_or_above_one}};
    }
};

struct RgbStats {
    std::array<ScalarStats, 3> channels;
    ScalarStats luminance;
    std::uint64_t any_white = 0, all_white = 0;
    void add(const cv::Vec3f& p, const Weights& y) {
        bool any = false, all = true;
        for (int c = 0; c < 3; ++c) {
            channels[c].add(p[c]);
            any |= p[c] >= 1;
            all &= p[c] >= 1;
        }
        any_white += any;
        all_white += all;
        if (y != Weights{}) luminance.add(p.dot(cv::Vec3f(y)));
    }
    Json json() const {
        return {{"rgb", {channels[0].json(), channels[1].json(), channels[2].json()}},
            {"luminance", luminance.json()}, {"pixels_any_channel_ge_one", any_white},
            {"pixels_all_channels_ge_one", all_white}};
    }
};

template<class Sample>
Json measure(int width, int height, Sample sample, const Json& regions,
             const Weights& weights, const fs::path& output, const std::string& name, bool dump_evidence) {
    std::clog << "exposure_audit:measure:" << name << ":start\n";
    RgbStats overall;
    const double scale = std::min(1.0, 1024.0 / std::max(width, height));
    const int pw = std::max(1, static_cast<int>(std::lround(width * scale)));
    const int ph = std::max(1, static_cast<int>(std::lround(height * scale)));
    cv::Mat proxy, counts;
    if (dump_evidence) {
        const auto estimate = std::uintmax_t(pw) * ph * 16 + std::uintmax_t(width) * regions.size() * 128;
        dfee::research::check_storage(output, estimate);
        proxy = cv::Mat::zeros(ph, pw, CV_64FC3);
        counts = cv::Mat::zeros(ph, pw, CV_32S);
    }
    // Whole-pixel area bins, with explicit occupancy weights for exact sum checks.
    for (int y = 0; y < height; ++y) {
        const int py = static_cast<int>(static_cast<std::int64_t>(y) * ph / height);
        for (int x = 0; x < width; ++x) {
            const auto p = sample(x, y);
            overall.add(p, weights);
            if (dump_evidence) {
                const int px = static_cast<int>(static_cast<std::int64_t>(x) * pw / width);
                proxy.at<cv::Vec3d>(py, px) += cv::Vec3d(p);
                ++counts.at<int>(py, px);
            }
        }
    }
    cv::Vec3d reconstructed_sum{};
    for (int y = 0; dump_evidence && y < ph; ++y)
        for (int x = 0; x < pw; ++x) {
            const int count = counts.at<int>(y, x);
            require(count > 0, "empty area bin");
            auto& p = proxy.at<cv::Vec3d>(y, x);
            p /= count;
            reconstructed_sum += p * count;
        }
    Json result{{"width", width}, {"height", height}, {"overall", overall.json()}, {"evidence_dumped", dump_evidence}};
    if (dump_evidence) {
        result["proxy"] = name + ".tif";
        result["proxy_counts"] = name + "_counts.tif";
        result["proxy_method"] = "whole_pixel_area_bins_with_occupancy_weights";
        result["proxy_reconstructed_rgb_sum"] = {reconstructed_sum[0], reconstructed_sum[1], reconstructed_sum[2]};
    }
    result["luminance_coefficients"] = weights == Weights{} ? Json(nullptr)
        : Json{weights[0], weights[1], weights[2]};
    std::ofstream section;
    if (dump_evidence) {
        section.exceptions(std::ios::failbit | std::ios::badbit);
        section.open(output / (name + "_sections.csv"));
        section.precision(10);
        section << "region,x_normalized,y_normalized,R,G,B\n";
    }
    for (const auto& [label, bounds] : regions.items()) {
        const auto rect = region_rect(bounds.get<Bounds>(), width, height);
        RgbStats stats;
        for (int y = rect.y; y < rect.y + rect.height; ++y)
            for (int x = rect.x; x < rect.x + rect.width; ++x) stats.add(sample(x, y), weights);
        result["regions"][label] = stats.json();
        const int y = rect.y + rect.height / 2;
        for (int x = 0; dump_evidence && x < width; ++x) {
            const auto p = sample(x, y);
            section << label << ',' << (x + .5) / width << ',' << (y + .5) / height << ','
                << p[0] << ',' << p[1] << ',' << p[2] << '\n';
        }
    }
    if (dump_evidence) {
        proxy.convertTo(proxy, CV_32FC3);
        cv::cvtColor(proxy, proxy, cv::COLOR_RGB2BGR);
        require(cv::imwrite((output / (name + ".tif")).string(), proxy,
            {cv::IMWRITE_TIFF_COMPRESSION, 1}), "cannot save float proxy");
        counts.convertTo(counts, CV_32F);
        require(cv::imwrite((output / (name + "_counts.tif")).string(), counts,
            {cv::IMWRITE_TIFF_COMPRESSION, 1}), "cannot save proxy counts");
    }
    std::clog << "exposure_audit:measure:" << name << ":done\n";
    return result;
}

Json sensor_codes(const fs::path& raw, const Json& regions, cv::Size developed_extent) {
    auto processor = std::make_unique<LibRaw>();
    require(processor->open_file(raw.string().c_str()) == LIBRAW_SUCCESS, "sensor open failed");
    require(processor->unpack() == LIBRAW_SUCCESS, "sensor unpack failed");
    const auto& d = processor->imgdata;
    const auto& s = d.sizes;
    const auto& c = d.color;
    Json result{{"make", d.idata.make}, {"model", d.idata.model},
        {"libraw_version", LibRaw::version()}, {"visible_extent", {s.width, s.height}},
        {"raw_extent", {s.raw_width, s.raw_height}}, {"margins", {s.left_margin, s.top_margin}},
        {"flip", s.flip}, {"nominal_white", c.maximum}, {"global_black", c.black},
        {"linear_max", {c.linear_max[0], c.linear_max[1], c.linear_max[2], c.linear_max[3]}},
        {"cblack_channel", {c.cblack[0], c.cblack[1], c.cblack[2], c.cblack[3]}},
        {"spatial_black_pattern", {c.cblack[4], c.cblack[5]}},
        {"sensor_saturation_verified", false}, {"threshold_interpretation", "metadata_white_not_measured_saturation"}};
    if (!d.rawdata.raw_image || !d.idata.filters) {
        result["status"] = "unsupported_non_mosaic_integer_buffer";
        return result;
    }
    const unsigned stride = s.raw_pitch / sizeof(ushort);
    require(stride >= s.raw_width && s.left_margin + s.width <= s.raw_width &&
        s.top_margin + s.height <= s.raw_height, "invalid sensor buffer layout");
    const auto& inset = s.raw_inset_crops[0];
    int left = 0, top = 0, width = s.width, height = s.height;
    if (inset.cwidth && inset.cheight) {
        left = std::clamp(int(inset.cleft) - int(s.left_margin), 0, width - 1);
        top = std::clamp(int(inset.ctop) - int(s.top_margin), 0, height - 1);
        width = std::min(int(inset.cwidth), width - left);
        height = std::min(int(inset.cheight), height - top);
    }
    result["default_crop_visible_coordinates"] = {left, top, width, height};
    const bool aligned = s.flip == 0 && std::abs(width - developed_extent.width) <= 4 &&
        std::abs(height - developed_extent.height) <= 4;
    result["roi_alignment"] = aligned ? "approximate_normalized_visible_frame_unrotated_within_4_pixels"
        : "not_mapped_orientation_crop_or_extent_requires_validation";
    result["cfa_coordinate_convention"] = "LibRaw_COLOR_in_visible_coordinates";
    Json selections = Json::object();
    selections["whole"] = Bounds{0, 0, 1, 1};
    if (aligned) for (const auto& [name, b] : regions.items()) selections[name] = b;
    for (const auto& [name, bounds] : selections.items()) {
        const auto rect = region_rect(bounds.get<Bounds>(), width, height) + cv::Point(left, top);
        std::array<ScalarStats, 4> code;
        std::array<std::uint64_t, 4> at_white{}, near_white{};
        std::array<std::array<std::uint64_t, 8>, 4> white_tail{};
        for (int y = rect.y; y < rect.y + rect.height; ++y)
            for (int x = rect.x; x < rect.x + rect.width; ++x) {
                const int channel = processor->COLOR(y, x);
                require(channel >= 0 && channel < 4, "unsupported CFA channel");
                const unsigned value = d.rawdata.raw_image[
                    static_cast<std::size_t>(y + s.top_margin) * stride + x + s.left_margin];
                const unsigned white = c.linear_max[channel] ? c.linear_max[channel] : c.maximum;
                require(white > 0, "missing nominal sensor white");
                code[channel].add(value);
                at_white[channel] += value >= white;
                near_white[channel] += value >= .98 * white;
                if (value <= white && white - value < 8) ++white_tail[channel][white - value];
            }
        for (int channel = 0; channel < 4; ++channel) {
            // Raw-code statistics are not RGB [0,1] clipping counts.
            result["regions"][name].push_back(code[channel].count ? Json{
                {"channel_index", channel}, {"samples", code[channel].count},
                {"code_min", code[channel].low}, {"code_max", code[channel].high},
                {"code_mean", code[channel].sum / code[channel].count},
                {"at_or_above_metadata_white", at_white[channel]}, {"ge_98pct_white_code", near_white[channel]},
                {"counts_at_white_minus_0_to_7_codes", white_tail[channel]}}
                : Json(nullptr));
        }
    }
    result["status"] = "complete";
    return result;
}

#include "clipped_highlight_trace.hpp"

void run(const fs::path& root, const fs::path& raw_path, const fs::path& manifest_path, const fs::path& output,
         bool dump_evidence, bool trace_highlight) {
    require(fs::is_regular_file(raw_path), "RAW input must be an existing file");
    Json manifest;
    { std::ifstream stream(manifest_path); stream >> manifest; }
    require(manifest.at("source_filename") == raw_path.filename().string(), "regions belong to a different RAW");
    const auto regions = manifest.at("regions");
    require(regions.is_object() && !regions.empty(), "regions must be a nonempty object");
    for (const auto& b : regions) region_rect(b.get<Bounds>(), 16, 16);
    dfee::research::check_storage(output, dump_evidence ? 512ULL * 1024 * 1024 : 1024 * 1024);
    require(fs::create_directory(output), "audit output must be a new directory");
    Json report{{"schema", "dfee.exposure-audit.v1"}, {"status", "running"},
        {"raw", raw_path.string()}, {"source_bytes", fs::file_size(raw_path)},
        {"regions", manifest}, {"film_emulation_applied", false}, {"evidence_dumped", dump_evidence},
        {"stages", Json::object()}};
    const auto save = [&] {
        dfee::research::check_storage(output);
        const auto temporary = output / "report.json.tmp";
        std::ofstream stream(temporary);
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream << report.dump(2) << '\n';
        stream.close();
        // Windows readers/virus scanners can briefly deny an atomic replacement.
        std::error_code rename_error;
        for (int attempt = 0; attempt < 10; ++attempt) {
            fs::rename(temporary, output / "report.json", rename_error);
            if (!rename_error) break;
            if (rename_error != std::errc::permission_denied) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
        if (rename_error) throw fs::filesystem_error("audit report replacement failed", temporary, rename_error);
    };
    save();
    try {
        for (bool half : {false, true}) {
            const std::string prefix = half ? "half_" : "full_";
            std::string error;
            auto camera = dfee::dcp::decode_raw(raw_path, half, error, trace_highlight);
            require(camera.has_value(), error);
            if (!half) { report["sensor_codes"] = sensor_codes(raw_path, regions, camera->camera.size()); save(); }
            auto path = dfee::dcp::find_adobe_standard(camera->unique_camera_model, camera->make, camera->model, nullptr, "v2");
            auto profile = path ? dfee::dcp::load_dcp(*path) : std::nullopt;
            if (!profile) profile = camera->fallback_profile;
            require(profile.has_value(), "no technical camera profile");
            const auto record = [&](const std::string& name, const cv::Mat& image, const Weights& y) {
                report["stages"][prefix + name] = measure(image.cols, image.rows,
                    [&](int x, int row) { return image.at<cv::Vec3f>(row, x); }, regions, y, output, prefix + name, dump_evidence);
                save();
            };
            record("camera_rgb", camera->camera, {});
            auto technical = dfee::dcp::develop_scene_linear(*camera, *profile);
            const auto context = Json::parse(technical.context_json);
            report[prefix + "technical_context"] = context;
            const auto white = context.at("camera_white_applied").get<std::array<double, 3>>();
            const auto m = technical.camera_to_working;
            if (!half && trace_highlight) {
                report["clipped_highlight_trace"] = highlight_trace::run(raw_path, *camera, *profile, technical, regions, output);
                save();
            }
            report["stages"][prefix + "white_balanced_camera"] = measure(camera->camera.cols, camera->camera.rows,
                [&](int x, int y) { auto p = camera->camera.at<cv::Vec3f>(y, x);
                    for (int c = 0; c < 3; ++c) p[c] = static_cast<float>(p[c] / white[c]); return p; },
                regions, {}, output, prefix + "white_balanced_camera", dump_evidence);
            report["stages"][prefix + "developer_first_camera_cap"] = measure(camera->camera.cols, camera->camera.rows,
                [&](int x, int y) { auto p = camera->camera.at<cv::Vec3f>(y, x);
                    for (int c = 0; c < 3; ++c) p[c] = static_cast<float>(std::min(double(p[c]), white[c]));
                    cv::Vec3f q{};
                    for (int c = 0; c < 3; ++c) for (int j = 0; j < 3; ++j) q[c] += static_cast<float>(m[c * 3 + j] * p[j]);
                    return q; }, regions, kProPhotoY, output, prefix + "developer_first_camera_cap", dump_evidence);
            camera.reset();
            record("technical_prophoto", technical.rgb, kProPhotoY);
            // Reproduce the developer's PCS conversion, without its display clamp.
            const cv::Matx33d prophoto_to_pcs(.7977, .1352, .0313, .2880, .7119, .0001, 0, 0, .8249);
            const cv::Matx33d srgb_to_pcs(.4361, .3851, .1431, .2225, .7169, .0606, .0139, .0971, .7141);
            const auto to_srgb = srgb_to_pcs.inv() * prophoto_to_pcs;
            report["technical_prophoto_to_srgb_matrix"] = std::array<double, 9>{
                to_srgb(0,0),to_srgb(0,1),to_srgb(0,2),to_srgb(1,0),to_srgb(1,1),to_srgb(1,2),to_srgb(2,0),to_srgb(2,1),to_srgb(2,2)};
            cv::transform(technical.rgb, technical.rgb, to_srgb);
            record("technical_srgb", technical.rgb, kSrgbY);
            cv::Mat area;
            const double scale = std::min(1.0, 2048.0 / std::max(technical.rgb.cols, technical.rgb.rows));
            cv::resize(technical.rgb, area, {}, scale, scale, cv::INTER_AREA);
            record("technical_srgb_area2048", area, kSrgbY);
            technical.rgb.release(); area.release();
            for (const std::string developer : {"adobe", "legacy"}) {
                auto decoded = dfee::decode_raw_image_from_file({.filename = raw_path.string(), .draft_mode = half,
                    .raw_developer = developer, .raw_profiles_dir = (root / "profiles/raw").string()});
                require(decoded.ok, "production decode failed: " + decoded.error.detail);
                report[prefix + developer + "_input_kind"] = decoded.decoded.metadata.input_kind;
                decoded.decoded.luminance = {};
                decoded.decoded.clipping_masks = {};
                auto image = std::move(decoded.decoded.rgb_linear);
                cv::Mat view(image.height, image.width, CV_32FC3, image.pixels.data());
                record(developer + "_production", view, kSrgbY);
                if (!half && trace_highlight && developer == "adobe") {
                    for (auto& [label, crop] : report["clipped_highlight_trace"]["crops"].items()) {
                        const auto r = crop.at("output_rect_xywh").get<std::array<int, 4>>();
                        require(view.cols == report["stages"]["full_camera_rgb"]["width"] &&
                            view.rows == report["stages"]["full_camera_rgb"]["height"], "production comparison geometry mismatch");
                        crop["adobe_production_linear_srgb"] = label + "_adobe.pfm";
                        highlight_trace::write_crop(output, label + "_adobe.pfm", view(cv::Rect(r[0],r[1],r[2],r[3])));
                    }
                    save();
                }
                // Controlled normalization assays, not a claim to replay arbitrary saved recipes.
                dfee::ZoneMasks zero_masks;
                for (auto& zone : zero_masks.zones) zone = dfee::LuminanceImage(1, 1);
                auto normalized = dfee::FilmRenderer{}.apply_pre_film_normalization(image, zero_masks, {});
                image = std::move(normalized);
                view = cv::Mat(image.height, image.width, CV_32FC3, image.pixels.data());
                record(developer + "_normalization_zero_controls", view, kSrgbY);
                if (developer == "legacy") {
                    image = dfee::apply_raw_baseline_develop(image);
                    view = cv::Mat(image.height, image.width, CV_32FC3, image.pixels.data());
                    record("legacy_baseline", view, kSrgbY);
                }
            }
        }
        report["status"] = "complete";
        save();
    } catch (const std::exception& e) {
        report["status"] = "failed";
        report["error"] = e.what();
        try { save(); } catch (const std::exception& write_error) {
            std::cerr << "exposure_audit:cannot_persist_failure: " << write_error.what() << '\n';
        }
        throw;
    }
}

void self_test() {
    ScalarStats s;
    for (double v : {-1., 0., .5, 1., 2.}) s.add(v);
    require(s.negative == 1 && s.at_one == 1 && s.above_one == 1 && s.at_or_above_one == 2 && s.sum == 2.5,
        "signed/headroom statistics failed");
    bool rejected = false;
    try { s.add(std::numeric_limits<double>::quiet_NaN()); } catch (...) { rejected = true; }
    require(rejected, "nonfinite value accepted");
    rejected = false;
    try { region_rect({0, 0, 1.1, 1}, 8, 8); } catch (...) { rejected = true; }
    require(rejected && region_rect({.99, .99, 1, 1}, 8, 8).area() == 1, "region checks failed");
    dfee::Image image(2, 1, 3);
    for (int c = 0; c < 3; ++c) { image.at(0, 0, c) = .2F; image.at(1, 0, c) = 2; }
    dfee::ZoneMasks zero_masks;
    for (auto& zone : zero_masks.zones) zone = dfee::LuminanceImage(1, 1);
    const auto normalized = dfee::FilmRenderer{}.apply_pre_film_normalization(image, zero_masks, {});
    require(std::abs(normalized.at(0, 0, 0) - .2F) < 1e-5 && normalized.at(1, 0, 0) <= 1,
        "normalization assay did not preserve mids or demonstrate its highlight clamp");
    dfee::dcp::RawInput authored;
    authored.camera = cv::Mat::zeros(1, 1, CV_32FC3);
    authored.neutral = {.5, 1, .6};
    dfee::dcp::Profile profile;
    profile.name = "authored diagnostic, not measured chemistry";
    profile.illuminant1 = 21;
    profile.color1 = {1,0,0,0,1,0,0,0,1};
    profile.has_forward1 = true;
    profile.forward1 = {.7977,.1352,.0313,.2880,.7119,.0001,0,0,.8249};
    const auto linear = dfee::dcp::develop_scene_linear(authored, profile);
    const auto white = Json::parse(linear.context_json).at("camera_white_applied").get<std::array<double,3>>();
    const auto ramps = highlight_trace::synthetic(authored, profile, white, linear.camera_to_working);
    require(ramps.at("samples").size() == 52, "missing clipping-ramp samples");
    std::cout << "exposure audit scalar/domain/region/normalization self-tests passed\n";
    std::cout << "highlight trace authored clipping/neutral/matrix/tone-independence tests passed\n";
}
} // namespace

int main(int argc, char** argv) {
    cv::setNumThreads(1);
    try {
        if (argc == 2 && std::string(argv[1]) == "--self-test") self_test();
        else if (argc >= 5 && argc <= 7) {
            bool dump = false, trace = false;
            for (int i = 5; i < argc; ++i) {
                const std::string flag(argv[i]);
                if (flag == "--dump-evidence" && !dump) dump = true;
                else if (flag == "--trace-clipped-highlight" && !trace) trace = true;
                else throw std::invalid_argument("unknown or duplicate audit flag: " + flag);
            }
            run(fs::absolute(argv[1]), fs::absolute(argv[2]), fs::absolute(argv[3]), fs::absolute(argv[4]), dump, trace);
        } else throw std::invalid_argument("usage: dfee_exposure_audit ROOT RAW REGIONS_JSON NEW_OUTPUT [--dump-evidence] [--trace-clipped-highlight] | --self-test");
        return 0;
    } catch (const std::exception& e) { std::cerr << "exposure_audit:failed: " << e.what() << '\n'; return 1; }
}
