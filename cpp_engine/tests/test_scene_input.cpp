#include "dfee/scene_input.hpp"
#include "dfee/scene_analysis.hpp"
#include "dfee/scene_spatial.hpp"
#include "dfee/film_character.hpp"
#include "dfee/monotone_response.hpp"
#include "dfee/research_character_profiles.hpp"
#include "dfee/research_kodachrome64.hpp"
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
dfee::dcp::SceneLinearRaw scene(float ev = 0,
        dfee::dcp::SceneColorRoute route = dfee::dcp::SceneColorRoute::ProfileMatrix) {
    dfee::dcp::RawInput raw;
    raw.neutral = {.9642, 1, .8249};
    raw.make = "Authored";
    raw.model = "contract-control";
    raw.camera = cv::Mat(96, 96, CV_32FC3, cv::Scalar(.1, .2, .3));
    raw.decode_context_json = Json{{"schema_version", 1},
        {"source", "shared_decoder_float_cfa_external_demosaic"},
        {"actual_output_bits", 32}, {"source_wb_already_applied", false},
        {"libraw_version", "authored"}, {"settings", Json::object()}, {"float_reference", capture()}}.dump();
    return dfee::dcp::develop_scene_linear(raw, profile(), ev, route);
}
void change_context(dfee::dcp::SceneLinearRaw& value, const std::function<void(Json&)>& edit) {
    auto context = Json::parse(value.context_json);
    edit(context);
    value.context_json = context.dump();
}

