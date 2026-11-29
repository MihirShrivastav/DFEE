#pragma once

#include "dfee/film_character.hpp"
#include <stdexcept>

namespace dfee {

// Independent authored positive appearance; not measured negative density or C-41 chemistry.
inline CharacterProfile authored_gold200(const std::string& control = "full") {
    if (control != "identity" && control != "tone" && control != "palette"
        && control != "cast-off" && control != "full")
        throw std::invalid_argument("Unknown Gold 200 control");
    CharacterProfile p;
    p.id = "authored:gold200-" + control + ".v1";
    if (control == "identity") return p;
    if (control != "palette")
        p.tone_ev_curve = {{-12,-12},{-8,-7.9},{-5,-5},{-3,-3.1},{-2,-1.95},
            {-1,-.75},{0,.5},{1,1.85},{2,3.05},{3,4.25},{5,5.9},{8,8.1},{12,12}};
    if (control == "tone") return p;
    constexpr std::array<double,12> gains{1.28,1.10,1.10,1.18,1.15,1.10,1.20,1.40,1.45,1.15,1.05,1.15};
    constexpr std::array<double,12> shifts{0,-1,-1,-3,-6,-5,-3,-8,-12,-5,2,1};
    constexpr std::array<double,12> depths{-.28,-.06,-.01,-.08,-.28,-.35,-.32,-.45,-.52,-.28,-.06,-.16};
    constexpr std::array<double,3> color_weight{.65,1.,.8}, depth_weight{.75,1.,.55};
    for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
        p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z]*(gains[h]-1);
        p.zones[z].hue_shift_degrees[h] = color_weight[z]*shifts[h];
        p.zones[z].hue_lightness_ev[h] = depth_weight[z]*depths[h];
    }
    p.zones[0].relative_chroma_curve = {{0,0},{.03,.03},{.08,.082},{.16,.19},
        {.3,.345},{.6,.54},{1,.76},{2,1.2},{4,1.8}};
    p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.084},{.16,.205},
        {.3,.39},{.6,.60},{1,.82},{2,1.25},{4,1.9}};
    p.zones[2].relative_chroma_curve = {{0,0},{.03,.03},{.08,.082},{.16,.185},
        {.3,.335},{.6,.53},{1,.72},{2,1.12},{4,1.7}};
    if (control == "full") {
        p.zones[0].cast_per_lightness = {-.0004,-.0008};
        p.zones[1].cast_per_lightness = {.0007,.0020};
        p.zones[2].cast_per_lightness = {.0001,.0004};
    }
    p.validate();
    return p;
}

