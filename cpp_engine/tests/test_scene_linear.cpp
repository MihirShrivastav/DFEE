#include "dfee/dcp_developer.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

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

void test_explicit_inverse_camera_route() {
    using dfee::dcp::SceneColorRoute;
    dfee::dcp::RawInput raw;
    raw.neutral = {.3457/.3585, 1., (1.-.3457-.3585)/.3585};
    raw.camera = cv::Mat(2, 4, CV_32FC3, cv::Scalar(.08, .16, .12)).clone();
    raw.camera.at<cv::Vec3f>(0,0) = {0,0,0};
    raw.camera.at<cv::Vec3f>(0,1) = {0,1,0};
    raw.camera.at<cv::Vec3f>(0,2) = {4,2,.5};
    const auto original = raw.camera.clone();
    auto profile = identity_profile();
    const auto legacy = dfee::dcp::develop_scene_linear(raw,profile);
    const auto explicit_legacy = dfee::dcp::develop_scene_linear(raw,profile,0,SceneColorRoute::ProfileMatrix);
    require(cv::norm(legacy.rgb,explicit_legacy.rgb,cv::NORM_INF) == 0, "Default route changed");
    const auto corrected = dfee::dcp::develop_scene_linear(raw,profile,0,SceneColorRoute::InverseColorMatrix);
    // Independent XYZ-camera/D50 control: ColorMatrix=I, so PCS->working is P^-1.
    const cv::Matx33d pcs(.7977,.1352,.0313,.2880,.7119,.0001,0,0,.8249);
    const auto expected = pcs.inv();
    for (int i=0;i<9;++i)
        require(std::abs(corrected.camera_to_working[i]-expected.val[i]) < 1e-7,
                "Direct inverse route differs from independent D50 expectation");
    require(corrected.minimum < 0 && corrected.maximum > 1, "Inverse route lost signed/HDR coordinates");
    require(corrected.rgb.at<cv::Vec3f>(0,0) == cv::Vec3f(0,0,0), "Inverse route changed black");
    const auto exposed = dfee::dcp::develop_scene_linear(raw,profile,2,SceneColorRoute::InverseColorMatrix);
    require(cv::norm(exposed.rgb,corrected.rgb*4,cv::NORM_INF) < 1e-6, "Inverse route lost exposure scaling");
    profile.forward1[0] += .1;
    profile.baseline_exposure_offset = 8;
    profile.tone_curve = {{0,.4F},{1,.6F}};
    profile.look.data = {30,2,2};
    const auto unchanged = dfee::dcp::develop_scene_linear(raw,profile,0,SceneColorRoute::InverseColorMatrix);
    require(cv::norm(unchanged.rgb,corrected.rgb,cv::NORM_INF) == 0, "Inverse route consumed forward/look/tone controls");
    require(cv::norm(raw.camera,original,cv::NORM_INF) == 0, "Camera stage mutated input");
    const auto context = nlohmann::json::parse(corrected.context_json);
    require(context.at("uses_forward_matrix") == false && context["profile"]["has_forward1"] == true,
            "Applied route or original profile provenance was misreported");
    require(context["camera_color"]["requested"] == "inverse-color-matrix"
        && context["camera_color"]["application"] == "direct_camera_to_working_before_analysis",
        "Missing explicit camera selection/order");
    bool failed = false;
    try { (void)dfee::dcp::develop_scene_linear(raw,profile,0,static_cast<SceneColorRoute>(999)); }
    catch (const std::invalid_argument&) { failed = true; }
    require(failed, "Unknown camera route silently accepted");
}

