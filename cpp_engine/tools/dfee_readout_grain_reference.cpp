// Isolated authored readout texture. No scene input, tone, stock or app changes.
#include "readout_grain.hpp"
#include <nlohmann/json.hpp>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <regex>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;
using dfee::Image;
using dfee::research::GrainGeometry;
using dfee::research::readout_grain;

void require(bool okay, const char* message) {
    if (!okay) throw std::runtime_error(message);
}

std::uint64_t positive_integer(const Json& value, std::uint64_t maximum) {
    // Read unsigned JSON first: comparing a high-bit content ID to signed zero
    // through JSON's mixed numeric operators is not a safe validation rule.
    std::uint64_t number = 0;
    if (value.is_number_unsigned()) number = value.get<std::uint64_t>();
    else if (value.is_number_integer() && value.get<std::int64_t>() > 0)
        number = static_cast<std::uint64_t>(value.get<std::int64_t>());
    else throw std::invalid_argument("Grain identity requires positive integer values");
    if (number == 0 || number > maximum) throw std::invalid_argument("Grain identity outside integer range");
    return number;
}

Image load(const fs::path& path) {
    const auto matrix = cv::imread(path.string(),cv::IMREAD_UNCHANGED);
    require(matrix.type() == CV_32FC3,"Expected float RGB PFM");
    Image image(matrix.cols,matrix.rows,3);
    for (int y = 0; y < matrix.rows; ++y) for (int x = 0; x < matrix.cols; ++x)
        for (int c = 0; c < 3; ++c) image.at(x,y,c) = matrix.at<cv::Vec3f>(y,x)[2-c];
    return image;
}

void save(const fs::path& path, const Image& image) {
    cv::Mat matrix(image.height,image.width,CV_32FC3);
    for (int y = 0; y < matrix.rows; ++y) for (int x = 0; x < matrix.cols; ++x)
        for (int c = 0; c < 3; ++c) matrix.at<cv::Vec3f>(y,x)[2-c] = image.at(x,y,c);
    require(cv::imwrite(path.string(),matrix),"Cannot write grain float output");
    require(load(path).pixels == image.pixels,"Grain float round trip changed pixels");
}

double rms_difference(const Image& a, const Image& b) {
    double squared = 0;
    for (std::size_t i = 0; i < a.pixels.size(); ++i) {
        const double d = double(a.pixels[i])-b.pixels[i];
        squared += d*d;
    }
    return std::sqrt(squared/a.pixels.size());
}

void self_test() {
    require(positive_integer(Json::parse("14996791225560277155"),std::numeric_limits<std::uint64_t>::max())
        == 14996791225560277155ULL,"High-bit source identity must remain unsigned");
    for (const auto& invalid : {Json(-1),Json(0),Json(1.5),Json(true)}) {
        bool threw = false;
        try { (void)positive_integer(invalid,std::numeric_limits<std::uint64_t>::max()); }
        catch (const std::invalid_argument&) { threw = true; }
        require(threw,"Invalid integer identity accepted");
    }
    const dfee::GrainFieldIdentity identity{dfee::GrainIdentityPolicy::Material,918273,1234567};
    const GrainGeometry geometry{384,256};
    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = .34F; effects.grain_size = .48F;
    effects.grain_roughness = .5F; effects.grain_chroma_strength = .18F;
    Image input(384,256,3);
    std::fill(input.pixels.begin(),input.pixels.end(),.18F);
    const auto before = input.pixels;
    const auto result = readout_grain(input,geometry,identity,effects);
    require(result.pixels == readout_grain(input,geometry,identity,effects).pixels,"Grain deterministic replay");
    require(input.pixels == before,"Grain source immutability");
    auto off = effects; off.grain_strength = 0;
    require(readout_grain(input,geometry,identity,off).pixels == input.pixels,"Grain exact off");
    auto stronger = effects; stronger.grain_strength = 2;
    require(rms_difference(input,readout_grain(input,geometry,identity,stronger)) >
        rms_difference(input,result)*1.5,"Grain strength must remain effective");
    double mean_delta = 0;
    for (std::size_t i = 0; i < input.pixels.size(); ++i) mean_delta += result.pixels[i]-input.pixels[i];
    mean_delta /= input.pixels.size();
    require(std::abs(mean_delta) < .002,"Grain excessive mean shift on gray control");
    Image crop(32,32,3);
    std::fill(crop.pixels.begin(),crop.pixels.end(),.18F);
    const auto cropped = readout_grain(crop,{384,256,93,71,false},identity,effects);
    for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) for (int c = 0; c < 3; ++c)
        require(cropped.at(x,y,c) == result.at(x+93,y+71,c),"Native grain crop alignment");
    auto different = identity; ++different.seed;
    require(readout_grain(input,geometry,different,effects).pixels != result.pixels,"Grain explicit seed control");
    auto mono = effects; mono.grain_chroma_strength = 0;
    const auto neutral = readout_grain(input,geometry,identity,mono);
    for (std::size_t i = 0; i < neutral.pixels.size(); i += 3)
        require(neutral.pixels[i] == neutral.pixels[i+1] && neutral.pixels[i] == neutral.pixels[i+2],"Neutral mono grain");
    Image preview(96,64,3); std::fill(preview.pixels.begin(),preview.pixels.end(),.18F);
    const auto projected = readout_grain(preview,geometry,identity,effects);
    require(rms_difference(preview,projected) < rms_difference(input,result),"Preview grain integrates rather than renormalizes");
    const auto rejected = [&](const Image& image, GrainGeometry grid, dfee::GrainFieldIdentity id,
                              dfee::MaterialEffectsPlan plan) {
        try { (void)readout_grain(image,grid,id,plan); }
        catch (const std::invalid_argument&) { return; }
        throw std::runtime_error("Invalid grain input accepted");
    };
    for (float invalid : {-1.F,1.01F,std::numeric_limits<float>::quiet_NaN()}) {
        auto bad = input; bad.pixels[0] = invalid; rejected(bad,geometry,identity,effects);
    }
    auto bad_controls = effects; bad_controls.grain_strength = -1;
    rejected(input,geometry,identity,bad_controls);
    rejected(crop,{384,256,380,0,false},identity,effects);
    rejected(crop,geometry,identity,effects);
    rejected(input,geometry,{dfee::GrainIdentityPolicy::Material,0,0},effects);
    std::cout << Json{{"schema","dfee.readout-grain-tests.v1"},{"passed",true},
        {"gray_mean_delta",mean_delta},{"native_rms",rms_difference(input,result)},
        {"projected_rms",rms_difference(preview,projected)}}.dump() << '\n';
}

