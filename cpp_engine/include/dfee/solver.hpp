#pragma once

#include "dfee/develop_scan.hpp"
#include "dfee/reversal_density.hpp"
#include "dfee/bw_negative_density.hpp"

#include <memory>
#include "dfee/print_density.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "dfee/analyzer.hpp"
#include "dfee/bias.hpp"
#include "dfee/characteristic_curve.hpp"
#include "dfee/profile.hpp"

namespace dfee {

struct SolverInput {
    TonalDistribution tonal_distribution;
    ColorAnalysis hue_saturation_state;
    SpatialAnalysis spatial_frequency;
    std::unordered_map<std::string, float> clipping_ratios;
    std::optional<CameraBiasAnalysis> camera_input_bias;
    std::optional<int> raw_iso;
    AnalysisProvenance provenance;
};

struct SolverControls {
    float adaptation_strength = 1.0F;
    std::string exposure_intent = "Preserve";
    std::string color_cast_handling = "Auto";
    std::string grain_amount = "Auto";
    float grain_strength = -1.0F;
    float grain_size = -1.0F;
    float grain_roughness = -1.0F;
    // Relative grain controls (-1 = the film's own). Amount and Size are 0-200 with 100 = the
    // film; Character is 0-100 with 50 = the film. They win over the legacy absolute values.
    float grain_amount_rel = -1.0F;
    float grain_size_rel = -1.0F;
    float grain_character = -1.0F;
    bool grain_correlated = false;
    std::string grain_model; // Empty retains the legacy boolean contract.
    std::string halation_amount = "Auto";
    std::string output_finish = "Natural";
    float sharpness = 0.0F;
    float sharpness_mask = 0.5F;
    float film_color = 100.0F;
    float highlight_color_hold = 0.0F;
    float shadow_color_retention = 0.0F;
    float palette_range = 0.0F;
    float emulsion_color_density = 0.0F;
    float film_color_density = 100.0F;
    float film_color_compression = 100.0F;
    float highlight_rolloff = 100.0F;
    float film_contrast = 100.0F;
    float crossover = 100.0F;           // 0..200, 100 = stock's authored dye-layer crossover
    float develop_push = 0.0F;          // Push/Pull, stops (-2..2); 0 = normal development
    float light_character = 0.0F;       // 0..100, share of the shooting light's colour the film keeps
    // Temperature / Tint (-100..100). Applied before the film by the session; here only so
    // Auto scan keeps the chosen white balance instead of neutralizing it.
    float white_balance_temp = 0.0F, white_balance_tint = 0.0F;
    // Develop & Scan (slider units; all neutral = the stage is skipped).
    bool scan_auto = false;
    float scan_punch = 0.0F, scan_highlights = 0.0F, scan_shadows = 0.0F;   // -100..100
    float scan_fade = 0.0F;                                                  // 0..100
    std::string scan_fade_color = "stock";                                   // stock | neutral | warm | cool
    float scan_color = 0.0F, scan_palette = 0.0F;                            // -100..100
    float scan_balance_warmth = 0.0F, scan_balance_tint = 0.0F;              // -100..100
    float scan_black = 0.0F, scan_white = 0.0F;                              // -100..100, on Auto's levels
    float profile_strength = 100.0F;
    bool adaptive = true;              // scene-referred steering on/off
    float film_exposure_ev = 0.0F;        // Film Exposure slider value (stops); used for curve placement
    bool subtractive_pipeline = false;    // set true for filmic_v3/v4 (gates subtractive tone steering)
    bool characteristic_pipeline = false; // set true for filmic_v4 (gates characteristic curve path)
    bool negative_stage = false;          // filmic_v5: negative curve + scan re-centring before the curve
    bool scene_analysis_v2 = false;
    float halation_strength = 100.0F;  // 0..200, 100 = stock default (0 = off)
    float halation_threshold = 50.0F;  // 0..100, lower = more highlights bloom
    float halation_saturation = 100.0F;
    float halation_color = 0.0F;
    float shadow_lift = 0.0F;          // -100..100 bipolar; 0 = stock's natural base-fog floor
    float print_strength = 1.0F;
    float print_c = 0.0F;
    float print_m = 0.0F;
    float print_y = 0.0F;
    float print_contrast = 0.0F;
    float print_black_point = 0.0F;
    // Density print model (print_density_v1): printer timing in printer points.
    bool print_auto_timing = false;
    float print_density = 0.0F;
    float print_light_c = 0.0F;
    float print_light_m = 0.0F;
    float print_light_y = 0.0F;
};

struct InputDiagnosis {
    std::string tonal_state = "normal";
    float dynamic_range_stops = 0.0F;
    std::string shadow_cast = "normal";
    float midtone_anchor = 0.18F;
    float highlight_headroom = 0.0F;
    float neon_risk = 0.0F;
    float specular_candidate_strength = 0.0F;
};

struct PreFilmNormalization {
    float exposure_compensation_stops = 0.0F;
    float shadow_blue_normalization = 0.0F;
    float green_magenta_stabilization = 0.0F;
    float highlight_channel_recovery = 0.0F;
    float contrast_compensation = 0.0F;
    float highlights_compensation = 0.0F;
    float shadows_compensation = 0.0F;
    float blacks_compensation = 0.0F;
    float whites_compensation = 0.0F;
    float midtones_compensation = 0.0F;
    bool preserve_film_exposure_headroom = false;
};

struct FilmResponsePlan {
    bool exposure_referenced_zones = false;
    float material_exposure_ev = 0.0F;
    float toe_strength = 0.0F;
    float toe_length = 0.0F;
    float midtone_density = 0.0F;
    float shoulder_strength = 0.0F;
    float highlight_rolloff_start = 0.0F;
    float black_density_floor = 0.0F;
    float shadow_lift_knee = 0.25F;  // deep-shadow footprint of the base-fog floor (Shadow Lift widens/tightens it)
    float shadow_lift_amount = 0.0F; // compressive-toe lift strength (mirror of highlight_rolloff_amount; 0 = off, filmic_v3)
    float highlight_desaturation = 0.0F;
    float blue_cyan_compression = 0.0F;
    float red_orange_compression = 0.0F;
    float red_orange_chroma_protection = 0.0F;
    float red_source_chroma_protection = 0.0F;
    float yellow_green_muting = 0.0F;
    float neon_compression = 0.0F;
    float chroma_boost = 1.0F;
    std::array<float, 3> channel_toe_mult{1.0F, 1.0F, 1.0F};
    std::array<float, 3> channel_shoulder_mult{1.0F, 1.0F, 1.0F};
    std::array<float, 3> channel_midtone_mult{1.0F, 1.0F, 1.0F};
    std::array<float, 3> shadow_bias_lab{0.0F, 0.0F, 0.0F};
    std::array<float, 3> midtone_bias_lab{0.0F, 0.0F, 0.0F};
    std::array<float, 3> highlight_bias_lab{0.0F, 0.0F, 0.0F};
    float pan_weight_r = 0.25F;
    float pan_weight_g = 0.55F;
    float pan_weight_b = 0.20F;
    std::unordered_map<std::string, float> chroma_coupling;
    std::unordered_map<std::string, float> dye_contamination;
    std::unordered_map<std::string, float> hue_chroma_gain; // per-hue-family chroma gain (filmic_v3), 0 = neutral
    // Per-stock film crossover (drives the Crossbalance control). shadow/highlight_cast are
    // OKLab (a,b) direction magnitudes (~-1..1); exposure_sensitivity is how strongly the
    // scene's exposure shifts the shadow<->highlight balance. scene_exposure_key is resolved
    // from analysis (-1 underexposed .. +1 overexposed).
    std::array<float, 2> crossover_shadow_cast{0.0F, 0.0F};
    std::array<float, 2> crossover_highlight_cast{0.0F, 0.0F};
    float crossover_exposure_sensitivity = 0.0F;
    float scene_exposure_key = 0.0F;
    std::string stock_type = "color_negative";
    float film_color = 100.0F;
    float highlight_color_hold = 0.0F;
    float shadow_color_retention = 0.0F;
    float palette_range = 0.0F;
    float emulsion_color_density = 0.0F;
    float highlight_hold_sensitivity = 0.0F;
    float shadow_retention_sensitivity = 0.0F;
    float emulsion_density_sensitivity = 0.0F;
    float palette_range_sensitivity = 0.0F;
    std::vector<float> palette_anchors;
    std::vector<float> palette_anchor_weights;
    float film_color_density = 100.0F;    // control value (0..200), 100 = stock default
    float density_strength = 0.0F;        // stock authored subtractive-density strength
    float density_low_luma_limit = 0.10F; // OKLab L below which density is suppressed
    float film_color_compression = 100.0F; // control value (0..200), 100 = stock default
    float compression_strength = 0.0F;     // chroma-shoulder amount
    float compression_threshold = 0.45F;   // normalized chroma where the shoulder starts
    float compression_crosstalk = 0.0F;    // neighbour-lean amount
    float highlight_rolloff = 100.0F;      // control value (0..200), 100 = stock default
    float film_contrast = 100.0F;          // control value (0..200), 100 = stock default
    float profile_strength = 100.0F;       // master stock-tone control, 100 = authored baseline
    float tone_adaptive_factor = 1.0F;     // resolved scene-referred factor (report/diagnostic)
    float highlight_rolloff_knee = 1.0F;   // renderer highlight-shoulder knee (>=1.0 = off, filmic_v3)
    float highlight_rolloff_amount = 0.0F; // renderer highlight-shoulder strength (0 = off, filmic_v3)
    // Strength of the film tone response (1.0 = full, RAW/parity default). Reduced for
    // rendered (TIFF) inputs so the stock's tone curve is applied subtly on top of the
    // TIFF's baked-in tone rather than double-mapped (which blows highlights).
    float tone_response_strength = 1.0F;
    // Characteristic curve fields (filmic_v4 only). use_characteristic_curve is false
    // unless the stock YAML has a characteristic_curve.gamma key AND the pipeline is
    // filmic_v4; when false the renderer uses the legacy logistic path unchanged.
    bool use_characteristic_curve = false;
    CharacteristicCurve characteristic_curve;
    float scene_midtone_anchor = 0.18F;
    float scene_exposure_shift = 0.0F;
    std::array<float, 3> curve_gamma_mult{1.0F, 1.0F, 1.0F}; // per-dye-layer gamma; absorbs crossover
    // Negative stage (filmic_v5): scene log exposure -> negative -> scan re-centring -> the
    // curve above. recentre_ref_ev is the film exposure the scan undoes (0 with Auto scan off).
    bool use_negative_stage = false;
    NegativeCurve negative_curve;
    float recentre_ref_ev = 0.0F;
    // Reversal stage (slides with reversal_density tables, filmic_v5): per-layer positive
    // density from the data sheet, projected like a print. Replaces the negative stage;
    // the film exposure is not printed back.
    bool use_reversal_stage = false;
    std::shared_ptr<const ReversalDensityTables> reversal_tables;
    ReversalSettings reversal_settings;
    // Black-and-white negative stage (monochrome stocks with bw_negative_density tables,
    // filmic_v5): the data-sheet curve at the Push/Pull development time, scanned with the
    // shared grade. Replaces the negative stage and the characteristic curve. Auto scan is
    // applied as bw_curve->pin_density; recentre_ref_ev keeps the same value so the stages
    // after the film (scan_recentre_ev, print_back_ev) see the print-back as before.
    bool use_bw_negative_stage = false;
    std::shared_ptr<const BwDevelopedCurve> bw_curve;
    // Light character: OKLab {a, b} cast applied before the film (developed RAW only).
    std::array<float, 2> light_cast_ab{0.0F, 0.0F};
    // Shadow Lift for the characteristic-curve (filmic_v4) path, normalized to
    // [-1, 1]. Applied as a black-preserving toe on the final tone (see renderer)
    // rather than as a d_min floor lift, which reads as milky fog.
    float shadow_lift_norm = 0.0F;
    bool preserve_film_exposure_headroom = false;
};

// Stops the scan prints the negative back by (filmic_v5 with Auto scan; 0 otherwise). Stages
// that read exposure after the scan (colour placement, the halation source) subtract it.
[[nodiscard]] inline float scan_recentre_ev(const FilmResponsePlan& film) {
    return film.use_negative_stage || film.use_bw_negative_stage ? film.recentre_ref_ev : 0.0F;
}

// Exposure the colour stages place each pixel at: the printed placement under filmic_v5,
// the raw material exposure under filmic_v4, unchanged.
[[nodiscard]] inline float colour_stage_exposure_ev(const FilmResponsePlan& film) {
    return film.material_exposure_ev - scan_recentre_ev(film);
}

struct MaterialEffectsPlan {
    float grain_strength = 0.0F;
    float grain_size = 0.0F;
    float grain_roughness = 0.0F;
    float grain_amount_mult = 1.0F; // resolved amount relative to the stock (1 = the film's own)
    // filmic_v5: grain generated in negative density. G is the granularity in negative stops
    // at normal mid-grey, after Amount and push.
    float grain_granularity = 0.0F;
    bool grain_on_negative = false;
    bool grain_correlated = false;
    // Inputs which reproduce this plan's Auto result when passed back through
    // the Custom grain controls. These differ from the final strength when a
    // scene-wide noise-suppression factor is applied after user controls.
    float grain_custom_strength = 0.0F;
    float grain_custom_size = 0.0F;
    float grain_custom_roughness = 0.0F;
    float grain_chroma_strength = 0.0F;
    std::uint32_t grain_seed = 0U;
    std::string grain_family = "modern_color_negative_fine";
    float grain_target_pgi = 37.0F;
    float grain_clumpiness = 0.45F;
    float grain_micro_grit = 0.22F;
    float grain_layer_correlation = 0.75F;
    float grain_shadow_response = 0.72F;
    float grain_midtone_response = 1.0F;
    float grain_highlight_response = 0.28F;
    float grain_underexposure_coarsening = 0.25F;
    float grain_overexposure_smoothing = 0.25F;
    std::string grain_peak_zone = "lower_mid_to_mid";
    float grain_texture_masking = 1.0F;
    float halation_strength = 0.0F;
    float halation_threshold = 0.58F;  // luminance threshold where highlights begin to bloom (filmic_v3)
    bool halation_subtractive = false; // filmic_v3 threshold+strength halation model
    std::string halation_trigger = "specular_only";
    float halation_radius_inner = 5.0F;
    float halation_radius_outer = 20.0F;
    std::array<float, 3> halation_warm_core{1.0F, 0.22F, 0.08F};
    std::array<float, 3> halation_red_fringe{1.0F, 0.16F, 0.045F};
    float halation_core_weight = 1.0F;
    float halation_fringe_weight = 1.0F;
    float halation_saturation = 100.0F;
    float halation_color = 0.0F;
    bool halation_scene_response = false;
    bool halation_reference_v2 = false;
    float halation_exposure_gain = 1.0F;
    float bloom_strength = 0.0F;
    float edge_softening = 0.0F;
    float sharpness = 0.0F;
    float sharpness_mask = 0.5F;
};

struct PrintFinishPlan {
    float strength = 1.0F;
    float print_c = 0.0F;
    float print_m = 0.0F;
    float print_y = 0.0F;
    float print_contrast = 0.0F;
    float print_black_point = 0.0F;
    float shadow_lift = 0.02F;
    float contrast_boost = 1.10F;
    float highlight_rolloff = 0.78F;
    float highlight_rolloff_rate = 2.0F;
    float toe_depth = 0.85F;
    // Per-channel print tone curve (deeper print engine). 0/[1,1,1] = identity (no-op),
    // so profiles without these fields render exactly as before. Per-channel toe/shoulder
    // differences put the print's colour into the tone scale (see print-engine spec).
    float print_toe = 0.0F;
    float print_shoulder = 0.0F;
    std::array<float, 3> channel_toe_mult{1.0F, 1.0F, 1.0F};
    std::array<float, 3> channel_shoulder_mult{1.0F, 1.0F, 1.0F};
    std::array<float, 3> shadow_bias_lab{0.0F, 0.0F, 0.0F};
    std::array<float, 3> midtone_bias_lab{0.0F, 0.0F, 0.0F};
    std::array<float, 3> highlight_bias_lab{0.0F, 0.0F, 0.0F};
    float blue_suppression = 0.0F;
    float red_boost = 0.0F;
    float green_shift = 0.0F;
    float saturation_scale = 1.0F;
    float grain_strength = 0.0F;
    float grain_size = 0.3F;

