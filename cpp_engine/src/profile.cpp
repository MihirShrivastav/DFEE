#include "dfee/profile.hpp"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace dfee {
namespace {

[[nodiscard]] std::string trim(std::string value) {
    const auto first = std::ranges::find_if_not(value, [](unsigned char c) { return std::isspace(c) != 0; });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char c) { return std::isspace(c) != 0; }).base();
    if (first >= last) {
        return {};
    }
    return {first, last};
}

[[nodiscard]] std::string join_path(const std::string& prefix, const std::string& key) {
    if (prefix.empty()) {
        return key;
    }
    return prefix + "." + key;
}

[[nodiscard]] std::string scalar_to_string(const YAML::Node& node) {
    return trim(node.as<std::string>());
}

[[nodiscard]] bool try_parse_double(const std::string& value, double& out) {
    try {
        size_t consumed = 0;
        out = std::stod(value, &consumed);
        return consumed == value.size();
    } catch (...) {
        return false;
    }
}

[[nodiscard]] std::vector<double> parse_numeric_sequence(const YAML::Node& node) {
    std::vector<double> values;
    values.reserve(node.size());
    for (const auto& item : node) {
        if (!item.IsScalar()) {
            throw std::runtime_error("Expected a scalar numeric sequence item.");
        }
        values.push_back(item.as<double>());
    }
    return values;
}

template <typename TProfile>
void flatten_yaml_node(
    const YAML::Node& node,
    const std::string& prefix,
    TProfile& profile) {
    if (node.IsMap()) {
        for (const auto& entry : node) {
            if (!entry.first.IsScalar()) {
                throw std::runtime_error("Profile keys must be scalar strings.");
            }
            flatten_yaml_node(entry.second, join_path(prefix, scalar_to_string(entry.first)), profile);
        }
        return;
    }

    if (node.IsSequence()) {
        if (node.size() == 0) {
            profile.string_values[prefix] = "[]";
            return;
        }
        profile.numeric_arrays[prefix] = parse_numeric_sequence(node);
        return;
    }

    if (node.IsScalar()) {
        const std::string value = scalar_to_string(node);
        double number = 0.0;
        if (try_parse_double(value, number)) {
            profile.numeric_values[prefix] = number;
        } else {
            profile.string_values[prefix] = value;
        }
        return;
    }

    if (node.IsNull()) {
        profile.string_values[prefix] = "null";
        return;
    }

    throw std::runtime_error("Unsupported YAML node type in profile.");
}

[[nodiscard]] YAML::Node load_yaml_document(const std::filesystem::path& path, const std::string& kind) {
    try {
        const YAML::Node root = YAML::LoadFile(path.string());
        if (!root || root.IsNull()) {
            throw std::runtime_error(kind + " profile must contain a YAML mapping at the top level.");
        }
        if (!root.IsMap()) {
            throw std::runtime_error(kind + " profile must contain a YAML mapping at the top level.");
        }
        return root;
    } catch (const YAML::Exception& ex) {
        throw std::runtime_error("Failed to parse YAML file " + path.string() + ": " + ex.what());
    }
}

void require_mapping_key(const YAML::Node& root, const std::string& key, const std::filesystem::path& path, const std::string& kind) {
    const YAML::Node node = root[key];
    if (!node || node.IsNull()) {
        throw std::runtime_error(kind + " profile " + path.string() + " is missing required section: '" + key + "'");
    }
}