void check_context(const dfee::dcp::SceneLinearRaw& output) {
    const auto context = nlohmann::json::parse(output.context_json);
    require(context.at("schema_version") == 1 && context.at("kind") == "research_raw_context_v1", "Versioned RAW context");
    require(context.at("camera_to_working_matrix").get<dfee::dcp::Mat3>() == output.camera_to_working, "Exact applied matrix retained");
    require(context.at("matrix_condition_number_2").get<double>() >= 1, "Measured matrix conditioning");
    require(context.at("inverse_matrix_residual_max").get<double>() < 1e-10, "Applied inverse residual");
    require(context.at("decoded_camera_inverse_max_abs_error").get<double>() < 1e-5, "Decoded camera round trip");
    require(context.at("sensor_headroom_known") == false && context.at("white_is_measured_spd") == false, "No invented spectral evidence");
}

void test_context_and_profile_provenance() {
    dfee::dcp::RawInput raw;
    raw.neutral = {0.9642, 1, 0.8249};
    raw.make = "Synthetic";
    raw.model = "context-test";
    raw.camera = cv::Mat(2, 3, CV_32FC3, cv::Scalar(.08, .16, .12)).clone();
    auto profile = identity_profile();
    for (float exposure : {-16.0F, 0.0F, 16.0F}) {
        const auto output = dfee::dcp::develop_scene_linear(raw, profile, exposure);
        check_context(output);
        const auto context = nlohmann::json::parse(output.context_json);
        require(context.at("selected_camera_neutral").get<std::array<double, 3>>() == raw.neutral, "Selected neutral retained");
        require(context.at("explicit_exposure_gain") == std::exp2(exposure), "Explicit gain retained");
    }
    const auto before = nlohmann::json::parse(dfee::dcp::develop_scene_linear(raw, profile).context_json);
    profile.forward1[0] += .01;
    const auto after = nlohmann::json::parse(dfee::dcp::develop_scene_linear(raw, profile).context_json);
    require(before.at("profile") != after.at("profile"), "Numeric profile provenance changes even when label does not");
    profile.has_forward1 = false;
    const auto fallback = dfee::dcp::develop_scene_linear(raw, profile);
    check_context(fallback);
    require(nlohmann::json::parse(fallback.context_json).at("uses_forward_matrix") == false, "Record color-matrix fallback");
    for (const auto* invalid : {"[1]", "{broken", "{\"schema_version\":999}"}) {
        raw.decode_context_json = invalid;
        bool rejected = false;
        try { (void)dfee::dcp::develop_scene_linear(raw, profile); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Reject malformed/unsupported decode context");
    }
    // A minimal valid DCP lets us check fingerprints of the exact parsed bytes.
    const auto path = std::filesystem::temp_directory_path() / "dfee-context-profile-test.dcp";
    require(!std::filesystem::exists(path), "Test profile destination must not exist");
    std::vector<unsigned char> bytes(62);
    const auto put = [&](std::size_t at, unsigned value, int count) {
        for (int i = 0; i < count; ++i) bytes[at + i] = static_cast<unsigned char>(value >> (8 * i));
    };
    bytes[0] = bytes[1] = 'I';
    put(2, 42, 2); put(4, 8, 4); put(8, 1, 2);
    put(10, 50721, 2); put(12, 11, 2); put(14, 9, 4); put(18, 26, 4);
    for (int i = 0; i < 9; ++i) {
        const float value = i % 4 == 0 ? 1.0F : 0.0F;
        std::memcpy(bytes.data() + 26 + 4 * i, &value, sizeof(value));
    }
    {
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    const auto parsed = dfee::dcp::load_dcp(path);
    std::filesystem::remove(path);
    require(parsed && parsed->source_bytes == bytes.size() && parsed->source_fnv1a64.size() == 16, "Fingerprint includes exact DCP bytes");
    require(parsed->source_file == std::filesystem::absolute(path).string(), "Profile path provenance");
}

void test_offline_highlight_decode_isolation() {
    constexpr int size = 64;
    std::vector<std::uint16_t> codes(size * size);
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        const int c = y % 2 ? (x % 2 ? 2 : 1) : (x % 2 ? 1 : 0);
        codes[y * size + x] = c == 1 ? 205 : 4054;
    }
    const auto unchanged = codes;
    std::string error;
    using namespace dfee::dcp;
    auto before = decode_bayer_reference(codes,size,size,4095,0,RawReferenceMode::Existing,error);
    require(before.has_value(),error.c_str());
    auto control = decode_bayer_highlight_reference(codes,size,size,4095,0,{{.5,1,.6},false},error);
    require(control.has_value(),error.c_str());
    auto rebuild = decode_bayer_highlight_reference(codes,size,size,4095,0,{{.5,1,.6},true},error);
    require(rebuild.has_value(),error.c_str());
    const cv::Rect interior(12,12,40,40);
    const auto a = cv::mean(control->camera(interior)), b = cv::mean(rebuild->camera(interior));
    require(std::abs(a[2]-4054./4095) < .001, "Control must preserve known unclipped blue");
    // Keep the discovered limitation visible; this is not approval of the estimator.
    require(b[2]-a[2] > .19, "Pinned LibRaw near-ceiling counterexample unexpectedly changed");
    auto after = decode_bayer_reference(codes,size,size,4095,0,RawReferenceMode::Existing,error);
    require(after.has_value(),error.c_str());
    require(cv::norm(before->camera,after->camera,cv::NORM_INF) == 0
        && before->decode_context_json == after->decode_context_json, "Offline mode leaked into default decode");
    require(codes == unchanged, "Authored source codes changed");
    for (const auto white : {std::array<double,3>{0,1,.6}, {NAN,1,.6}, {.5,.9,.6}, {.5,1,2}})
        require(!decode_bayer_highlight_reference(codes,size,size,4095,0,{white,true},error),
            "Malformed highlight white accepted");
}
}

