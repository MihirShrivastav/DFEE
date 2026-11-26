#include "dfee/independent_material.hpp"
#include "dfee/film_density.hpp"
#include "dfee/material_diagnostic.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void near(double a, double b, double tolerance = 1e-10) { check(std::abs(a-b) <= tolerance, "Numeric comparison failed"); }
template<class F> void rejects(F action) {
    bool rejected = false;
    try { action(); } catch (const std::exception&) { rejected = true; }
    check(rejected, "Invalid input was accepted");
}
dfee::IndependentMaterialDefinition synthetic(bool decreasing, int count = 1) {
    dfee::IndependentMaterialDefinition p;
    p.id = "synthetic"; p.revision = "synthetic_v1"; p.process = "authored";
    p.input_basis = "authored_records"; p.output_basis = "authored_effective_records";
    p.exposure_units = "log10_relative"; p.evidence = "authored_control";
    p.reference_evidence = "authored_unit_reference";
    p.model_evidence = "authored_independent_record_surrogate";
    for (int i = 0; i < count; ++i) {
        dfee::IndependentRecord r;
        r.label = "record_" + std::to_string(i);
        r.direction = decreasing ? dfee::DensityDirection::Decreasing : dfee::DensityDirection::Increasing;
        r.knots = decreasing ? std::vector<dfee::DensityKnot>{{-2, 3}, {0, 2}, {2, 1}}
                            : std::vector<dfee::DensityKnot>{{-2, 1}, {0, 2}, {2, 3}};
        r.zero_density = decreasing ? 4 : 0;
        p.records.push_back(r);
    }
    return p;
}
void test_synthetic() {
    using namespace dfee;
    for (bool down : {false, true}) for (int count : {1, 3}) {
        const IndependentMaterial film(synthetic(down, count));
        const auto input = FilmExposureInput{"authored_records", "test_input", std::vector<double>(count, 1)};
        const auto state = film.evaluate(input);
        check(state.output_basis == "authored_effective_records" && state.source_revision == "test_input", "Typed provenance");
        for (const auto& r : state.records) {
            near(*r.density, 2);
            near(*r.slope_per_ev, (down ? -.5 : .5) * std::log10(2.0));
        }
        for (int i = -100; i <= 100; ++i) {
            const double x = i / 50.0;
            const auto r = film.evaluate_record(0, std::pow(10., x));
            check(r.support == MaterialSupport::Supported, "Linear fixture support");
            near(*r.density, 2 + (down ? -.5 : .5) * x);
        }
        near(*film.evaluate_record(0, 0).density, down ? 4 : 0);
        check(!film.evaluate_record(0, 0).slope_per_ev, "Zero has no finite log derivative");
        check(film.evaluate_record(0, 1e-100).support == MaterialSupport::BelowSupport, "Low tail must not clamp");
        check(film.evaluate_record(0, 1e100).support == MaterialSupport::AboveSupport, "High tail must not extrapolate");
        auto renamed = film.definition(); renamed.id = "not_a_stock";
        near(*IndependentMaterial(renamed).evaluate_record(0, 2).density, *film.evaluate_record(0, 2).density, 0);
        auto bad_input = input; bad_input.basis = "linear_prophoto";
        rejects([&] { (void)film.evaluate(bad_input); });
        bad_input = input; bad_input.source_revision.clear();
        rejects([&] { (void)film.evaluate(bad_input); });
        bad_input = input; bad_input.relative_exposures.push_back(1);
        rejects([&] { (void)film.evaluate(bad_input); });
        for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
            rejects([&] { (void)film.evaluate_record(0, bad); });
        rejects([&] { (void)film.evaluate_record(3, 1); });
    }
    auto p = synthetic(false, 3);
    p.records[0].zero_density.reset();
    check(!IndependentMaterial(p).evaluate_record(0, 0).density, "Unknown zero must stay unknown");
    auto changed = FilmExposureInput{"authored_records", "a", {1, 1, 1}};
    const IndependentMaterial film(p);
    const auto a = film.evaluate(changed);
    changed.relative_exposures[1] = 10;
    const auto b = film.evaluate(changed);
    near(*a.records[0].density, *b.records[0].density, 0);
    near(*a.records[2].density, *b.records[2].density, 0);
    check(*a.records[1].density != *b.records[1].density, "Record independence");
}
void test_curved_and_validation() {
    using namespace dfee;
    for (bool down : {false, true}) {
        auto p = synthetic(down);
        p.records[0].knots = {{-2, 1}, {-1, 1.1}, {0, 1.1}, {.4, 2.4}, {2, 3}};
        if (down) for (auto& k : p.records[0].knots) k.density = 4-k.density;
        const IndependentMaterial film(p);
        double last = down ? 4 : 0;
        for (int i = 0; i <= 4000; ++i) {
            const double x = -2 + i*.001;
            const auto r = film.evaluate_record(0, std::pow(10., x));
            const double value = *r.density;
            check(down ? value <= last+1e-12 : value >= last-1e-12, "PCHIP monotonicity");
            check(value >= 1-1e-12 && value <= 3+1e-12, "PCHIP bounds");
            last = value;
        }
        for (const auto& k : p.records[0].knots) {
            near(*film.evaluate_record(0, std::pow(10., k.log_h)).density, k.density);
            if (k.log_h > -2 && k.log_h < 2) {
                auto l = film.evaluate_record(0, std::pow(10., k.log_h-1e-8));
                auto r = film.evaluate_record(0, std::pow(10., k.log_h+1e-8));
                near(*l.slope_per_ev, *r.slope_per_ev, 1e-6);
            }
        }
        near(*film.evaluate_record(0, std::pow(10., -.5)).slope_per_ev, 0);
    }
    auto p = synthetic(false); p.records[0].knots[1].log_h = -2;
    rejects([&] { IndependentMaterial bad(p); });
    p = synthetic(false); p.records[0].knots[1].density = 4;
    rejects([&] { IndependentMaterial bad(p); });
    p = synthetic(false); p.records[0].zero_density = 2;
    rejects([&] { IndependentMaterial bad(p); });
    p = synthetic(false); p.reference_log_h = 3;
    rejects([&] { IndependentMaterial bad(p); });
    p = synthetic(false); p.output_basis = "isolated_dyes";
    rejects([&] { IndependentMaterial bad(p); });
}
void test_sources() {
    using namespace dfee;
    const auto root = std::filesystem::path(DFEE_REPO_ROOT) / "profiles/experimental";
    const auto old = load_density_prototype_profile(root / "portra_400_density_v0.yaml");
    const IndependentMaterial portra(load_independent_material(root / "portra_400_independent_v1.yaml"));
    const IndependentMaterial e100(load_independent_material(root / "e100_independent_v1.yaml"));
    for (std::size_t c = 0; c < 3; ++c) {
        for (std::size_t i = 0; i < old.curves[c].size(); ++i) {
            near(portra.definition().records[c].knots[i].log_h, old.curves[c][i][0], 1e-6);
            near(portra.definition().records[c].knots[i].density, old.curves[c][i][1], 1e-6);
        }
        for (const auto* film : {&portra, &e100}) {
            for (const auto& k : film->definition().records[c].knots) {
                const double h = std::pow(10., k.log_h-film->definition().reference_log_h);
                const auto r = film->evaluate_record(c, h);
                check(r.support == MaterialSupport::Supported, "Source knot support");
                near(*r.density, k.density);
            }
            check(!film->evaluate_record(c, 0).density, "Published zero limit is unknown");
        }
    }
    near(*e100.evaluate_record(0, 1).density, 1.6653);
    near(*portra.evaluate_record(0, 1).density, .8884);
    check(e100.evaluate_record(0, 2).slope_per_ev.value() < 0, "Reversal direction");
    check(portra.evaluate_record(0, 2).slope_per_ev.value() > 0, "Negative direction");
}

