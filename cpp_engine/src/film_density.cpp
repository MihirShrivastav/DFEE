#include "dfee/film_density.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <stdexcept>
#include <utility>
#include <yaml-cpp/yaml.h>

namespace dfee {
DensityPrototypeProfile load_density_prototype_profile(const std::filesystem::path& path) {
    const auto root = YAML::LoadFile(path.string());
    if (root["schema_version"].as<int>() != 1) throw std::invalid_argument("Unsupported density prototype profile schema");
    DensityPrototypeProfile profile;
    profile.id = root["id"].as<std::string>();
    profile.source_url = root["source_url"].as<std::string>();
    profile.source_sha256 = root["source_sha256"].as<std::string>();
    profile.calibration_status = root["calibration_status"].as<std::string>();
    profile.reference_log_h = root["reference_log_h"].as<float>();
    profile.scan_exponent = root["scan_exponent"].as<float>();
    const auto matrix = root["record_matrix"].as<std::vector<float>>();
    if (matrix.size() != 9) throw std::invalid_argument("Density record matrix needs nine coefficients");
    std::copy(matrix.begin(), matrix.end(), profile.record_matrix.begin());
    const std::array<const char*, 3> keys{"red", "green", "blue"};
    for (int c = 0; c < 3; ++c) {
        const auto nodes = root["curves"][keys[c]];
        if (!nodes.IsSequence() || nodes.size() < 2 || nodes.size() > 256)
            throw std::invalid_argument("Density curves need 2..256 knots");
        for (const auto& node : nodes) {
            const auto point = node.as<std::vector<float>>();
            if (point.size() != 2) throw std::invalid_argument("Density knots need log10 exposure and optical density");
            profile.curves[c].push_back({point[0], point[1]});
        }
    }
    return profile;
}

FilmDensityPrototype::FilmDensityPrototype(DensityPrototypeProfile profile, DensityTailPolicy tail_policy)
    : profile_(std::move(profile)), tail_policy_(tail_policy) {
    if (tail_policy_ != DensityTailPolicy::ConstantLow && tail_policy_ != DensityTailPolicy::AuthoredAsymptoticToeV1)
        throw std::invalid_argument("Unknown density tail policy");
    if (profile_.id.empty() || profile_.source_url.empty() || profile_.source_sha256.size() != 64
            || !std::all_of(profile_.source_sha256.begin(), profile_.source_sha256.end(), [](unsigned char c) { return std::isxdigit(c); })
            || profile_.calibration_status != "uncalibrated_prototype"
            || !std::isfinite(profile_.reference_log_h) || !std::isfinite(profile_.scan_exponent)
            || profile_.scan_exponent <= 0 || profile_.scan_exponent > 4)
        throw std::invalid_argument("Invalid or misleading density prototype metadata");
    for (int c = 0; c < 3; ++c) {
        float sum = 0;
        for (int j = 0; j < 3; ++j) {
            const float coefficient = profile_.record_matrix[c * 3 + j];
            if (!std::isfinite(coefficient) || coefficient < 0) throw std::invalid_argument("Invalid effective-record matrix");
            sum += coefficient;
        }
        if (std::abs(sum - 1.0F) > 1e-5F) throw std::invalid_argument("Effective-record matrix must preserve neutral exposure");
        const auto& knots = profile_.curves[c];
        if (knots.size() < 2 || knots.size() > 256) throw std::invalid_argument("Invalid density curve size");
        std::vector<float> secants;
        for (std::size_t i = 0; i < knots.size(); ++i) {
            if (!std::isfinite(knots[i][0]) || !std::isfinite(knots[i][1]) || knots[i][1] < 0 || knots[i][1] > 8
                    || std::abs(knots[i][0]) > 20)
                throw std::invalid_argument("Invalid density knot");
            if (i > 0) {
                const float dx = knots[i][0] - knots[i - 1][0];
                if (dx < 1e-4F || knots[i][1] < knots[i - 1][1]) throw std::invalid_argument("Density knots must increase in exposure and not decrease in density");
                secants.push_back((knots[i][1] - knots[i - 1][1]) / dx);
            }
        }
        if (profile_.reference_log_h <= knots.front()[0] || profile_.reference_log_h >= knots.back()[0])
            throw std::invalid_argument("Reference exposure must be inside measured curve support");
        auto& slopes = slopes_[c];
        slopes.resize(knots.size());
        slopes.front() = 0; // C1 join to the declared constant low tail.
        base_density_[c] = knots.front()[1];
        if (tail_policy_ == DensityTailPolicy::AuthoredAsymptoticToeV1) {
            slopes.front() = secants.front();
            base_density_[c] -= static_cast<double>(slopes.front()) / std::log(10.0);
            if (slopes.front() <= 0 || base_density_[c] < 0)
                throw std::invalid_argument("Authored toe needs positive initial slope and nonnegative estimated base");
        }
        slopes.back() = secants.back();
        for (std::size_t i = 1; i + 1 < knots.size(); ++i) {
            const float left = secants[i - 1], right = secants[i];
            const float hl = knots[i][0] - knots[i - 1][0], hr = knots[i + 1][0] - knots[i][0];
            const float w1 = 2 * hr + hl, w2 = hr + 2 * hl;
            slopes[i] = left > 0 && right > 0 ? (w1 + w2) / (w1 / left + w2 / right) : 0;
        }
        if (tail_policy_ == DensityTailPolicy::AuthoredAsymptoticToeV1) {
            // Analytic derivative minimum on the changed first Hermite interval.
            const double a = 3.0 * (slopes[0] + slopes[1] - 2.0 * secants[0]);
            const double b = 6.0 * secants[0] - 4.0 * slopes[0] - 2.0 * slopes[1];
            if (a > 0) {
                const double t = -b / (2 * a);
                if (t > 0 && t < 1 && (a * t + b) * t + slopes[0] < -1e-8)
                    throw std::invalid_argument("Authored toe join is not monotone");
            }
        }
        reference_density_[c] = density_at(c, profile_.reference_log_h);
        if (reference_density_[c] - knots.front()[1] < 0.01F)
            throw std::invalid_argument("Reference density is too close to base density for inversion");
    }
}

float FilmDensityPrototype::density_at(int record, float log_h) const {
    if (record < 0 || record > 2 || !std::isfinite(log_h) || std::abs(log_h) > 100)
        throw std::invalid_argument("Invalid record or exposure");
    const auto& knots = profile_.curves[record];
    if (log_h <= knots.front()[0]) {
        if (tail_policy_ == DensityTailPolicy::AuthoredAsymptoticToeV1)
            return static_cast<float>(base_density_[record] + image_density_at(record, log_h));
        return knots.front()[1];
    }
    if (log_h >= knots.back()[0]) return knots.back()[1] + (log_h - knots.back()[0]) * slopes_[record].back();
    const auto upper = std::upper_bound(knots.begin(), knots.end(), log_h,
        [](float x, const auto& point) { return x < point[0]; });
    const auto i = static_cast<std::size_t>(upper - knots.begin() - 1);
    const float width = knots[i + 1][0] - knots[i][0], t = (log_h - knots[i][0]) / width;
    const float t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * knots[i][1] + (t3 - 2 * t2 + t) * width * slopes_[record][i]
        + (-2 * t3 + 3 * t2) * knots[i + 1][1] + (t3 - t2) * width * slopes_[record][i + 1];
}

double FilmDensityPrototype::image_density_at(int record, float log_h) const {
    if (record < 0 || record > 2 || !std::isfinite(log_h) || std::abs(log_h) > 100)
        throw std::invalid_argument("Invalid image-density record or exposure");
    const auto& first = profile_.curves[record].front();
    if (log_h <= first[0])
        return (static_cast<double>(first[1]) - base_density_[record])
            * std::exp(std::log(10.0) * (static_cast<double>(log_h) - first[0]));
    return static_cast<double>(density_at(record, log_h)) - base_density_[record];
}

float FilmDensityPrototype::density_slope_at(int record, float log_h) const {
    (void)density_at(record, log_h); // Shared public domain validation.
    const auto& knots = profile_.curves[record];
    if (log_h <= knots.front()[0])
        return tail_policy_ == DensityTailPolicy::ConstantLow ? 0
            : static_cast<float>(std::log(10.0) * image_density_at(record, log_h));
    if (log_h >= knots.back()[0]) return slopes_[record].back();
    const auto upper = std::upper_bound(knots.begin(), knots.end(), log_h,
        [](float x, const auto& point) { return x < point[0]; });
    const auto i = static_cast<std::size_t>(upper - knots.begin() - 1);
    const float width = knots[i + 1][0] - knots[i][0], t = (log_h - knots[i][0]) / width;
    return 6 * t * (1 - t) * (knots[i + 1][1] - knots[i][1]) / width
        + (3 * t * t - 4 * t + 1) * slopes_[record][i]
        + (3 * t * t - 2 * t) * slopes_[record][i + 1];
}

float FilmDensityPrototype::log_h_at_density(int record, float density) const {
    if (record < 0 || record > 2 || !std::isfinite(density))
        throw std::invalid_argument("Invalid inverse density input");
    const auto& knots = profile_.curves[record];
    if (density <= knots.front()[1] || density >= knots.back()[1])
        throw std::invalid_argument("Inverse density must lie strictly inside curve support");
    for (std::size_t i = 1; i < knots.size(); ++i)
        if (knots[i][1] == density && knots[i - 1][1] == density)
            throw std::invalid_argument("Inverse density is ambiguous on a plateau");
    float low = knots.front()[0], high = knots.back()[0];
    for (int i = 0; i < 48; ++i) {
        const float middle = low + (high - low) * 0.5F;
        if (middle == low || middle == high) break;
        if (density_at(record, middle) < density) low = middle;
        else high = middle;
    }
    return low + (high - low) * 0.5F;
}

DensitySample FilmDensityPrototype::evaluate(const std::array<float, 3>& rgb, float exposure_ev, float coupling) const {
    auto result = evaluate_material(rgb, exposure_ev, coupling);
    result.preview_prophoto = diagnostic_positive(result, {0, profile_.scan_exponent});
    return result;
}

DensitySample FilmDensityPrototype::evaluate_material(const std::array<float, 3>& rgb, float exposure_ev, float coupling) const {
    if (!std::isfinite(exposure_ev) || std::abs(exposure_ev) > 16 || !std::isfinite(coupling) || coupling < 0 || coupling > 0.25F)
        throw std::invalid_argument("Invalid density exposure/coupling control");
    for (float value : rgb)
        if (!std::isfinite(value) || std::abs(value) > 1e20F) throw std::invalid_argument("Invalid density RGB input");
    DensitySample result;
    result.tail_policy = tail_policy_;
    std::array<float, 3> exposure{}, activity{};
    std::array<bool, 3> positive{};
    for (int c = 0; c < 3; ++c) {
        float h = 0;
        for (int j = 0; j < 3; ++j) h += profile_.record_matrix[c * 3 + j] * rgb[j];
        result.nonpositive_records += h <= 0;
        positive[c] = h > 0;
        result.floored_records += h < 1e-12F;
        exposure[c] = std::log10(std::max(h, 1e-12F) / 0.18F) + profile_.reference_log_h + exposure_ev * std::log10(2.0F);
        activity[c] = std::tanh(exposure[c] - profile_.reference_log_h);
    }
    const float mean_activity = (activity[0] + activity[1] + activity[2]) / 3;
    for (int c = 0; c < 3; ++c) {
        const float log_h = exposure[c] + coupling * (activity[c] - mean_activity);
        result.low_tail_records += log_h < profile_.curves[c].front()[0];
        result.high_tail_records += log_h > profile_.curves[c].back()[0];
        float d = density_at(c, log_h);
        if (tail_policy_ == DensityTailPolicy::AuthoredAsymptoticToeV1) {
            result.image_density[c] = positive[c] ? image_density_at(c, log_h) : 0;
            if (!positive[c]) d = static_cast<float>(base_density_[c]);
        }
        result.density[c] = d;
        result.transmittance[c] = std::pow(10.0F, -d);
    }
    return result;
}

std::array<float, 3> FilmDensityPrototype::diagnostic_positive(const DensitySample& sample, DensityDiagnosticView view) const {
    if (sample.tail_policy != tail_policy_) throw std::invalid_argument("Density sample/view tail policy mismatch");
    if (!std::isfinite(view.exposure_ev) || std::abs(view.exposure_ev) > 16
            || !std::isfinite(view.exponent) || view.exponent <= 0 || view.exponent > 4)
        throw std::invalid_argument("Invalid diagnostic view controls");
    std::array<float, 3> result{};
    for (int c = 0; c < 3; ++c) {
        const float d = sample.density[c];
        if (!std::isfinite(d) || d < 0) throw std::invalid_argument("Invalid diagnostic density");
        const double base = base_density_[c];
        double excess = static_cast<double>(d) - base;
        if (tail_policy_ == DensityTailPolicy::AuthoredAsymptoticToeV1) {
            excess = sample.image_density[c];
            if (!std::isfinite(excess) || excess < 0
                    || std::abs(base + excess - d) > 1e-6 * std::max(1.0, static_cast<double>(d)))
                throw std::invalid_argument("Invalid or inconsistent image density");
        }
        const double k = std::log(10.0) * view.exponent;
        const auto log_expm1 = [](double x) { return x > 50 ? x + std::log1p(-std::exp(-x)) : std::log(std::expm1(x)); };
        if (excess <= 0) continue;
        const double log_u = std::log(0.18 / 0.82) + log_expm1(k * excess)
            - log_expm1(k * (reference_density_[c] - base)) + view.exposure_ev * std::log(2.0);
        const double e = std::exp(-std::abs(log_u));
        result[c] = static_cast<float>(log_u >= 0 ? 1 / (1 + e) : e / (1 + e));
    }
    return result;
}
}