void validate_film_stock_profile_schema(const YAML::Node& root, const std::filesystem::path& path) {
    static constexpr const char* kRequiredKeys[] = {
        "stock_id",
        "stock_name",
        "stock_type",
        "adaptation",
        "tone_response",
        "color_response",
        "hue_saturation_response",
        "grain",
        "halation",
    };
    for (const char* key : kRequiredKeys) {
        require_mapping_key(root, key, path, "Film stock");
    }
    if (!root["stock_id"].IsScalar()) {
        throw std::runtime_error("Film stock profile " + path.string() + " has a non-scalar stock_id.");
    }
    if (!root["stock_name"].IsScalar()) {
        throw std::runtime_error("Film stock profile " + path.string() + " has a non-scalar stock_name.");
    }
    if (!root["stock_type"].IsScalar()) {
        throw std::runtime_error("Film stock profile " + path.string() + " has a non-scalar stock_type.");
    }
    if (!root["adaptation"].IsMap() || !root["tone_response"].IsMap() || !root["color_response"].IsMap() ||
        !root["hue_saturation_response"].IsMap() || !root["grain"].IsMap() || !root["halation"].IsMap()) {
        throw std::runtime_error("Film stock profile " + path.string() + " has one or more required sections with the wrong YAML type.");
    }
}

void validate_print_stock_profile_schema(const YAML::Node& root, const std::filesystem::path& path) {
    // The density print model carries measured tables instead of the authored tone/colour sections.
    if (root["print_pipeline"] && root["print_pipeline"].IsScalar() &&
        root["print_pipeline"].as<std::string>() == "print_density_v1") {
        for (const char* key : {"print_stock_id", "print_stock_name", "density", "default_timing"}) {
            require_mapping_key(root, key, path, "Print stock");
        }
        if (!root["print_stock_id"].IsScalar() || !root["print_stock_name"].IsScalar() ||
            !root["density"].IsMap() || !root["default_timing"].IsMap()) {
            throw std::runtime_error("Print stock profile " + path.string() + " has one or more required sections with the wrong YAML type.");
        }
        return;
    }
    static constexpr const char* kRequiredKeys[] = {
        "print_stock_id",
        "print_stock_name",
        "tone",
        "color",
        "grain",
    };
    for (const char* key : kRequiredKeys) {
        require_mapping_key(root, key, path, "Print stock");
    }
    if (!root["print_stock_id"].IsScalar()) {
        throw std::runtime_error("Print stock profile " + path.string() + " has a non-scalar print_stock_id.");
    }
    if (!root["print_stock_name"].IsScalar()) {
        throw std::runtime_error("Print stock profile " + path.string() + " has a non-scalar print_stock_name.");
    }
    if (!root["tone"].IsMap() || !root["color"].IsMap() || !root["grain"].IsMap()) {
        throw std::runtime_error("Print stock profile " + path.string() + " has one or more required sections with the wrong YAML type.");
    }
}

template <typename TProfile>
void flatten_profile_document(const YAML::Node& root, TProfile& profile) {
    for (const auto& entry : root) {
        if (!entry.first.IsScalar()) {
            throw std::runtime_error("Profile keys must be scalar strings.");
        }
        flatten_yaml_node(entry.second, scalar_to_string(entry.first), profile);
    }
}

template <typename TProfile>
void validate_profile_fields(
    const TProfile& profile,
    const std::unordered_set<std::string>& numeric_fields,
    const std::unordered_set<std::string>& array_fields,
    const std::unordered_set<std::string>& string_fields,
    const std::unordered_set<std::string>& variable_array_fields,
    const std::string& kind) {
    for (const auto& [key, value] : profile.numeric_values) {
        if (!numeric_fields.contains(key)) {
            throw std::runtime_error(kind + " profile contains an unsupported numeric field: '" + key + "'.");
        }
        if (!std::isfinite(value)) {
            throw std::runtime_error(kind + " profile contains a non-finite numeric field: '" + key + "'.");
        }
    }
    for (const auto& [key, values] : profile.numeric_arrays) {
        const bool is_fixed3 = array_fields.contains(key);
        const bool is_variable = variable_array_fields.contains(key);
        if (!is_fixed3 && !is_variable) {
            throw std::runtime_error(kind + " profile contains an unsupported array field: '" + key + "'.");
        }
        if (is_fixed3 && values.size() != 3U) {
            throw std::runtime_error(kind + " profile array field must contain exactly three values: '" + key + "'.");
        }
        if (values.empty()) {
            throw std::runtime_error(kind + " profile array field must not be empty: '" + key + "'.");
        }
        for (const double value : values) {
            if (!std::isfinite(value)) {
                throw std::runtime_error(kind + " profile contains a non-finite array value: '" + key + "'.");
            }
        }
    }
    for (const auto& [key, value] : profile.string_values) {
        if (!string_fields.contains(key)) {
            throw std::runtime_error(kind + " profile contains an unsupported string field: '" + key + "'.");
        }
        if (value.empty()) {
            throw std::runtime_error(kind + " profile contains an empty string field: '" + key + "'.");
        }
    }
}

