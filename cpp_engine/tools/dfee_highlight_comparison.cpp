// Offline comparison only: unchanged technical and Adobe-compatible developers.
#include "dfee/dcp_developer.hpp"
#include "research_storage.hpp"
#include <libraw/libraw.h>
#include <nlohmann/json.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

Json rgb(cv::Vec3f p) { return {p[0], p[1], p[2]}; }

struct Selection {
    std::array<std::uint64_t, 3> at_ceiling{};
    std::uint64_t any = 0, all = 0;
    std::vector<cv::Point> points;
};

Selection select(const cv::Mat& camera) {
    require(camera.type() == CV_32FC3 && camera.rows >= 384 && camera.cols >= 384,
        "comparison requires full-size finite camera RGB at least 384 square");
    require(cv::checkRange(camera, true, nullptr, 0, 1e6), "invalid camera values");
    Selection result;
    cv::Mat mask = cv::Mat::zeros(camera.size(), CV_8U);
    cv::Mat any = mask.clone();
    for (int y = 0; y < camera.rows; ++y) for (int x = 0; x < camera.cols; ++x) {
        const auto p = camera.at<cv::Vec3f>(y,x);
        int n = 0;
        for (int c = 0; c < 3; ++c) { result.at_ceiling[c] += p[c] >= 1; n += p[c] >= 1; }
        result.any += n > 0; result.all += n == 3;
        any.at<uchar>(y,x) = n ? 255 : 0;
        mask.at<uchar>(y,x) = n == 3 ? 255 : 0;
    }
    if (!result.all) mask = std::move(any);
    if (!result.any) {
        cv::Mat maximum;
        std::vector<cv::Mat> channels;
        cv::split(camera, channels);
        cv::max(channels[0], channels[1], maximum); cv::max(maximum, channels[2], maximum);
        cv::Point point;
        cv::minMaxLoc(maximum, nullptr, nullptr, nullptr, &point);
        result.points.push_back(point);
        return result;
    }
    cv::Mat labels, stats, centres;
    const int count = cv::connectedComponentsWithStats(mask, labels, stats, centres, 8, CV_32S);
    std::vector<int> order(count - 1);
    std::iota(order.begin(), order.end(), 1);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return stats.at<int>(a, cv::CC_STAT_AREA) > stats.at<int>(b, cv::CC_STAT_AREA);
    });
    for (int i = 0; i < std::min(3, int(order.size())); ++i) {
        const int component = order[i];
        const cv::Rect rect(stats.at<int>(component,0),stats.at<int>(component,1),
            stats.at<int>(component,2),stats.at<int>(component,3));
        const cv::Point2d centre(centres.at<double>(component,0), centres.at<double>(component,1));
        double distance = std::numeric_limits<double>::infinity();
        cv::Point chosen;
        for (int y = rect.y; y < rect.br().y; ++y) for (int x = rect.x; x < rect.br().x; ++x) {
            if (labels.at<int>(y,x) != component) continue;
            const double d = (x-centre.x)*(x-centre.x) + (y-centre.y)*(y-centre.y);
            if (d < distance) { distance = d; chosen = {x,y}; }
        }
        result.points.push_back(chosen);
    }
    return result;
}

void write(const fs::path& directory, const std::string& name, const cv::Mat& image, bool bgr = false) {
    dfee::research::check_storage(directory, image.total() * image.elemSize() + 4096);
    cv::Mat storage;
    if (bgr) storage = image; else cv::cvtColor(image, storage, cv::COLOR_RGB2BGR);
    require(cv::imwrite((directory / name).string(), storage), "float comparison write failed");
    const auto restored = cv::imread((directory / name).string(), cv::IMREAD_UNCHANGED);
    require(restored.type() == storage.type() && restored.size() == storage.size() &&
        cv::norm(restored, storage, cv::NORM_INF) == 0, "comparison float round trip failed");
}

