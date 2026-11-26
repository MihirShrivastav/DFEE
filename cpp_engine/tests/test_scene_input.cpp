#include "dfee/scene_input.hpp"
#include "dfee/scene_analysis.hpp"
#include "dfee/film_character.hpp"
#include "dfee/color_spaces.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <numeric>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <type_traits>

namespace {
using Json = nlohmann::json;
void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
template<class Action> void rejected(Action action) {
    bool failed = false;
    try { action(); } catch (const std::invalid_argument&) { failed = true; }
    require(failed, "Malformed input was accepted");
}
dfee::SceneInputDescriptor descriptor() {
    dfee::SceneInputDescriptor value;
    value.source_identity = "authored:scene-contract-fixture.v1";
    value.producer_version = "authored-tests.v1";
    value.pixel_revision = "authored:base.v1";
    value.demosaic_id = "authored_rgb_control";
    value.demosaic_version = "1";
    return value;
}
dfee::dcp::Profile profile() {
    dfee::dcp::Profile value;
    value.name = "authored-identity";
    value.illuminant1 = 23;
    value.color1 = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    value.forward1 = {.7977, .1352, .0313, .2880, .7119, .0001, 0, 0, .8249};
    value.has_forward1 = true;
    return value;
}
Json capture() {
    return {{"schema", "dfee.raw-float-cfa.v1"}, {"width", 96}, {"height", 96},
        {"raw_margins", {0, 0}}, {"raw_extent", {96, 96}}, {"output_flip", 0},
        {"cropbox", {0, 0, 96, 96}}, {"cfa_tile_rgb", {{0, 1}, {1, 2}}},
        {"source_wb_applied", false}, {"ceiling_is_verified_sensor_saturation", false},
        {"integer_demosaic_skipped", true}, {"normalization_denominator", 3840},
        {"corrected_channel_maxima", {3839, 3839, 3839}},
        {"at_observed_maximum_sites", {100, 200, 100}}, {"at_processing_ceiling_sites", {0, 0, 0}}};
}
dfee::dcp::SceneLinearRaw scene(float ev = 0) {
    dfee::dcp::RawInput raw;
    raw.neutral = {.9642, 1, .8249};
    raw.make = "Authored";
    raw.model = "contract-control";
    raw.camera = cv::Mat(96, 96, CV_32FC3, cv::Scalar(.1, .2, .3));
    raw.decode_context_json = Json{{"schema_version", 1},
        {"source", "shared_decoder_float_cfa_external_demosaic"},
        {"actual_output_bits", 32}, {"source_wb_already_applied", false},
        {"libraw_version", "authored"}, {"settings", Json::object()}, {"float_reference", capture()}}.dump();
    return dfee::dcp::develop_scene_linear(raw, profile(), ev);
}
void change_context(dfee::dcp::SceneLinearRaw& value, const std::function<void(Json&)>& edit) {
    auto context = Json::parse(value.context_json);
    edit(context);
    value.context_json = context.dump();
}

void test_ownership_signed_pixels_and_statistics() {
    static_assert(!std::is_copy_constructible_v<dfee::SceneInput>);
    static_assert(std::is_same_v<decltype(std::declval<const dfee::SceneInput>().row(0)), std::span<const float>>);
    auto value = scene();
    value.rgb.setTo(cv::Scalar(0, 0, 0));
    value.rgb.at<cv::Vec3f>(0, 0) = {-2, -1, 0};
    value.rgb.at<cv::Vec3f>(0, 1) = {2, 3, 4};
    value.rgb.at<cv::Vec3f>(0, 2) = {-1, 1, 0};
    const auto* address = value.rgb.ptr<float>();
    auto input = dfee::make_scene_input(std::move(value), descriptor());
    require(value.rgb.empty() && input.row(0).data() == address, "Input must transfer without copying pixels");
    const auto& s = input.statistics();
    require(s.pixels == 9216 && s.negative_channels == 3 && s.above_one_channels == 3, "RGB counts");
    require(s.negative_y == 1 && s.positive_y == 2 && s.zero_y == 9213, "Signed Y counts");
    require(std::abs(s.minimum_y - (-2 * .288 - .7119)) < 1e-12, "Independent signed Y expectation");
    require(s.minimum == -2 && s.maximum == 4 && input.row(0)[0] == -2, "Signs/headroom retained");
    const auto report = Json::parse(input.report_json());
    require(report["schema"] == "dfee.scene-input.v1" && report["scale"]["units"] == "decoder_relative", "Contract ID/units");
    require(report["film_illumination"] == "unknown" && report["user_wb"] == "identity", "No inferred illumination/WB");
    require(report["optional_analysis_attached"] == false && report["film_rendering_applied"] == false, "No hidden work");
    const auto summary = input.exposure_summary();
    require(summary.status == "available" && summary.positive_samples == 2 && summary.excluded_nonpositive == 9214, "Log validity");
    require(summary.width == 96 && summary.height == 96 && summary.pixel_revision == descriptor().pixel_revision, "Analysis binding");
    require(input.row(0)[0] == -2, "Optional analysis changed source");
    bool bounds = false;
    try { (void)input.row(96); } catch (const std::out_of_range&) { bounds = true; }
    require(bounds, "Row bounds");
}

void test_zero_negative_and_legacy_y() {
    for (float v : {0.0F, -1.0F}) {
        auto value = scene();
        value.rgb.setTo(cv::Scalar(v, v, v));
        const auto input = dfee::make_scene_input(std::move(value), descriptor());
        const auto summary = input.exposure_summary();
        require(summary.status == "no_positive_luminance" && !summary.minimum_ev && !summary.mean_ev
            && !summary.maximum_ev && summary.positive_samples == 0 && summary.excluded_nonpositive == 9216,
            "No finite log exposure for zero/negative Y");
        require(input.row(0)[0] == v, "Nonpositive pixels mutated");
    }
    dfee::Image legacy(1, 1);
    legacy.pixels = {-1, -1, -1};
    require(dfee::compute_working_luminance(legacy, dfee::WorkingRgbSpace::LinearProphotoD50).values[0] == 0,
        "Legacy Y behavior changed");
}

void test_exposure_and_context_invariance() {
    for (float ev : {-16.0F, 0.0F, 2.0F, 16.0F}) {
        auto base = scene(), exposed = scene(ev);
        const auto a = dfee::make_scene_input(std::move(base), descriptor());
        auto d = descriptor();
        d.pixel_revision += ":" + std::to_string(ev);
        const auto b = dfee::make_scene_input(std::move(exposed), d);
        for (int x = 0; x < 3; ++x)
            require(std::abs(b.row(0)[x] - a.row(0)[x] * std::exp2(ev)) <= std::abs(b.row(0)[x]) * 1e-6,
                "Adapter applied extra gain or WB");
        require(std::abs(*b.exposure_summary().mean_ev - *a.exposure_summary().mean_ev - ev) < 1e-6,
            "Exposure summary must retain explicit EV");
        require(b.exposure_summary().scene_exposure_ev == ev, "Scene EV provenance");
    }
    auto raw = scene();
    auto alias = raw.rgb;
    rejected([&] { (void)dfee::make_scene_input(std::move(raw), descriptor()); });
    require(!raw.rgb.empty(), "Failed validation consumed pixels");
    alias.release();
    (void)dfee::make_scene_input(std::move(raw), descriptor());
}

void test_noncontiguous_and_orientation() {
    auto value = scene();
    cv::Mat backing(96, 100, CV_32FC3, cv::Scalar(.2, .3, .4));
    value.rgb = backing(cv::Rect(0, 0, 96, 96));
    backing.release();
    require(!value.rgb.isContinuous(), "Stride fixture");
    const auto input = dfee::make_scene_input(std::move(value), descriptor());
    require(input.row(95)[287] == .4F, "Row stride changed samples");
    const auto strided = dfee::analyze_scene(input, {96, false});
    const auto expected = dfee::analyze_scene_color_sample({.2F, .3F, .4F});
    require(std::abs(*strided.tonal().mean_ev - *expected.exposure_ev) < 1e-6, "Proxy respects padded row stride");
    for (int flip = 0; flip < 8; ++flip) {
        auto oriented = scene();
        const int width = (flip & 4) ? 36 : 96, height = (flip & 4) ? 96 : 36;
        oriented.rgb = cv::Mat(height, width, CV_32FC3, cv::Scalar(0, 0, 0));
        change_context(oriented, [flip](Json& c) {
            c["decode"]["float_reference"]["height"] = 36;
            c["decode"]["float_reference"]["output_flip"] = flip;
        });
        const auto result = dfee::make_scene_input(std::move(oriented), descriptor());
        require(result.width() == width && result.height() == height, "Orientation dimensions");
        const auto analysis = dfee::analyze_scene(result, {48, false});
        require(analysis.grid().proxy_width == width / 2 && analysis.grid().proxy_height == height / 2,
            "Feature registration follows oriented full frame");
    }
    const Json tile = {{1, 0, 1, 1, 2, 1}, {2, 1, 2, 0, 1, 0},
        {1, 0, 1, 1, 2, 1}, {1, 2, 1, 1, 0, 1},
        {0, 1, 0, 2, 1, 2}, {1, 2, 1, 1, 0, 1}};
    for (int dy = 0; dy < 6; ++dy) for (int dx = 0; dx < 6; ++dx) {
        auto xtrans = scene();
        xtrans.rgb = cv::Mat(39, 37, CV_32FC3, cv::Scalar(.2, .3, .4));
        change_context(xtrans, [&](Json& c) {
            auto& f = c["decode"]["float_reference"];
            f["width"] = 37;
            f["height"] = 39;
            auto phase = tile;
            for (int y = 0; y < 6; ++y) for (int x = 0; x < 6; ++x)
                phase[y][x] = tile[(y + dy) % 6][(x + dx) % 6];
            f["cfa_tile_rgb"] = phase;
        });
        const auto result = dfee::make_scene_input(std::move(xtrans), descriptor());
        require(result.statistics().pixels == 37 * 39, "X-Trans partial-tile geometry");
    }
}

void test_highlight_selector_and_applied_provenance() {
    auto capture_json = capture();
    require(dfee::select_scene_highlights_from_capture(capture_json.dump()).policy
        == dfee::SceneHighlightPolicy::ObservedPlateau, "Capture selector before RGB handoff");
    capture_json["width"] = 96.5;
    rejected([&] { (void)dfee::select_scene_highlights_from_capture(capture_json.dump()); });
    rejected([&] { (void)dfee::select_scene_highlights_from_capture("malformed"); });
    dfee::SceneCeilingEvidence evidence{3840, {3839, 3839, 3839}, {1000, 2000, 1000}, {100, 200, 100}};
    auto selection = dfee::select_scene_highlight_policy(evidence);
    require(selection.policy == dfee::SceneHighlightPolicy::ObservedPlateau
        && selection.threshold == static_cast<float>(3839.0 / 3840), "Eligible float32 plateau");
    require(dfee::select_scene_highlight_policy(evidence, dfee::SceneHighlightMode::Nominal).threshold == 1, "Explicit nominal");
    for (int reason = 0; reason < 3; ++reason) {
        auto ineligible = evidence;
        if (reason == 0) ineligible.maxima[1] = 3838;
        if (reason == 1) ineligible.maxima = {3000, 3000, 3000};
        if (reason == 2) ineligible.maximum_sites[0] = 99;
        selection = dfee::select_scene_highlight_policy(ineligible);
        require(selection.policy == dfee::SceneHighlightPolicy::Nominal && selection.threshold == 1
            && !selection.ineligibility_reasons.empty(), "Nominal fallback reason");
        rejected([&] { (void)dfee::select_scene_highlight_policy(ineligible, dfee::SceneHighlightMode::ObservedPlateau); });
    }
    auto malformed = evidence;
    malformed.nominal = 0;
    rejected([&] { (void)dfee::select_scene_highlight_policy(malformed); });
    malformed = evidence;
    malformed.maximum_sites[0] = 1001;
    rejected([&] { (void)dfee::select_scene_highlight_policy(malformed); });
    auto d = descriptor();
    d.reconstruction_applied = true;
    d.reconstruction_version = "authored-worker.v1";
    d.applied_policy = dfee::SceneHighlightPolicy::ObservedPlateau;
    d.applied_threshold = static_cast<float>(3839.0 / 3840);
    auto source = scene();
    const auto result = dfee::make_scene_input(std::move(source), d);
    require(Json::parse(result.report_json())["highlights"]["reconstruction_applied"] == true, "Applied state");
    d.applied_threshold = 1.0F;
    source = scene();
    rejected([&] { (void)dfee::make_scene_input(std::move(source), d); });
}

void test_validation() {
    for (const auto& edit : std::vector<std::function<void(Json&)>>{
        [](Json& c) { c["schema_version"] = 99; },
        [](Json& c) { c["baseline_exposure_applied"] = true; },
        [](Json& c) { c["explicit_exposure_gain"] = 2; },
        [](Json& c) { c["camera_to_working_matrix"][0] = 10; },
        [](Json& c) { c["camera_to_working_matrix"].push_back(0); },
        [](Json& c) { c["white_balance_fallback"] = true; },
        [](Json& c) { c["selected_camera_neutral"][0] = 0; },
        [](Json& c) { c["profile"] = Json::object(); },
        [](Json& c) { c["profile"]["color1"][0] = nullptr; },
        [](Json& c) { c["profile"]["color1"].push_back(0); },
        [](Json& c) { c["decode"]["source"] = "LibRaw_processed_camera_integer"; },
        [](Json& c) { c["decode"]["float_reference"]["width"] = 95; },
        [](Json& c) { c["decode"]["float_reference"]["width"] = 96.5; },
        [](Json& c) { c["decode"]["float_reference"]["raw_margins"] = {1, 0}; },
        [](Json& c) { c["decode"]["float_reference"]["cfa_tile_rgb"] = {{0, 1}, {1, 3}}; },
        [](Json& c) { c["decode"]["float_reference"]["at_processing_ceiling_sites"] = {1, 0, 0}; },
        [](Json& c) { c["decode"]["float_reference"].erase("at_observed_maximum_sites"); }}) {
        auto source = scene();
        change_context(source, edit);
        rejected([&] { (void)dfee::make_scene_input(std::move(source), descriptor()); });
    }
    for (float v : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        auto source = scene();
        source.rgb.at<cv::Vec3f>(0, 0)[0] = v;
        rejected([&] { (void)dfee::make_scene_input(std::move(source), descriptor()); });
    }
    auto source = scene();
    source.exposure_ev = std::numeric_limits<float>::quiet_NaN();
    rejected([&] { (void)dfee::make_scene_input(std::move(source), descriptor()); });
    source = scene();
    source.context_json = "broken json";
    rejected([&] { (void)dfee::make_scene_input(std::move(source), descriptor()); });
    source = scene();
    auto d = descriptor();
    d.source_identity.clear();
    rejected([&] { (void)dfee::make_scene_input(std::move(source), d); });
}

void test_shared_float_decoder_handoff() {
    for (unsigned code : {0u, 4094u, 8190u}) {
        std::vector<std::uint16_t> codes(96 * 96, static_cast<std::uint16_t>(code));
        dfee::dcp::FloatMosaicReference settings;
        settings.process = [](const cv::Mat& cfa, const std::string&) {
            cv::Mat rgb;
            cv::merge(std::vector<cv::Mat>{cfa, cfa, cfa}, rgb);
            return rgb;
        };
        std::string error;
        auto decoded = dfee::dcp::decode_bayer_float_reference(codes, 96, 96, 4095, 0, settings, error);
        require(decoded.has_value(), error.c_str());
        // Authored fixture uses the real decoder/characterizer, not a real camera calibration.
        decoded->make = "Authored";
        decoded->model = "float-control";
        auto output = dfee::dcp::develop_scene_linear(*decoded, profile());
        const auto input = dfee::make_scene_input(std::move(output), descriptor());
        const auto report = Json::parse(input.report_json());
        require(report["technical_context"]["decode"]["float_reference"]["at_observed_maximum_sites"]
            == Json{2304, 4608, 2304}, "Observed maxima counts from shared capture");
        if (code == 0) require(input.statistics().zero_y == 9216, "Exact decoder black");
        if (code == 4094) require(input.highlight_selection().policy == dfee::SceneHighlightPolicy::ObservedPlateau,
            "Near-ceiling path");
        if (code == 8190) require(input.statistics().above_one_channels > 0
            && input.highlight_selection().policy == dfee::SceneHighlightPolicy::Nominal, "Above-one fallback");
    }
}
void test_rich_analysis_binding_and_local_features() {
    auto source = scene();
    source.rgb.setTo(cv::Scalar(.18, .18, .18));
    source.rgb.at<cv::Vec3f>(0, 0) = {-1, -1, -1};
    source.rgb.at<cv::Vec3f>(0, 1) = {0, 0, 0};
    source.rgb.at<cv::Vec3f>(0, 2) = {2, 2, 2};
    auto input = dfee::make_scene_input(std::move(source), descriptor());
    const auto before = std::vector<float>(input.row(0).begin(), input.row(0).end());
    const auto features = dfee::analyze_scene(input, {96, true});
    const auto report = Json::parse(features.report_json());
    require(report["schema"] == "dfee.film-analysis-input.v1", "Rich schema");
    require(report["geometry"]["proxy"] == Json{96, 96}, "Exact proxy geometry");
    require(report["tonal"]["negative_y"] == 1 && report["tonal"]["zero_y"] == 1, "Signed exclusions");
    require(report["occupancy"]["denominator"] == 9214, "Positive-only occupancy denominator");
    const auto mass = std::accumulate(features.color().exposure_hue_chroma.begin(),
        features.color().exposure_hue_chroma.end(), 0.0);
    require(std::abs(mass - 1) < 1e-6, "Joint mass");
    require(features.spatial().has_value() && features.spatial()->bright_regions.size() <= 32, "Bounded spatial descriptors");
    require(report["highlight_reliability"]["pixel_maps"] == "unavailable", "No invented confidence map");
    require(report["consumed_by_film"] == false && report["pixel_changes"] == false, "No implicit grading");
    const auto row = features.local_row(input, 0);
    require(!row[0].exposure_ev && !row[1].exposure_ev && row[0].hue_reliability == 0, "No floor EV");
    require(row[0].exposure_weights == std::array<float, 3>{}, "Undefined exposure has no weights");
    require(std::abs(*row[2].exposure_ev - std::log2(2 / .18)) < 1e-6, "HDR local EV");
    require(row[3].hue_reliability == 0 && row[3].relative_chroma < 1e-4, "Neutral coordinate stability");
    require(std::equal(before.begin(), before.end(), input.row(0).begin()), "Analysis mutated input");
    auto different = dfee::make_scene_input(scene(), descriptor());
    rejected([&] { features.validate(different); });
    rejected([&] { (void)features.local_row(different, 0); });
    auto moved = std::move(input);
    features.validate(moved);
    rejected([&] { features.validate(input); });
    for (int edge : {0, 15, 1025}) rejected([&] { (void)dfee::analyze_scene(moved, {edge, false}); });
    const auto smaller = Json::parse(dfee::analyze_scene(moved, {48, false}).report_json());
    require(smaller["geometry"]["pixel_footprint_xy"] == Json{2., 2.}, "Proxy registration");
    require(smaller["spatial"]["status"] == "unavailable", "Explicit disabled capability");
}

void test_rich_analysis_tails_exposure_and_locality() {
    auto source = scene();
    source.rgb.setTo(cv::Scalar(0, 0, 0));
    for (int x = 0; x < 3; ++x) {
        const float gray = .18F * std::exp2(float((x - 1) * 12));
        source.rgb.at<cv::Vec3f>(0, x) = {gray, gray, gray};
    }
    auto input = dfee::make_scene_input(std::move(source), descriptor());
    const auto features = dfee::analyze_scene(input, {96, false});
    const auto report = Json::parse(features.report_json());
    const auto& tonal = report["tonal"];
    std::uint64_t bins = 0;
    for (const auto& count : tonal["ev_histogram_counts"]) bins += count.get<std::uint64_t>();
    require(bins == 1 && tonal["below_range"] == 1 && tonal["above_or_equal_range"] == 1, "Explicit histogram tails");
    require(tonal["positive_samples"] == 3, "Histogram accounting");
    for (float gray : {0.F, -1.F}) {
        auto raw = scene(); raw.rgb.setTo(cv::Scalar(gray, gray, gray));
        const auto empty = dfee::make_scene_input(std::move(raw), descriptor());
        const auto f = dfee::analyze_scene(empty, {96, false});
        const auto r = Json::parse(f.report_json());
        require(r["tonal"]["status"] == "no_positive_luminance" && r["tonal"]["percentiles_ev"].is_null(), "Unavailable log statistics");
        require(std::accumulate(f.color().exposure_hue_chroma.begin(), f.color().exposure_hue_chroma.end(), 0.F) == 0, "No fake occupancy");
    }
    const auto a = dfee::analyze_scene_color_sample({.2F, .15F, .1F});
    const auto b = dfee::analyze_scene_color_sample({.4F, .3F, .2F});
    // Independent double-precision matrix chain with the engine's published
    // coefficients. Colour's direct XYZ/LMS matrix differs from its sRGB chain.
    require(std::abs(a.oklch[0] - .55038378) < 2e-6
        && std::abs(a.oklch[1] - .05565701) < 2e-6
        && std::abs(a.oklch[2] - .83859346) < 2e-5, "Independent native-matrix color expectation");
    // Separately bound that known coefficient difference against Colour 0.4.6:
    // measured dL=-6.34e-6, dC=3.76e-5, dh=4.32e-4 radians for this control.
    require(std::abs(a.oklch[0] - .55039012) < 1e-5
        && std::abs(a.oklch[1] - .05561938) < 5e-5
        && std::abs(a.oklch[2] - .83816109) < 5e-4, "Independent Colour conversion bound");
    require(std::abs(*b.exposure_ev - *a.exposure_ev - 1) < 1e-6, "Exposure scaling");
    require(std::abs(b.relative_chroma - a.relative_chroma) < 1e-6, "Relative chroma scale invariance");
    require(std::abs(b.oklch[2] - a.oklch[2]) < 1e-5, "Hue scale invariance");
    require(std::abs(std::accumulate(a.exposure_weights.begin(), a.exposure_weights.end(), 0.F) - 1) < 1e-6, "Zone partition");
    const auto bright = dfee::make_scene_input(scene(1), descriptor());
    const auto dark = dfee::make_scene_input(scene(), descriptor());
    const auto fa = dfee::analyze_scene(bright, {48, false});
    const auto fb = dfee::analyze_scene(dark, {48, false});
    const auto ra = Json::parse(fa.report_json()), rb = Json::parse(fb.report_json());
    require(std::abs(ra["tonal"]["image_key_ev"].get<double>() - rb["tonal"]["image_key_ev"].get<double>() - 1) < 1e-5, "Scene EV applied once");
    const auto local = features.local_row(input, 0);
    const auto direct = dfee::analyze_scene_color_sample({.18F, .18F, .18F});
    require(local[1].oklch == direct.oklch, "Local feature independent of unrelated content");
    rejected([] { (void)dfee::analyze_scene_color_sample({NAN, 0, 0}); });
    rejected([] { (void)dfee::analyze_scene_color_sample({INFINITY, 0, 0}); });
    auto extreme = scene(); extreme.rgb.setTo(cv::Scalar(1e19, 1e19, 1e19));
    const auto hdr = dfee::make_scene_input(std::move(extreme), descriptor());
    const auto large = dfee::analyze_scene(hdr, {16, true});
    require(!large.spatial() && large.tonal().positive_samples == 256, "Unsafe spatial arithmetic has explicit missingness");
}
void test_character_conversions_controls_and_binding() {
    for (const auto& rgb : {std::array<double, 3>{0, 0, 0}, {-.1, .4, .05}, {2, 3, 4}, {-2, -1, 0}, {.2, .15, .1}}) {
        const auto lab = dfee::character_scene_to_oklab(rgb);
        const auto back = dfee::character_oklab_to_scene(lab);
        for (int c = 0; c < 3; ++c) require(std::abs(back[c] - rgb[c]) < 2e-13, "Unclipped signed/HDR inverse");
    }
    for (double k : {0., .5, 4.}) {
        double previous = -1;
        for (int i = 0; i <= 400; ++i) {
            const double r = i * .01;
            const double c = dfee::character_compress_chroma(r, .2, k);
            require(c >= previous && c <= r && (k != 0 || c == r), "Monotonic bounded shoulder");
            previous = c;
        }
    }
    auto raw = scene(); raw.rgb.setTo(cv::Scalar(.2, .15, .1));
    auto input = dfee::make_scene_input(std::move(raw), descriptor());
    const auto analysis = dfee::analyze_scene(input, {48, false});
    dfee::CharacterProfile profile;
    const auto identity = dfee::render_character(input, analysis, profile);
    require(identity.rgb.pixels[0] == input.row(0)[0] && identity.rgb.pixels[1] == input.row(0)[1], "Exact identity bypass");
    const auto original = dfee::character_scene_to_oklab({.2F, .15F, .1F});
    const auto magnitude = [](const auto& lab) { return std::hypot(lab[1], lab[2]); };
    for (auto& z : profile.zones) z.chroma_gain = 1.4;
    const auto gained = dfee::render_character(input, analysis, profile);
    const auto glab = dfee::character_scene_to_oklab({gained.rgb.pixels[0], gained.rgb.pixels[1], gained.rgb.pixels[2]});
    require(std::abs(magnitude(glab) / magnitude(original) - 1.4) < 2e-6, "Chroma consumer uses authored gain");
    const auto report = Json::parse(gained.report_json);
    require(report["processed_pixels"] == 9216 && report["color_changed_pixels"] == 9216
        && report["consumed_capabilities"].size() == 4 && report["clipping_applied"] == false, "Real consumption reporting");
    require(report["active_modules"] == Json{"chroma_gain"}, "Inactive modules not reported consumed");
    profile.enabled = false;
    require(dfee::render_character(input, analysis, profile).rgb.pixels == identity.rgb.pixels, "Disabled exactness");
    const auto exposed = dfee::render_character(input, analysis, profile, {}, 1);
    require(exposed.rgb.pixels[0] == 2 * identity.rgb.pixels[0], "Film EV applied once");
    profile = {};
    for (auto& z : profile.zones) z.hue_shift_degrees.fill(10);
    const auto rotated = dfee::render_character(input, analysis, profile);
    const auto hlab = dfee::character_scene_to_oklab({rotated.rgb.pixels[0], rotated.rgb.pixels[1], rotated.rgb.pixels[2]});
    require(std::abs(std::atan2(hlab[2], hlab[1]) - std::atan2(original[2], original[1]) - 10 * std::acos(-1.) / 180) < 2e-6, "Hue consumer");
    auto other = dfee::make_scene_input(scene(), descriptor());
    rejected([&] { (void)dfee::render_character(other, analysis, profile); });
    rejected([&] { (void)dfee::render_character(input, analysis, profile, {0, 0, INT_MAX, 20, 64}); });
    rejected([&] { (void)dfee::render_character(input, analysis, profile, {}, NAN); });
    profile.zones[0].chroma_gain = 3;
    rejected([&] { profile.validate(); });
    profile = {}; profile.zones[0].hue_shift_degrees[0] = 31;
    rejected([&] { profile.validate(); });
    profile = {}; profile.zones[0].cast_per_lightness = {.05, .05};
    rejected([&] { profile.validate(); });
    profile = {}; profile.zones[0].compression_strength = -1;
    rejected([&] { profile.validate(); });
    profile = {}; profile.zones[0].chroma_gain = 2; profile.zones[0].hue_chroma_gain[0] = 2;
    rejected([&] { profile.validate(); });
    profile = {}; profile.zones[0].cast_per_lightness[0] = NAN;
    rejected([&] { profile.validate(); });
    for (int e : {-4, 0, 4}) {
        auto raw_ev = scene();
        const float g = std::exp2(float(e));
        raw_ev.rgb.setTo(cv::Scalar(.2F * g, .15F * g, .1F * g));
        const auto s = dfee::make_scene_input(std::move(raw_ev), descriptor());
        const auto f = dfee::analyze_scene(s, {16, false});
        dfee::CharacterProfile response;
        response.zones[0].chroma_gain = .5; response.zones[1].chroma_gain = 1.5; response.zones[2].chroma_gain = .75;
        const auto out = dfee::render_character(s, f, response);
        const auto weights = dfee::analyze_scene_color_sample({.2F * g, .15F * g, .1F * g}).exposure_weights;
        const double expected_gain = (.5 * weights[0] + 1.5 * weights[1] + .75 * weights[2])
            / (weights[0] + double(weights[1]) + weights[2]);
        const auto lab_in = dfee::character_scene_to_oklab({.2F * g, .15F * g, .1F * g});
        const auto lab_out = dfee::character_scene_to_oklab({out.rgb.pixels[0], out.rgb.pixels[1], out.rgb.pixels[2]});
        require(std::abs(magnitude(lab_out) / magnitude(lab_in) - expected_gain) < 2e-6, "Exposure-dependent consumer weights");
    }
    auto green = scene(); green.rgb.setTo(cv::Scalar(0, 1, 0));
    const auto gs = dfee::make_scene_input(std::move(green), descriptor());
    const auto ga = dfee::analyze_scene(gs, {16, false});
    profile = {};
    for (auto& z : profile.zones) { z.compression_strength = 1; z.compression_threshold = .8; }
    const auto untouched = dfee::render_character(gs, ga, profile);
    require(untouched.rgb.pixels[0] == 0 && untouched.rgb.pixels[1] == 1 && untouched.rgb.pixels[2] == 0,
        "Inactive shoulder exact per-pixel bypass");
    profile = {}; for (auto& z : profile.zones) z.chroma_gain = 1.8;
    require(Json::parse(dfee::render_character(gs, ga, profile).report_json)["output_negative_channels"].get<int>() > 0,
        "Active out-of-gamut scene RGB is not clipped");
}

void test_character_neutral_cast_locality_and_geometry() {
    dfee::CharacterProfile p;
    for (auto& z : p.zones) { z.chroma_gain = 1.3; z.hue_shift_degrees.fill(8); z.cast_per_lightness = {.01, -.01}; }
    auto a = scene(), b = scene();
    a.rgb.setTo(cv::Scalar(.01, .01, .01)); b.rgb.setTo(cv::Scalar(8, 8, 8));
    a.rgb.at<cv::Vec3f>(20, 30) = b.rgb.at<cv::Vec3f>(20, 30) = {.2, .15, .1};
    const auto ia = dfee::make_scene_input(std::move(a), descriptor());
    const auto ib = dfee::make_scene_input(std::move(b), descriptor());
    const auto aa = dfee::analyze_scene(ia, {48, false}), ab = dfee::analyze_scene(ib, {48, false});
    const auto ra = dfee::render_character(ia, aa, p), rb = dfee::render_character(ib, ab, p);
    for (int c = 0; c < 3; ++c) require(ra.rgb.at(30, 20, c) == rb.rgb.at(30, 20, c), "Fixed look is composition independent");
    require(ia.row(20)[90] == .2F, "Color consumer mutated source");
    const auto crop = dfee::render_character(ia, aa, {}, {10, 12, 40, 42, 16});
    require(crop.rgb.width == 15 && crop.rgb.height == 16, "Explicit crop/scale grid");
    auto raw = scene(); raw.rgb.setTo(cv::Scalar(.18, .18, .18));
    raw.rgb.at<cv::Vec3f>(0, 0) = {0, 0, 0}; raw.rgb.at<cv::Vec3f>(0, 1) = {-1, -1, -1};
    raw.rgb.at<cv::Vec3f>(0, 2) = {2, 2, 2};
    const auto input = dfee::make_scene_input(std::move(raw), descriptor());
    const auto analysis = dfee::analyze_scene(input, {96, false});
    const auto cast = dfee::render_character(input, analysis, p);
    require(cast.rgb.pixels[0] == 0 && cast.rgb.pixels[1] == 0 && cast.rgb.pixels[2] == 0, "Exact black under cast");
    require(cast.rgb.pixels[3] == -1 && cast.rgb.pixels[4] == -1, "Nonpositive color bypass preserves signs");
    require(cast.rgb.pixels[6] > 1 && Json::parse(cast.report_json)["output_above_one_channels"].get<int>() > 0, "HDR not clipped");
    const auto l0 = dfee::character_scene_to_oklab({.18F, .18F, .18F});
    const auto l1 = dfee::character_scene_to_oklab({cast.rgb.pixels[9], cast.rgb.pixels[10], cast.rgb.pixels[11]});
    require(l1[1] - l0[1] > .005 && l1[2] - l0[2] < -.005, "Cast is not suppressed on neutrals");
    const auto wrapped = [&](double h) {
        const auto rgb = dfee::character_oklab_to_scene({.55, .08 * std::cos(h), .08 * std::sin(h)});
        auto r = scene(); r.rgb.setTo(cv::Scalar(rgb[0], rgb[1], rgb[2]));
        const auto s = dfee::make_scene_input(std::move(r), descriptor());
        const auto f = dfee::analyze_scene(s, {16, false});
        auto look = p; look.zones[0].hue_shift_degrees[0] = -10;
        return dfee::render_character(s, f, look).rgb.pixels;
    };
    const auto left = wrapped(-1e-6), right = wrapped(1e-6);
    for (int c = 0; c < 3; ++c) require(std::abs(left[c] - right[c]) < 2e-6, "Circular hue continuity");
}
} // namespace

int main() {
    try {
        test_ownership_signed_pixels_and_statistics();
        test_zero_negative_and_legacy_y();
        test_exposure_and_context_invariance();
        test_noncontiguous_and_orientation();
        test_highlight_selector_and_applied_provenance();
        test_validation();
        test_shared_float_decoder_handoff();
        test_rich_analysis_binding_and_local_features();
        test_rich_analysis_tails_exposure_and_locality();
        test_character_conversions_controls_and_binding();
        test_character_neutral_cast_locality_and_geometry();
        std::cout << "Scene input: eleven test groups passed (authored controls, not visual qualification)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Scene input failure: " << error.what() << '\n';
        return 1;
    }
}