void test_camera_correction_requires_fresh_analysis() {
    const auto before = dfee::make_scene_input(scene(),descriptor());
    const auto old_analysis = dfee::analyze_scene(before);
    auto revision = descriptor();
    revision.pixel_revision = "authored:inverse-camera.v1";
    const auto corrected = dfee::make_scene_input(
        scene(0,dfee::dcp::SceneColorRoute::InverseColorMatrix),revision);
    const auto fresh = dfee::analyze_scene(corrected);
    const auto report = Json::parse(corrected.report_json());
    const auto analysis = Json::parse(fresh.report_json());
    require(analysis["pixel_revision"] == revision.pixel_revision
        && analysis["full_frame_statistics"] == report["statistics"],
        "Analysis was not rebuilt from corrected pixels");
    require(report["technical_context"]["camera_color"]["requested"] == "inverse-color-matrix",
        "Corrected scene lost camera selection");
    const auto character = dfee::authored_portra800_v3();
    rejected([&] { (void)dfee::render_character(corrected,old_analysis,character); });
    const auto rendered = dfee::render_character(corrected,fresh,character);
    require(Json::parse(rendered.report_json)["pixel_revision"] == revision.pixel_revision,
        "Character did not bind corrected scene and fresh analysis");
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

void test_response_curves_and_color_depth() {
    const dfee::MonotoneResponse curve({{0, 0}, {.05, .07}, {.15, .22}, {.3, .36}, {.6, .53}, {1, .7}, {2, 1.4}});
    double previous = -1;
    for (int i = 0; i <= 4000; ++i) {
        const double x = i * .001, y = curve(x);
        require(y >= previous && std::isfinite(y), "PCHIP response monotonic including tails");
        previous = y;
    }
    require(curve(.15) > .15 && curve(1) < 1, "Expansion and compression are independent of blanket desaturation");
    for (double knot : {.05, .15, .3, .6, 1., 2.}) {
        constexpr double step = 1e-7;
        const double left = (curve(knot) - curve(knot - step)) / step;
        const double right = (curve(knot + step) - curve(knot)) / step;
        require(std::abs(left - right) < 1e-4, "Curve derivatives join continuously including tail");
    }
    rejected([] { (void)dfee::MonotoneResponse({{0, 0}, {1, .1}}, true); });
    rejected([] { (void)dfee::MonotoneResponse({{0, 0}, {1, 1}, {1, 2}}); });
    rejected([] { (void)dfee::MonotoneResponse({{0, 0}, {1, -1}}); });
    rejected([] { (void)dfee::MonotoneResponse({{0, 0}, {1, NAN}}); });
    dfee::CharacterProfile density;
    for (auto& z : density.zones) z.hue_lightness_ev.fill(-.6);
    density.validate();
    const auto rgb = dfee::character_oklab_to_scene({.55, -.06, -.1});
    std::array<float, 3> pixel{float(rgb[0]), float(rgb[1]), float(rgb[2])};
    const auto trace = dfee::trace_character_sample(pixel, density);
    const auto before = dfee::character_scene_to_oklab(trace.exposed);
    const auto after = dfee::character_scene_to_oklab(trace.output);
    require(std::abs(after[0] / before[0] - std::exp2(-.6 / 3)) < 2e-6, "Hue lightness deepens L independently");
    require(std::abs(after[1] - before[1]) < 1e-6 && std::abs(after[2] - before[2]) < 1e-6,
        "Density holds opponent chroma rather than fading it with L");
    for (const auto neutral : {std::array<float, 3>{0, 0, 0}, {.18F, .18F, .18F}, {-1, -1, -1}}) {
        const auto n = dfee::trace_character_sample(neutral, density);
        for (int c = 0; c < 3; ++c) require(n.output[c] == neutral[c], "Selective lightness preserves neutral/black/signed bypass");
    }
    dfee::CharacterProfile response;
    for (auto& z : response.zones) z.relative_chroma_curve = {{0, 0}, {.1, .15}, {.3, .36}, {1, .8}, {2, 1.5}};
    const auto mapped = dfee::trace_character_sample(pixel, response);
    require(mapped.toned == mapped.exposed && mapped.density_mapped == mapped.chroma_mapped,
        "Only the requested chroma stage changes samples");
    const auto mlab = dfee::character_scene_to_oklab(mapped.output);
    require(std::abs(mlab[0] - before[0]) < 1e-6, "Chroma curve holds lightness");
    const auto a = std::atan2(mlab[2], mlab[1]), b = std::atan2(before[2], before[1]);
    require(std::abs(a - b) < 1e-5, "Chroma curve preserves hue");
    response.zones[0].relative_chroma_curve = {{.01, .01}, {1, 1}};
    rejected([&] { response.validate(); });
    response = {}; response.zones[0].hue_lightness_ev[0] = 1.01;
    rejected([&] { response.validate(); });
    response = {}; response.tone_ev_curve = {{-4, -9}, {4, 4}};
    rejected([&] { response.validate(); });
}

void test_scene_tone_trace_and_v2_invariants() {
    dfee::CharacterProfile p;
    p.tone_ev_curve = {{-12, -12}, {-8, -8.4}, {-4, -4.3}, {0, 0}, {4, 3.7}, {8, 7.6}, {12, 12}};
    p.validate();
    const dfee::MonotoneResponse tone(p.tone_ev_curve, true);
    double previous_y = -1;
    for (int i = 0; i <= 400; ++i) {
        const double ev = -20 + i * .1;
        const float value = float(.18 * std::exp2(ev));
        const auto trace = dfee::trace_character_sample({value, value, value}, p);
        const double output_y = .288 * trace.output[0] + .7119 * trace.output[1] + .0001 * trace.output[2];
        require(output_y > previous_y, "Scene tone monotonic over HDR/near-black sweep");
        require(std::abs(std::log2(output_y / .18) - tone(std::log2(double(value) / .18))) < 1e-5,
            "Tone curve applied in Y-EV, not display gamma");
        previous_y = output_y;
    }
    const auto black = dfee::trace_character_sample({0, 0, 0}, p);
    require(black.output == black.input, "Tone exact black");
    auto raw = scene(); raw.rgb.setTo(cv::Scalar(.2, .15, .1));
    auto other = scene(); other.rgb.setTo(cv::Scalar(3, 3, 3));
    other.rgb.at<cv::Vec3f>(20, 30) = {.2, .15, .1};
    const auto s = dfee::make_scene_input(std::move(raw), descriptor());
    const auto o = dfee::make_scene_input(std::move(other), descriptor());
    const auto f = dfee::analyze_scene(s, {16, false}), of = dfee::analyze_scene(o, {16, false});
    for (auto& z : p.zones) { z.hue_lightness_ev[8] = -.75; z.relative_chroma_curve = {{0, 0}, {.1, .14}, {.3, .35}, {1, .8}, {2, 1.5}}; }
    const auto image = dfee::render_character(s, f, p), other_image = dfee::render_character(o, of, p);
    const auto trace = dfee::trace_character_sample({.2F, .15F, .1F}, p);
    for (int c = 0; c < 3; ++c) {
        require(image.rgb.at(30, 20, c) == trace.output[c], "Trace and image share exact evaluator");
        require(image.rgb.at(30, 20, c) == other_image.rgb.at(30, 20, c), "New responses remain composition independent");
    }
    const auto seam = [&](double hue) {
        const auto rgb = dfee::character_oklab_to_scene({.55, .08 * std::cos(hue), .08 * std::sin(hue)});
        return dfee::trace_character_sample({float(rgb[0]), float(rgb[1]), float(rgb[2])}, p).output;
    };
    const auto left = seam(-1e-6), right = seam(1e-6);
    for (int c = 0; c < 3; ++c)
        require(std::abs(left[c] - right[c]) < 2e-6, "Combined v2 response is continuous at hue wrap");
    const auto gray = dfee::trace_character_sample({.18F, .18F, .18F}, p);
    const auto gray_lab = dfee::character_scene_to_oklab(gray.output);
    require(std::hypot(gray_lab[1], gray_lab[2]) < .0002, "Combined response keeps near-neutral error bounded");
    p.enabled = false;
    require(dfee::render_character(s, f, p).rgb.pixels == dfee::render_character(s, f, {}).rgb.pixels,
        "Disabled new controls exact identity");
    p = {}; p.tone_ev_curve = {{-8, -8}, {8, 8}};
    for (auto& z : p.zones) z.relative_chroma_curve = {{0, 0}, {1, 1}};
    require(p.identity() && dfee::render_character(s, f, p).rgb.pixels == dfee::render_character(s, f, {}).rgb.pixels,
        "Explicit identity knots have exact no-op bypass");
}
void test_portra_v2_authored_targets() {
    const auto profile = dfee::authored_portra800_v2();
    const auto sample = [&](double hue, double relative_c, double ev = 0.) {
        const double angle = hue * std::acos(-1.) / 180;
        const auto rgb = dfee::character_oklab_to_scene({.55, .55 * relative_c * std::cos(angle), .55 * relative_c * std::sin(angle)});
        return dfee::trace_character_sample({float(rgb[0]),float(rgb[1]),float(rgb[2])}, profile, ev);
    };
    const auto ratio = [](const auto& rgb) {
        const auto lab = dfee::character_scene_to_oklab(rgb);
        return std::hypot(lab[1], lab[2]) / lab[0];
    };
    const auto blue = sample(240, .15);
    const auto blue_lab = dfee::character_scene_to_oklab(blue.output);
    const double blue_hue = std::atan2(blue_lab[2], blue_lab[1]) * 180 / std::acos(-1.) + 360;
    require(blue_hue > 214 && blue_hue < 226, "Authored cyanward blue trajectory is effective, not just node intent");
    require(ratio(blue.output) / ratio(blue.exposed) > 1.25, "Blue color gains presence");
    const auto skin = sample(50, .10);
    require(ratio(skin.output) / ratio(skin.exposed) > .85 && ratio(skin.output) / ratio(skin.exposed) < 1.15,
        "Skin-range modest chroma is not globally boosted");
    for (double h : {20., 100.}) {
        const auto vivid = sample(h, .25);
        require(ratio(vivid.output) / ratio(vivid.exposed) > 1.10, "Authored red/yellow presence");
    }
    const auto extreme = sample(240, 1.);
    require(ratio(extreme.output) < ratio(extreme.exposed), "Extreme blue chroma compresses while moderate chroma expands");
    require(dfee::trace_character_sample({0,0,0}, profile).output == std::array<double,3>{0,0,0}, "Portra v2 exact black");
    for (float gray : {.001F, .18F, 4.F}) {
        const auto t = dfee::trace_character_sample({gray,gray,gray}, profile);
        require(ratio(t.output) < .003, "Neutral drift remains restrained, including HDR");
    }
    for (double ev : {-6., -2., 0., 2., 6.}) for (double c : {.03, .1, .25, .6}) {
        double previous = 0;
        for (int h = 0; h <= 360; h += 5) {
            const auto t = sample(h, c, ev);
            const auto lab = dfee::character_scene_to_oklab(t.output);
            double hue = std::atan2(lab[2], lab[1]) * 180 / std::acos(-1.);
            if (h == 0) previous = hue;
            else {
                while (hue <= previous - 180) hue += 360;
                while (hue > previous + 180) hue -= 360;
                require(hue > previous && hue - previous < 15, "Authored hue mapping has no folds or detached jumps on sweep");
                previous = hue;
            }
        }
    }
}
void test_portra_v3_invariants() {
    const auto profile = dfee::authored_portra800_v3();
    const auto sample = [&](double h, double c, double ev) {
        const double a = h * std::acos(-1.) / 180;
        auto rgb = dfee::character_oklab_to_scene({.55,.55*c*std::cos(a),.55*c*std::sin(a)});
        const double y = .288*rgb[0] + .7119*rgb[1] + .0001*rgb[2];
        require(y > 0, "V3 sweep requires positive scene Y");
        for (auto& channel : rgb) channel *= .18*std::exp2(ev)/y;
        const auto t = dfee::trace_character_sample({float(rgb[0]),float(rgb[1]),float(rgb[2])}, profile);
        require(std::ranges::all_of(t.output, [](double v) { return std::isfinite(v); }), "V3 finite signed/HDR");
        return dfee::character_scene_to_oklab(t.output);
    };
    const auto hue = [](const auto& lab) { return std::atan2(lab[2],lab[1])*180/std::acos(-1.); };
    const auto delta = [](double a, double b) { return std::remainder(a-b,360.); };
    require(dfee::trace_character_sample({0,0,0}, profile).output == std::array<double,3>{0,0,0}, "V3 exact black");
    for (float gray : {.001F,.18F,4.F}) {
        const auto lab = dfee::character_scene_to_oklab(dfee::trace_character_sample({gray,gray,gray}, profile).output);
        require(std::hypot(lab[1],lab[2])/lab[0] < .003, "V3 neutral axis bounded");
    }
    for (double ev : {-4.,-2.,0.,2.,4.}) for (double c : {.1,.25,.6}) {
        double previous = hue(sample(0,c,ev));
        for (int h = 5; h <= 360; h += 5) {
            const double next = hue(sample(h,c,ev));
            const double step = delta(next,previous);
            require(step > 0 && step < 15, "V3 hue sweep has no folds or detached jumps");
            previous = next;
        }
    }
    for (int h = 0; h < 360; h += 15) {
        for (double c : {.05,.1,.25,.6}) for (int ev = -4; ev < 4; ++ev)
            require(std::abs(delta(hue(sample(h,c,ev+1)),hue(sample(h,c,ev)))) <= 5,
                "V3 adjacent exposure hue continuity");
        for (double ev : {-4.,0.,4.}) {
            double previous = -1;
            for (int i = 5; i <= 60; ++i) {
                const auto lab = sample(h,i*.01,ev);
                const double relative = std::hypot(lab[1],lab[2])/lab[0];
                require(relative > previous, "V3 chroma sweep remains monotonic above near-neutral cast");
                previous = relative;
            }
        }
    }
    const auto extreme = sample(240,1.,0);
    require(std::hypot(extreme[1],extreme[2])/extreme[0] < 1, "V3 extreme blue compression");
    auto a = scene(), b = scene();
    a.rgb.setTo(cv::Scalar(-.01,.15,.4)); b.rgb.setTo(cv::Scalar(4,4,4));
    b.rgb.at<cv::Vec3f>(20,30) = {-.01F,.15F,.4F};
    const auto s = dfee::make_scene_input(std::move(a), descriptor());
    const auto o = dfee::make_scene_input(std::move(b), descriptor());
    std::vector<float> before;
    for (int y = 0; y < s.height(); ++y) before.insert(before.end(),s.row(y).begin(),s.row(y).end());
    const auto result = dfee::render_character(s,dfee::analyze_scene(s,{16,false}),profile);
    const auto other = dfee::render_character(o,dfee::analyze_scene(o,{16,false}),profile);
    const auto trace = dfee::trace_character_sample({-.01F,.15F,.4F},profile);
    for (int c = 0; c < 3; ++c) {
        require(result.rgb.at(30,20,c) == trace.output[c], "V3 trace/image parity");
        require(result.rgb.at(30,20,c) == other.rgb.at(30,20,c), "V3 unrelated content cannot retune local response");
    }
    for (int y = 0; y < s.height(); ++y)
        require(std::equal(s.row(y).begin(),s.row(y).end(),before.begin()+y*s.width()*3), "V3 preserves source");
}
void test_curve01_diagnostics_and_candidates() {
    require(dfee::MonotoneResponse().derivative(-10) == 1, "Identity derivative exact");
    rejected([] { (void)dfee::MonotoneResponse().derivative(NAN); });
    const dfee::MonotoneResponse nonunit({{0,0},{1,.2},{3,2}});
    for (double x : {-1.,0.,.5,1.,2.,3.,4.})
        require(std::abs(nonunit.derivative(x)-(nonunit(x+1e-6)-nonunit(x-1e-6))/2e-6) < 2e-6,
            "Derivative also respects ordinary PCHIP endpoint/tail policy");
    rejected([] { (void)dfee::authored_curve01("unknown"); });
    for (const auto& strength : {"off","gentle","standard","firm"}) {
        const auto p = dfee::authored_curve01(strength);
        const dfee::MonotoneResponse curve(p.tone_ev_curve,true);
        require(dfee::trace_character_sample({0,0,0},p).output == std::array<double,3>{0,0,0}, "CURVE-01 exact black");
        for (int i = 0; i <= 640; ++i) {
            const double ev = -20+i*.0625, h = 1e-5;
            require(curve.derivative(ev) > 0, "CURVE-01 retains step separation");
            require(std::abs(curve.derivative(ev)-(curve(ev+h)-curve(ev-h))/(2*h)) < 2e-5,
                "Analytic derivative matches finite differences, including joins/tails");
        }
        for (const auto& knot : p.tone_ev_curve) {
            require(std::abs(curve(knot[0])-knot[1]) < 1e-12, "Curve interpolates authored anchors");
            require(std::abs(curve.derivative(knot[0]-1e-7)-curve.derivative(knot[0]+1e-7)) < 1e-6,
                "Curve one-sided derivatives agree");
        }
        require(curve.derivative(-20) == 1 && curve.derivative(20) == 1, "Declared unit tails");
        if (std::string(strength) != "off") {
            const double slope = std::string(strength) == "gentle" ? 1.10 : std::string(strength) == "standard" ? 1.25 : 1.40;
            for (double ev : {-1.,-.5,0.,.5,1.}) {
                require(std::abs(curve(ev)-(.10+slope*ev)) < 1e-12, "Fixed pivot/straight-line middle");
                require(std::abs(curve.derivative(ev)-slope) < 1e-12, "Authored slope actually effective");
            }
        }
        const auto t = dfee::trace_character_sample({-.01F,.15F,.4F},p);
        const double y = .288*t.input[0]+.7119*t.input[1]+.0001*t.input[2];
        const double ev = std::log2(y/.18), gain = std::exp2(curve(ev)-ev);
        for (int c = 0; c < 3; ++c)
            require(std::abs(t.toned[c]-t.input[c]*gain) < 2e-8, "Tone alone preserves signed RGB ratios");
        for (const auto& rgb : {std::array<float,3>{.2F,.12F,.08F}, {-.01F,.15F,.4F}, {8.F,2.F,.5F}}) {
            const auto baseline = dfee::trace_character_sample(rgb,dfee::authored_curve01("off"));
            const auto mapped = dfee::trace_character_sample(rgb,p);
            const double input_y = .288*rgb[0]+.7119*rgb[1]+.0001*rgb[2];
            const double input_ev = std::log2(input_y/.18), scale = std::exp2(curve(input_ev)-input_ev);
            for (int c = 0; c < 3; ++c)
                require(std::abs(mapped.output[c]-baseline.output[c]*scale) < 2e-6*std::max(1.,std::abs(mapped.output[c])),
                    "Replacement tone preserves homogeneous palette response before viewing");
        }
        require(dfee::trace_character_sample({-1,-1,-1},p).output == std::array<double,3>{-1,-1,-1},
            "Nonpositive-Y unsupported path remains explicit bypass");
    }
}
void test_finished_tone_candidate() {
    const auto p = dfee::authored_finished_tone01();
    const auto standard = dfee::authored_curve01("standard");
    const dfee::MonotoneResponse curve(p.tone_ev_curve,true), baseline(standard.tone_ev_curve,true);
    for (const auto& knot : p.tone_ev_curve) {
        require(std::abs(curve(knot[0])-knot[1]) < 1e-12, "Finished tone authored anchors");
        require(std::abs(curve.derivative(knot[0]-1e-7)-curve.derivative(knot[0]+1e-7)) < 1e-6,
            "Finished tone continuous joins");
    }
    for (int i = 0; i <= 640; ++i) {
        const double x = -20+i*.0625;
        require(curve.derivative(x) > 0, "Finished tone step separation");
        require(std::abs(curve.derivative(x)-(curve(x+1e-5)-curve(x-1e-5))/2e-5) < 2e-5,
            "Finished tone analytic derivative");
    }
    require(curve.derivative(-20) == 1 && curve.derivative(20) == 1, "Finished tone explicit tails");
    require(dfee::trace_character_sample({0,0,0},p).output == std::array<double,3>{0,0,0}, "Finished tone exact black");
    for (const auto& rgb : {std::array<float,3>{-.01F,.15F,.4F}, {.2F,.12F,.08F}, {8.F,2.F,.5F}}) {
        const auto a = dfee::trace_character_sample(rgb,standard), b = dfee::trace_character_sample(rgb,p);
        require(a.exposed == b.exposed, "Finished tone leaves exposure/feature input unchanged");
        const double ev = std::log2((.288*rgb[0]+.7119*rgb[1]+.0001*rgb[2])/.18);
        const double gain = std::exp2(curve(ev)-baseline(ev));
        for (int c = 0; c < 3; ++c)
            require(std::abs(b.output[c]-a.output[c]*gain) < 2e-6*std::max(1.,std::abs(b.output[c])),
                "Finished tone does not retune homogeneous palette/depth");
        auto disabled = p; disabled.enabled = false;
        const auto bypass = dfee::trace_character_sample(rgb,disabled);
        for (int c = 0; c < 3; ++c) require(bypass.output[c] == rgb[c], "Finished tone exact disabled bypass");
    }
    require(dfee::trace_character_sample({-1,-1,-1},p).output == std::array<double,3>{-1,-1,-1},
        "Finished tone retains nonpositive-Y bypass");
    auto source = scene(), other_source = scene();
    other_source.rgb.at<cv::Vec3f>(0,0) = {2,2,2};
    const auto s = dfee::make_scene_input(std::move(source),descriptor());
    const auto other = dfee::make_scene_input(std::move(other_source),descriptor());
    std::vector<float> before;
    for (int y = 0; y < s.height(); ++y) before.insert(before.end(),s.row(y).begin(),s.row(y).end());
    const auto a = dfee::render_character(s,dfee::analyze_scene(s,{16,false}),p);
    const auto b = dfee::render_character(other,dfee::analyze_scene(other,{16,false}),p);
    for (int c = 0; c < 3; ++c) require(a.rgb.at(30,20,c) == b.rgb.at(30,20,c), "Finished tone fixed-mode locality");
    for (int y = 0; y < s.height(); ++y)
        require(std::equal(s.row(y).begin(),s.row(y).end(),before.begin()+y*s.width()*3), "Finished tone source immutability");
}
void test_kodachrome_color_locality() {
    auto a = scene(), b = scene();
    b.rgb.setTo(cv::Scalar(4,.02,.1));
    b.rgb.at<cv::Vec3f>(20,30) = a.rgb.at<cv::Vec3f>(20,30);
    const auto s = dfee::make_scene_input(std::move(a),descriptor());
    const auto other = dfee::make_scene_input(std::move(b),descriptor());
    const auto analysis = dfee::analyze_scene(s,{16,false});
    const auto other_analysis = dfee::analyze_scene(other,{16,false});
    std::vector<float> before;
    for (int y = 0; y < s.height(); ++y) before.insert(before.end(),s.row(y).begin(),s.row(y).end());
    for (const auto& name : {"tone","palette","depth","full"}) {
        const auto p = dfee::authored_kodachrome64_color_control(name);
        const auto x = dfee::render_character(s,analysis,p);
        const auto y = dfee::render_character(other,other_analysis,p);
        for (int c = 0; c < 3; ++c)
            require(x.rgb.at(30,20,c) == y.rgb.at(30,20,c), "K64 responded to unrelated scene content");
        for (int row = 0; row < s.height(); ++row)
            require(std::equal(s.row(row).begin(),s.row(row).end(),before.begin()+row*s.width()*3), "K64 mutated source");
    }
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
        test_response_curves_and_color_depth();
        test_scene_tone_trace_and_v2_invariants();
        test_portra_v2_authored_targets();
        test_portra_v3_invariants();
        test_curve01_diagnostics_and_candidates();
        const auto standard = dfee::authored_curve01("standard");
        for (double amplitude : {0., .5}) {
            const auto p = dfee::authored_depth02(amplitude);
            require(p.tone_ev_curve == standard.tone_ev_curve, "DEPTH-02 preserves tone");
            for (int z = 0; z < 3; ++z) {
                require(p.zones[z].hue_shift_degrees == standard.zones[z].hue_shift_degrees &&
                    p.zones[z].hue_chroma_gain == standard.zones[z].hue_chroma_gain &&
                    p.zones[z].relative_chroma_curve == standard.zones[z].relative_chroma_curve &&
                    p.zones[z].cast_per_lightness == standard.zones[z].cast_per_lightness,
                    "DEPTH-02 preserves palette controls");
                for (int h = 0; h < 12; ++h)
                    require(p.zones[z].hue_lightness_ev[h] == amplitude * standard.zones[z].hue_lightness_ev[h],
                        "Only the declared depth amplitude changes");
            }
            for (const auto& rgb : {std::array<float,3>{0,0,0}, {-.01F,.15F,.4F}, {8.F,2.F,.5F}}) {
                const auto a = dfee::trace_character_sample(rgb,standard);
                const auto b = dfee::trace_character_sample(rgb,p);
                require(a.exposed == b.exposed && a.toned == b.toned && a.chroma_mapped == b.chroma_mapped,
                    "Depth ablation leaves upstream samples exact");
                if (rgb == std::array<float,3>{0,0,0})
                    require(b.output == std::array<double,3>{0,0,0}, "Depth ablation preserves black");
                if (amplitude == 0)
                    require(b.chroma_mapped == b.density_mapped, "Disabled depth is exact bypass");
            }
        }
        rejected([] { (void)dfee::authored_depth02(.25); });
        test_camera_correction_requires_fresh_analysis();
        test_finished_tone_candidate();
        test_kodachrome_color_locality();
        {
            const auto neutral = dfee::character_profile_from_edit_json(R"({"version":2})");
            require(neutral.identity(), "Empty version-2 edit is identity");
            const auto edited = dfee::character_profile_from_edit_json(
                R"({"version":2,"palette":{"red":{"hue":10,"chroma":0.2}},"crossover":{"neutral":{"shadow":{"a":-0.01}}}})");
            require(!edited.identity() && edited.zones[0].cast_per_lightness[0] == -.01,
                "Version-2 palette and neutral offsets are applied");
            require(edited.zones[1].hue_shift_degrees[1] > edited.zones[1].hue_shift_degrees[7],
                "Red family has stronger influence near red than cyan");
            rejected([] { (void)dfee::character_profile_from_edit_json(R"({"version":1})"); });
            rejected([] { (void)dfee::character_profile_from_edit_json(R"({"version":2,"palette":{"red":{"hue":31}}})"); });
            rejected([] { (void)dfee::character_profile_from_edit_json(R"({"version":2,"crossover":{"neutral":{"shadow":{"a":0.05,"b":0.05}}}})"); });
        }
        {
            const std::array<float, 3> pixel{.2F, .15F, .1F};
            const auto feature = dfee::analyze_scene_color_sample(pixel);
            dfee::CharacterProfile profile;
            profile.zones[0].chroma_gain = .6;
            profile.zones[2].chroma_gain = 1.4;
            const auto normal = dfee::trace_character_sample(pixel, profile);
            const auto explicit_ev = dfee::trace_character_sample_with_exposure(pixel, profile, *feature.exposure_ev);
            require(normal.output == explicit_ev.output, "Explicit source EV must match derived EV");
            const auto shadows = dfee::trace_character_sample_with_exposure(pixel, profile, -4);
            const auto highlights = dfee::trace_character_sample_with_exposure(pixel, profile, 4);
            require(shadows.output != highlights.output, "Exposure proxy must select a different response");
            require(shadows.exposed == highlights.exposed && shadows.exposed == shadows.input,
                "Exposure proxy must not re-expose the pixel");
            const auto identity = dfee::trace_character_sample_with_exposure(pixel, {}, 4);
            require(identity.output == identity.input, "Identity must bypass exactly at any proxy EV");
            rejected([&] { (void)dfee::trace_character_sample_with_exposure(pixel, profile, NAN); });
        }
        {
            const std::array<float, 3> prophoto{.24F, .17F, .11F};
            const auto srgb = dfee::working_rgb_to_linear_srgb(prophoto, dfee::WorkingRgbSpace::LinearProphotoD50);
            const auto a = dfee::analyze_scene_color_sample(prophoto);
            const auto b = dfee::analyze_working_color_sample(srgb, dfee::WorkingRgbSpace::LinearSrgb);
            require(std::abs(a.oklch[0] - b.oklch[0]) < 1e-6F &&
                    std::abs(a.oklch[1] - b.oklch[1]) < 1e-6F &&
                    std::abs(a.oklch[2] - b.oklch[2]) < 1e-6F,
                "Equivalent working colors must share perceptual coordinates");
            const auto wrong = dfee::analyze_scene_color_sample(srgb);
            require(std::abs(a.oklch[2] - wrong.oklch[2]) > .01F,
                "sRGB cannot be interpreted as ProPhoto without changing hue");
            require(dfee::character_developed_sample(srgb, {}, 2) == srgb,
                "Developed identity must bypass conversion exactly");
            const std::array<float, 3> hdr{-0.1F, .4F, 2.F};
            require(dfee::character_developed_sample(hdr, {}, 0) == hdr,
                "Developed identity must preserve signed HDR input");
            dfee::CharacterProfile p;
            for (auto& z : p.zones) z.chroma_gain = 1.2;
            const auto direct = dfee::trace_character_sample_with_exposure(prophoto, p, 0);
            const auto expected = dfee::working_rgb_to_linear_srgb(
                {float(direct.output[0]), float(direct.output[1]), float(direct.output[2])},
                dfee::WorkingRgbSpace::LinearProphotoD50);
            const auto adapted = dfee::character_developed_sample(srgb, p, 0);
            for (int c = 0; c < 3; ++c)
                require(std::abs(expected[c] - adapted[c]) < 1e-5F, "Developed adapter color conversion");
            dfee::Image image(2, 1, 3);
            image.pixels = {srgb[0], srgb[1], srgb[2], srgb[0], srgb[1], srgb[2]};
            dfee::LuminanceImage proxy(2, 1);
            proxy.values = {-4, 4};
            require(dfee::apply_developed_character(image, proxy, {}, 1).pixels == image.pixels,
                "Image adapter identity bypass must be exact");
            p = {};
            p.zones[0].chroma_gain = .6;
            p.zones[2].chroma_gain = 1.4;
            const auto mapped = dfee::apply_developed_character(image, proxy, p, 0);
            const auto ref0 = dfee::character_developed_sample(srgb, p, -4);
            const auto ref1 = dfee::character_developed_sample(srgb, p, 4);
            for (int c = 0; c < 3; ++c) {
                require(std::abs(mapped.pixels[c] - ref0[c]) < 1e-6F, "Image adapter shadow reference");
                require(std::abs(mapped.pixels[c + 3] - ref1[c]) < 1e-6F, "Image adapter highlight reference");
            }
            require(ref0 != ref1, "Image adapter uses local exposure proxy");
            dfee::Image alternate = image;
            alternate.pixels[3] = .01F;
            alternate.pixels[4] = .8F;
            alternate.pixels[5] = .2F;
            const auto alternate_result = dfee::apply_developed_character(alternate, proxy, p, 0);
            for (int c = 0; c < 3; ++c)
                require(mapped.pixels[c] == alternate_result.pixels[c],
                    "Equal color and exposure must not depend on surrounding content");
        }
        {
            const auto original = dfee::make_scene_input(scene(), descriptor());
            const auto old = dfee::analyze_scene(original);
            dfee::SceneSpatialControls controls;
            require(!dfee::apply_scene_spatial(original, controls, 1), "Off must retain original identity");
            controls.halation_gain = .02;
            controls.halation_sigma_mm = .8;
            const auto processed = dfee::apply_scene_spatial(original, controls, 1);
            require(processed && processed->instance_id() != original.instance_id()
                && processed->descriptor().pixel_revision != original.descriptor().pixel_revision,
                "Spatial pixels must have fresh identity");
            rejected([&] { old.validate(*processed); });
            const auto fresh = dfee::analyze_scene(*processed);
            fresh.validate(*processed);
            const auto a = Json::parse(original.report_json()), b = Json::parse(processed->report_json());
            require(a["technical_context"] == b["technical_context"] && a["highlights"] == b["highlights"],
                "Spatial effects changed original capture evidence");
            require(b["spatial_processing"]["exposure_ev_applied_before_spatial"] == 1,
                "Spatial exposure ledger missing");
            rejected([&] { (void)dfee::apply_scene_spatial(*processed,controls,1); });
            std::cout << "Spatial input: zero bypass, fresh analysis, immutable capture ledger passed\n";
        }
        std::cout << "Scene input: eighteen test groups passed (authored controls, not visual qualification)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Scene input failure: " << error.what() << '\n';
        return 1;
    }
}