void run(const fs::path& root, const fs::path& source, const fs::path& output) {
    require(fs::is_regular_file(source) && !fs::exists(output), "source missing or output exists");
    dfee::research::check_storage(output, 32ULL * 1024 * 1024);
    require(fs::create_directory(output), "cannot create fresh comparison directory");
    std::string error;
    auto raw = dfee::dcp::decode_raw(source, false, error, true);
    require(raw.has_value(), error);
    const auto profile_path = dfee::dcp::find_adobe_standard(raw->unique_camera_model, raw->make, raw->model, nullptr, "v2");
    auto profile = profile_path ? dfee::dcp::load_dcp(*profile_path) : raw->fallback_profile;
    if (!profile) profile = raw->fallback_profile;
    require(profile.has_value(), "missing technical profile");
    auto technical = dfee::dcp::develop_scene_linear(*raw, *profile);
    const auto selected = select(raw->camera);
    Json report{{"schema", "dfee.highlight-comparison-input.v1"}, {"status", "running"},
        {"source", source.string()}, {"width", raw->camera.cols}, {"height", raw->camera.rows},
        {"context", Json::parse(technical.context_json)}, {"camera_ceiling_rgb", selected.at_ceiling},
        {"camera_pixels_any_ceiling", selected.any}, {"camera_pixels_all_ceiling", selected.all},
        {"selection", selected.all ? "largest_all_processing_ceiling_components" : selected.any
            ? "largest_any_processing_ceiling_components" : "largest_decoded_channel_value"},
        {"selection_is_sensor_saturation_detection", false}, {"film_applied", false},
        {"scene_ev", 0}, {"crops", Json::array()}};
    std::vector<cv::Rect> rectangles;
    for (const auto point : selected.points) {
        const cv::Rect rect(std::clamp(point.x-192,0,raw->camera.cols-384),
            std::clamp(point.y-192,0,raw->camera.rows-384),384,384);
        const auto filename = "crop_" + std::to_string(rectangles.size()) + "_technical.pfm";
        rectangles.push_back(rect);
        write(output, filename, technical.rgb(rect));
        report["crops"].push_back({{"point_xy", {point.x,point.y}}, {"rect_xywh", {rect.x,rect.y,384,384}},
            {"camera_rgb", rgb(raw->camera.at<cv::Vec3f>(point))},
            {"technical_prophoto", rgb(technical.rgb.at<cv::Vec3f>(point))}, {"technical", filename}});
    }
    const double scale = std::min(1., 1024. / std::max(raw->camera.cols,raw->camera.rows));
    cv::Mat overview;
    cv::resize(technical.rgb, overview, {}, scale, scale, cv::INTER_AREA);
    write(output,"technical_overview.pfm",overview);
    raw.reset(); technical.rgb.release(); overview.release();
    std::clog << "highlight_comparison:adobe:start\n";
    dfee::dcp::DeveloperSettings settings;
    settings.exposure_table = root / "profiles/raw/baseline_exposure.yaml";
    auto adobe = dfee::dcp::develop_raw_file(source, settings, false, error);
    require(adobe.has_value(), error);
    require(adobe->srgb.cols == report["width"] && adobe->srgb.rows == report["height"], "developer geometry differs");
    report["adobe_profile"] = adobe->profile_source;
    report["adobe_exposure_ev"] = adobe->exposure_ev;
    report["adobe_storage"] = "already_srgb_encoded_no_second_encoding";
    for (int i = 0; i < int(rectangles.size()); ++i) {
        const auto filename = "crop_" + std::to_string(i) + "_adobe.pfm";
        write(output,filename,adobe->srgb(rectangles[i]),true);
        report["crops"][i]["adobe"] = filename;
        const auto point = report["crops"][i]["point_xy"].get<std::array<int,2>>();
        const auto bgr = adobe->srgb.at<cv::Vec3f>(point[1],point[0]);
        report["crops"][i]["adobe_encoded_rgb"] = {bgr[2],bgr[1],bgr[0]};
    }
    cv::resize(adobe->srgb,overview,{},scale,scale,cv::INTER_AREA);
    write(output,"adobe_overview.pfm",overview,true);
    report["status"] = "complete";
    std::ofstream stream(output / "report.json");
    stream << report.dump(2) << '\n'; stream.close();
    require(bool(stream), "comparison report write failed");
}
#include "libraw_highlight_methods.hpp"
#include "libraw_highlight_qualification.hpp"
} // namespace

int main(int argc, char** argv) {
    cv::setNumThreads(1);
    try {
        if (argc == 2 && std::string(argv[1]) == "--self-test") {
            cv::Mat image = cv::Mat::zeros(384,384,CV_32FC3);
            image(cv::Rect(10,10,8,8)).setTo(cv::Scalar(1,1,1));
            image(cv::Rect(60,60,4,4)).setTo(cv::Scalar(1,1,1));
            const auto selection = select(image);
            require(selection.all == 80 && selection.points.size() == 2 && selection.points[0] == cv::Point(13,13),
                "component selection test failed");
            image.setTo(cv::Scalar(.2,.4,.6));
            const auto no_clip = select(image);
            require(!no_clip.any && no_clip.points.size() == 1, "unclipped selection failed");
            std::cout << "highlight comparison deterministic selection tests passed\n";
            method_eval::self_test();
        } else if (argc == 3 && std::string(argv[1]) == "--qualify-self-test") {
            const auto output = fs::absolute(argv[2]);
            require(!fs::exists(output), "synthetic qualification output exists");
            dfee::research::check_storage(output);
            require(fs::create_directory(output), "cannot create qualification output");
            method_eval::save(output / "report.json", highlight_qualification::synthetic());
        } else if (argc == 5 && std::string(argv[4]) == "--qualify") {
            highlight_qualification::run(fs::absolute(argv[2]),fs::absolute(argv[3]));
        } else if (argc == 3 && std::string(argv[1]) == "--methods-self-test") {
            const auto output = fs::absolute(argv[2]);
            require(!fs::exists(output), "synthetic output exists");
            dfee::research::check_storage(output);
            require(fs::create_directory(output), "cannot create synthetic output");
            method_eval::save(output / "report.json", method_eval::self_test());
        } else if (argc == 5 && std::string(argv[4]) == "--methods") {
            method_eval::run(fs::absolute(argv[2]), fs::absolute(argv[3]));
        } else {
            require(argc == 4, "usage: dfee_highlight_comparison ROOT RAW NEW_OUTPUT [--methods|--qualify] | --self-test | --methods-self-test NEW_OUTPUT | --qualify-self-test NEW_OUTPUT");
            run(fs::absolute(argv[1]),fs::absolute(argv[2]),fs::absolute(argv[3]));
        }
        return 0;
    } catch (const std::exception& e) { std::cerr << "highlight_comparison:failed: " << e.what() << '\n'; return 1; }
}
