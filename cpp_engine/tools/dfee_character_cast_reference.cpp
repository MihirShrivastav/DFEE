#include "dfee/film_character.hpp"
#include "dfee/research_gold200.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Json = nlohmann::json;

void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

dfee::CharacterProfile control(const std::string& name, bool tone) {
    dfee::CharacterProfile p;
    p.id = "authored:cast-diagnostic-" + name + (tone ? "-tone.v1" : ".v1");
    if (tone) p.tone_ev_curve = {{-12,-12},{-4,-4.4},{0,0},{2,2.8},{6,6},{12,12}};
    if (name == "constant") {
        for (auto& zone : p.zones) zone.cast_per_lightness = {.002, .006};
    } else if (name == "exposure" || name == "disabled") {
        p.zones[0].cast_per_lightness = {-.002, -.003};
        p.zones[1].cast_per_lightness = {.002, .006};
        p.zones[2].cast_per_lightness = {-.001, .002};
        p.enabled = name != "disabled";
    } else require(name == "off", "Unknown diagnostic cast control");
    p.validate();
    return p;
}

Json profile(const dfee::CharacterProfile& p) {
    auto casts = Json::array();
    for (const auto& zone : p.zones) casts.push_back(zone.cast_per_lightness);
    return {{"id", p.id}, {"enabled", p.enabled}, {"zone_cast_per_lightness", casts},
        {"tone_ev_curve", p.tone_ev_curve}, {"other_color_controls", "identity"},
        {"evidence", "authored_test_controls_not_Gold200_coefficients"}};
}

