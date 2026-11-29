// Offline shared-decoder IPC adapter. No upstream GPL kernel is linked here.
#include "dfee/dcp_developer.hpp"
#include "dfee/scene_input.hpp"
#include "dfee/scene_analysis.hpp"
#include "dfee/scene_spatial.hpp"
#include "dfee/film_character.hpp"
#include "dfee/research_character_profiles.hpp"
#include "dfee/research_kodachrome64.hpp"
#include "dfee/research_gold200.hpp"
#include "dfee/monotone_response.hpp"
#include "research_storage.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <io.h>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
dfee::CharacterProfile character_recipe(const std::string& name);
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}
const char* policy_name(dfee::SceneHighlightPolicy policy) {
  return policy == dfee::SceneHighlightPolicy::Nominal ? "nominal" : "observed-common-ceiling";
}
dfee::SceneInputDescriptor scene_descriptor(const Json& value) {
  dfee::SceneInputDescriptor descriptor;
  descriptor.source_identity = value.at("source_identity");
  descriptor.producer_version = value.at("producer_version");
  descriptor.pixel_revision = value.at("pixel_revision");
  descriptor.demosaic_id = value.at("demosaic_id");
  descriptor.demosaic_version = value.at("demosaic_version");
  const auto mode = value.at("requested_highlights").get<std::string>();
  if (mode == "auto") descriptor.requested_highlights = dfee::SceneHighlightMode::PlateauElseNominal;
  else if (mode == "nominal") descriptor.requested_highlights = dfee::SceneHighlightMode::Nominal;
  else if (mode == "observed-common-ceiling") descriptor.requested_highlights = dfee::SceneHighlightMode::ObservedPlateau;
  else throw std::invalid_argument("Unsupported descriptor highlight mode");
  descriptor.reconstruction_applied = value.at("reconstruction_applied").get<bool>();
  descriptor.reconstruction_version = value.at("reconstruction_version");
  if (!value.at("applied_policy").is_null()) {
    const auto policy = value.at("applied_policy").get<std::string>();
    require(policy == "nominal" || policy == "observed-common-ceiling", "Unsupported applied policy");
    descriptor.applied_policy = policy == "nominal" ? dfee::SceneHighlightPolicy::Nominal
        : dfee::SceneHighlightPolicy::ObservedPlateau;
  }
  if (!value.at("applied_threshold").is_null())
    descriptor.applied_threshold = value.at("applied_threshold").get<float>();
  return descriptor;
}
Json self_test() {
  std::vector<std::uint16_t> codes(96 * 96, 8190);
  dfee::dcp::FloatMosaicReference settings;
  Json capture;
  settings.process = [&](const cv::Mat &cfa, const std::string &context) {
    capture = Json::parse(context);
    require(cv::norm(cfa - 2, cv::NORM_INF) == 0, "CFA headroom lost");
    cv::Mat rgb;
    cv::merge(std::vector<cv::Mat>{cfa, cfa, cfa}, rgb);
    return rgb;
  };
  std::string error;
  const auto result = dfee::dcp::decode_bayer_float_reference(
      codes, 96, 96, 4095, 0, settings, error);
  require(result.has_value(), error);
  require(cv::norm(result->camera - cv::Scalar(2, 2, 2), cv::NORM_INF) == 0,
          "RGB integer round-trip or clipping");
  const auto context = Json::parse(result->decode_context_json);
  require(context["float_reference"]["integer_demosaic_skipped"] == true,
          "Integer path not skipped");
  require(context["postprocess_maximum"] == 4095 && result->neutral[1] == 1,
          "Cancellation lost metadata");
  require(capture["cfa_tile_rgb"] == Json{{0, 1}, {1, 2}}, "CFA phase changed");
  auto expect_failure = [&](const dfee::dcp::FloatMosaicReference &bad) {
    const auto failed = dfee::dcp::decode_bayer_float_reference(
        codes, 96, 96, 4095, 0, bad, error);
    require(!failed && !error.empty(), "Invalid float callback was accepted");
  };
  expect_failure({});
  settings.process = [](const cv::Mat &, const std::string &) {
    return cv::Mat(1, 1, CV_32FC3);
  };
  expect_failure(settings);
  settings.process = [](const cv::Mat &cfa, const std::string &) {
    auto alias = cfa;
    alias.at<float>(0, 0) = 0;
    return cv::Mat(cfa.size(), CV_32FC3, cv::Scalar(1, 1, 1));
  };
  expect_failure(settings);
  settings.process = [](const cv::Mat &cfa, const std::string &) {
    return cv::Mat(cfa.size(), CV_32FC3, cv::Scalar(-1, 1, 1));
  };
  expect_failure(settings);
  settings.process = [](const cv::Mat &cfa, const std::string &) {
    return cv::Mat(cfa.size(), CV_32FC3,
                   cv::Scalar(std::numeric_limits<float>::quiet_NaN(), 1, 1));
  };
  expect_failure(settings);
  settings.process = [](const cv::Mat &, const std::string &) -> cv::Mat {
    throw std::runtime_error("authored failure");
  };
  expect_failure(settings);
  std::fill(codes.begin(), codes.end(), 255);
  settings.process = [](const cv::Mat &cfa, const std::string &) {
    require(cv::norm(cfa, cv::NORM_INF) == 0, "Black correction not exact");
    return cv::Mat(cfa.size(), CV_32FC3, cv::Scalar(0, 0, 0));
  };
  const auto black = dfee::dcp::decode_bayer_float_reference(
      codes, 96, 96, 4350, 255, settings, error);
  require(black && cv::norm(black->camera, cv::NORM_INF) == 0, error);
  auto authored = *black;
  authored.make = "Authored";
  authored.model = "IPC-contract-control";
  dfee::dcp::Profile control;
  control.illuminant1 = 23;
  control.color1 = {1, 0, 0, 0, 1, 0, 0, 0, 1};
  control.forward1 = {.7977, .1352, .0313, .2880, .7119, .0001, 0, 0, .8249};
  control.has_forward1 = true;
  Json descriptor = {{"source_identity", "authored:IPC-control"}, {"producer_version", "IPC-test.v1"},
      {"pixel_revision", "authored:black"}, {"demosaic_id", "authored_rgb_control"},
      {"demosaic_version", "1"}, {"requested_highlights", "nominal"},
      {"reconstruction_applied", false}, {"reconstruction_version", ""},
      {"applied_policy", nullptr}, {"applied_threshold", nullptr}};
  const auto input_scene = dfee::make_scene_input(
      dfee::dcp::develop_scene_linear(authored, control), scene_descriptor(descriptor));
  require(input_scene.statistics().zero_y == 96 * 96, "Contract black handoff failed");
  const auto portra = character_recipe("portra800-authored-v1");
  portra.validate();
  const auto black_analysis = dfee::analyze_scene(input_scene, {16, false});
  const auto black_character = dfee::render_character(input_scene, black_analysis, portra);
  require(std::ranges::all_of(black_character.rgb.pixels, [](float v) { return v == 0; }),
      "Authored Portra changed exact black");
  for (double ev : {-6., -2., 0., 2., 6.}) {
    auto ramp = authored;
    ramp.camera = cv::Mat(96, 96, CV_32FC3);
    for (int y = 0; y < 96; ++y) {
      auto* row = ramp.camera.ptr<cv::Vec3f>(y);
      for (int x = 0; x < 96; ++x) {
        const double hue = x * 2 * std::acos(-1.) / 96;
        const auto rgb = dfee::character_oklab_to_scene({.55, .08 * std::cos(hue), .08 * std::sin(hue)});
        row[x] = cv::Vec3f(float(rgb[0] * std::exp2(ev)), float(rgb[1] * std::exp2(ev)), float(rgb[2] * std::exp2(ev)));
      }
    }
    const auto s = dfee::make_scene_input(dfee::dcp::develop_scene_linear(ramp, control), scene_descriptor(descriptor));
    const auto a = dfee::analyze_scene(s, {16, false});
    const auto result = dfee::render_character(s, a, portra);
    require(std::ranges::all_of(result.rgb.pixels, [](float v) { return std::isfinite(v); }),
        "Authored Portra exposure/hue sweep became nonfinite");
    require(Json::parse(result.report_json)["profile"]["id"] == portra.id, "Wrong authored profile identity");
  }
  descriptor["reconstruction_applied"] = true;
  descriptor["reconstruction_version"] = "authored:worker";
  descriptor["applied_policy"] = "nominal";
  descriptor["applied_threshold"] = .5;
  bool rejected = false;
  try {
    (void)dfee::make_scene_input(dfee::dcp::develop_scene_linear(authored, control), scene_descriptor(descriptor));
  } catch (const std::invalid_argument&) { rejected = true; }
  require(rejected, "IPC reconstruction threshold mismatch was accepted");
  Json atlas = Json::array();
  for (const auto& name : {"identity", "foundation-tone", "foundation-density", "foundation-chroma", "foundation-combined"}) {
    const auto p = character_recipe(name);
    for (double ev : {-4., 0., 4.}) for (double relative_c : {0., .05, .2, .5}) for (int h = 0; h < 12; ++h) {
      if (relative_c == 0 && h != 0) continue;
      const double lightness = .5 * std::exp2(ev / 3), angle = h * std::acos(-1.) / 6;
      const auto rgb = dfee::character_oklab_to_scene({lightness, lightness * relative_c * std::cos(angle), lightness * relative_c * std::sin(angle)});
      const auto t = dfee::trace_character_sample({float(rgb[0]), float(rgb[1]), float(rgb[2])}, p);
      atlas.push_back({{"recipe", name}, {"authored_exposure_scale_ev", ev}, {"relative_chroma", relative_c},
        {"hue_degrees", h * 30}, {"input", t.input}, {"exposed", t.exposed}, {"toned", t.toned},
        {"chroma_mapped", t.chroma_mapped}, {"density_mapped", t.density_mapped}, {"output", t.output},
        {"unsupported_color_bypass", t.unsupported_color_bypass}});
    }
  }
  Json portra_atlas = Json::array(), tuning_atlas = Json::array(), tuning_profiles = Json::object();
  Json curve_atlas = Json::array(), curve_controls = Json::object();
  for (const auto& name : {"identity", "portra800-authored-v1", "portra800-v2-palette", "portra800-authored-v2",
      "portra800-v3-hue", "portra800-v3-chroma", "portra800-authored-v3",
      "curve01-off", "curve01-gentle", "curve01-standard", "curve01-firm"}) {
    const auto p = character_recipe(name);
    const bool tuning = std::string(name).find("v3") != std::string::npos;
    if (tuning) {
      const auto result = dfee::render_character(input_scene, black_analysis, p);
      require(std::ranges::all_of(result.rgb.pixels, [](float v) { return v == 0; }), "Portra v3 changed black");
      tuning_profiles[name] = Json::parse(result.report_json)["profile"];
    }
    for (double ev : {-4., -2., 0., 2., 4.}) for (double relative_c : {0., .05, .1, .25, .6}) {
      for (int h = 0; h < 360; h += 15) {
        if (relative_c == 0 && h != 0) continue;
        const double angle = h * std::acos(-1.) / 180;
        auto rgb = dfee::character_oklab_to_scene({.55, .55 * relative_c * std::cos(angle), .55 * relative_c * std::sin(angle)});
        const double y = .288 * rgb[0] + .7119 * rgb[1] + .0001 * rgb[2];
        require(y > 0, "Authored atlas direction has nonpositive luminance");
        for (auto& channel : rgb) channel *= .18 * std::exp2(ev) / y;
        const auto t = dfee::trace_character_sample({float(rgb[0]),float(rgb[1]),float(rgb[2])}, p);
        (std::string(name).starts_with("curve01-") ? curve_atlas : tuning ? tuning_atlas : portra_atlas).push_back({{"recipe", name}, {"input_y_ev", ev}, {"input_relative_chroma", relative_c},
          {"hue_degrees", h}, {"input", t.input}, {"exposed", t.exposed}, {"toned", t.toned},
          {"chroma_mapped", t.chroma_mapped}, {"density_mapped", t.density_mapped}, {"output", t.output}});
      }
    }
  }
  Json finished_tone_controls = Json::object();
  for (const auto& name : {"identity", "portra800-authored-v3", "curve01-off", "curve01-gentle", "curve01-standard", "curve01-firm", "finished-tone01"}) {
    const auto p = character_recipe(name);
    const dfee::MonotoneResponse curve(p.tone_ev_curve, true);
    auto tone_only = p;
    tone_only.zones = {};
    Json samples = Json::array(), joins = Json::array();
    for (int i = 0; i <= 256; ++i) {
      const double ev = -16 + i*.125, epsilon = 1e-5;
      const float gray = float(.18*std::exp2(ev));
      const auto t = dfee::trace_character_sample({gray,gray,gray},p);
      const auto tone = dfee::trace_character_sample({gray,gray,gray},tone_only);
      samples.push_back({{"input_ev",ev},{"output_ev",curve(ev)},{"derivative",curve.derivative(ev)},
          {"finite_difference",(curve(ev+epsilon)-curve(ev-epsilon))/(2*epsilon)},
          {"input",t.input},{"exposed",t.exposed},{"toned",t.toned},{"chroma_mapped",t.chroma_mapped},
          {"density_mapped",t.density_mapped},{"output",t.output},{"tone_only_output",tone.output}});
    }
    for (const auto& knot : p.tone_ev_curve)
      joins.push_back({{"input_ev",knot[0]},{"value",curve(knot[0])},
          {"left_derivative",curve.derivative(knot[0]-1e-7)},
          {"derivative",curve.derivative(knot[0])},{"right_derivative",curve.derivative(knot[0]+1e-7)}});
    auto& controls = std::string(name) == "finished-tone01" ? finished_tone_controls : curve_controls;
    controls[name] = {{"profile",Json::parse(dfee::render_character(input_scene,black_analysis,p).report_json)["profile"]},
        {"samples",samples},{"joins",joins},{"tail_policy","unit_slope_linear_extrapolation"},
        {"evidence","authored_scene_look_not_physical_density"}};
  }
  return {
      {"schema", "dfee.float-raw-controls.v1"}, {"portra_color_atlas", portra_atlas},
      {"portra_v3_atlas", tuning_atlas}, {"portra_v3_profiles", tuning_profiles},
      {"curve01_atlas",curve_atlas},{"curve01_controls",curve_controls},
      {"finished_tone_controls",finished_tone_controls},
      {"status", "complete"},
      {"response_atlas_evidence", "authored_engine_controls_not_film_measurements"}, {"response_atlas", atlas},
      {"tests",
       {"above_one_without_integer_transport",
        "metadata_survives_intentional_cancel", "exact_cfa_phase",
        "invalid_callback_rejected", "shape_rejected",
        "source_mutation_rejected", "negative_rejected", "nonfinite_rejected",
        "callback_exception_rejected", "shared_black_correction_exact",
        "descriptor_parser_to_contract", "applied_threshold_mismatch_rejected",
        "authored_portra_black", "authored_portra_exposure_hue_sweep"}}};
}
void write_scene(const fs::path &path, const cv::Mat &rgb) {
  cv::Mat bgr;
  cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
  require(cv::imwrite(path.string(), bgr), "PFM write failed");
  const auto restored = cv::imread(path.string(), cv::IMREAD_UNCHANGED);
  require(restored.type() == bgr.type() && restored.size() == bgr.size() &&
              cv::norm(restored, bgr, cv::NORM_INF) == 0,
          "PFM readback changed scene data");
}
dfee::CharacterProfile character_recipe(const std::string& name) {
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "10")
      return dfee::authored_gold200_v10(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "09")
      return dfee::authored_gold200_v9(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "08")
      return dfee::authored_gold200_v8(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "07")
      return dfee::authored_gold200_v7(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "06")
      return dfee::authored_gold200_v6(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "05")
      return dfee::authored_gold200_v5(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "04")
      return dfee::authored_gold200_v4(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "03")
      return dfee::authored_gold200_v3(control);
  for (const auto& control : {"cast", "palette", "combined"})
    if (name == std::string("gold200-") + control + "02")
      return dfee::authored_gold200_v2(control);
  for (const auto& control : {"identity", "tone", "palette", "cast-off", "full"})
    if (name == std::string("gold200-") + control + "01")
      return dfee::authored_gold200(control);
  if (name == "kodachrome64-response-shadow01") return dfee::authored_kodachrome64_response01("shadow");
  if (name == "kodachrome64-response-upper01") return dfee::authored_kodachrome64_response01("upper");
  if (name == "kodachrome64-response-balanced01") return dfee::authored_kodachrome64_response01("balanced");
  if (name == "kodachrome64-character02") return dfee::authored_kodachrome64_character02();
  for (const auto& control : {"baseline", "tone", "color", "combined"})
    if (name == std::string("kodachrome64-punch-") + control + "01")
      return dfee::authored_kodachrome64_punch01(control);
  for (const auto& control : {"baseline", "tone", "color", "combined"})
    if (name == std::string("kodachrome64-punch-") + control + "02")
      return dfee::authored_kodachrome64_punch02(control);
  if (name == "kodachrome64-body01") return dfee::authored_kodachrome64_body("body");
  if (name == "kodachrome64-body-mild01") return dfee::authored_kodachrome64_body("body-mild");
  if (name == "kodachrome64-shoulder-mild01") return dfee::authored_kodachrome64_shoulder("mild");
  if (name == "kodachrome64-shoulder-firm01") return dfee::authored_kodachrome64_shoulder("firm");
  if (name == "kodachrome64-character01") return dfee::authored_kodachrome64_character01();
  if (name == "kodachrome64-palette01") return dfee::authored_kodachrome64_color_control("palette");
  if (name == "kodachrome64-depth01") return dfee::authored_kodachrome64_color_control("depth");
  if (name == "kodachrome64-tone01") return dfee::authored_kodachrome64_tone01();
  if (name == "finished-tone01") return dfee::authored_finished_tone01();
  if (name == "depth02-zero") return dfee::authored_depth02(0);
  if (name == "depth02-half") return dfee::authored_depth02(.5);
  if (name.starts_with("curve01-")) return dfee::authored_curve01(name.substr(8));
  if (name == "portra800-authored-v3" || name == "portra800-v3-hue" || name == "portra800-v3-chroma") {
    const auto v3 = dfee::authored_portra800_v3();
    auto p = dfee::authored_portra800_v2();
    for (int z = 0; z < 3; ++z) {
      if (name != "portra800-v3-chroma") p.zones[z].hue_shift_degrees = v3.zones[z].hue_shift_degrees;
      if (name != "portra800-v3-hue") {
        p.zones[z].hue_chroma_gain = v3.zones[z].hue_chroma_gain;
        p.zones[z].relative_chroma_curve = v3.zones[z].relative_chroma_curve;
      }
    }
    p.id = name == "portra800-authored-v3" ? v3.id : "authored:" + name;
    p.validate();
    return p;
  }
  if (name == "portra800-authored-v2" || name == "portra800-v2-palette" || name == "portra800-v2-tone") {
    auto p = dfee::authored_portra800_v2();
    if (name == "portra800-v2-palette") { p.tone_ev_curve.clear(); p.id += ":palette-only"; }
    if (name == "portra800-v2-tone") { p.zones = {}; p.id += ":tone-only"; }
    return p;
  }
  if (name == "foundation-tone" || name == "foundation-density" || name == "foundation-chroma" || name == "foundation-combined") {
    dfee::CharacterProfile p;
    p.id = "authored:" + name + ".v1";
    if (name == "foundation-tone" || name == "foundation-combined")
      p.tone_ev_curve = {{-12,-12},{-8,-8.4},{-4,-4.3},{0,0},{4,3.7},{8,7.6},{12,12}};
    for (auto& z : p.zones) {
      if (name == "foundation-density" || name == "foundation-combined") {
        z.hue_lightness_ev[0] = -.3; z.hue_lightness_ev[3] = -.4; z.hue_lightness_ev[8] = -.75;
      }
      if (name == "foundation-chroma" || name == "foundation-combined")
        z.relative_chroma_curve = {{0,0},{.05,.07},{.15,.22},{.3,.36},{.6,.53},{1,.7},{2,1.4}};
    }
    p.validate();
    return p;
  }
  require(name == "identity" || name == "gain" || name == "hue" || name == "compression"
      || name == "cast" || name == "combined" || name == "portra800-authored-v1", "Unknown authored character recipe");
  dfee::CharacterProfile p;
  if (name == "portra800-authored-v1") {
    // Authored photographic interpretation, not measured layer chemistry or a shipping preset.
    p.id = "authored:portra800-character.v1";
    for (int z = 0; z < 3; ++z) {
      auto& c = p.zones[z];
      c.chroma_gain = std::array<double, 3>{1.06, 1.16, 1.02}[z];
      c.hue_chroma_gain = {1.02, 1.04, 1.02, .98, .92, .94, .98, 1.01, 1.04, 1.02, .98, 1.0};
      c.hue_shift_degrees = {1., -1., 0., -2., -4., -3., -1., 0., -2., -2., 0., 1.};
      c.compression_strength = std::array<double, 3>{.6, .9, 1.4}[z];
      c.compression_threshold = std::array<double, 3>{.28, .26, .24}[z];
      c.cast_per_lightness = std::array<std::array<double, 2>, 3>{{{-.001, -.001}, {.0015, .0035}, {.0005, .002}}}[z];
    }
    p.validate();
    return p;
  }
  p.id = "authored:control-" + name + ".v1";
  for (int z = 0; z < 3; ++z) {
    auto& c = p.zones[z];
    if (name == "gain" || name == "combined") {
      c.chroma_gain = std::array<double, 3>{1.12, 1.25, 1.08}[z];
      c.hue_chroma_gain[4] = 1.1;
      c.hue_chroma_gain[8] = 1.08;
    }
    if (name == "hue" || name == "combined") {
      c.hue_shift_degrees[1] = 8;
      c.hue_shift_degrees[8] = -10;
    }
    if (name == "compression" || name == "combined") {
      c.compression_strength = std::array<double, 3>{.8, 1.5, 2}[z];
      c.compression_threshold = .12;
    }
    if (name == "cast" || name == "combined")
      c.cast_per_lightness = std::array<std::array<double, 2>, 3>{{{-.003, -.008}, {.005, .004}, {.003, .008}}}[z];
  }
  return p;
}

