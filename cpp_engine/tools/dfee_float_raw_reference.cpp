// Offline shared-decoder IPC adapter. No upstream GPL kernel is linked here.
#include "dfee/dcp_developer.hpp"
#include "research_storage.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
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
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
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
  return {
      {"schema", "dfee.float-raw-controls.v1"},
      {"status", "complete"},
      {"tests",
       {"above_one_without_integer_transport",
        "metadata_survives_intentional_cancel", "exact_cfa_phase",
        "invalid_callback_rejected", "shape_rejected",
        "source_mutation_rejected", "negative_rejected", "nonfinite_rejected",
        "callback_exception_rejected", "shared_black_correction_exact"}}};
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
Json evaluate(const fs::path &input, const fs::path &output) {
  Json response, header;
  dfee::dcp::FloatMosaicReference settings;
  settings.process = [&](const cv::Mat &cfa, const std::string &context) {
    header = Json::parse(context);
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
        dfee::dcp::develop_scene_linear(sample, *profile, 0);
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
    require(std::fread(rgb.data, sizeof(float), rgb.total() * 3, stdin) ==
                    rgb.total() * 3 &&
                std::fgetc(stdin) == EOF,
            "Malformed IPC float RGB payload");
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
  const auto scene = dfee::dcp::develop_scene_linear(*decoded, *profile, 0);
  require(Json::parse(scene.context_json).at("camera_to_working_matrix") ==
              header.at("technical_context").at("camera_to_working_matrix"),
          "Characterization changed between capture and viewing");
  cv::Mat overview;
  const double factor =
      std::min(1.0, 1024.0 / std::max(scene.rgb.cols, scene.rgb.rows));
  cv::resize(scene.rgb, overview, {}, factor, factor, cv::INTER_AREA);
  write_scene(output / "overview.pfm", overview);
  const auto regions =
      response.at("regions").get<std::vector<std::array<int, 4>>>();
  require(!regions.empty() && regions.size() <= 4,
          "Invalid IPC review regions");
  for (std::size_t i = 0; i < regions.size(); ++i) {
    const auto &r = regions[i];
    const cv::Rect rect(r[0], r[1], r[2], r[3]);
    require(rect.width > 0 && rect.height > 0 && rect.area() <= 512 * 512 &&
                (rect & cv::Rect(0, 0, scene.rgb.cols, scene.rgb.rows)) == rect,
            "Invalid crop extent");
    write_scene(output / ("crop" + std::to_string(i) + ".pfm"),
                scene.rgb(rect));
  }
  return {{"schema", "dfee.float-raw-case.v1"},
          {"status", "complete"},
          {"decode_context", Json::parse(decoded->decode_context_json)},
          {"scene_context", Json::parse(scene.context_json)},
          {"shape", {scene.rgb.rows, scene.rgb.cols, 3}},
          {"regions", regions},
          {"overview_order",
           "AREA linear reduction then viewing; native crops not reduced"},
          {"no_film", true},
          {"app_changed", false}};
}
} // namespace
int main(int argc, char **argv) {
  try {
    static_assert(sizeof(float) == 4 &&
                  std::endian::native == std::endian::little);
    require(argc == 3, "Usage: dfee_float_raw_reference RAW NEW_OUTPUT | "
                       "--self-test NEW_OUTPUT");
    const fs::path output = fs::absolute(argv[2]);
    require(!fs::exists(output), "Output must be new");
    fs::create_directory(output);
    dfee::research::check_storage(output);
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    const auto report = std::string(argv[1]) == "--self-test"
                            ? self_test()
                            : evaluate(argv[1], output);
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