void test_xy_to_temperature_tint_reference_points() {
    const auto d65 = dfee::dcp::xy_to_temperature_tint(0.3127, 0.3290);
    require(std::fabs(d65.temperature_k - 6504.0) < 50.0, "D65 temperature ~6504 K");
    // The daylight locus lies above the Planckian locus: DNG/Lightroom report daylight
    // at about tint +10 (Lightroom's Daylight preset is 5500 K / +10).
    require(std::fabs(d65.tint - 10.0) < 2.0, "D65 tint ~+10 (daylight locus, DNG convention)");
    const auto a = dfee::dcp::xy_to_temperature_tint(0.4476, 0.4074);
    require(std::fabs(a.temperature_k - 2856.0) < 40.0, "Illuminant A temperature ~2856 K");
    require(std::fabs(a.tint) < 3.0, "Illuminant A tint ~0");
    const auto d50 = dfee::dcp::xy_to_temperature_tint(0.3457, 0.3585);
    require(std::fabs(d50.temperature_k - 5003.0) < 50.0, "D50 temperature ~5003 K");
    std::cout << "test_xy_to_temperature_tint_reference_points passed\n";
}

void test_xy_to_temperature_tint_rejects_garbage() {
    const auto bad = dfee::dcp::xy_to_temperature_tint(std::numeric_limits<double>::quiet_NaN(), 0.33);
    require(bad.temperature_k == 0.0 && bad.tint == 0.0, "non-finite xy gives {0,0}");
    std::cout << "test_xy_to_temperature_tint_rejects_garbage passed\n";
}

int main(int argc, char** argv) {
    try {
        if (argc != 1 && argc != 3) throw std::invalid_argument("Usage: dfee_scene_linear_tests [--raw input.raw]");
        test_xy_to_temperature_tint_reference_points();
        test_xy_to_temperature_tint_rejects_garbage();
        test_linearity_headroom_and_look_independence();
        test_signed_gamut_and_validation();
        test_explicit_inverse_camera_route();
        test_context_and_profile_provenance();
        test_offline_highlight_decode_isolation();
        if (argc == 3) {
            if (std::string(argv[1]) != "--raw") throw std::invalid_argument("Expected --raw");
            std::string error;
            const auto base = dfee::dcp::develop_scene_linear_file(argv[2], true, 0, error);
            require(base.has_value(), error.c_str());
            check_context(*base);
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