Json emit_character(const dfee::SceneInput& scene, const dfee::SceneAnalysis& analysis,
    const Json& request, const fs::path& output, const std::vector<std::array<int, 4>>& regions) {
  struct Variant { std::string key, recipe, suffix; double ev; Json spatial = nullptr; };
  std::vector<Variant> variants;
  const bool explicit_variants = request.contains("variants");
  if (explicit_variants) {
    require(!request.contains("recipes") && !request.contains("exposure_brackets") && !request.contains("film_ev"),
        "Explicit variants cannot be combined with legacy recipe controls");
    const auto& list = request.at("variants");
    require(list.is_array() && !list.empty() && list.size() <= 6, "Invalid explicit variant count");
    std::vector<std::string> keys;
    for (const auto& item : list) {
      const auto key = item.at("id").get<std::string>();
      require(!key.empty() && key.size() <= 40 && std::ranges::all_of(key, [](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; }), "Invalid variant ID");
      require(std::find(keys.begin(), keys.end(), key) == keys.end(), "Duplicate variant ID");
      keys.push_back(key);
      variants.push_back({key, item.at("recipe").get<std::string>(), "", item.at("film_ev").get<double>()});
      variants.back().spatial = item.value("spatial", Json(nullptr));
    }
  } else {
    const auto names = request.at("recipes").get<std::vector<std::string>>();
    require(!names.empty() && names.size() <= 6, "Invalid character recipe count");
    auto unique = names;
    std::sort(unique.begin(), unique.end());
    require(std::adjacent_find(unique.begin(), unique.end()) == unique.end(), "Duplicate character recipe");
    const bool brackets = request.value("exposure_brackets", false);
    for (int b = 0; b < (brackets ? 3 : 1); ++b) for (const auto& name : names)
      variants.push_back({name, name, brackets ? "-ev" + std::to_string(b) : "", request.value("film_ev", 0.) + b});
  }
  for (const auto& v : variants) {
    require(std::isfinite(v.ev) && std::abs(v.ev) <= 16, "Invalid variant film EV");
    character_recipe(v.recipe).validate();
  }
  const int edge = request.value("long_edge", 768), crop_edge = request.value("crop_edge", 256);
  require(edge >= 16 && edge <= 1024 && crop_edge >= 16 && crop_edge <= 384, "Invalid offline character grid limit");
  Json reports = Json::array();
    for (const auto& variant : variants) {
      const auto& name = variant.recipe;
      const auto profile = character_recipe(name);
      std::optional<dfee::SceneInput> spatial_scene;
      if (!variant.spatial.is_null()) {
        const auto& j = variant.spatial;
        require(j.is_object() && j.size() == 6, "Expected six explicit spatial controls");
        dfee::SceneSpatialControls controls;
        controls.bloom_fraction = j.at("bloom_fraction").get<double>();
        controls.bloom_sigma_mm = j.at("bloom_sigma_mm").get<double>();
        controls.halation_gain = j.at("halation_gain").get<double>();
        controls.halation_sigma_mm = j.at("halation_sigma_mm").get<double>();
        controls.return_color = j.at("return_color").get<std::array<double, 3>>();
        controls.frame_mm = j.at("frame_mm").get<std::array<double, 2>>();
        std::clog << "spatial:full-frame:" << variant.key << ":start\n";
        spatial_scene = dfee::apply_scene_spatial(scene, controls, variant.ev);
      }
      const auto spatial_analysis = spatial_scene
          ? std::optional(dfee::analyze_scene(*spatial_scene)) : std::nullopt;
      const auto& active_scene = spatial_scene ? *spatial_scene : scene;
      const auto& active_analysis = spatial_analysis ? *spatial_analysis : analysis;
      const double character_ev = spatial_scene ? 0 : variant.ev;
      for (std::size_t r = 0; r <= std::min<std::size_t>(2, regions.size()); ++r) {
        dfee::CharacterGrid grid;
        grid.max_edge = edge;
        const std::string region = r == 0 ? "overview" : "crop" + std::to_string(r - 1);
        if (r) {
          const auto& box = regions[r - 1];
          grid = {box[0], box[1], box[2], box[3], crop_edge};
        }
        std::clog << "character:render:" << name << ":" << region << ":start\n";
        auto result = dfee::render_character(active_scene, active_analysis, profile, grid, character_ev);
        const auto filename = "character-" + variant.key + "-" + region + variant.suffix + ".pfm";
        cv::Mat image(result.rgb.height, result.rgb.width, CV_32FC3, result.rgb.pixels.data());
        write_scene(output / filename, image);
        Json report = Json::parse(result.report_json);
        report["recipe"] = name; report["region"] = region; report["filename"] = filename;
        if (explicit_variants) report["variant"] = variant.key;
        if (!variant.spatial.is_null()) {
          report["requested_film_ev"] = variant.ev;
          report["spatial_scene"] = Json::parse(active_scene.report_json());
          report["spatial_analysis"] = Json::parse(active_analysis.report_json());
        }
        if ((r == 0 && request.value("trace_samples", false))
            || (r > 0 && request.value("trace_crop_samples", false))) {
          const auto source = dfee::render_character(active_scene, active_analysis, {}, grid, 0);
          Json samples = Json::array();
          for (double fy : {.2, .5, .8}) for (double fx : {.2, .5, .8}) {
            const int x = int(std::lround(fx * (source.rgb.width - 1))), y = int(std::lround(fy * (source.rgb.height - 1)));
            std::array<float, 3> pixel{};
            for (int c = 0; c < 3; ++c) pixel[c] = source.rgb.at(x, y, c);
            const auto t = dfee::trace_character_sample(pixel, profile, character_ev);
            for (int c = 0; c < 3; ++c) require(t.output[c] == result.rgb.at(x, y, c), "Trace/image mismatch");
            samples.push_back({{"proxy_xy", {x,y}}, {"input", t.input}, {"exposed", t.exposed},
              {"toned", t.toned}, {"chroma_mapped", t.chroma_mapped}, {"density_mapped", t.density_mapped},
              {"output", t.output}, {"unsupported_color_bypass", t.unsupported_color_bypass}});
          }
          report["sample_traces"] = samples;
        }
        reports.push_back(report);
        std::clog << "character:render:" << name << ":" << region << ":done\n";
      }
    }
  return reports;
}

