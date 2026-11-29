#pragma once

#include "dfee/film_character.hpp"
#include <stdexcept>

namespace dfee {

// Independent authored positive-appearance tone trial, not measured K-14 density.
inline CharacterProfile authored_kodachrome64_tone01() {
    CharacterProfile p;
    p.id = "authored:kodachrome64-tone.v1";
    p.tone_ev_curve = {{-12,-12}, {-8,-8.6}, {-5,-5.4}, {-3,-3.2}, {-2,-2.0},
        {-1,-.65}, {0,.5}, {1,1.9}, {2,3.2}, {3,4.3}, {5,6.1}, {8,8.2}, {12,12}};
    p.validate();
    return p;
}

// Observable color character, not measured dye chemistry. Tone is unchanged.
inline CharacterProfile authored_kodachrome64_character01() {
    auto p = authored_kodachrome64_tone01();
    p.id = "authored:kodachrome64-character.v1";
    constexpr std::array<double,12> gains{1.05,.98,.95,1.02,1.,.98,1.,1.02,1.05,1.,.93,1.02};
    constexpr std::array<double,12> shifts{0,0,0,0,-3,-3,-1,-2,-4,-2,2,0};
    constexpr std::array<double,12> depth{-.12,-.03,0,-.04,-.12,-.15,-.13,-.18,-.22,-.16,-.04,-.08};
    constexpr std::array<double,3> color_weight{.65,1.,.6}, depth_weight{.75,1.,.5};
    for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
        p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z] * (gains[h] - 1);
        p.zones[z].hue_shift_degrees[h] = color_weight[z] * shifts[h];
        p.zones[z].hue_lightness_ev[h] = depth_weight[z] * depth[h];
    }
    p.zones[0].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.174},{.30,.32},{.60,.58},{1.,.80},{2.,1.15},{4.,1.75}};
    p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.19},{.30,.36},{.60,.61},{1.,.84},{2.,1.2},{4.,1.8}};
    p.zones[2].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.18},{.30,.33},{.60,.58},{1.,.80},{2.,1.15},{4.,1.75}};
    p.validate();
    return p;
}

inline CharacterProfile authored_kodachrome64_color_control(const std::string& name) {
    if (name == "tone") return authored_kodachrome64_tone01();
    auto p = authored_kodachrome64_character01();
    if (name == "full") return p;
    if (name != "palette" && name != "depth") throw std::invalid_argument("Unknown K64 color control");
    p.id = "authored:kodachrome64-" + name + ".v1";
    for (auto& zone : p.zones) {
        if (name == "palette") zone.hue_lightness_ev = {};
        else {
            zone.hue_chroma_gain.fill(1);
            zone.hue_shift_degrees = {};
            zone.relative_chroma_curve.clear();
        }
    }
    p.validate();
    return p;
}

// Offline alternatives only: freeze the palette and reduce upper-tone lift.
inline CharacterProfile authored_kodachrome64_shoulder(const std::string& name) {
    auto p = authored_kodachrome64_character01();
    if (name == "original") return p;
    if (name != "mild" && name != "firm")
        throw std::invalid_argument("Unknown K64 shoulder control");
    const double scale = name == "mild" ? 1. : 2.;
    for (auto& knot : p.tone_ev_curve) {
        if (knot[0] == 2.) knot[1] -= .25 * scale;
        if (knot[0] == 3.) knot[1] -= .30 * scale;
        if (knot[0] == 5.) knot[1] -= .25 * scale;
    }
    p.id = "authored:kodachrome64-shoulder-" + name + ".v1";
    p.validate();
    return p;
}

// Four-arm tonal-body study, with the original palette and gray knot held fixed.
inline CharacterProfile authored_kodachrome64_body(const std::string& name) {
    if (name == "original") return authored_kodachrome64_character01();
    if (name == "mild") return authored_kodachrome64_shoulder("mild");
    if (name != "body" && name != "body-mild")
        throw std::invalid_argument("Unknown K64 body control");
    auto p = authored_kodachrome64_shoulder(name == "body" ? "original" : "mild");
    for (auto& knot : p.tone_ev_curve) {
        if (knot[0] == -2.) knot[1] -= .05;
        if (knot[0] == -1.) knot[1] -= .20;
        if (knot[0] == 1.) knot[1] += .10;
    }
    p.id = "authored:kodachrome64-" + name + ".v1";
    p.validate();
    return p;
}

// Coordinated authored palette on the body+mild tonal control, not new chemistry.
inline CharacterProfile authored_kodachrome64_character02() {
    auto p = authored_kodachrome64_body("body-mild");
    p.id = "authored:kodachrome64-character.v2";
    constexpr std::array<double,12> gains{1.12,1.06,.98,1.05,1.04,.98,1.02,1.12,1.18,1.02,.94,1.08};
    constexpr std::array<double,12> shifts{0,-1,-1,-2,-4,-3,0,-2,-5,-1,2,1};
    constexpr std::array<double,12> depth{-.16,-.04,0,-.025,-.10,-.14,-.12,-.18,-.22,-.12,-.02,-.10};
    constexpr std::array<double,3> color_weight{.5,1.,.85}, depth_weight{.65,1.,.35};
    for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
        p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z] * (gains[h] - 1);
        p.zones[z].hue_shift_degrees[h] = color_weight[z] * shifts[h];
        p.zones[z].hue_lightness_ev[h] = depth_weight[z] * depth[h];
    }
    p.zones[0].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.172},{.30,.33},{.60,.58},{1,.80},{2,1.15},{4,1.75}};
    p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.20},{.30,.385},{.60,.62},{1,.84},{2,1.2},{4,1.8}};
    p.zones[2].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.195},{.30,.37},{.60,.61},{1,.82},{2,1.18},{4,1.78}};
    p.validate();
    return p;
}

