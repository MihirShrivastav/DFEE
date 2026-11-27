#include "dfee/scene_spatial.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>
#include <opencv2/imgproc.hpp>
#include <stdexcept>

namespace dfee {
namespace {
using Json = nlohmann::json;
constexpr std::array<double, 3> weights{.2880, .7119, .0001};

void bound(double v, double lo, double hi) {
    if (!std::isfinite(v) || v < lo || v > hi) throw std::invalid_argument("Invalid spatial control");
}

cv::Mat kernel(double sigma) {
    if (!std::isfinite(sigma) || sigma < 1.25 || sigma > 4096)
        throw std::invalid_argument("Scattering under-resolved or exceeds kernel resource bound");
    const int radius = int(std::ceil(6 * sigma));
    cv::Mat k(1, 2 * radius + 1, CV_64F);
    double total = 0;
    for (int i = -radius; i <= radius; ++i) {
        const double v = .5 * (std::erf((i + .5) / (sigma * std::sqrt(2.)))
            - std::erf((i - .5) / (sigma * std::sqrt(2.))));
        k.at<double>(0, i + radius) = v;
        total += v;
    }
    return k / total;
}

cv::Mat scatter(const cv::Mat& source, double mm, const std::array<double, 2>& frame) {
    cv::Mat result;
    cv::sepFilter2D(source, result, -1, kernel(mm * source.cols / frame[0]),
        kernel(mm * source.rows / frame[1]), {-1, -1}, 0, cv::BORDER_CONSTANT);
    return result;
}

Json sums(const cv::Mat& image, double area) {
    const auto s = cv::sum(image);
    return Json::array({s[0] * area, s[1] * area, s[2] * area});
}
}

void SceneSpatialControls::validate() const {
    bound(bloom_fraction, 0, 1); bound(halation_gain, 0, 1);
    bound(bloom_sigma_mm, .000001, 10); bound(halation_sigma_mm, .000001, 10);
    for (double v : frame_mm) bound(v, .000001, 1000);
    for (double v : return_color) bound(v, 0, 100);
    if (weights[0] * return_color[0] + weights[1] * return_color[1] + weights[2] * return_color[2] <= 0)
        throw std::invalid_argument("Return color must have positive luminance");
}

SceneSpatialPixels scene_spatial_pixels(const cv::Mat& source, const SceneSpatialControls& p, double ev) {
    p.validate(); bound(ev, -16, 16);
    if (source.empty() || source.type() != CV_32FC3 || source.dims != 2)
        throw std::invalid_argument("Spatial stage requires full-frame float RGB");
    for (int y = 0; y < source.rows; ++y) for (int x = 0; x < source.cols * 3; ++x)
        if (!std::isfinite(source.ptr<float>(y)[x])) throw std::invalid_argument("Nonfinite spatial source");
    const double area = p.frame_mm[0] * p.frame_mm[1] / source.total();
    SceneSpatialPixels result;
    source.convertTo(result.rgb, CV_32FC3, std::exp2(ev));
    if (!cv::checkRange(result.rgb, true, nullptr, -std::numeric_limits<double>::max(),
            std::numeric_limits<double>::max())) throw std::invalid_argument("Spatial exposure overflow");
    const auto incident = sums(result.rgb, area);
    Json bloom_escape = Json::array({0., 0., 0.});
    if (p.bloom_fraction != 0) {
        const auto blurred = scatter(result.rgb, p.bloom_sigma_mm, p.frame_mm);
        const auto spread = sums(blurred, area);
        for (int c = 0; c < 3; ++c)
            bloom_escape[c] = p.bloom_fraction * (incident[c].get<double>() - spread[c].get<double>());
        result.rgb = (1 - p.bloom_fraction) * result.rgb + p.bloom_fraction * blurred;
    }
    double source_sum = 0, returned_sum = 0;
    double peak_source_y = -1, returned_at_peak = 0;
    std::array<int, 2> peak_xy{};
    std::uint64_t excluded = 0;
    const double color_y = weights[0] * p.return_color[0] + weights[1] * p.return_color[1]
        + weights[2] * p.return_color[2];
    std::array<double, 3> color{};
    for (int c = 0; c < 3; ++c) color[c] = p.return_color[c] / color_y;
    if (p.halation_gain != 0) {
        cv::Mat luminance(source.rows, source.cols, CV_32F);
        for (int y = 0; y < source.rows; ++y) for (int x = 0; x < source.cols; ++x) {
            const auto pixel = result.rgb.at<cv::Vec3f>(y, x);
            const double Y = weights[0] * pixel[0] + weights[1] * pixel[1] + weights[2] * pixel[2];
            excluded += Y <= 0;
            luminance.at<float>(y, x) = float(std::max(0., Y));
            const double source_y = std::max(0., Y);
            if (source_y > peak_source_y) { peak_source_y = source_y; peak_xy = {x, y}; }
        }
        source_sum = cv::sum(luminance)[0] * area;
        const auto returned = scatter(luminance, p.halation_sigma_mm, p.frame_mm);
        returned_sum = cv::sum(returned)[0] * area * p.halation_gain;
        returned_at_peak = returned.at<float>(peak_xy[1], peak_xy[0]) * p.halation_gain;
        for (int y = 0; y < source.rows; ++y) for (int x = 0; x < source.cols; ++x) {
            auto& pixel = result.rgb.at<cv::Vec3f>(y, x);
            for (int c = 0; c < 3; ++c)
                pixel[c] = float(pixel[c] + returned.at<float>(y, x) * p.halation_gain * color[c]);
        }
    }
    if (!cv::checkRange(result.rgb, true, nullptr, -std::numeric_limits<double>::max(),
            std::numeric_limits<double>::max())) throw std::invalid_argument("Nonfinite spatial output");
    result.report_json = Json{{"schema", "dfee.scene-spatial.v1"}, {"authored_not_calibrated", true},
        {"controls", {{"bloom_fraction", p.bloom_fraction}, {"bloom_sigma_mm", p.bloom_sigma_mm},
            {"halation_gain", p.halation_gain}, {"halation_sigma_mm", p.halation_sigma_mm},
            {"return_color", p.return_color}, {"frame_mm", p.frame_mm}}},
        {"exposure_ev_applied_before_spatial", ev}, {"character_ev_required", 0},
        {"full_wh", {source.cols, source.rows}}, {"return_color_unit_Y", color},
        {"incident_signed_coordinate_integrals", incident}, {"output_signed_coordinate_integrals", sums(result.rgb, area)},
        {"bloom_signed_coordinate_escape", bloom_escape}, {"halation_scalar_source_integral", source_sum},
        {"halation_return_Y_integral", returned_sum},
        {"source_peak_xy", peak_source_y >= 0 ? Json(peak_xy) : Json(nullptr)},
        {"source_peak_Y", peak_source_y >= 0 ? Json(peak_source_y) : Json(nullptr)},
        {"returned_Y_at_source_peak", peak_source_y >= 0 ? Json(returned_at_peak) : Json(nullptr)},
        {"halation_scalar_escape_integral", p.halation_gain * source_sum - returned_sum},
        {"nonpositive_Y_excluded", excluded}, {"photon_energy_ledger", false},
        {"source_spectral_selectivity", "not_modeled_equal_Y_equal_return"},
        {"boundary", "zero_exterior_finite_aperture"}, {"sampling", "full_frame_before_AREA_or_ROI"},
        {"identity", p.identity()}, {"clipping_applied", false}}.dump();
    return result;
}

std::optional<SceneInput> apply_scene_spatial(const SceneInput& source,
    const SceneSpatialControls& controls, double ev) {
    controls.validate(); bound(ev, -16, 16);
    if (controls.identity()) return std::nullopt;
    if (!source.spatial_context_.empty()) throw std::invalid_argument("Spatial stage already applied");
    const cv::Mat pixels(source.height(), source.width(), CV_32FC3,
        const_cast<float*>(source.row(0).data()), source.row_stride_bytes());
    auto result = scene_spatial_pixels(pixels, controls, ev);
    const auto context = Json::parse(source.technical_context_);
    dcp::SceneLinearRaw transport;
    transport.rgb = std::move(result.rgb);
    transport.camera_to_working = context.at("camera_to_working_matrix").get<dcp::Mat3>();
    transport.exposure_ev = source.scene_exposure_ev();
    transport.context_json = source.technical_context_;
    auto descriptor = source.descriptor();
    const auto controls_json = Json::parse(result.report_json).at("controls").dump();
    descriptor.pixel_revision += ":scene-spatial.v1:ev=" + Json(ev).dump() + ":" + controls_json;
    auto scene = make_scene_input(std::move(transport), std::move(descriptor));
    auto report = Json::parse(result.report_json);
    report["parent_pixel_revision"] = source.descriptor().pixel_revision;
    report["parent_instance_id"] = source.instance_id();
    scene.spatial_context_ = report.dump();
    return scene;
}
} // namespace dfee
