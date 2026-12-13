#pragma once

namespace dfee {

// A point in pixel units; pixel coordinates use pixel centres (the OpenCV convention).
struct Point2 {
    float x = 0.0F;
    float y = 0.0F;

    bool operator==(const Point2&) const = default;
};

}  // namespace dfee
