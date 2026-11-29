#include "dfee/research_kodachrome64.hpp"
#include "dfee/monotone_response.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

namespace {
void require(bool v, const char* why) { if (!v) throw std::runtime_error(why); }

nlohmann::json color_profile(const dfee::CharacterProfile& p) {
    auto zones = nlohmann::json::array();
    for (const auto& z : p.zones) zones.push_back({{"chroma_gain",z.chroma_gain},
        {"hue_chroma_gain",z.hue_chroma_gain},{"hue_shift_degrees",z.hue_shift_degrees},
        {"hue_lightness_ev",z.hue_lightness_ev},{"relative_chroma_curve",z.relative_chroma_curve},
        {"compression_strength",z.compression_strength},{"compression_threshold",z.compression_threshold},
        {"cast_per_lightness",z.cast_per_lightness}});
    return {{"id",p.id},{"enabled",p.enabled},{"tone_ev_curve",p.tone_ev_curve},
        {"zones_shadow_mid_highlight",zones}};
}

void verify_color() {
    for (const auto& name : {"tone","palette","depth","full"}) {
        auto p = dfee::authored_kodachrome64_color_control(name);
        require(p.tone_ev_curve == dfee::authored_kodachrome64_tone01().tone_ev_curve, "K64 color changed tone");
        require(dfee::trace_character_sample({0,0,0},p).output == std::array<double,3>{}, "K64 changed black");
        for (const auto& rgb : {std::array<float,3>{-1,-1,-1},{-.1F,.2F,4.F},{8.F,.3F,.2F}}) {
            const auto trace = dfee::trace_character_sample(rgb,p);
            for (auto value : trace.output) require(std::isfinite(value), "Nonfinite K64 stress output");
            if (rgb[0] == -1) require(trace.output == trace.exposed, "K64 changed nonpositive-Y bypass");
        }
        p.enabled = false;
        require(dfee::trace_character_sample({-.1F,.2F,4.F},p).output
            == std::array<double,3>{-.1F,.2F,4.F}, "Disabled K64 changed data");
    }
}

void color_samples(int mode = 0) {
    using Json = nlohmann::json;
    const auto request = Json::parse(std::cin);
    const std::string prefix = mode == 6 ? "dfee.k64-punch2" : mode == 5 ? "dfee.k64-punch" : mode == 4 ? "dfee.k64-response" : mode == 3 ? "dfee.k64-palette2" : mode == 2 ? "dfee.k64-body" : mode == 1 ? "dfee.k64-shoulder" : "dfee.k64-color";
    require(request.at("schema") == prefix + "-samples.v1", "Unknown color request");
    const auto& samples = request.at("samples");
    require(samples.is_array() && !samples.empty() && samples.size() <= 20000, "Invalid color sample count");
    Json profiles = Json::object(), output = Json::object();
    const std::vector<std::string> names = mode >= 5 ? std::vector<std::string>{"baseline","tone","color","combined"}
        : mode == 4 ? std::vector<std::string>{"baseline","shadow","upper","balanced"}
        : mode == 3 ? std::vector<std::string>{"baseline","palette","depth","candidate"}
        : mode == 2 ? std::vector<std::string>{"original","mild","body","body-mild"}
        : mode == 1 ? std::vector<std::string>{"original","mild","firm"}
        : std::vector<std::string>{"tone","palette","depth","full"};
    for (const auto& name : names) {
        const auto p = mode == 6 ? dfee::authored_kodachrome64_punch02(name)
            : mode == 5 ? dfee::authored_kodachrome64_punch01(name)
            : mode == 4 ? dfee::authored_kodachrome64_response01(name)
            : mode == 3 ? dfee::authored_kodachrome64_palette02_control(name)
            : mode == 2 ? dfee::authored_kodachrome64_body(name)
            : mode == 1 ? dfee::authored_kodachrome64_shoulder(name)
            : dfee::authored_kodachrome64_color_control(name);
        profiles[name] = color_profile(p);
        auto rows = Json::array();
        for (const auto& sample : samples) {
            require(sample.is_array() && sample.size() == 3
                && std::all_of(sample.begin(), sample.end(), [](const auto& v) { return v.is_number(); }),
                "Expected exactly three numeric RGB channels");
            const auto rgb = sample.get<std::array<float,3>>();
            const auto t = dfee::trace_character_sample(rgb,p);
            const auto f = dfee::analyze_scene_color_sample(rgb);
            rows.push_back({{"input",t.input},{"exposed",t.exposed},{"toned",t.toned},
                {"chroma_mapped",t.chroma_mapped},{"density_mapped",t.density_mapped},{"output",t.output},
                {"bypass",t.unsupported_color_bypass},{"hue",f.oklch[2]},
                {"reliability",f.hue_reliability},{"weights",f.exposure_weights}});
        }
        output[name] = std::move(rows);
    }
    std::cout << Json{{"schema",prefix + "-controls.v1"},{"profiles",profiles},
        {"rows",output},{"app_changed",false},{"stock_calibrated",false}}.dump() << '\n';
}
}

