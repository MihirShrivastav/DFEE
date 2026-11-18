#include "dfee/film_density_output.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dfee {

DensityReferenceOutput::DensityReferenceOutput(const FilmDensityPrototype& film) : film_(film) {
    if (film_.tail_policy() != DensityTailPolicy::AuthoredAsymptoticToeV1)
        throw std::invalid_argument("Neutral density reference requires authored_asymptotic_toe_v1");
    constexpr int subdivisions = 256;
    for (int c = 0; c < 3; ++c) {
        const auto& knots = film_.profile().curves[c];
        auto& table = inverse_[c];
        table.reserve((knots.size() - 1) * subdivisions + 1);
        table.push_back({film_.image_density_at(c, knots.front()[0]), knots.front()[0]});
        for (std::size_t i = 1; i < knots.size(); ++i) {
            if (knots[i][1] <= knots[i - 1][1])
                throw std::invalid_argument("Neutral reference cannot invert a density plateau");
            for (int j = 1; j <= subdivisions; ++j) {
                const float x = j == subdivisions ? knots[i][0]
                    : knots[i - 1][0] + (knots[i][0] - knots[i - 1][0]) * (static_cast<float>(j) / subdivisions);
                const double excess = film_.image_density_at(c, x);
                if (x <= table.back().log_h || excess <= table.back().image_density)
                    throw std::invalid_argument("Neutral inverse grid is not strictly increasing at working precision");
                table.push_back({excess, x});
            }
        }
    }
    reference_image_density_ = common_image_density(film_.profile().reference_log_h);
}

double DensityReferenceOutput::common_image_density(float log_h) const {
    double total = 0;
    for (int c = 0; c < 3; ++c) total += film_.image_density_at(c, log_h);
    return total / 3;
}

double DensityReferenceOutput::equivalent_log_h(int record, double excess) const {
    if (record < 0 || record > 2 || !std::isfinite(excess) || excess <= 0)
        throw std::invalid_argument("Inverse reference needs a valid record and positive finite image density");
    const auto& table = inverse_[record];
    double x;
    if (excess <= table.front().image_density) {
        x = table.front().log_h + std::log(excess / table.front().image_density) / std::log(10.0);
    } else if (excess >= table.back().image_density) {
        const float slope = film_.density_slope_at(record, table.back().log_h);
        x = table.back().log_h + (excess - table.back().image_density) / slope;
    } else {
        const auto upper = std::lower_bound(table.begin(), table.end(), excess,
            [](const InversePoint& point, double value) { return point.image_density < value; });
        const auto& a = *(upper - 1);
        const auto& b = *upper;
        const double t = (excess - a.image_density) / (b.image_density - a.image_density);
        x = a.log_h + t * (static_cast<double>(b.log_h) - a.log_h);
    }
    if (!std::isfinite(x) || std::abs(x) > 100)
        throw std::invalid_argument("Equivalent exposure is outside the reference model domain");
    return x;
}

std::array<float, 3> DensityReferenceOutput::positive(const DensitySample& sample,
                                                    DensityReferenceOutputControls controls) const {
    if (sample.tail_policy != film_.tail_policy()) throw std::invalid_argument("Neutral output sample/policy mismatch");
    if (!std::isfinite(controls.view.exposure_ev) || std::abs(controls.view.exposure_ev) > 16
            || !std::isfinite(controls.view.exponent) || controls.view.exponent <= 0 || controls.view.exponent > 4)
        throw std::invalid_argument("Invalid neutral output exposure/contrast");
    for (float balance : controls.balance_ev)
        if (!std::isfinite(balance) || std::abs(balance) > 8)
            throw std::invalid_argument("Invalid neutral output color balance");
    const double k = std::log(10.0) * controls.view.exponent;
    const auto log_expm1 = [](double x) { return x > 50 ? x + std::log1p(-std::exp(-x)) : std::log(std::expm1(x)); };
    const double normalization = std::log(0.18 / 0.82) - log_expm1(k * reference_image_density_);
    std::array<float, 3> result{};
    for (int c = 0; c < 3; ++c) {
        const double excess = sample.image_density[c];
        const double d = sample.density[c];
        if (!std::isfinite(d) || d < 0 || !std::isfinite(excess) || excess < 0
                || std::abs(film_.base_density()[c] + excess - d) > 1e-6 * std::max(1.0, d))
            throw std::invalid_argument("Invalid or inconsistent neutral output material sample");
        if (excess == 0) continue;
        const float x = static_cast<float>(equivalent_log_h(c, excess));
        const double common = common_image_density(x);
        const double log_odds = normalization + log_expm1(k * common)
            + (static_cast<double>(controls.view.exposure_ev) + controls.balance_ev[c]) * std::log(2.0);
        const double e = std::exp(-std::abs(log_odds));
        result[c] = static_cast<float>(log_odds >= 0 ? 1 / (1 + e) : e / (1 + e));
    }
    return result;
}

std::size_t DensityReferenceOutput::inverse_table_bytes() const noexcept {
    std::size_t bytes = 0;
    for (const auto& table : inverse_) bytes += table.capacity() * sizeof(InversePoint);
    return bytes;
}

}  // namespace dfee
