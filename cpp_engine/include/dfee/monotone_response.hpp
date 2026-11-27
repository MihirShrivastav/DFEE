#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace dfee {

// Standard PCHIP, using the same Fritsch-Butland slopes as independent_material.
// No fit/solver: authored knots, analytic monotonicity check and explicit tails.
class MonotoneResponse {
public:
    explicit MonotoneResponse(std::vector<std::array<double, 2>> knots = {}, bool unit_tails = false)
        : knots_(std::move(knots)) {
        if (knots_.empty()) return;
        if (knots_.size() < 2 || knots_.size() > 16) fail();
        std::vector<double> h, d;
        for (std::size_t i = 0; i < knots_.size(); ++i) {
            const auto& p = knots_[i];
            if (!std::isfinite(p[0]) || !std::isfinite(p[1])) fail();
            identity_ &= p[0] == p[1];
            if (i) {
                const double dx = p[0] - knots_[i - 1][0], dy = p[1] - knots_[i - 1][1];
                if (!std::isfinite(dx) || !std::isfinite(dy) || dx <= 0 || dy <= 0
                    || !std::isfinite(dy / dx)) fail();
                h.push_back(dx); d.push_back(dy / dx);
            }
        }
        slopes_.assign(knots_.size(), d.front());
        if (knots_.size() > 2) {
            slopes_.front() = endpoint(h[0], h[1], d[0], d[1]);
            slopes_.back() = endpoint(h.back(), h[h.size() - 2], d.back(), d[d.size() - 2]);
            for (std::size_t i = 1; i + 1 < knots_.size(); ++i) {
                const double w1 = 2 * h[i] + h[i - 1], w2 = h[i] + 2 * h[i - 1];
                slopes_[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i]);
            }
        }
        if (unit_tails) slopes_.front() = slopes_.back() = 1;
        if (std::ranges::any_of(slopes_, [](double slope) { return !std::isfinite(slope); })
            || slopes_.front() < 0 || slopes_.back() <= 0) fail();
        for (std::size_t i = 0; i < h.size(); ++i) {
            const double a = slopes_[i], b = slopes_[i + 1];
            const double q2 = 3 * (a + b - 2 * d[i]), q1 = 6 * d[i] - 4 * a - 2 * b;
            double minimum = std::min(a, b);
            if (q2 > 0) {
                const double t = -q1 / (2 * q2);
                if (t > 0 && t < 1) minimum = std::min(minimum, (q2 * t + q1) * t + a);
            }
            if (!std::isfinite(minimum) || minimum < -1e-12) fail();
        }
    }

    [[nodiscard]] bool identity() const { return identity_; }
    [[nodiscard]] double derivative(double x) const {
        if (!std::isfinite(x)) fail();
        if (identity_) return 1;
        if (x <= knots_.front()[0]) return slopes_.front();
        if (x >= knots_.back()[0]) return slopes_.back();
        const auto upper = std::upper_bound(knots_.begin(), knots_.end(), x,
            [](double value, const auto& p) { return value < p[0]; });
        const auto i = std::size_t(upper - knots_.begin() - 1);
        const double w = knots_[i + 1][0] - knots_[i][0], t = (x - knots_[i][0]) / w;
        return (6*t*t-6*t)*(knots_[i][1]-knots_[i+1][1])/w
             + (3*t*t-4*t+1)*slopes_[i] + (3*t*t-2*t)*slopes_[i+1];
    }
    [[nodiscard]] double operator()(double x) const {
        if (!std::isfinite(x)) fail();
        if (identity_) return x;
        if (x <= knots_.front()[0]) return knots_.front()[1] + (x - knots_.front()[0]) * slopes_.front();
        if (x >= knots_.back()[0]) return knots_.back()[1] + (x - knots_.back()[0]) * slopes_.back();
        const auto upper = std::upper_bound(knots_.begin(), knots_.end(), x,
            [](double value, const auto& p) { return value < p[0]; });
        const auto i = std::size_t(upper - knots_.begin() - 1);
        const double w = knots_[i + 1][0] - knots_[i][0], t = (x - knots_[i][0]) / w;
        const double t2 = t * t, t3 = t2 * t;
        return (2*t3-3*t2+1)*knots_[i][1] + (t3-2*t2+t)*w*slopes_[i]
             + (-2*t3+3*t2)*knots_[i+1][1] + (t3-t2)*w*slopes_[i+1];
    }

private:
    [[noreturn]] static void fail() { throw std::invalid_argument("Invalid monotone response knots/slopes"); }
    static double endpoint(double h0, double h1, double d0, double d1) {
        return std::max(0., ((2 * h0 + h1) * d0 - h0 * d1) / (h0 + h1));
    }
    std::vector<std::array<double, 2>> knots_;
    std::vector<double> slopes_;
    bool identity_ = true;
};

} // namespace dfee
