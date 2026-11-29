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
} // namespace dfee