void self_test() {
    for (const auto& name : {"off", "constant", "exposure", "disabled"}) {
        for (bool tone : {false, true}) {
            const auto p = control(name, tone);
            require(dfee::trace_character_sample({0,0,0}, p).output == std::array<double,3>{},
                "Diagnostic cast changed exact black");
            for (const auto& rgb : {std::array<float,3>{-1,-1,-1}, {-.1F,.2F,4}, {8,.3F,.2F}}) {
                const auto t = dfee::trace_character_sample(rgb, p);
                for (double v : t.output) require(std::isfinite(v), "Nonfinite diagnostic output");
                if (rgb[0] == -1 || std::string(name) == "disabled")
                    require(t.output == t.exposed, "Bypass or disabled changed source");
            }
        }
    }
    auto p = control("exposure", false);
    p.zones[0].cast_per_lightness[0] = std::numeric_limits<double>::quiet_NaN();
    bool rejected = false;
    try { p.validate(); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Nonfinite cast accepted");
    for (double bad : {-1., 1.01, std::numeric_limits<double>::quiet_NaN()}) {
        p = control("exposure", false);
        p.cast_protection_relative_chroma = bad;
        rejected = false;
        try { p.validate(); } catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Invalid cast protection accepted");
    }
}

Json gold_profile(const dfee::CharacterProfile& p) {
    auto zones = Json::array();
    for (const auto& z : p.zones) zones.push_back({{"chroma_gain",z.chroma_gain},
        {"hue_chroma_gain",z.hue_chroma_gain},{"hue_shift_degrees",z.hue_shift_degrees},
        {"hue_lightness_ev",z.hue_lightness_ev},{"relative_chroma_curve",z.relative_chroma_curve},
        {"compression_strength",z.compression_strength},{"compression_threshold",z.compression_threshold},
        {"cast_per_lightness",z.cast_per_lightness}});
    Json result = {{"id",p.id},{"enabled",p.enabled},{"tone_ev_curve",p.tone_ev_curve},
        {"zones_shadow_mid_highlight",zones},{"evidence","authored_not_stock_calibration"},
        {"hue_nodes","12_uniform_radian_centres_from_zero"},
        {"hue_kernel","normalized_periodic_exp_4_cos_minus_one"},{"response_revision","local-response.v2"}};
    if (p.cast_protection_relative_chroma > 0) {
        result["cast_protection_relative_chroma"] = p.cast_protection_relative_chroma;
        result["response_revision"] = "local-response.v3";
    }
    return result;
}

void samples(bool gold = false, int revision = 1) {
    const auto request = Json::parse(std::cin);
    const auto gold_schema = "dfee.gold200-samples.v" + std::to_string(revision);
    require(request.at("schema") == (gold ? gold_schema : "dfee.cast-samples.v1"), "Unknown cast request schema");
    const auto& input = request.at("samples");
    require(input.is_array() && !input.empty() && input.size() <= 20000, "Expected 1-20000 samples");
    require(!request.contains("tone") || request["tone"].is_boolean(), "Tone must be boolean");
    require(!request.contains("film_ev") || request["film_ev"].is_number(), "Film EV must be numeric");
    const bool tone = request.value("tone", false);
    const double film_ev = request.value("film_ev", 0.);
    require(std::isfinite(film_ev) && std::abs(film_ev) <= 16, "Film EV outside finite bounds");
    Json profiles = Json::object(), rows = Json::object();
    require(!gold || !tone, "Gold has its own tone controls");
    const std::vector<std::string> names = gold && revision >= 2
        ? std::vector<std::string>{"baseline","cast","palette","combined"} : gold
        ? std::vector<std::string>{"identity","tone","palette","cast-off","full"}
        : std::vector<std::string>{"off","constant","exposure","disabled"};
    for (const auto& name : names) {
        const auto p = [&]() {
            if (!gold) return control(name, tone);
            switch (revision) {
                case 10: return dfee::authored_gold200_v10(name);
                case 9: return dfee::authored_gold200_v9(name);
                case 8: return dfee::authored_gold200_v8(name);
                case 7: return dfee::authored_gold200_v7(name);
                case 6: return dfee::authored_gold200_v6(name);
                case 5: return dfee::authored_gold200_v5(name);
                case 4: return dfee::authored_gold200_v4(name);
                case 3: return dfee::authored_gold200_v3(name);
                case 2: return dfee::authored_gold200_v2(name);
                default: return dfee::authored_gold200(name);
            }
        }();
        profiles[name] = gold ? gold_profile(p) : profile(p);
        auto results = Json::array();
        for (const auto& sample : input) {
            require(sample.is_array() && sample.size() == 3
                && std::all_of(sample.begin(), sample.end(), [](const auto& v) { return v.is_number(); }),
                "Expected numeric RGB triplets");
            const auto rgb = sample.get<std::array<float,3>>();
            const auto t = dfee::trace_character_sample(rgb, p, film_ev);
            std::array<float,3> exposed{};
            for (int c = 0; c < 3; ++c) exposed[c] = static_cast<float>(t.exposed[c]);
            const auto f = dfee::analyze_scene_color_sample(exposed);
            results.push_back({{"input", t.input}, {"exposed", t.exposed},
                {"toned", t.toned}, {"chroma_mapped", t.chroma_mapped}, {"density_mapped", t.density_mapped},
                {"precast", t.density_mapped}, {"output", t.output},
                {"precast_oklab", dfee::character_scene_to_oklab(t.density_mapped)},
                {"output_oklab", dfee::character_scene_to_oklab(t.output)},
                {"weights", f.exposure_weights}, {"hue_reliability", f.hue_reliability},
                {"hue", f.oklch[2]}, {"reliability", f.hue_reliability},
                {"exposure_ev", f.exposure_ev ? Json(*f.exposure_ev) : Json(nullptr)},
                {"bypass", t.unsupported_color_bypass}});
        }
        rows[name] = std::move(results);
    }
    const auto gold_response = "dfee.gold200-controls.v" + std::to_string(revision);
    std::cout << Json{{"schema", gold ? gold_response : "dfee.cast-controls.v1"}, {"profiles", profiles},
        {"rows", rows}, {"film_ev", film_ev}, {"tone", tone},
        {"stock_calibrated", false}, {"app_changed", false}}.dump() << '\n';
}
}

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--self-test") {
            self_test();
            std::cout << "Diagnostic cast safety controls passed\n";
            return 0;
        }
        require(argc == 2, "Expected one diagnostic mode");
        const std::string option(argv[1]);
        int revision = option == "--samples" ? 0 : option == "--gold-samples" ? 1 : -1;
        for (int i = 2; i <= 10; ++i)
            if (option == "--gold" + std::to_string(i) + "-samples") revision = i;
        require(revision >= 0, "Expected --samples, --gold-samples or --gold[2..10]-samples");
        samples(revision > 0, std::max(1, revision));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Cast reference: " << error.what() << '\n';
        return 1;
    }
}