void validate_native_film_stock_contract(const FilmStockProfile& profile) {
    static const std::unordered_set<std::string> kNumericFields{
        "adaptation.base_iso", "adaptation.default_strength", "adaptation.camera_cast_compensation_sensitivity",
        "adaptation.highlight_stress_sensitivity", "adaptation.shadow_noise_sensitivity",
        "adaptation.design_illuminant_k", "adaptation.green_light_rejection",
        "tone_response.toe_strength", "tone_response.toe_length", "tone_response.midtone_contrast",
        "tone_response.shoulder_strength", "tone_response.highlight_rolloff_start", "tone_response.black_density_floor",
        "tone_response.raw_baseline_strength",
        "tone_response.profile_strength_toe_sensitivity",
        "tone_response.profile_strength_midtone_sensitivity",
        "tone_response.profile_strength_shoulder_sensitivity",
        "tone_response.profile_strength_rolloff_sensitivity",
        "color_response.blue_cast_suppression", "color_response.green_magenta_stabilization",
        "color_response.pan_weight_r", "color_response.pan_weight_g", "color_response.pan_weight_b",
        "hue_saturation_response.saturation_boost", "hue_saturation_response.red_orange_midtone_compression",
        "hue_saturation_response.red_orange_chroma_protection",
        "hue_saturation_response.red_source_chroma_protection",
        "hue_saturation_response.yellow_green_muting", "hue_saturation_response.cyan_blue_highlight_compression",
        "hue_saturation_response.neon_compression", "hue_saturation_response.highlight_desaturation",
        "grain.size", "grain.strength", "grain.roughness", "grain.chroma_strength", "grain.texture_masking",
        "grain.target_pgi_35mm_4x6", "grain.clumpiness", "grain.micro_grit", "grain.layer_correlation",
        "grain.shadow_response", "grain.midtone_response", "grain.highlight_response",
        "grain.underexposure_coarsening", "grain.overexposure_smoothing", "grain.granularity",
        "halation.strength", "halation.threshold", "halation.radius_inner", "halation.radius_outer",
        "halation.core_weight", "halation.fringe_weight", "halation.bloom_strength",
        "halation.scene_response", "halation.exposure_gain", "halation.reference_v2",
        "chroma_coupling.hi_rolloff_start", "chroma_coupling.hi_rolloff_rate", "chroma_coupling.hi_compression",
        "chroma_coupling.sh_rolloff_start", "chroma_coupling.sh_compression", "chroma_coupling.hi_hue_conv_rad",
        "chroma_coupling.hi_hue_conv_str",
        "dye_contamination.r_to_g", "dye_contamination.g_to_r", "dye_contamination.b_to_g",
        "dye_contamination.b_to_r", "dye_contamination.r_to_b", "dye_contamination.g_to_b",
        "color_character.highlight_hold_sensitivity",
        "color_character.shadow_retention_sensitivity",
        "color_character.emulsion_density_sensitivity",
        "color_character.palette.range_sensitivity",
        "density.strength", "density.low_luma_limit",
        "compression.strength", "compression.threshold", "compression.crosstalk",
        "hue_chroma_gain.red", "hue_chroma_gain.orange", "hue_chroma_gain.yellow",
        "hue_chroma_gain.green", "hue_chroma_gain.cyan", "hue_chroma_gain.blue",
        "hue_chroma_gain.magenta",
        "crossover.shadow_cast_a", "crossover.shadow_cast_b",
        "crossover.highlight_cast_a", "crossover.highlight_cast_b",
        "crossover.exposure_sensitivity",
        "characteristic_curve.gamma", "characteristic_curve.latitude_stops",
        "characteristic_curve.toe_onset", "characteristic_curve.toe_hardness",
        "characteristic_curve.shoulder_onset", "characteristic_curve.shoulder_hardness",
        "characteristic_curve.d_min", "characteristic_curve.d_max",
        "negative.toe_start", "negative.toe_span", "negative.shoulder_start", "negative.shoulder_span",
        // Black-and-white negative stage: scalars of the bw_negative_density block.
        "bw_negative_density.base_fog", "bw_negative_density.normal_minutes", "bw_negative_density.speed_iso",
    };
    static const std::unordered_set<std::string> kArrayFields{
        "tone_response.channel_toe_mult", "tone_response.channel_shoulder_mult", "tone_response.channel_midtone_mult",
        "color_response.shadow_bias_lab", "color_response.midtone_bias_lab", "color_response.highlight_bias_lab",
        "halation.warm_core", "halation.red_fringe",
        "characteristic_curve.channel_gamma_mult",
    };
    static const std::unordered_set<std::string> kStringFields{
        "stock_id", "stock_name", "stock_type", "grain.family", "grain.peak_zone", "grain.default_model", "grain.granularity_source", "halation.trigger",
        "authored_character.default_edit_json",
        "bw_negative_density.reference_developer", "bw_negative_density.grey_weights_source",
    };
    static const std::unordered_set<std::string> kVariableArrayFields{
        "scan.fade_base_oklab",
        // Reversal density stage (slides): data-sheet curves, aim and a 3x3 crosstalk.
        "reversal_density.log_h", "reversal_density.red", "reversal_density.green", "reversal_density.blue",
        "reversal_density.aim", "reversal_density.crosstalk",
        // Black-and-white negative stage: data-sheet curve family and push table.
        "bw_negative_density.log_h", "bw_negative_density.development_minutes", "bw_negative_density.density",
        "bw_negative_density.push_minutes",
        "color_character.palette.anchors",
        "color_character.palette.anchor_weights",
    };
    validate_profile_fields(profile, kNumericFields, kArrayFields, kStringFields, kVariableArrayFields, "Film stock");
    const auto illuminant = profile.numeric_values.find("adaptation.design_illuminant_k");
    if (illuminant != profile.numeric_values.end() &&
        !(illuminant->second >= 2000.0 && illuminant->second <= 10000.0)) {
        throw std::invalid_argument("Film stock adaptation.design_illuminant_k must be within 2000-10000 K");
    }
    const auto rejection = profile.numeric_values.find("adaptation.green_light_rejection");
    if (rejection != profile.numeric_values.end() && !(rejection->second >= 0.0 && rejection->second <= 1.0)) {
        throw std::invalid_argument("Film stock adaptation.green_light_rejection must be within 0-1");
    }
    if (const auto fade = profile.numeric_arrays.find("scan.fade_base_oklab"); fade != profile.numeric_arrays.end()) {
        if (fade->second.size() != 2 ||
            !std::all_of(fade->second.begin(), fade->second.end(), [](double v) { return std::abs(v) <= 0.05; }))
            throw std::invalid_argument("Film stock scan.fade_base_oklab must be two OKLab values within +/-0.05");
    }
}