// Bounded tone/color interaction trial. The v2 palette and gray placement stay fixed.
inline CharacterProfile authored_kodachrome64_response01(const std::string& name) {
    auto p = authored_kodachrome64_character02();
    if (name == "baseline") return p;
    if (name != "shadow" && name != "upper" && name != "balanced")
        throw std::invalid_argument("Unknown K64 response control");
    for (auto& knot : p.tone_ev_curve) {
        if (name != "upper") {
            if (knot[0] == -5.) knot[1] += .20;
            if (knot[0] == -3.) knot[1] += .12;
            if (knot[0] == -2.) knot[1] += .04;
        }
        if (name != "shadow") {
            if (knot[0] == 2.) knot[1] -= .20;
            if (knot[0] == 3.) knot[1] -= .25;
            if (knot[0] == 5.) knot[1] -= .15;
        }
    }
    p.id = "authored:kodachrome64-response-" + name + ".v1";
    p.validate();
    return p;
}

// Appearance study: independently attribute tonal body and selective color density.
// Parameters are authored from photographic review, not measured K-14 chemistry.
inline CharacterProfile authored_kodachrome64_punch01(const std::string& name) {
    auto p = authored_kodachrome64_character02();
    if (name == "baseline") return p;
    if (name != "tone" && name != "color" && name != "combined")
        throw std::invalid_argument("Unknown K64 punch control");
    p.id = "authored:kodachrome64-punch-" + name + ".v1";
    if (name != "color") {
        p.tone_ev_curve = {{-12,-12},{-8,-8.6},{-5,-5.4},{-3,-3.3},{-2,-2.25},
            {-1,-1.05},{0,.5},{1,1.70},{2,2.75},{3,4.30},{5,6.10},{8,8.2},{12,12}};
    }
    if (name != "tone") {
        constexpr std::array<double,12> gains{1.24,1.08,1.00,1.12,1.16,1.12,1.10,1.25,1.32,1.06,.94,1.14};
        constexpr std::array<double,12> depth{-.30,-.06,-.02,-.08,-.25,-.30,-.26,-.38,-.48,-.28,-.04,-.18};
        constexpr std::array<double,3> color_weight{.65,1.,1.}, depth_weight{.75,1.,.85};
        for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
            p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z] * (gains[h] - 1);
            p.zones[z].hue_lightness_ev[h] = depth_weight[z] * depth[h];
        }
    }
    p.validate();
    return p;
}

inline CharacterProfile authored_kodachrome64_punch02(const std::string& name) {
    auto p = authored_kodachrome64_punch01(name);
    if (name == "baseline") return p;
    p.id = "authored:kodachrome64-punch-" + name + ".v2";
    if (name != "color") {
        p.tone_ev_curve = {{-12,-12},{-8,-8.6},{-5,-5.4},{-3,-3.4},{-2,-2.4},
            {-1,-1.2},{0,.5},{1,1.8},{2,3.0},{3,4.9},{5,6.7},{8,8.2},{12,12}};
    }
    if (name != "tone") {
        constexpr std::array<double,12> gains{1.24,1.08,1.00,1.13,1.30,1.30,1.25,1.55,1.65,1.24,.94,1.14};
        constexpr std::array<double,12> depth{-.30,-.06,-.02,-.10,-.42,-.50,-.42,-.62,-.75,-.42,-.04,-.18};
        constexpr std::array<double,3> weights{.65,1.,1.}, depth_weights{.75,1.,.85};
        for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
            p.zones[z].hue_chroma_gain[h] = 1 + weights[z] * (gains[h] - 1);
            p.zones[z].hue_lightness_ev[h] = depth_weights[z] * depth[h];
        }
    }
    p.validate();
    return p;
}

inline CharacterProfile authored_kodachrome64_palette02_control(const std::string& name) {
    if (name == "baseline") return authored_kodachrome64_body("body-mild");
    if (name == "candidate") return authored_kodachrome64_character02();
    if (name != "palette" && name != "depth")
        throw std::invalid_argument("Unknown K64 v2 palette control");
    auto p = authored_kodachrome64_character02();
    const auto baseline = authored_kodachrome64_body("body-mild");
    for (int z = 0; z < 3; ++z) {
        if (name == "palette") p.zones[z].hue_lightness_ev = baseline.zones[z].hue_lightness_ev;
        else {
            const auto depth = p.zones[z].hue_lightness_ev;
            p.zones[z] = baseline.zones[z];
            p.zones[z].hue_lightness_ev = depth;
        }
    }
    p.id = "authored:kodachrome64-v2-" + name + ".v1";
    p.validate();
    return p;
}

} // namespace dfee
