#pragma once

#include "dfee/color_spaces.hpp"

#include <QImage>
#include <algorithm>
#include <array>
#include <cmath>

// Returns the nearest film-character family, or -1 for an unreliable sample.
inline int filmColorFamilyAt(const QImage& source, double x, double y)
{
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || x > 1 || y < 0 || y > 1) return -1;
    const QImage image = source.convertToFormat(QImage::Format_RGB888);
    if (image.isNull()) return -1;
    const int px = std::clamp(static_cast<int>(x * image.width()), 0, image.width() - 1);
    const int py = std::clamp(static_cast<int>(y * image.height()), 0, image.height() - 1);
    std::array<double, 3> rgb{};
    int count = 0;
    for (int yy = std::max(0, py - 1); yy <= std::min(image.height() - 1, py + 1); ++yy) {
        for (int xx = std::max(0, px - 1); xx <= std::min(image.width() - 1, px + 1); ++xx) {
            const auto* pixel = image.constScanLine(yy) + xx * 3;
            for (int c = 0; c < 3; ++c) {
                const double v = pixel[c] / 255.0;
                rgb[c] += v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            }
            ++count;
        }
    }
    for (double& channel : rgb) channel /= count;
    dfee::Image linear(1, 1, 3);
    for (int c = 0; c < 3; ++c) linear.pixels[c] = static_cast<float>(rgb[c]);
    const auto lab = dfee::rgb_to_oklab(linear);
    if (std::hypot(lab.pixels[1], lab.pixels[2]) < 0.025 || lab.pixels[0] < 0.12 || lab.pixels[0] > 0.98) return -1;
    constexpr std::array<double, 7> angles{29, 55, 105, 145, 200, 260, 330};
    constexpr double pi = 3.14159265358979323846;
    const double hue = std::atan2(lab.pixels[2], lab.pixels[1]) * 180.0 / pi;
    int best = 0;
    double bestDistance = 360.0;
    for (int i = 0; i < static_cast<int>(angles.size()); ++i) {
        const double distance = std::abs(std::remainder(hue - angles[i], 360.0));
        if (distance < bestDistance) { bestDistance = distance; best = i; }
    }
    return best;
}