void validate_native_print_stock_contract(const PrintStockProfile& profile) {
    static const std::unordered_set<std::string> kNumericFields{
        "tone.shadow_lift", "tone.contrast_boost", "tone.highlight_rolloff", "tone.highlight_rolloff_rate", "tone.toe_depth",
        "tone.print_toe", "tone.print_shoulder",
        "tone.gamma", "tone.latitude_stops", "tone.toe_onset", "tone.toe_hardness",
        "tone.shoulder_onset", "tone.shoulder_hardness", "tone.d_min", "tone.d_max",
        "color.chroma_scale", "color.shadow_chroma_scale", "color.highlight_chroma_scale",
        "color.blue_suppression", "color.red_boost", "color.green_shift", "color.saturation_scale",
        "grain.strength", "grain.size",
        "default_timing.density", "default_timing.c", "default_timing.m", "default_timing.y",
    };
    static const std::unordered_set<std::string> kArrayFields{
        "color.shadow_bias_lab", "color.midtone_bias_lab", "color.highlight_bias_lab",
        "color.neutral_balance_lab", "color.v2_shadow_bias_lab", "color.v2_midtone_bias_lab",
        "color.v2_highlight_bias_lab",
        "tone.channel_toe_mult", "tone.channel_shoulder_mult", "density.lad",
    };
    static const std::unordered_set<std::string> kStringFields{
        "print_stock_id", "print_stock_name", "print_pipeline",
    };
    // Density print model tables (print_density_v1): sampled curves and a 3x3 matrix.
    static const std::unordered_set<std::string> kVariableArrayFields{
        "density.log_h", "density.red", "density.green", "density.blue", "density.crosstalk",
    };
    validate_profile_fields(profile, kNumericFields, kArrayFields, kStringFields, kVariableArrayFields, "Print stock");
}

