#pragma once

#include "dfee/film_character.hpp"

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

} // namespace dfee
