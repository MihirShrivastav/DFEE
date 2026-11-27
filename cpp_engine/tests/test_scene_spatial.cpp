#include "dfee/scene_spatial.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
void check(bool v, const char* why) { if (!v) throw std::runtime_error(why); }
template<class F> void reject(F f) {
    bool caught = false;
    try { f(); } catch (const std::invalid_argument&) { caught = true; }
    check(caught, "Invalid spatial input accepted");
}
}

int main() {
    try {
        using namespace dfee;
        SceneSpatialControls p;
        p.frame_mm = {36, 36}; p.bloom_fraction = .1; p.halation_gain = .04;
        p.bloom_sigma_mm = p.halation_sigma_mm = .5;
        cv::Mat impulse(256, 256, CV_32FC3, cv::Scalar(0, 0, 0));
        impulse.at<cv::Vec3f>(128, 128) = {4, 2, 1};
        const auto original = impulse.clone();
        const auto a = scene_spatial_pixels(impulse, p);
        check(cv::norm(original, impulse, cv::NORM_INF) == 0, "Source mutated");
        check(cv::norm(scene_spatial_pixels(impulse * 2, p).rgb, a.rgb * 2, cv::NORM_INF) < 2e-6,
            "Exposure scaling failed");
        const auto second = impulse * .5;
        check(cv::norm(scene_spatial_pixels(impulse + second, p).rgb,
            a.rgb + scene_spatial_pixels(second, p).rgb, cv::NORM_INF) < 2e-6, "Superposition failed");
        check(cv::norm(scene_spatial_pixels(cv::Mat::zeros(256, 256, CV_32FC3), p).rgb, cv::NORM_INF) == 0,
            "Black changed");
        SceneSpatialControls off;
        check(cv::norm(scene_spatial_pixels(impulse, off).rgb, impulse, cv::NORM_INF) == 0, "Off changed pixels");
        const auto uniform = cv::Mat(256, 256, CV_32FC3, cv::Scalar(1, 1, 1));
        auto bloom = p; bloom.halation_gain = 0;
        check(cv::norm(scene_spatial_pixels(uniform, bloom).rgb(cv::Rect(64, 64, 128, 128)),
            uniform(cv::Rect(64, 64, 128, 128)), cv::NORM_INF) < 2e-6, "Interior uniform bloom halo");
        const auto report = nlohmann::json::parse(a.report_json);
        check(report.at("source_peak_xy") == nlohmann::json::array({128,128})
            && report.at("returned_Y_at_source_peak").get<double>() > 0,
            "Brightest source must receive nonzero transported return");
        const auto color = report.at("return_color_unit_Y").get<std::array<double, 3>>();
        for (int c = 0; c < 3; ++c) {
            const auto sum = cv::sum(a.rgb)[c];
            check(std::abs(sum - (original.at<cv::Vec3f>(128,128)[c]
                + report.at("halation_return_Y_integral").get<double>() * color[c] * 256 * 256 / (36 * 36))) < 3e-5,
                "Interior integrated contribution mismatch");
        }
        cv::Mat large = impulse.clone();
        large.at<cv::Vec3f>(128,129) = {4,2,1};
        check(cv::sum(scene_spatial_pixels(large,p).rgb)[0] > cv::sum(a.rgb)[0], "Source area collapsed");
        auto signed_source = impulse.clone(); signed_source.at<cv::Vec3f>(100,100) = {-1, 2, 4};
        check(scene_spatial_pixels(signed_source,p).rgb.at<cv::Vec3f>(100,100)[0] < 0, "Signed coordinate clipped");
        auto bad = p; bad.bloom_fraction = std::numeric_limits<double>::quiet_NaN();
        reject([&] { (void)scene_spatial_pixels(impulse,bad); });
        bad = p; bad.halation_sigma_mm = .001;
        reject([&] { (void)scene_spatial_pixels(impulse,bad); });
        bad = p; bad.return_color = {0,0,0};
        reject([&] { (void)scene_spatial_pixels(impulse,bad); });
        signed_source.at<cv::Vec3f>(0,0)[0] = std::numeric_limits<float>::infinity();
        reject([&] { (void)scene_spatial_pixels(signed_source,p); });
        nlohmann::json samples = nlohmann::json::array();
        for (int x = 110; x <= 146; ++x) samples.push_back(a.rgb.at<cv::Vec3f>(128,x)[0]);
        std::cout << nlohmann::json{{"passed",true}, {"impulse_red_row",samples}, {"transport",report}}.dump() << '\n';
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