dfee::MaterialEffectsPlan effects_from(const Json& job) {
    dfee::MaterialEffectsPlan effects;
    effects.grain_strength = job.at("strength").get<float>();
    effects.grain_size = job.at("size").get<float>();
    effects.grain_roughness = job.at("roughness").get<float>();
    effects.grain_chroma_strength = job.at("chroma_strength").get<float>();
    effects.grain_target_pgi = job.value("target_pgi",37.F);
    effects.grain_clumpiness = job.value("clumpiness",.45F);
    effects.grain_micro_grit = job.value("micro_grit",.22F);
    effects.grain_layer_correlation = job.value("layer_correlation",.75F);
    effects.grain_shadow_response = job.value("shadow_response",.72F);
    effects.grain_midtone_response = job.value("midtone_response",1.F);
    effects.grain_highlight_response = job.value("highlight_response",.28F);
    effects.grain_underexposure_coarsening = job.value("underexposure_coarsening",.25F);
    effects.grain_overexposure_smoothing = job.value("overexposure_smoothing",.25F);
    effects.grain_peak_zone = job.value("peak_zone",std::string("lower_mid_to_mid"));
    return effects;
}

void pipe_run() {
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    char line[65537];
    std::cin.getline(line,sizeof(line));
    require(bool(std::cin),"Missing or oversized grain pipe header");
    const auto request = Json::parse(line);
    require(request.at("schema") == "dfee.grain-pipe.v1","Unknown grain pipe schema");
    const auto wh = request.at("render_wh").get<std::array<int,2>>();
    require(wh[0]>0 && wh[1]>0 && wh[0]<=2048 && wh[1]<=2048,"Invalid grain pipe extent");
    const auto full = request.at("full_wh").get<std::array<int,2>>();
    const auto xy = request.at("origin_xy").get<std::array<int,2>>();
    const auto sampling = request.at("sampling").get<std::string>();
    require(sampling=="whole-frame-area" || sampling=="native-crop","Unknown pipe sampling");
    const dfee::GrainFieldIdentity identity{dfee::GrainIdentityPolicy::Material,
        static_cast<std::uint32_t>(positive_integer(request.at("seed"),std::numeric_limits<std::uint32_t>::max())),
        positive_integer(request.at("source_id"),std::numeric_limits<std::uint64_t>::max())};
    Image image(wh[0],wh[1],3);
    const auto bytes = static_cast<std::streamsize>(image.pixels.size()*sizeof(float));
    std::cin.read(reinterpret_cast<char*>(image.pixels.data()),bytes);
    require(std::cin.gcount()==bytes,"Truncated grain pipe image");
    require(std::cin.peek()==std::char_traits<char>::eof(),"Trailing grain pipe bytes");
    const auto output = readout_grain(image,{full[0],full[1],xy[0],xy[1],sampling=="whole-frame-area"},
                                     identity,effects_from(request.at("controls")));
    std::cout << Json{{"schema","dfee.grain-pipe.v1"},{"render_wh",wh},{"full_wh",full},
        {"grain_field_enabled",bool(DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT)},
        {"grain_structure_enabled",bool(DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT)},
        {"source_id",identity.source_id},{"seed",identity.seed},{"sampling",sampling},{"origin_xy",xy},
        {"controls",request.at("controls")},{"exact_identity",output.pixels==image.pixels}}.dump() << '\n';
    std::cout.write(reinterpret_cast<const char*>(output.pixels.data()),bytes);
    require(bool(std::cout),"Grain pipe output failed");
}

