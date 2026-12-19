#pragma once
// Internal helpers shared by the density-table stages (print, reversal, black-and-white
// negative): a Fritsch-Carlson monotone cubic through (x, y), flat beyond the ends, and a
// bisection for an increasing function. Moved verbatim from print_density.cpp.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace dfee::detail {

// Fritsch-Carlson monotone cubic tangents for (x, y).
inline std::vector<float> monotone_tangents(const std::vector<float>& x, const std::vector<float>& y) {
    const std::size_t n = x.size();
    std::vector<float> secant(n - 1);
    for (std::size_t i = 0; i + 1 < n; ++i) secant[i] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
    std::vector<float> m(n);
    m[0] = secant[0];
    m[n - 1] = secant[n - 2];
    for (std::size_t i = 1; i + 1 < n; ++i) {
        m[i] = secant[i - 1] * secant[i] <= 0.0F ? 0.0F : 0.5F * (secant[i - 1] + secant[i]);
    }
    for (std::size_t i = 0; i + 1 < n; ++i) {
        if (secant[i] == 0.0F) {
            m[i] = 0.0F;
            m[i + 1] = 0.0F;
            continue;
        }
        const float a = m[i] / secant[i];
        const float b = m[i + 1] / secant[i];
        const float h = a * a + b * b;
        if (h > 9.0F) {
            const float t = 3.0F / std::sqrt(h);
            m[i] = t * a * secant[i];
            m[i + 1] = t * b * secant[i];
        }
    }
    return m;
}

// Cubic Hermite evaluation with tangents m; flat beyond the ends.
inline float hermite(const std::vector<float>& x, const std::vector<float>& y, const std::vector<float>& m, float v) {
    if (v <= x.front()) return y.front();
    if (v >= x.back()) return y.back();
    const auto it = std::upper_bound(x.begin(), x.end(), v);
    const std::size_t i = static_cast<std::size_t>(it - x.begin()) - 1U;
    const float h = x[i + 1] - x[i];
    const float t = (v - x[i]) / h;
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * y[i] + (t3 - 2 * t2 + t) * h * m[i] + (-2 * t3 + 3 * t2) * y[i + 1] +
           (t3 - t2) * h * m[i + 1];
}

// Where increasing f crosses target in [lo, hi] (60 halvings); the end when out of range.
template <typename F>
float bisect_increasing(F f, float target, float lo, float hi) {
    if (target <= f(lo)) return lo;
    if (target >= f(hi)) return hi;
    for (int i = 0; i < 60; ++i) {
        const float mid = 0.5F * (lo + hi);
        (f(mid) < target ? lo : hi) = mid;
    }
    return 0.5F * (lo + hi);
}

}  // namespace dfee::detail