void test_readout_and_mapping_boundary() {
    using namespace dfee;
    for (bool down : {false, true}) {
        IndependentMaterial film(synthetic(down));
        MaterialDiagnosticReadout view(film);
        const auto state = film.evaluate({"authored_records", "source_v1", {1}});
        near(*view.positive_records(state)[0], .18);
        near(*view.positive_records(state, 1)[0], .36);
        check(*view.positive_records(film.evaluate({"authored_records", "source_v1", {2}}))[0] > .18,
              "Both negative and reversal diagnostics brighten with exposure");
        near(*state.records[0].density, 2, 0);
        auto unsupported = film.evaluate({"authored_records", "source_v1", {1e100}});
        check(!view.positive_records(unsupported)[0], "Unsupported records must not become black");
        auto wrong = state; wrong.output_basis = "effective_status_A";
        rejects([&] { (void)view.positive_records(wrong); });
        wrong = state; wrong.definition_binding.reset();
        rejects([&] { (void)view.positive_records(wrong); });
        wrong = state; wrong.records[0].support = MaterialSupport::AboveSupport;
        rejects([&] { (void)view.positive_records(wrong); });
        auto p = film.definition(); p.process = "different_process_same_revision";
        IndependentMaterial other(p);
        rejects([&] { (void)view.positive_records(other.evaluate({"authored_records", "source_v1", {1}})); });
        p = film.definition(); p.records[0].knots[1].density += .01;
        IndependentMaterial changed(p);
        rejects([&] { (void)view.positive_records(changed.evaluate({"authored_records", "source_v1", {1}})); });
        // An identical definition in a separate object is compatible by content.
        IndependentMaterial equivalent(film.definition());
        near(*view.positive_records(equivalent.evaluate({"authored_records", "source_v1", {1}}))[0], .18);
        rejects([&] { (void)view.positive_records(state, std::numeric_limits<double>::quiet_NaN()); });
    }
    auto mixed = synthetic(false, 3); mixed.records[1] = synthetic(true).records[0]; mixed.records[1].label = "record_1";
    IndependentMaterial mixed_film(mixed);
    rejects([&] { MaterialDiagnosticReadout invalid(mixed_film); });
    ExposureMappingContext context{"mapper_v1", "authored_unit_v1", "authored_D50", "scene_v1", "authored_records"};
    auto mapped = checked_mapping_result(context, {1, 2, 3});
    check(mapped.exposure.has_value() && mapped.exposure->relative_exposures[1] == 2, "Supported HDR exposure unchanged");
    context.lookup_bounded = true;
    check(!checked_mapping_result(context, {1,2,3}).exposure, "Bounded lookup is unsupported");
    context.lookup_bounded = false; context.intensity_floor_used = true;
    check(!checked_mapping_result(context, {0,0,0}).exposure, "Floor use is unsupported");
    context.intensity_floor_used = false;
    check(checked_mapping_result(context, {0,0,0}, true).support == MappingSupport::Zero, "Exact zero is explicit");
    check(!checked_mapping_result(context, {-1,2,3}).exposure, "Negative photons rejected");
    rejects([&] { (void)checked_mapping_result(context, {0,0,0}); });
    context.illumination_id.clear();
    rejects([&] { (void)checked_mapping_result(context, {1,2,3}); });
}
}
int main() {
    try { test_synthetic(); test_curved_and_validation(); test_sources(); test_readout_and_mapping_boundary();
        std::cout << "Independent material: synthetic, PCHIP, domain, provenance and source controls passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
