// DNG-camera-profile RAW developer (native RAW programme, phase P2).
//
// Reproduces Lightroom/Camera Raw's baseline rendering of a RAW with an Adobe DCP
// profile, following the reference pipeline in Adobe's DNG SDK (dng_render.cpp,
// dng_color_spec.cpp, dng_reference.cpp): camera -> ProPhoto via the white-balanced
// forward/colour matrices -> HueSatMap -> exposure ramp -> LookTable -> RGB-preserving
// tone curve (profile curve, else the ACR3 default) -> sRGB.
//
// Portions derived from the Adobe DNG SDK. Copyright 2006-2012 Adobe Systems
// Incorporated. Used under the Adobe DNG SDK license. DCP files themselves are Adobe
// data: they are read from the user's own Lightroom / DNG Converter installation and
// are never bundled.
//
// Measured with experiments/parity_score.cpp against edit-free Lightroom Adobe Color
// exports: mean CIEDE2000 1.40 over 35 pairs, 1.39 on 15 held-out pairs (2026-09-27).

#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <opencv2/core.hpp>

#include "dfee/cancel.hpp"

namespace dfee::dcp {

using Mat3 = std::array<double, 9>;  // row-major 3x3

struct HueSatTable {
    int hue = 0, sat = 0, val = 0;  // divisions
    std::vector<float> data;        // (hueShiftDeg, satScale, valScale) per entry
    [[nodiscard]] bool valid() const { return !data.empty() && hue > 0 && sat > 1; }
};

struct Profile {
    std::string name;
    std::string camera;  // UniqueCameraModel
    int illuminant1 = 0, illuminant2 = 0;
    Mat3 color1{}, color2{}, forward1{}, forward2{};
    bool has_color2 = false, has_forward1 = false, has_forward2 = false;
    HueSatTable hue_sat1, hue_sat2, look;
    int hue_sat_encoding = 0, look_encoding = 0;  // 0 linear, 1 sRGB
    std::vector<std::pair<float, float>> tone_curve;  // empty => ACR3 default
    float baseline_exposure_offset = 0.0F;
    // Fingerprint of the exact bytes parsed, not a security digest. Research
    // audit verifies this before recording an external SHA-256 of the file.
    std::string source_file, source_fnv1a64;
    std::uint64_t source_bytes = 0;
};

[[nodiscard]] std::optional<Profile> load_dcp(const std::filesystem::path& path);

// Finds the installed Adobe Standard DCP for a camera. Tries the DNG
// UniqueCameraModel first, then make + model, then a normalised fuzzy match.
// `version` selects a revised profile ("v2" -> "<camera> Adobe Standard v2.dcp"),
// falling back to the base profile when that version is not installed.
[[nodiscard]] std::optional<std::filesystem::path> find_adobe_standard(const std::string& unique_camera_model,
                                                                       const std::string& make,
                                                                       const std::string& model,
                                                                       std::string* matched_name = nullptr,
                                                                       const std::string& version = {});

struct RawInput {
    cv::Mat camera;                    // Nonnegative CV_32FC3 RGB; default [0,1], research may exceed one.
    std::array<double, 3> neutral{};   // as-shot camera neutral (1 / white-balance multipliers)
    float baseline_exposure = 0.0F;    // DNG BaselineExposure tag (0 for proprietary RAWs)
    bool has_baseline_exposure = false;
    std::string make, model, unique_camera_model;
    // Fallback when no Adobe DCP is installed for this camera: the DNG's own embedded
    // colour/forward matrices, else LibRaw's Adobe-derived XYZ->camera matrix (D65).
    std::optional<Profile> fallback_profile;
    std::string fallback_source;       // "dng-embedded" | "libraw-matrix"
    bool white_balance_fallback = false;
    std::string decode_context_json = "{}";  // versioned factual decode metadata
    double unpack_ms = 0.0;
    double process_ms = 0.0;
};

[[nodiscard]] std::optional<RawInput> decode_raw(const std::filesystem::path& path, bool half_size,
                                                 std::string& error);

// Offline observation only. Read-only progress snapshots; default callers install no handler.
[[nodiscard]] std::optional<RawInput> decode_raw(const std::filesystem::path& path, bool half_size,
                                                 std::string& error, bool audit_normalization);

// Explicit offline modes. Never selected by shipping preview/export requests.
enum class RawReferenceMode { Existing, FixedScaledV1, DeferredNormalizationV1 };
[[nodiscard]] std::optional<RawInput> decode_raw_reference(const std::filesystem::path& path,
    RawReferenceMode mode, std::string& error);
// Authored synthetic RGGB codes through the SAME processing implementation; no file fixtures.
[[nodiscard]] std::optional<RawInput> decode_bayer_reference(std::span<const std::uint16_t> codes,
    int width, int height, unsigned nominal_white, unsigned black, RawReferenceMode mode, std::string& error);

// Offline LibRaw qualification: WB before demosaicing, optional existing rebuild,
// then undo WB gains in returned camera coordinates. Never a shipping default.
struct HighlightReference {
    std::array<double, 3> camera_white{};
    bool rebuild = false;
};
[[nodiscard]] std::optional<RawInput> decode_raw_highlight_reference(const std::filesystem::path& path,
    const HighlightReference& settings, std::string& error);
[[nodiscard]] std::optional<RawInput> decode_bayer_highlight_reference(std::span<const std::uint16_t> codes,
    int width, int height, unsigned nominal_white, unsigned black,
    const HighlightReference& settings, std::string& error);

// Offline full-CFA transport experiment. The processor receives WB-balanced
// exposure and factual geometry/levels, and returns a separate estimate buffer.
// No reconstruction algorithm is linked into the decoder or selected by default.
struct MosaicReference {
    std::array<double, 3> camera_white{1, 1, 1};
    double codes_per_balanced_unit = 4096;
    std::function<cv::Mat(const cv::Mat&, const std::string&)> process;
};
// Offline float transport. Called after shared black correction/green merge;
// input is unbalanced relative camera CFA, output is unbalanced RGB at that
// same origin. No reconstructed samples pass back through LibRaw integers.
struct FloatMosaicReference {
    std::function<cv::Mat(const cv::Mat&, const std::string&)> process;
};
[[nodiscard]] std::optional<RawInput> decode_raw_float_reference(const std::filesystem::path& path,
    const FloatMosaicReference& settings, std::string& error);
[[nodiscard]] std::optional<RawInput> decode_bayer_float_reference(std::span<const std::uint16_t> codes,
    int width, int height, unsigned nominal_white, unsigned black,
    const FloatMosaicReference& settings, std::string& error);
[[nodiscard]] std::optional<RawInput> decode_raw_mosaic_reference(const std::filesystem::path& path,
    const MosaicReference& settings, std::string& error);
[[nodiscard]] std::optional<RawInput> decode_bayer_mosaic_reference(std::span<const std::uint16_t> codes,
    int width, int height, unsigned nominal_white, unsigned black,
    const MosaicReference& settings, std::string& error);

// A Camera Raw "look" profile (e.g. Adobe Raw/Adobe Color.xmp): it names the camera's
// Adobe Standard DCP as its base and carries its own look table plus a PV2012 point
// curve (0..255 input/output pairs). Measured against Lightroom Adobe Color exports
// (2026-09-27, 50 pairs): the preset table is applied ON TOP of the DCP's own look
// table, and the point curve is not applied as a plain curve (adding it darkens
// shadows ~1.5 L*, in every encoding and order tried). Best: --preset-parts stack-look.
struct LookPreset {
    std::string name;
    HueSatTable look;
    int look_encoding = 0;
    std::vector<std::pair<float, float>> point_curve;  // master RGB curve, 0..255
};

// Decodes the XMP look table (DNG SDK big-table encoding: Z85-like text -> zlib ->
// look-table stream) and the master ToneCurvePV2012.
[[nodiscard]] std::optional<LookPreset> load_look_preset(const std::filesystem::path& xmp_path, std::string& error);

enum class CurveSpace { Srgb, Gamma22, Linear };

struct DevelopOptions {
    float exposure_bias = 0.0F;  // extra stops on top of the baseline exposure
    bool shadows = true;         // Camera Raw's default 0.5% black ("Shadows 5")
    bool hue_sat = true;
    bool look = true;
    const LookPreset* preset = nullptr;          // look preset (Adobe Color); see stack_looks
    CurveSpace curve_space = CurveSpace::Srgb;   // encoding the point curve is applied in
    bool preset_look = true;           // use the preset's look table (else keep the DCP's)
    bool stack_looks = false;          // apply the DCP look, then the preset look (matches Lightroom)
    bool preset_curve = true;          // apply the preset's point curve
    bool curve_rgb_preserving = false; // point curve via RefBaselineRGBTone instead of per channel
    bool curve_before_tone = false;    // apply the point curve before the base (ACR3/profile) tone
};

// Returns a BGR CV_32FC3 image, sRGB-encoded, in [0,1].
[[nodiscard]] cv::Mat develop(const RawInput& raw, const Profile& profile, const DevelopOptions& options,
                              std::string* log = nullptr);

// Research entry point, separate from the display-referred developer. No tone,
// look tables, baseline exposure compensation or [0,1] output clamp is applied.
struct SceneLinearRaw {
    cv::Mat rgb;  // CV_32FC3 RGB, linear ProPhoto/D50, signed and unbounded
    Mat3 camera_to_working{};
    std::string profile_source;
    float exposure_ev = 0.0F;
    float minimum = 0.0F, maximum = 0.0F;
    std::uint64_t negative_channels = 0, above_one_channels = 0;
    std::string context_json;  // research_raw_context_v1; no additional image planes
};

// Uses relative as-shot white balance, not an absolute radiometric calibration.
// Throws invalid_argument for malformed pixels, neutrals, profiles or exposure.
enum class SceneColorRoute { ProfileMatrix, InverseColorMatrix };
[[nodiscard]] SceneLinearRaw develop_scene_linear(const RawInput& raw, const Profile& profile,
                                                   float exposure_ev = 0.0F);
// Explicit research selection; the three-argument API keeps its existing behavior.
[[nodiscard]] SceneLinearRaw develop_scene_linear(const RawInput& raw, const Profile& profile,
                                                   float exposure_ev, SceneColorRoute route);
[[nodiscard]] std::optional<SceneLinearRaw> develop_scene_linear_file(
    const std::filesystem::path& path, bool half_size, float exposure_ev, std::string& error);

// ---- engine entry point ----------------------------------------------------------

// Baseline exposure for a proprietary RAW whose camera is not in the exposure table
// (median of the corpus fits in profiles/raw/baseline_exposure.yaml).
inline constexpr float kDefaultProprietaryBaselineExposure = 0.28F;

struct DeveloperSettings {
    std::filesystem::path exposure_table;  // profiles/raw/baseline_exposure.yaml; empty => built-in default
    bool adobe_color = true;               // apply Lightroom's Adobe Color look when installed
    // Optional: another thread may stop the develop; it then fails with kCancelledError.
    const CancelToken* cancel = nullptr;
};

// The error develop_raw_file reports when its CancelToken was cancelled.
inline constexpr const char* kCancelledError = "cancelled";

struct DevelopedRaw {
    cv::Mat srgb;                // CV_32FC3 BGR, sRGB-encoded, [0,1] -- like a Lightroom sRGB export
    std::string profile_source;  // e.g. "Nikon Z 7 Adobe Standard v2 + Adobe Color", "libraw-matrix"
    float exposure_ev = 0.0F;    // total baseline exposure applied
    // Shooting light from the as-shot camera neutral (DNG neutral-to-xy, then Robertson's
    // method). 0 / 0 when unknown or outside 2000-12000 K. Not an illuminant spectrum.
    float scene_cct_k = 0.0F;
    float scene_tint = 0.0F;
};

// Correlated colour temperature and tint of a chromaticity, as Adobe's dng_temperature
// (Robertson's method; tint = perpendicular uv offset x -3000, positive = magenta).
// Non-finite input returns {0, 0}.
struct TemperatureTint {
    double temperature_k = 0.0;
    double tint = 0.0;
};
[[nodiscard]] TemperatureTint xy_to_temperature_tint(double x, double y);

// Develops a RAW file to Lightroom's default Adobe Color render: the installed Adobe
// Standard DCP (revision v2 when present) when available, else the file's own matrices.
[[nodiscard]] std::optional<DevelopedRaw> develop_raw_file(const std::filesystem::path& path,
                                                           const DeveloperSettings& settings, bool half_size,
                                                           std::string& error);

}  // namespace dfee::dcp