Json evaluate(const fs::path &input, const fs::path &output, dfee::dcp::SceneColorRoute route) {
  Json response, header;
  dfee::dcp::FloatMosaicReference settings;
  settings.process = [&](const cv::Mat &cfa, const std::string &context) {
    header = Json::parse(context);
    const auto selection = dfee::select_scene_highlights_from_capture(context);
    header["default_highlight_selection"] = {
        {"selector", "observed_plateau_else_nominal_v1"},
        {"policy", policy_name(selection.policy)}, {"threshold", selection.threshold},
        {"ineligibility_reasons", selection.ineligibility_reasons}};
    dfee::dcp::RawInput sample;
    sample.camera = cv::Mat(1, 1, CV_32FC3, cv::Scalar(0, 0, 0));
    sample.make = header.at("make");
    sample.model = header.at("model");
    sample.unique_camera_model = header.at("unique_camera_model");
    const auto multipliers =
        header.at("camera_multipliers").get<std::array<double, 3>>();
    for (int c = 0; c < 3; ++c) {
      require(std::isfinite(multipliers[c]) && multipliers[c] > 0,
              "Unusable as-shot WB");
      sample.neutral[c] = multipliers[1] / multipliers[c];
    }
    const auto path = dfee::dcp::find_adobe_standard(
        sample.unique_camera_model, sample.make, sample.model, nullptr, "v2");
    require(path.has_value(), "Installed technical DCP unavailable");
    const auto profile = dfee::dcp::load_dcp(*path);
    require(profile.has_value(), "Technical DCP cannot be loaded");
    const auto characterization =
        dfee::dcp::develop_scene_linear(sample, *profile, 0, route);
    header["technical_context"] = Json::parse(characterization.context_json);
    header["protocol"] = "dfee.float-raw-ipc.v1";
    const auto line = header.dump() + '\n';
    require(std::fwrite(line.data(), 1, line.size(), stdout) == line.size(),
            "IPC header write failed");
    require(cfa.isContinuous() &&
                std::fwrite(cfa.data, sizeof(float), cfa.total(), stdout) ==
                    cfa.total() &&
                !std::fflush(stdout),
            "IPC CFA write failed");
    std::string request;
    for (int ch; (ch = std::fgetc(stdin)) != '\n';) {
      require(ch != EOF && request.size() < 65536, "Malformed IPC request");
      request.push_back(static_cast<char>(ch));
    }
    response = Json::parse(request);
    require(response.at("protocol") == "dfee.float-raw-ipc.v1",
            "IPC response protocol mismatch");
    cv::Mat rgb(cfa.size(), CV_32FC3);
    const auto expected = rgb.total()*3;
    errno = 0;
    const auto received = std::fread(rgb.data,sizeof(float),expected,stdin);
    const auto read_errno = errno;
    require(received == expected, "Truncated IPC float RGB payload: floats=" + std::to_string(received)
        + "/" + std::to_string(expected) + " errno=" + std::to_string(read_errno)
        + " ferror=" + std::to_string(std::ferror(stdin)) + " feof=" + std::to_string(std::feof(stdin)));
    require(std::fgetc(stdin) == EOF, "Excess IPC float RGB payload after expected floats=" + std::to_string(expected));
    return rgb;
  };
  std::string error;
  const auto decoded =
      dfee::dcp::decode_raw_float_reference(input, settings, error);
  require(decoded.has_value(), error);
  const auto profile_path = dfee::dcp::find_adobe_standard(
      decoded->unique_camera_model, decoded->make, decoded->model, nullptr,
      "v2");
  require(profile_path.has_value(), "Technical DCP disappeared");
  const auto profile = dfee::dcp::load_dcp(*profile_path);
  require(profile.has_value(), "Technical DCP cannot be reloaded");
  auto scene = dfee::dcp::develop_scene_linear(*decoded, *profile, 0, route);
  require(Json::parse(scene.context_json).at("camera_to_working_matrix") ==
              header.at("technical_context").at("camera_to_working_matrix"),
          "Characterization changed between capture and viewing");
  require(Json::parse(scene.context_json).at("profile") == header.at("technical_context").at("profile"),
          "Technical profile changed during external processing");
  const bool reports_only = response.value("reports_only", false);
  require(!reports_only || response.contains("scene_input_descriptor"), "Reports-only requires scene contract");
  const auto regions = response.at("regions").get<std::vector<std::array<int, 4>>>();
  require(reports_only ? regions.empty() : (!regions.empty() && regions.size() <= 4),
          "Invalid IPC review regions");
  if (!reports_only) {
    cv::Mat overview;
    const int technical_edge = response.value("technical_long_edge", 1024);
    require(technical_edge >= 16 && technical_edge <= 2048, "Invalid technical proxy long edge");
    const double factor =
        std::min(1.0, double(technical_edge) / std::max(scene.rgb.cols, scene.rgb.rows));
    cv::resize(scene.rgb, overview, {}, factor, factor, cv::INTER_AREA);
    write_scene(output / "overview.pfm", overview);
    for (std::size_t i = 0; i < regions.size(); ++i) {
      const auto &r = regions[i];
      const cv::Rect rect(r[0], r[1], r[2], r[3]);
      require(rect.width > 0 && rect.height > 0 && rect.area() <= 512 * 512 &&
                  (rect & cv::Rect(0, 0, scene.rgb.cols, scene.rgb.rows)) == rect,
              "Invalid crop extent");
      write_scene(output / ("crop" + std::to_string(i) + ".pfm"), scene.rgb(rect));
    }
  }
  Json result = {{"schema", "dfee.float-raw-case.v1"},
          {"status", "complete"},
          {"decode_context", Json::parse(decoded->decode_context_json)},
          {"scene_context", Json::parse(scene.context_json)},
          {"shape", {scene.rgb.rows, scene.rgb.cols, 3}},
          {"regions", regions},
          {"overview_order", reports_only ? "not_generated_reports_only" :
           "AREA linear reduction then viewing; native crops not reduced"},
          {"reports_only", reports_only},
          {"no_film", true},
          {"app_changed", false}};
  if (response.contains("scene_input_descriptor")) {
    std::clog << "scene_input:validate:start\n";
    const auto input_scene = dfee::make_scene_input(std::move(scene),
        scene_descriptor(response.at("scene_input_descriptor")));
    result["scene_input"] = Json::parse(input_scene.report_json());
    const auto summary = input_scene.exposure_summary();
    const auto nullable = [](const std::optional<double>& value) -> Json {
      return value ? Json(*value) : Json(nullptr);
    };
    result["exposure_summary"] = {{"schema", summary.schema}, {"algorithm", summary.algorithm},
        {"pixel_revision", summary.pixel_revision}, {"status", summary.status},
        {"working_space", summary.working_space}, {"width", summary.width}, {"height", summary.height},
        {"scene_exposure_ev", summary.scene_exposure_ev}, {"positive_samples", summary.positive_samples},
        {"excluded_nonpositive", summary.excluded_nonpositive}, {"minimum_ev", nullable(summary.minimum_ev)},
        {"maximum_ev", nullable(summary.maximum_ev)}, {"mean_ev", nullable(summary.mean_ev)}};
    std::clog << "scene_analysis:compute:start\n";
    const auto analysis = dfee::analyze_scene(input_scene);
    result["film_analysis"] = Json::parse(analysis.report_json());
    result["scene_input"]["optional_analysis_attached"] = true;
    if (response.contains("character")) {
      require(!reports_only, "Character images cannot be requested in reports-only mode");
      result["character"] = emit_character(input_scene, analysis, response.at("character"), output, regions);
      result["character_outputs_separate_from_technical_proxies"] = true;
    }
    std::clog << "scene_analysis:compute:done\n";
    std::clog << "scene_input:validate:done\n";
  }
  return result;
}
} // namespace
int main(int argc, char **argv) {
  try {
    static_assert(sizeof(float) == 4 &&
                  std::endian::native == std::endian::little);
    require(argc == 3 || argc == 5, "Usage: dfee_float_raw_reference RAW NEW_OUTPUT "
                       "[--camera-color profile-matrix|inverse-color-matrix] | "
                       "--self-test NEW_OUTPUT");
    auto route = dfee::dcp::SceneColorRoute::ProfileMatrix;
    if (argc == 5) {
      require(std::string(argv[1]) != "--self-test" && std::string(argv[3]) == "--camera-color",
              "Expected --camera-color for RAW evaluation");
      const std::string name(argv[4]);
      require(name == "profile-matrix" || name == "inverse-color-matrix", "Unknown camera-color route");
      if (name == "inverse-color-matrix") route = dfee::dcp::SceneColorRoute::InverseColorMatrix;
    }
    const fs::path output = fs::absolute(argv[2]);
    require(!fs::exists(output), "Output must be new");
    fs::create_directory(output);
    dfee::research::check_storage(output);
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    const auto report = std::string(argv[1]) == "--self-test"
                            ? self_test()
                            : evaluate(argv[1], output, route);
    std::ofstream file(output / "report.json");
    file << report.dump(2) << '\n';
    file.close();
    require(bool(file), "Report write failed");
    std::cerr << "float_raw:complete:" << output << '\n';
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "float_raw:failed:" << error.what() << '\n';
    return 1;
  }
}
