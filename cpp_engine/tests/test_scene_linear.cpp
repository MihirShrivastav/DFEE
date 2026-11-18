#include "dfee/dcp_developer.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

dfee::dcp::Profile identity_profile() {
    dfee::dcp::Profile profile;
    profile.illuminant1 = 23; // D50
    profile.color1 = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    profile.forward1 = {0.7977, 0.1352, 0.0313, 0.2880, 0.7119, 0.0001, 0, 0, 0.8249};
    profile.has_forward1 = true;
    return profile;
}

void test_linearity_headroom_and_look_independence() {
    dfee::dcp::RawInput raw;
    raw.neutral = {0.9642, 1.0, 0.8249};
    raw.camera = cv::Mat(2, 4, CV_32FC3, cv::Scalar(0.08, 0.16, 0.12)).clone();
    raw.camera.at<cv::Vec3f>(0, 0) = {0.0F, 0.0F, 0.0F};
    raw.camera.at<cv::Vec3f>(0, 1) = {0.95F, 0.80F, 0.60F};
    auto profile = identity_profile();
    const auto base = dfee::dcp::develop_scene_linear(raw, profile);
    const auto exposed = dfee::dcp::develop_scene_linear(raw, profile, 2.0F);
    auto scaled = raw;
    scaled.camera = raw.camera.clone();
    scaled.camera *= 4.0F;
    const auto doubled_input = dfee::dcp::develop_scene_linear(scaled, profile);
    require(cv::norm(exposed.rgb, doubled_input.rgb, cv::NORM_INF) < 1e-6, "Exposure must be a linear gain");
    require(cv::norm(exposed.rgb, base.rgb * 4.0F, cv::NORM_INF) < 1e-6, "No hidden tone curve");
    require(exposed.maximum > 1.0F && exposed.above_one_channels > 0, "Highlight headroom must survive");
    require(exposed.rgb.at<cv::Vec3f>(0, 0) == cv::Vec3f(0, 0, 0), "Black must remain zero");

    raw.baseline_exposure = 3.0F;
    profile.baseline_exposure_offset = 2.0F;
    profile.tone_curve = {{0.0F, 0.4F}, {1.0F, 0.6F}};
    profile.look.hue = 1; profile.look.sat = 2; profile.look.val = 1;
    profile.look.data = {30, 0, 0, 30, 0, 0};
    profile.hue_sat1 = profile.look;
    const auto unchanged = dfee::dcp::develop_scene_linear(raw, profile);
    require(cv::norm(base.rgb, unchanged.rgb, cv::NORM_INF) == 0, "Technical output must ignore display look and exposure compensation");
    require(dfee::dcp::develop_scene_linear(raw, profile, -16).maximum > 0, "Low exposures must remain valid");
}

void test_signed_gamut_and_validation() {
    dfee::dcp::RawInput raw;
    raw.neutral = {1, 1, 1};
    raw.camera = cv::Mat(1, 1, CV_32FC3, cv::Scalar(0, 1, 0)).clone();
    auto profile = identity_profile();
    profile.forward1 = {1.4, -0.5, 0.0642, 0, 1, 0, 0, 0, 0.8249};
    const auto signed_output = dfee::dcp::develop_scene_linear(raw, profile);
    require(signed_output.minimum < 0 && signed_output.negative_channels > 0, "Signed working coordinates must not be clipped");
    const auto rejected = [&](auto action) {
        try { action(); } catch (const std::invalid_argument&) { return true; }
        return false;
    };
    raw.camera.at<cv::Vec3f>(0, 0)[0] = std::numeric_limits<float>::quiet_NaN();
    require(rejected([&] { (void)dfee::dcp::develop_scene_linear(raw, profile); }), "Reject NaN pixels");
    raw.camera.setTo(cv::Scalar(0.2, 0.2, 0.2));
    raw.neutral[0] = 0;
    require(rejected([&] { (void)dfee::dcp::develop_scene_linear(raw, profile); }), "Reject missing white balance");
    raw.neutral[0] = 1;
    raw.white_balance_fallback = true;
    require(rejected([&] { (void)dfee::dcp::develop_scene_linear(raw, profile); }), "Do not invent as-shot white balance");
    raw.white_balance_fallback = false;
    profile.color1 = {};
    require(rejected([&] { (void)dfee::dcp::develop_scene_linear(raw, profile); }), "Reject singular profiles");
    std::string error;
    require(!dfee::dcp::develop_scene_linear_file("missing-input.nef", true, 0, error) && !error.empty(), "File failures need diagnostics");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 1 && argc != 3) throw std::invalid_argument("Usage: dfee_scene_linear_tests [--raw input.raw]");
        test_linearity_headroom_and_look_independence();
        test_signed_gamut_and_validation();
        if (argc == 3) {
            if (std::string(argv[1]) != "--raw") throw std::invalid_argument("Expected --raw");
            std::string error;
            const auto base = dfee::dcp::develop_scene_linear_file(argv[2], true, 0, error);
            require(base.has_value(), error.c_str());
            const auto exposed = dfee::dcp::develop_scene_linear_file(argv[2], true, 1, error);
            require(exposed.has_value(), error.c_str());
            const double difference = cv::norm(exposed->rgb, base->rgb * 2.0F, cv::NORM_INF);
            std::cout << "Real RAW +1 EV maximum channel error: " << difference << '\n';
            require(difference < 1e-6, "Real RAW exposure scaling must match explicit gain");
        }
        std::cout << "Scene-linear RAW tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Scene-linear RAW failure: " << error.what() << '\n';
        return 1;
    }
}