template <typename TProfile>
std::vector<TProfile> list_profiles_from_directory(
    const std::filesystem::path& directory,
    TProfile (*loader)(const std::filesystem::path&)) {
    std::vector<TProfile> profiles;
    if (!std::filesystem::is_directory(directory)) {
        return profiles;
    }
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".yaml") {
            continue;
        }
        try {
            profiles.push_back(loader(entry.path()));
        } catch (...) {
            continue;
        }
    }
    return profiles;
}

}  // namespace

std::string to_string(const StockType stock_type) {
    switch (stock_type) {
        case StockType::ColorNegative:
            return "color_negative";
        case StockType::ColorReversal:
            return "color_reversal";
        case StockType::Monochrome:
            return "monochrome";
    }
    return "color_negative";
}

StockType parse_stock_type(const std::string& value) {
    if (value == "color_negative") {
        return StockType::ColorNegative;
    }
    if (value == "color_reversal") {
        return StockType::ColorReversal;
    }
    if (value == "monochrome" || value == "black_and_white") {
        return StockType::Monochrome;
    }
    throw std::runtime_error("Invalid stock_type: " + value);
}

FilmStockProfile load_film_stock_profile(const std::filesystem::path& path) {
    const YAML::Node root = load_yaml_document(path, "Film stock");
    validate_film_stock_profile_schema(root, path);

    FilmStockProfile profile;
    profile.path = path;
    profile.stock_id = root["stock_id"].as<std::string>();
    profile.stock_name = root["stock_name"].as<std::string>();
    profile.stock_type = parse_stock_type(root["stock_type"].as<std::string>());
    flatten_profile_document(root, profile);
    validate_native_film_stock_contract(profile);
    return profile;
}

PrintStockProfile load_print_stock_profile(const std::filesystem::path& path) {
    const YAML::Node root = load_yaml_document(path, "Print stock");
    validate_print_stock_profile_schema(root, path);

    PrintStockProfile profile;
    profile.path = path;
    profile.print_stock_id = root["print_stock_id"].as<std::string>();
    profile.print_stock_name = root["print_stock_name"].as<std::string>();
    flatten_profile_document(root, profile);
    validate_native_print_stock_contract(profile);
    return profile;
}

std::vector<FilmStockProfile> list_film_stock_profiles(const std::filesystem::path& directory) {
    auto profiles = list_profiles_from_directory(directory, load_film_stock_profile);
    std::ranges::sort(profiles, {}, &FilmStockProfile::stock_name);
    return profiles;
}

std::vector<PrintStockProfile> list_print_stock_profiles(const std::filesystem::path& directory) {
    auto profiles = list_profiles_from_directory(directory, load_print_stock_profile);
    std::ranges::sort(profiles, {}, &PrintStockProfile::print_stock_name);
    return profiles;
}

}  // namespace dfee