int main(int argc, char** argv) {
    try {
        verify_color();
        if (argc == 2 && std::string(argv[1]) == "--color-samples") { color_samples(); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--shoulder-samples") { color_samples(1); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--body-samples") { color_samples(2); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--palette2-samples") { color_samples(3); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--response-samples") { color_samples(4); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--punch-samples") { color_samples(5); return 0; }
        if (argc == 2 && std::string(argv[1]) == "--punch2-samples") { color_samples(6); return 0; }
        require(argc == 1, "Expected no arguments or --color-samples/--shoulder-samples/--body-samples/--palette2-samples/--response-samples");
        using Json = nlohmann::json;
        const auto profile = dfee::authored_kodachrome64_tone01();
        auto palette = profile;
        palette.tone_ev_curve.clear();
        require(palette.identity(), "Tone trial must have a fresh identity palette");
        const dfee::MonotoneResponse curve(profile.tone_ev_curve, true);
        Json rows = Json::array(), joins = Json::array(), stress = Json::array();
        double previous = -std::numeric_limits<double>::infinity();
        for (int i = -128; i <= 128; ++i) {
            const double ev = i / 8., step = 1e-5;
            const float value = float(.18 * std::exp2(ev));
            const auto trace = dfee::trace_character_sample({value,value,value},profile);
            const double finite = (curve(ev + step) - curve(ev - step)) / (2 * step);
            require(curve(ev) > previous && curve.derivative(ev) > 0, "Tone ramp not strictly monotone");
            require(std::abs(curve.derivative(ev) - finite) < 2e-5, "Tone derivative mismatch");
            previous = curve(ev);
            rows.push_back({{"input_ev",ev}, {"output_ev",curve(ev)}, {"derivative",curve.derivative(ev)},
                {"finite_difference",finite}, {"input_rgb",trace.input}, {"output_rgb",trace.output}});
        }
        for (const auto& knot : profile.tone_ev_curve) {
            const double x = knot[0], epsilon = 1e-7;
            require(curve(x) == knot[1] && std::abs(curve.derivative(x-epsilon)-curve.derivative(x+epsilon)) < 1e-6,
                "Tone knot/continuity failure");
            joins.push_back({{"input_ev",x},{"value",curve(x)},
                {"left_derivative",curve.derivative(x-epsilon)},{"right_derivative",curve.derivative(x+epsilon)}});
        }
        const std::array<std::array<float,3>,6> colors{{{0,0,0},{-1,-1,-1},
            {-.02F,.1F,.6F},{4.F,.8F,.1F},{.03F,.09F,1.2F},{.15F,.2F,.3F}}};
        for (const auto& rgb : colors) for (double ev : {-2.,0.,2.}) {
            const auto trace = dfee::trace_character_sample(rgb,profile,ev);
            const double y = .288 * trace.exposed[0] + .7119 * trace.exposed[1] + .0001 * trace.exposed[2];
            const double e = y > 0 ? std::log2(y/.18) : 0;
            const double gain = y > 0 ? std::exp2(curve(e)-e) : 1;
            for (int c = 0; c < 3; ++c) {
                require(std::isfinite(trace.output[c]), "Nonfinite tone stress output");
                require(std::abs(trace.output[c] - trace.exposed[c]*gain)
                    <= 5e-6 * std::max(1.,std::abs(trace.exposed[c]*gain)), "Tone changed scene chromaticity");
                if (y <= 0) require(trace.output[c] == trace.exposed[c], "Black/negative-Y bypass changed");
            }
            stress.push_back({{"input",rgb},{"film_ev",ev},{"exposed",trace.exposed},{"output",trace.output}});
        }
        auto disabled = profile;
        disabled.enabled = false;
        require(dfee::trace_character_sample({-.1F,.3F,4.F},disabled).output
            == std::array<double,3>{-.1F,.3F,4.F}, "Disabled tone not exact");
        bool rejected = false;
        try { (void)dfee::trace_character_sample({1,1,1},profile,std::numeric_limits<double>::quiet_NaN()); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Nonfinite film EV accepted");
        std::cout << Json{{"schema","dfee.kodachrome64-tone-controls.v1"},{"status","complete"},
            {"profile_id",profile.id},{"recipe","kodachrome64-tone01"},{"knots",profile.tone_ev_curve},
            {"palette_identity",palette.identity()},{"tail_policy","unit_slope_linear_extrapolation"},
            {"samples",rows},{"joins",joins},{"stress",stress},{"black_exact",true},
            {"disabled_exact",true},{"app_changed",false},{"stock_calibrated",false}}.dump() << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "kodachrome64-tone:failed:" << error.what() << '\n';
        return 1;
    }
}
