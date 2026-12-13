#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace dfee {

// How a spot is removed. Auto picks Repair for thin, colourless dust shadows and
// Heal otherwise; Clone copies the source patch without blending.
enum class SpotMode { Auto, Repair, Heal, Clone };

// One spot, in normalised source coordinates: after EXIF orientation, before
// crop/straighten/rotate/flip. Positions are fractions of width and height;
// radius and source offset are fractions of the long edge.
struct Spot {
    std::string id;
    std::string origin = "manual";  // manual | detected
    float x = 0.0F;
    float y = 0.0F;
    float radius = 0.0F;
    SpotMode mode = SpotMode::Auto;
    float source_dx = 0.0F;
    float source_dy = 0.0F;
    float feather = 0.5F;
    float opacity = 1.0F;

    bool operator==(const Spot&) const = default;
};

[[nodiscard]] std::optional<SpotMode> parse_spot_mode(std::string_view name);
[[nodiscard]] std::string_view spot_mode_name(SpotMode mode);

}  // namespace dfee
