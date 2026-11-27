#pragma once

#include "dfee/film_character.hpp"
#include <stdexcept>

namespace dfee {

// Offline authored appearance candidate. Not measured chemistry or an app preset.
inline CharacterProfile authored_portra800_v2() {
    CharacterProfile p;
    p.id = "authored:portra800-character.v2";
    p.tone_ev_curve = {{-12,-12}, {-8,-7.75}, {-4,-3.65}, {0,.10},
        {2,1.96}, {4,3.76}, {8,7.76}, {12,12}};
    const std::array<double, 12> gains{1.35,.60,.65,1.30,1.20,1.10,1.10,1.35,1.45,1.20,1.12,1.30};
    const std::array<double, 12> shifts{0,0,0,-2,-5,-8,-6,-24,-30,-20,-6,0};
    const std::array<double, 12> lightness{-.12,0,0,-.10,-.18,-.22,-.15,-.30,-.42,-.28,-.16,-.12};
    for (int z = 0; z < 3; ++z) {
        auto& c = p.zones[z];
        c.hue_chroma_gain = gains;
        for (int h = 0; h < 12; ++h) {
            c.hue_shift_degrees[h] = shifts[h] * std::array<double,3>{.8,1.,.75}[z];
            c.hue_lightness_ev[h] = lightness[h] * std::array<double,3>{.75,1.,.5}[z];
        }
        c.cast_per_lightness = std::array<std::array<double,2>,3>{{
            {-.0006,-.001}, {.0004,.0015}, {.0002,.0018}}}[z];
    }
    p.zones[0].relative_chroma_curve = {{0,0},{.03,.03},{.08,.088},{.16,.18},
        {.30,.33},{.6,.5},{1.,.7},{2.,1.2}};
    p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.095},{.16,.205},
        {.30,.37},{.6,.56},{1.,.78},{2.,1.32}};
    p.zones[2].relative_chroma_curve = {{0,0},{.03,.03},{.08,.085},{.16,.18},
        {.30,.31},{.6,.47},{1.,.68},{2.,1.2}};
    p.validate();
    return p;
}

inline CharacterProfile authored_portra800_v3() {
    auto p = authored_portra800_v2();
    p.id = "authored:portra800-character.v3";
    const std::array<double,12> gains{1.35,.60,.65,1.25,1.10,1.05,1.10,1.35,1.45,1.12,.90,1.10};
    const std::array<double,12> shifts{0,0,0,-2,-5,-8,-6,-24,-30,-14,10,4};
    for (int z = 0; z < 3; ++z) {
        p.zones[z].hue_chroma_gain = gains;
        for (int h = 0; h < 12; ++h)
            p.zones[z].hue_shift_degrees[h] = shifts[h] * std::array<double,3>{.8,1.,.75}[z];
    }
    p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.095},{.16,.220},
        {.30,.380},{.6,.56},{1.,.78},{2.,1.32}};
    p.validate();
    return p;
}

// Replacement scene-look curves. Unit tails are not physical density limits.
inline CharacterProfile authored_curve01(const std::string& strength) {
    auto p = authored_portra800_v3();
    p.id = "authored:curve01-" + strength + ".v2";
    if (strength == "off") {
        p.tone_ev_curve.clear();
    } else {
        const double slope = strength == "gentle" ? 1.10 : strength == "standard" ? 1.25
            : strength == "firm" ? 1.40 : 0;
        if (slope == 0) throw std::invalid_argument("Unknown CURVE-01 strength");
        constexpr double pivot = .10;
        p.tone_ev_curve = {{-12,-12},{-8,-7.75},{-5,-4.65},
            {-2,pivot-2*slope},{-1,pivot-slope},{0,pivot},{1,pivot+slope},{2,pivot+2*slope},
            {5,4.6},{8,7.76},{12,12}};
    }
    p.validate();
    return p;
}

// Fixed ablation controls only; retained standard and shipping profiles are unchanged.
inline CharacterProfile authored_finished_tone01() {
    auto p = authored_curve01("standard");
    p.id = "authored:finished-tone-feasibility.v1";
    p.tone_ev_curve = {{-12,-12},{-8,-7.75},{-5,-4.65},{-3,-2.85},{-2,-1.65},
        {-1,-.55},{0,.5},{1,1.55},{2,2.55},{4,4.15},{6,6.15},{8,8},{12,12}};
    p.validate();
    return p;
}

inline CharacterProfile authored_depth02(double amplitude) {
    if (amplitude != 0 && amplitude != .5)
        throw std::invalid_argument("DEPTH-02 supports only zero and half controls");
    auto p = authored_curve01("standard");
    p.id = amplitude == 0 ? "authored:depth02-zero.v1" : "authored:depth02-half.v1";
    for (auto& zone : p.zones)
        for (auto& value : zone.hue_lightness_ev) value *= amplitude;
    p.validate();
    return p;
}

} // namespace dfee