// V1 remains immutable. These ablations isolate the authored warmth/palette revision.
inline CharacterProfile authored_gold200_v2(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v2 control");
    auto p = authored_gold200("full");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v2";
    if (control == "palette" || control == "combined") {
        constexpr std::array<double,12> gains{1.22,1.12,1.05,1.16,1.12,1.08,1.03,1.06,1.10,1.04,1.02,1.14};
        constexpr std::array<double,12> shifts{1,2,0,-1,-4,-3,-1,-2,-3,-1,1,1};
        constexpr std::array<double,12> depths{-.27,-.08,-.02,-.08,-.25,-.30,-.26,-.29,-.32,-.23,-.08,-.19};
        constexpr std::array<double,3> color_weight{.65,1.,.8}, depth_weight{.75,1.,.55};
        for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
            p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z]*(gains[h]-1);
            p.zones[z].hue_shift_degrees[h] = color_weight[z]*shifts[h];
            p.zones[z].hue_lightness_ev[h] = depth_weight[z]*depths[h];
        }
        p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.081},{.16,.195},
            {.3,.375},{.6,.58},{1,.80},{2,1.24},{4,1.88}};
    }
    if (control == "cast" || control == "combined") {
        p.zones[0].cast_per_lightness = {-.0005,.0010};
        p.zones[1].cast_per_lightness = {.0050,.0220};
        p.zones[2].cast_per_lightness = {.0015,.0070};
    }
    p.validate();
    return p;
}
// Review candidate: preserve v2 as a control; no shipping contract promotion.
inline CharacterProfile authored_gold200_v3(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v3 control");
    auto p = authored_gold200_v2("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v3";
    if (control == "palette" || control == "combined") {
        p.tone_ev_curve = {{-12,-12},{-8,-7.8},{-5,-4.75},{-3,-2.8},{-2,-1.65},
            {-1,-.55},{0,.5},{1,1.85},{2,3.05},{3,4.25},{5,5.9},{8,8.1},{12,12}};
        constexpr std::array<double,12> gains{1.18,1.10,1.06,1.15,1.10,1.04,.95,.91,.94,.98,1.02,1.10};
        constexpr std::array<double,12> depths{-.19,-.05,0,-.04,-.18,-.20,-.16,-.13,-.14,-.16,-.06,-.14};
        constexpr std::array<double,3> color_weight{.45,1.,.75}, depth_weight{.40,.8,.45};
        for (int z = 0; z < 3; ++z) for (int h = 0; h < 12; ++h) {
            p.zones[z].hue_chroma_gain[h] = 1 + color_weight[z]*(gains[h]-1);
            p.zones[z].hue_lightness_ev[h] = depth_weight[z]*depths[h];
        }
    }
    if (control == "cast" || control == "combined") {
        p.zones[0].cast_per_lightness = {-.004,-.006};
        p.zones[1].cast_per_lightness = {.008,.042};
        p.zones[2].cast_per_lightness = {.006,.032};
    }
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v4(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v4 control");
    auto p = authored_gold200_v3("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v4";
    if (control == "palette" || control == "combined") {
        p.tone_ev_curve = {{-12,-12},{-8,-7.6},{-5,-4.35},{-3,-2.55},{-2,-1.5},
            {-1,-.45},{0,.65},{1,2.05},{2,3.30},{3,4.45},{5,6.0},{8,8.1},{12,12}};
        for (int z = 0; z < 3; ++z) {
            p.zones[z].hue_chroma_gain[0] = 1.04;
            p.zones[z].hue_chroma_gain[1] = 1.00;
            p.zones[z].hue_shift_degrees[0] = 0;
            p.zones[z].hue_shift_degrees[1] = 0;
        }
    }
    if (control == "cast" || control == "combined") {
        p.zones[1].cast_per_lightness = {.009,.045};
        p.zones[2].cast_per_lightness = {.007,.035};
    }
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v5(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v5 control");
    auto p = authored_gold200_v4("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v5";
    if (control == "palette" || control == "combined") {
        p.tone_ev_curve = {{-12,-12},{-8,-6.8},{-5,-3.95},{-3,-2.4},{-2,-1.45},
            {-1,-.45},{0,.65},{1,2.05},{2,3.30},{3,4.45},{5,6.0},{8,8.1},{12,12}};
        for (int z = 0; z < 3; ++z) {
            p.zones[z].hue_chroma_gain[0] = 1.0;
            p.zones[z].hue_chroma_gain[1] = .94;
            p.zones[z].hue_chroma_gain[2] = 1.02;
            p.zones[z].hue_shift_degrees[0] = -3;
            p.zones[z].hue_shift_degrees[1] = -5;
            p.zones[z].hue_shift_degrees[2] = -2;
            p.zones[z].hue_lightness_ev[0] *= .5;
            p.zones[z].hue_lightness_ev[1] *= .5;
        }
    }
    if (control == "cast" || control == "combined") {
        p.zones[0].cast_per_lightness = {-.002,-.005};
        p.zones[1].cast_per_lightness = {.017,.038};
        p.zones[2].cast_per_lightness = {.013,.030};
    }
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v6(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v6 control");
    auto p = authored_gold200_v5("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v6";
    if (control == "palette" || control == "combined") {
        for (int z = 0; z < 3; ++z) {
            p.zones[z].hue_chroma_gain[0] = .98;
            p.zones[z].hue_chroma_gain[1] = .88;
            p.zones[z].hue_chroma_gain[2] = .96;
            p.zones[z].hue_shift_degrees[4] = -1;
            p.zones[z].hue_shift_degrees[5] = 0;
            p.zones[z].hue_shift_degrees[6] = 1;
        }
    }
    if (control == "cast" || control == "combined")
        p.zones[1].cast_per_lightness = {.015,.034};
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v7(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v7 control");
    auto p = authored_gold200_v6("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v7";
    // Cast-only is intentionally a no-op: this round retains the reviewed cast.
    if (control == "palette" || control == "combined") {
        for (int h = 2; h <= 8; ++h)
            p.zones[1].hue_lightness_ev[h] -= h <= 3 ? .04 : .10;
        p.zones[1].hue_chroma_gain[7] += .04;
        p.zones[1].hue_chroma_gain[8] += .04;
    }
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v8(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v8 control");
    auto p = authored_gold200_v7("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v8";
    if (control == "cast" || control == "combined")
        p.cast_protection_relative_chroma = .065;
    if (control == "palette" || control == "combined") {
        p.zones[0].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.175},
            {.3,.30},{.6,.49},{1,.70},{2,1.10},{4,1.65}};
        p.zones[1].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.185},
            {.3,.30},{.6,.50},{1,.74},{2,1.17},{4,1.80}};
        p.zones[2].relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.17},
            {.3,.27},{.6,.46},{1,.66},{2,1.05},{4,1.60}};
        for (auto& zone : p.zones) {
            zone.hue_shift_degrees[0] = 0;
            zone.hue_shift_degrees[1] = 0;
            zone.hue_shift_degrees[2] = 0;
        }
        for (int z : {1,2}) {
            p.zones[z].hue_lightness_ev[0] = -.80;
            p.zones[z].hue_lightness_ev[1] = -1.0;
            p.zones[z].hue_lightness_ev[2] = -.40;
        }
    }
    p.validate();
    return p;
}
inline CharacterProfile authored_gold200_v9(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v9 control");
    auto p = authored_gold200_v8("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v9";
    // No new cast: preserve the reviewed neutral/colored-material separation.
    if (control == "palette" || control == "combined")
        for (int z : {1,2}) for (int h = 6; h <= 9; ++h)
            p.zones[z].hue_lightness_ev[h] -= .25;
    p.validate();
    return p;
}
// Complete current comparison point. Exact inherited doubles retain its profile hash.
inline CharacterProfile authored_gold200_v10_combined() {
    CharacterProfile p;
    p.id = "authored:gold200-combined.v10";
    p.cast_protection_relative_chroma = .065;
    p.tone_ev_curve = {{-12,-12},{-8,-6.8},{-5,-3.95},{-3,-2.4},{-2,-1.45},
        {-1,-.45},{0,.65},{1,2.05},{2,3.3},{3,4.45},{5,6},{8,8.1},{12,12}};

    auto& shadow = p.zones[0];
    shadow.hue_chroma_gain = {.98,.88,.96,1.0675,1.045,1.018,.9775,.9595,.973,.991,1.009,1.045};
    shadow.hue_shift_degrees = {0,0,0,-.65,-1,0,1,-1.3,-1.9500000000000002,-.65,.65,.65};
    shadow.hue_lightness_ev = {-.038000000000000006,-.010000000000000002,0,-.016,
        -.072,-.08000000000000002,-.064,-.052000000000000005,-.05600000000000001,
        -.064,-.024,-.05600000000000001};
    shadow.relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.175},
        {.3,.30},{.6,.49},{1,.70},{2,1.10},{4,1.65}};
    shadow.cast_per_lightness = {-.002,-.005};

    auto& middle = p.zones[1];
    middle.hue_chroma_gain = {.98,.88,.96,1.15,1.1,1.04,1.0699999999999998,
        1.07,1.1,1.1,1.02,1.1};
    middle.hue_shift_degrees = {0,0,0,-1,-1,0,1,-4,-7,-5,1,1};
    middle.hue_lightness_ev = {-.8,-1,-.4,-.07200000000000001,-.244,-.26,
        -.478,-.454,-.462,-.378,-.048,-.11200000000000002};
    middle.relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.185},
        {.3,.30},{.6,.50},{1,.74},{2,1.17},{4,1.80}};
    middle.cast_per_lightness = {.015,.034};

    auto& highlight = p.zones[2];
    highlight.hue_chroma_gain = {.98,.88,.96,1.1124999999999998,1.0750000000000002,
        1.03,1.0825,1.0525,1.075,1.105,1.0150000000000001,1.0750000000000002};
    highlight.hue_shift_degrees = {0,0,0,-.8,-1,0,1,-3.6,-6.4,-4.8,.8,.8};
    highlight.hue_lightness_ev = {-.8,-1,-.4,-.018000000000000002,-.081,
        -.09000000000000001,-.322,-.3085,-.313,-.322,-.027,-.06300000000000001};
    highlight.relative_chroma_curve = {{0,0},{.03,.03},{.08,.08},{.16,.17},
        {.3,.27},{.6,.46},{1,.66},{2,1.05},{4,1.60}};
    highlight.cast_per_lightness = {.013,.030};
    p.validate();
    return p;
}

inline CharacterProfile authored_gold200_v10(const std::string& control = "combined") {
    if (control != "baseline" && control != "cast" && control != "palette" && control != "combined")
        throw std::invalid_argument("Unknown Gold 200 v10 control");
    if (control == "combined") return authored_gold200_v10_combined();
    auto p = authored_gold200_v9("combined");
    if (control == "baseline") return p;
    p.id = "authored:gold200-" + control + ".v10";
    if (control == "palette")
        for (int z : {1,2}) {
            for (int h = 6; h <= 9; ++h) p.zones[z].hue_chroma_gain[h] += .12;
            p.zones[z].hue_shift_degrees[7] -= 2;
            p.zones[z].hue_shift_degrees[8] -= 4;
            p.zones[z].hue_shift_degrees[9] -= 4;
        }
    p.validate();
    return p;
}
} // namespace dfee