void run(const fs::path& request_path, const fs::path& output) {
    std::ifstream stream(request_path);
    const auto request = Json::parse(stream);
    require(request.at("schema") == "dfee.readout-grain-request.v1","Unknown grain request");
    require(!fs::exists(output),"Grain output must be new");
    const auto wh = request.at("full_wh").get<std::array<int,2>>();
    const dfee::GrainFieldIdentity identity{dfee::GrainIdentityPolicy::Material,
        static_cast<std::uint32_t>(positive_integer(request.at("seed"),std::numeric_limits<std::uint32_t>::max())),
        positive_integer(request.at("source_id"),std::numeric_limits<std::uint64_t>::max())};
    const auto& jobs = request.at("jobs");
    require(jobs.is_array() && !jobs.empty() && jobs.size() <= 24,"Invalid grain job count");
    fs::create_directories(output);
    Json report{{"schema","dfee.readout-grain-reference.v1"},{"status","running"},
        {"domain","bounded_linear_sRGB_D65_after_ACES_authored_readout_texture"},
        {"full_wh",wh},{"source_id",identity.source_id},{"seed",identity.seed},
        {"grain_field_enabled",bool(DFEE_ENABLE_GRAIN_FIELD_EXPERIMENT)},
        {"grain_structure_enabled",bool(DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT)},
        {"jobs",Json::array()},{"app_changed",false}};
    try {
        for (const auto& job : jobs) {
            const auto started = std::chrono::steady_clock::now();
            const auto id = job.at("id").get<std::string>();
            require(std::regex_match(id,std::regex("[a-z][a-z0-9-]{0,63}")),"Unsafe grain job ID");
            const auto destination = output/(id+".pfm");
            require(!fs::exists(destination),"Duplicate grain job");
            const auto mode = job.at("sampling").get<std::string>();
            require(mode == "whole-frame-area" || mode == "native-crop","Unknown grain sampling");
            const auto xy = job.at("origin_xy").get<std::array<int,2>>();
            const GrainGeometry geometry{wh[0],wh[1],xy[0],xy[1],mode == "whole-frame-area"};
            const auto effects = effects_from(job);
            const auto input = load(job.at("input").get<std::string>());
            const auto rendered = readout_grain(input,geometry,identity,effects);
            save(destination,rendered);
            report["jobs"].push_back({{"id",id},{"sampling",mode},{"origin_xy",xy},
                {"render_wh",{input.width,input.height}},{"strength",effects.grain_strength},
                {"size",effects.grain_size},{"roughness",effects.grain_roughness},
                {"chroma_strength",effects.grain_chroma_strength},{"linear_rms_delta",rms_difference(input,rendered)},
                {"target_pgi",effects.grain_target_pgi},{"clumpiness",effects.grain_clumpiness},
                {"micro_grit",effects.grain_micro_grit},{"layer_correlation",effects.grain_layer_correlation},
                {"shadow_response",effects.grain_shadow_response},{"midtone_response",effects.grain_midtone_response},
                {"highlight_response",effects.grain_highlight_response},
                {"underexposure_coarsening",effects.grain_underexposure_coarsening},
                {"overexposure_smoothing",effects.grain_overexposure_smoothing},{"peak_zone",effects.grain_peak_zone},
                {"exact_identity",input.pixels == rendered.pixels},
                {"seconds",std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()}});
            std::clog << "readout-grain:" << id << ":done\n";
        }
        report["status"] = "complete";
    } catch (const std::exception& error) {
        report["status"] = "failed"; report["error"] = error.what();
        std::ofstream(output/"report.json") << report.dump(2); throw;
    }
    std::ofstream saved(output/"report.json");
    saved.exceptions(std::ios::failbit | std::ios::badbit);
    saved << report.dump(2) << '\n';
}
} // namespace

int main(int argc, char** argv) {
    try {
        cv::setNumThreads(1);
        if (argc == 2 && std::string(argv[1]) == "--self-test") self_test();
        else if (argc == 2 && std::string(argv[1]) == "--pipe") pipe_run();
        else if (argc == 3) run(argv[1],argv[2]);
        else throw std::invalid_argument("Usage: dfee_readout_grain_reference REQUEST.json NEW_OUTPUT | --self-test");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "readout-grain:failed:" << error.what() << '\n'; return 1;
    }
}
