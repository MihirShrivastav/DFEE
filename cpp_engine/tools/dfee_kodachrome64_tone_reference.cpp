#include "dfee/research_kodachrome64.hpp"
#include "dfee/monotone_response.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
void require(bool v, const char* why) { if (!v) throw std::runtime_error(why); }
}

int main() {
    try {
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