    // Print V2 models the print as one bounded exposure-to-density response. Legacy
    // profiles retain the original path until they are individually reauthored.
    bool use_print_v2 = false;
    CharacteristicCurve characteristic_curve{};
    std::array<float, 3> neutral_balance_lab{0.0F, 0.0F, 0.0F};
    float chroma_scale = 1.0F;
    float shadow_chroma_scale = 1.0F;
    float highlight_chroma_scale = 1.0F;

    // Density print model (print_pipeline: print_density_v1). Checked before use_print_v2.
    bool use_print_density = false;
    std::optional<PrintDensityTables> density_tables;
    NegativeInversion negative;     // the camera stock's tone, for recovering exposure
    bool auto_timing = false;
    float density_points = 0.0F;    // printer points
    float light_c = 0.0F;
    float light_m = 0.0F;
    float light_y = 0.0F;
};

struct RenderPlan {
    std::string stock_type = "color_negative";
    InputDiagnosis input_diagnosis;
    PreFilmNormalization pre_film_normalization;
    FilmResponsePlan film_response;
    DevelopScanParams develop_scan;   // Develop & Scan stage, after grain and before print
    MaterialEffectsPlan material_effects;
    std::optional<PrintFinishPlan> print_finish;
    std::optional<PrintFinishPlan> paper_finish;   // Texture tab paper surface, after print
    std::vector<std::string> warnings;
};

class RenderPlanSolver {
public:
    [[nodiscard]] RenderPlan solve(
        const SolverInput& input,
        const FilmStockProfile& stock_profile,
        const SolverControls& controls = {},
        const PrintStockProfile* print_stock = nullptr) const;

    // Develop a RAW without an emulation profile. This deliberately retains only
    // scene placement: it must not inherit a negative/reversal stock bias, tone
    // compensation, grain, or colour response just because the user selected
    // "None" in the Film Lab.
    [[nodiscard]] RenderPlan solve_neutral(
        const SolverInput& input,
        const SolverControls& controls = {}) const;

    // A paper finish (Texture tab) is an authored print_v2 profile applied at full
    // strength with neutral timing, after any print.
    [[nodiscard]] PrintFinishPlan paper_finish_plan(const PrintStockProfile& paper) const;
};

// Re-derives the density print's negative inversion from the plan's final film stage.
// The session changes the film stage after solve (rendered-input tone strength, Shadows,
// Film exposure headroom), so call this after those changes and before printing.
void sync_print_inversion(RenderPlan& plan);

}  // namespace dfee
