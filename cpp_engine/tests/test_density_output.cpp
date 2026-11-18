#include "dfee/film_density_output.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
template<class Action> bool rejects(Action action) {
    try { action(); } catch (const std::invalid_argument&) { return true; }
    return false;
}
dfee::DensityPrototypeProfile profile() {
    return dfee::load_density_prototype_profile(std::filesystem::path(DFEE_REPO_ROOT) / "profiles/experimental/portra_400_density_v0.yaml");
}
double reference_inverse(const dfee::FilmDensityPrototype& film, int record, double excess) {
    float low = -30, high = 30;
    for (int i = 0; i < 60; ++i) {
        const float mid = low + (high - low) * 0.5F;
        if (mid == low || mid == high) break;
        if (film.image_density_at(record, mid) < excess) low = mid;
        else high = mid;
    }
    return (static_cast<double>(low) + high) / 2;
}
void test_output() {
    const dfee::FilmDensityPrototype film(profile(), dfee::DensityTailPolicy::AuthoredAsymptoticToeV1);
    const dfee::DensityReferenceOutput output(film);
    double max_inverse_error_ev = 0, max_reference_error_ev = 0, max_neutral_spread = 0;
    float previous = 0;
    for (int i = 0; i <= 2000; ++i) {
        const float ev = -14 + i * 0.01F;
        const float h = 0.18F * std::exp2(ev);
        const auto material = film.evaluate_material({h, h, h});
        const auto before = material;
        const auto positive = output.positive(material);
        const auto bounds = std::minmax_element(positive.begin(), positive.end());
        const double spread = (*bounds.second - *bounds.first) / *bounds.second;
        max_neutral_spread = std::max(max_neutral_spread, spread);
        require(spread <= 1e-4, "Neutral reference must stay neutral over the declared exposure wedge");
        require(positive[0] > previous, "Neutral wedge must remain ordered");
        previous = positive[0];
        const float x = std::log10(h / 0.18F) + film.profile().reference_log_h;
        for (int c = 0; c < 3; ++c) {
            const double inverse = output.equivalent_log_h(c, material.image_density[c]);
            const double error = std::abs(inverse - x) / std::log10(2.0);
            const double reference_error = std::abs(inverse - reference_inverse(film, c, material.image_density[c])) / std::log10(2.0);
            max_inverse_error_ev = std::max(max_inverse_error_ev, error);
            max_reference_error_ev = std::max(max_reference_error_ev, reference_error);
            require(error <= 1e-4 && reference_error <= 1e-4, "Inverse lookup must match known exposure and independent bracketed inverse");
        }
        require(before.density == material.density && before.transmittance == material.transmittance
            && before.image_density == material.image_density && before.low_tail_records == material.low_tail_records,
            "Output cannot mutate material data");
    }
    for (int c = 0; c < 3; ++c)
        for (const auto& knot : film.profile().curves[c])
            require(output.equivalent_log_h(c, film.image_density_at(c, knot[0])) == knot[0], "Source-knot inverse must be exact");
    for (int c = 0; c < 3; ++c) {
        const auto& knots = film.profile().curves[c];
        for (float x : {-20.0F, knots.front()[0] - 1e-5F, knots.front()[0] + 1e-5F,
                knots.back()[0] - 1e-5F, knots.back()[0] + 1e-5F, 10.0F, 24.0F})
            require(std::abs(output.equivalent_log_h(c, film.image_density_at(c, x)) - x) / std::log10(2.0) <= 1e-4,
                "Analytic tail inverse and support seams must match material exposure");
    }
    for (float aim : {0.77F, 0.82F, 0.87F}) {
        auto anchored = profile();
        anchored.reference_log_h = film.log_h_at_density(0, aim);
        const dfee::FilmDensityPrototype placed(anchored, dfee::DensityTailPolicy::AuthoredAsymptoticToeV1);
        const dfee::DensityReferenceOutput placed_output(placed);
        for (float value : placed_output.positive(placed.evaluate_material({0.18F, 0.18F, 0.18F})))
            require(std::abs(value - 0.18F) < 1e-5F, "Explicit reference aims must retain neutral gray output");
    }
    const auto gray = output.positive(film.evaluate_material({0.18F, 0.18F, 0.18F}));
    for (float value : gray) require(std::abs(value - 0.18F) < 1e-5F, "Reference gray target");
    const auto sample = film.evaluate_material({0.001F, 0.018F, 0.18F}, 0, 0.15F);
    const auto normal = output.positive(sample);
    const auto exposed = output.positive(sample, {{1, 1.5F}, {}});
    const auto red_balance = output.positive(sample, {{0, 1.5F}, {1, 0, 0}});
    for (int c = 0; c < 3; ++c) {
        require(std::abs(exposed[c] - 2 * normal[c] / (1 + normal[c])) < 1e-6F, "Output EV is pre-shoulder gain");
        require(std::abs(red_balance[c] - (c == 0 ? exposed[c] : normal[c])) < 1e-6F, "Output balance cannot permute or affect other records");
    }
    const std::array<std::array<float, 3>, 6> patches{{{0.18F, 0.018F, 0.009F}, {0.018F, 0.18F, 0.009F},
        {0.009F, 0.018F, 0.18F}, {0.18F, 0.18F, 0.009F}, {0.009F, 0.18F, 0.18F}, {0.18F, 0.009F, 0.18F}}};
    for (auto patch : patches) {
        std::array<float, 3> previous_color{};
        for (int i = 0; i <= 2000; ++i) {
            auto rgb = patch;
            for (auto& value : rgb) value *= std::exp2(-14 + i * 0.01F);
            const auto color = output.positive(film.evaluate_material(rgb));
            for (int c = 0; c < 3; ++c) {
                require(std::isfinite(color[c]) && color[c] >= 0 && color[c] <= 1, "Finite bounded colored ramp");
                require(color[c] >= previous_color[c] - 1e-6F && color[c] - previous_color[c] < 0.02F, "Colored ramp must be continuous/ordered");
                for (int j = 0; j < 3; ++j)
                    if (patch[c] > patch[j]) require(color[c] >= color[j] - 1e-6F, "Shared tone scale cannot permute channel ordering");
            }
            previous_color = color;
        }
    }
    for (float ev : {-16.0F, 16.0F}) {
        for (const auto rgb : {std::array<float, 3>{0, 0, 0}, std::array<float, 3>{-1, 0.18F, 1e20F},
                std::array<float, 3>{1e-30F, 1e-10F, 1e-12F}}) {
            const auto material = film.evaluate_material(rgb, ev, 0.25F);
            const auto color = output.positive(material, {{ev, 4}, {8, -8, 0}});
            for (int c = 0; c < 3; ++c) {
                require(std::isfinite(color[c]) && color[c] >= 0 && color[c] <= 1, "Extreme output must be bounded");
                if (rgb[c] <= 0) require(color[c] == 0, "Zero/projected records must stay black");
            }
        }
    }
    require(output.inverse_table_bytes() < 200000, "Reference inverse tables must stay bounded for this profile");
    require(rejects([&] { dfee::DensityReferenceOutput invalid{dfee::FilmDensityPrototype(profile())}; }), "Reject constant-tail output combination");
    auto flat = profile(); flat.curves[0][4][1] = flat.curves[0][3][1];
    require(rejects([&] { dfee::DensityReferenceOutput invalid{dfee::FilmDensityPrototype(flat, dfee::DensityTailPolicy::AuthoredAsymptoticToeV1)}; }), "Reject ambiguous curve plateau");
    require(rejects([&] { (void)output.equivalent_log_h(0, 0); }), "Zero excess has no finite inverse");
    require(rejects([&] { (void)output.equivalent_log_h(3, 1); }), "Reject invalid inverse record");
    require(rejects([&] { (void)output.equivalent_log_h(0, std::numeric_limits<double>::infinity()); }), "Reject nonfinite inverse density");
    require(rejects([&] { (void)output.positive(sample, {{17, 1.5F}, {}}); }), "Reject output exposure outside contract");
    require(rejects([&] { (void)output.positive(sample, {{0, 0}, {}}); }), "Reject zero output exponent");
    require(rejects([&] { (void)output.positive(sample, {{0, 1.5F}, {0, 9, 0}}); }), "Reject output balance outside contract");
    auto invalid = sample; invalid.tail_policy = dfee::DensityTailPolicy::ConstantLow;
    require(rejects([&] { (void)output.positive(invalid); }), "Reject sample policy mismatch");
    invalid = sample; invalid.image_density[0] = -1;
    require(rejects([&] { (void)output.positive(invalid); }), "Reject negative image density");
    invalid = sample; invalid.image_density[0] += 1;
    require(rejects([&] { (void)output.positive(invalid); }), "Reject inconsistent total/image density");
    invalid = sample; invalid.density[0] = std::numeric_limits<float>::quiet_NaN();
    require(rejects([&] { (void)output.positive(invalid); }), "Reject nonfinite sample");
    std::cout << "max_inverse_error_ev=" << max_inverse_error_ev << " max_reference_error_ev=" << max_reference_error_ev
              << " max_neutral_spread=" << max_neutral_spread << " inverse_table_bytes=" << output.inverse_table_bytes() << '\n';
}
}

int main() {
    try { test_output(); std::cout << "Neutral density output tests passed\n"; return 0; }
    catch (const std::exception& error) { std::cerr << "Neutral output failure: " << error.what() << '\n'; return 1; }
}
