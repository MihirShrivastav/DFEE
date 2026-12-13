#pragma once

#include "dfee/export_exif.hpp"
#include "dfee/export_sharpening.hpp"
#include "dfee/export_size.hpp"
#include "dfee/spots.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "dfee/cuda_runtime.hpp"
#include "dfee/native_error.hpp"

namespace dfee {

class CancelToken;  // dfee/cancel.hpp

struct NativeStageTiming {
    std::string stage;
    double milliseconds = 0.0;
};

struct NativeEngineMetadata {
    std::string engine_version;
    CudaStatus cuda_status;
    bool libraw_enabled = false;
    std::string libraw_version;
    std::vector<NativeStageTiming> timings;
    std::string metadata_json;
};

struct NativeStockSummary {
    std::string stock_id;
    std::string stock_name;
    std::string stock_type;
    std::filesystem::path path;
    float design_illuminant_k = 5500.0F;   // the light the stock is balanced for
    float green_light_rejection = 0.0F;    // share of a green light's cast suppressed (fourth layer)
};

struct NativePrintStockSummary {
    std::string print_stock_id;
    std::string print_stock_name;
    std::filesystem::path path;
    std::string pipeline;                          // print_pipeline: "print_density_v1", "print_v2" or ""
    std::array<float, 4> default_timing{};         // density, c, m, y in printer points (density model)
};

struct NativeProfilesResponse {
    std::vector<NativeStockSummary> stocks;
    std::vector<NativePrintStockSummary> print_stocks;
    NativeEngineMetadata engine;
};

struct NativeSelectRequest {
    std::string filename;
    std::string color_space = "srgb"; // for TIFF/rendered inputs: srgb | adobe_rgb | prophoto
};

struct NativeRawMetadata {
    std::string camera_make;
    std::string camera_model;
    std::string lens_model;
    int iso = 100;
    double shutter_speed = 1.0 / 125.0;
    std::string shutter_speed_str;
    double aperture = 4.0;
    double focal_length = 0.0;
    // Capture time (EXIF DateTimeOriginal as LibRaw reads it, local time, seconds since
    // the epoch); 0 when the file has none (rendered TIFFs).
    std::int64_t capture_timestamp = 0;
    // Set only when the file really recorded the value; the numbers above have defaults.
    bool iso_known = false;
    bool shutter_known = false;
    bool aperture_known = false;
    bool focal_known = false;
    // Signed decimal degrees (north and east positive) and metres, when the file has GPS.
    bool has_gps = false;
    double gps_latitude = 0.0;
    double gps_longitude = 0.0;
    double gps_altitude = 0.0;
    std::vector<double> white_balance_multipliers{1.0, 1.0, 1.0, 1.0};
    int black_level = 0;
    int white_level = 0;
    int image_height = 0;
    int image_width = 0;
    // The camera recorded a 90-degree orientation: the decoded image is image_height wide.
    bool axes_swapped = false;
    int raw_height = 0;
    int raw_width = 0;
    // How the pixels were produced. "raw": legacy LibRaw scene-linear decode (the film
    // path adds its own baseline develop). "rendered": an already-developed image (TIFF).
    // "developed_raw": the native Adobe-parity developer's display-referred output, which
    // takes exactly the rendered-image (Lightroom TIFF) film path.
    std::string input_kind = "raw";
    std::string developer_profile;  // developed_raw only: camera profile (+ look) used
    // developed_raw only: shooting light from the recorded white balance; 0 when unknown.
    float scene_cct_k = 0.0F;
    float scene_tint = 0.0F;
    std::string metadata_json;
};

struct NativeSelectDiagnostics {
    std::string tonal_skew = "normal";
    float dynamic_range_stops = 0.0F;
    float midtone_anchor = 0.18F;
    float highlight_headroom = 0.0F;
    float shadow_depth = 0.0F;
    float neon_risk = 0.0F;
    std::array<std::string, 3> dominant_hues{"Red", "Orange", "Yellow"};
    float palette_entropy = 0.0F;
    float specular_ratio = 0.0F;
    float neutral_confidence = 0.0F;
};

struct NativeSelectResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    std::string message;
    NativeRawMetadata metadata;
    NativeSelectDiagnostics diagnostics;
    NativeError error;
    NativeEngineMetadata engine;
    bool from_prefetch = false;  // opened from EngineSession::prefetch_file's work
};

// EngineSession::prefetch_file. status: prefetched | recent (already held) | current
// (the open photo) | cancelled | over_budget | disabled | error.
struct NativePrefetchResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    NativeError error;
    NativeEngineMetadata engine;
};

struct NativeRawPreviewRequest {
    std::string filename;
    int max_edge = 1024;
};

struct NativeRawMetadataRequest {
    std::string filename;
};

struct NativeRawMetadataResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    NativeRawMetadata metadata;
    NativeError error;
    NativeEngineMetadata engine;
};

struct NativeRawDecodeRequest {
    std::string filename;
    bool draft_mode = true;
    std::string color_space = "srgb"; // for TIFF/rendered inputs: srgb | adobe_rgb | prophoto
    // RAW inputs: "adobe" develops to Lightroom's default Adobe Color render and then
    // follows the rendered-image path; "legacy" is the scene-linear LibRaw decode.
    std::string raw_developer = "adobe";
    std::string raw_profiles_dir;     // holds baseline_exposure.yaml; empty => built-in default
    // Optional: lets another thread stop the developed-RAW decode (status "cancelled").
    const CancelToken* cancel = nullptr;
};

struct NativeRawDecodeSummary {
    int image_width = 0;
    int image_height = 0;
    int channels = 3;
    float min_value = 0.0F;
    float max_value = 0.0F;
    float clipping_ratio_r = 0.0F;
    float clipping_ratio_g = 0.0F;
    float clipping_ratio_b = 0.0F;
    float raw_clipping_ratio = 0.0F;
    std::string summary_json;
};

struct NativeRawDecodeResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    NativeRawDecodeSummary summary;
    NativeRawMetadata metadata;
    NativeError error;
    NativeEngineMetadata engine;
};

struct NativeSessionCacheState {
    std::string selected_filename;
    bool draft_decode_cached = false;
    int draft_width = 0;
    int draft_height = 0;
    std::size_t draft_decode_bytes = 0;
    bool preview_cached = false;
    int preview_width = 0;
    int preview_height = 0;
    std::size_t preview_bytes = 0;
    bool raw_preview_jpeg_cached = false;
    std::size_t raw_preview_jpeg_bytes = 0;
    bool preview_analysis_cached = false;
    std::size_t preview_analysis_bytes = 0;
    bool full_decode_cached = false;
    int full_width = 0;
    int full_height = 0;
    std::size_t full_decode_bytes = 0;
    bool export_analysis_cached = false;
    std::size_t export_analysis_bytes = 0;
    std::size_t total_estimated_bytes = 0;
    std::size_t cache_budget_bytes = 0;
    std::string prefetched_filename;      // photo decoded ahead of time, empty if none
    std::size_t prefetched_bytes = 0;
    std::size_t profile_cache_entries = 0;  // parsed stock + print profiles held
    std::size_t profile_loads = 0;          // YAML parses since the session started
    bool proxy_source_cached = false;
    int proxy_width = 0;
    int proxy_height = 0;
};

struct NativeSessionCacheStateResponse {
    bool ok = false;
    NativeSessionCacheState cache;
    NativeEngineMetadata engine;
};

struct NativeRawPreviewResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    std::string content_type = "image/jpeg";
    std::vector<std::uint8_t> jpeg_bytes;
    NativeError error;
    NativeEngineMetadata engine;
};

struct NativePreviewRenderRequest {
    std::string filename;
    // Spot removal, in normalised source coordinates; applied before the film stages.
    std::vector<Spot> spots;
    bool visualize_spots = false;
    float visualize_spots_threshold = 0.5F;  // 0..1
    std::string stock;
    std::string effect_pipeline_version = "parity_v1";
    int scene_analysis_version = 1; // 2 enables exposure-referenced material behavior on filmic_v4
    std::string film_character_edit; // Optional version-2 JSON; empty preserves existing rendering.
    float exposure = 0.0F;
    std::string exposure_placement = "as_shot";
    float film_exposure_ev = 0.0F;
    float highlights = 0.0F;
    float shadows = 0.0F;
    float blacks = 0.0F;
    float whites = 0.0F;
    float midtones = 0.0F;
    float contrast = 0.0F;
    float temp = 0.0F;
    float tint = 0.0F;
    float saturation = 0.0F;
    float vibrance = 0.0F;
    std::string curves = "[[0,0],[1,1]]";
    float hsl_red_h = 0.0F;
    float hsl_red_s = 0.0F;
    float hsl_red_l = 0.0F;
    float hsl_orange_h = 0.0F;
    float hsl_orange_s = 0.0F;
    float hsl_orange_l = 0.0F;
    float hsl_yellow_h = 0.0F;
    float hsl_yellow_s = 0.0F;
    float hsl_yellow_l = 0.0F;
    float hsl_green_h = 0.0F;
    float hsl_green_s = 0.0F;
    float hsl_green_l = 0.0F;
    float hsl_aqua_h = 0.0F;
    float hsl_aqua_s = 0.0F;
    float hsl_aqua_l = 0.0F;
    float hsl_blue_h = 0.0F;
    float hsl_blue_s = 0.0F;
    float hsl_blue_l = 0.0F;
    float hsl_purple_h = 0.0F;
    float hsl_purple_s = 0.0F;
    float hsl_purple_l = 0.0F;
    float hsl_magenta_h = 0.0F;
    float hsl_magenta_s = 0.0F;
    float hsl_magenta_l = 0.0F;
    // Color grading (perceptual 3-way + global). 0 = neutral.
    float cg_shadow_hue = 0.0F;
    float cg_shadow_sat = 0.0F;
    float cg_shadow_lum = 0.0F;
    float cg_midtone_hue = 0.0F;
    float cg_midtone_sat = 0.0F;
    float cg_midtone_lum = 0.0F;
    float cg_highlight_hue = 0.0F;
    float cg_highlight_sat = 0.0F;
    float cg_highlight_lum = 0.0F;
    float cg_global_hue = 0.0F;
    float cg_global_sat = 0.0F;
    float cg_global_lum = 0.0F;
    float cg_balance = 0.0F;
    float cg_blending = 0.0F;
    float cg_crossbalance = 0.0F;
    float clarity = 0.0F;
    float texture = 0.0F;
    float dehaze = 0.0F;
    float sharpness = 0.0F;
    float sharpness_mask = 0.5F;
    float bloom = 0.0F;
    float adaptation = 1.0F;
    std::string grain = "Auto";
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
    std::string halation = "Auto";
    float film_color = 100.0F;
    float highlight_color_hold = 0.0F;
    float shadow_color_retention = 0.0F;
    float palette_range = 0.0F;
    float emulsion_color_density = 0.0F;
    float film_color_density = 100.0F;
    float film_color_compression = 100.0F;
    float highlight_rolloff = 100.0F;
    float film_contrast = 100.0F;
    float crossover = 100.0F;  // 0..200, 100 = stock's authored dye-layer crossover strength
    float develop_push = 0.0F;  // Push/Pull, stops (-2..2); 0 = normal development
    float light_character = 0.0F;  // 0..100, share of the shooting light's colour the film keeps (RAW only)
    // Develop & Scan (slider units; all neutral = the stage is skipped).
    bool scan_auto = false;
    float scan_punch = 0.0F, scan_highlights = 0.0F, scan_shadows = 0.0F;   // -100..100
    float scan_fade = 0.0F;                                                  // 0..100
    std::string scan_fade_color = "stock";                                   // stock | neutral | warm | cool
    float scan_color = 0.0F, scan_palette = 0.0F;                            // -100..100
    float scan_balance_warmth = 0.0F, scan_balance_tint = 0.0F;              // -100..100
    float scan_black = 0.0F, scan_white = 0.0F;                              // -100..100, on Auto's levels
    // Master stock-tone control. 100 = the profile's authored baseline.
    float profile_strength = 100.0F;
    // Rendered-input (TIFF) handling: how much to trust the TIFF's baked exposure/tone
    // and apply the film's own tone subtly. 0 = full RAW-style auto exposure + tone,
    // 100 = fully trust the TIFF (film tone applied gently). Ignored for RAW inputs.
    float rendered_input = 80.0F;
    bool adaptive = true;
    float halation_strength = 100.0F;
    float halation_threshold = 50.0F;
    float halation_saturation = 100.0F; // 0..200; 100 preserves stock color
    float halation_color = 0.0F; // -100 red, 0 stock color, +100 amber
    float shadow_lift = 0.0F;  // -100..100 bipolar; 0 = stock's natural base-fog floor
    std::string print_stock = "none";
    float print_strength = 1.0F;
    float print_c = 0.0F;
    float print_m = 0.0F;
    float print_y = 0.0F;
    float print_contrast = 0.0F;
    float print_black_point = 0.0F;
    // Density print model (print_density_v1): printer timing in printer points.
    bool print_auto_timing = false;   // off: the RAW placement has already exposed the frame
    float print_density = 0.0F;
    float print_light_c = 0.0F;
    float print_light_m = 0.0F;
    float print_light_y = 0.0F;
    // Paper finish (Texture tab): a profile id in profiles/paper_finishes, or "none".
    std::string paper_finish = "none";
    // Geometry (Phase 1): a final spatial transform applied after the full render.
    // Composition order: flip -> 90-degree quadrant rotate -> straighten (fine angle,
    // auto-cropped to the largest inscribed rect) -> normalized crop. crop_* are in
    // [0,1] on the flipped/rotated/straightened image. Identity defaults = whole frame.
    float crop_x = 0.0F;
    float crop_y = 0.0F;
    float crop_w = 1.0F;
    float crop_h = 1.0F;
    float straighten_deg = 0.0F;  // -45..45, positive rotates the image clockwise
    int rotate_quadrant = 0;      // 0..3, number of 90-degree clockwise rotations
    bool flip_h = false;
    bool flip_v = false;
    bool operator==(const NativePreviewRenderRequest&) const = default;
};

// Auto scan's grey balance for the rendered photo, in Scan color slider units
// (-100..100; + warm, + magenta): the correction Auto scan applies. The Scan color pad
// marks it and adds the manual offset on top. measured is false without Auto scan.
struct NativeScanAutoBalance {
    bool measured = false;
    float warmth = 0.0F;
    float tint = 0.0F;
    float black = 0.0F;          // Auto's Black point, slider units 0..100
    float white = 0.0F;          // Auto's White point, slider units 0..100
    float print_back_ev = 0.0F;  // stops Auto prints an over/under negative back toward normal
};

struct NativePreviewRenderResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    std::string content_type = "image/jpeg";
    std::vector<std::uint8_t> jpeg_bytes;
    NativeScanAutoBalance scan_auto_balance;
    // The mode each spot actually used, in list order: repair | heal | clone | skipped.
    std::vector<std::string> spot_modes;
    NativeError error;
    NativeEngineMetadata engine;
};

// A source patch for a new spot, chosen once when the spot is placed and then stored.
struct NativeSpotSourceRequest {
    std::string filename;
    Spot spot;
    // Snap the spot to the speck under it (a new spot); off when asking for another
    // source for a spot already placed.
    bool snap = true;
    // Sources already tried, as offsets normalised to the long edge: skipped.
    std::vector<Point2> tried;
};

struct NativeSpotSourceResponse {
    bool ok = false;
    // The speck found under the click, if any: the spot snapped to it (normalised
    // source coordinates; radius a fraction of the long edge). The source is chosen
    // for the snapped spot.
    bool speck_found = false;
    float x = 0.0F;
    float y = 0.0F;
    float radius = 0.0F;
    float source_dx = 0.0F;  // normalised to the long edge
    float source_dy = 0.0F;
    NativeError error;
};

// Dust found across the frame (see find_dust), as ready-made spots.
struct NativeFindDustRequest {
    std::string filename;
    float sensitivity = 0.5F;   // 0..1, higher finds fainter dust
    // Spots already on the photo: dust they cover is not returned again.
    std::vector<Spot> existing;
};

struct NativeFindDustResponse {
    bool ok = false;
    // origin "detected", mode Auto, with a source chosen; ids empty (the caller names them).
    std::vector<Spot> spots;
    NativeError error;
};

// The solver-resolved camera-grain values for the active RAW/stock pair.
// This lets the UI materialize Auto grain into equivalent Custom controls
// without rendering another preview or reimplementing stock/ISO logic in JS.
struct NativeGrainResolutionResponse {
    bool ok = false;
    std::string filename;
    std::string stock;
    std::string status;
    float grain_strength = 0.0F;
    float grain_size = 0.0F;
    float grain_roughness = 0.0F;
    NativeError error;
    NativeEngineMetadata engine;
};

// A small render of the open photo through any recipe — a Films / Looks tile.
// Reuses the preview's analysis; grain is off unless asked for.
struct NativeLookProxyRequest {
    NativePreviewRenderRequest look;   // the recipe; look.filename picks the photo
    int max_edge = 256;
    bool include_grain = false;
    bool apply_geometry = true;
    // Scale fixed-pixel effects (acutance kernels) by the proxy's size so a tile
    // shows the same detail shaping as the preview. Off only for comparisons.
    bool scale_pixel_effects = true;
    // Desktop detail view: sample the cached decode, not the 1024px analysis image.
    bool use_draft_source = false;
};

struct NativeLookProxyResponse {
    bool ok = false;
    std::string status;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb8;    // packed RGB, row-major, width * height * 3, sRGB
    NativeError error;
    NativeEngineMetadata engine;
};

struct NativeExportRequest : NativePreviewRenderRequest {
    std::string export_format = "tiff";
    int jpeg_quality = 92;
    int export_dpi = 300;
    bool embed_metadata = true;
    std::string export_color_space = "srgb";
    // TIFF only: none | lzw | zip (Adobe deflate, horizontal predictor).
    std::string tiff_compression = "none";
    // Embeds the ICC profile of the written pixels. The Lightroom round trip turns it off.
    bool embed_color_profile = true;
    ExportMetadataSettings metadata;
    ExportSizeSettings size;
    OutputSharpening sharpening;
    // JPEG only: largest file in KB; 0 is no limit.
    int jpeg_max_kb = 0;
    // Written as EXIF Software; empty writes "FilmLab <engine version>".
    std::string software;
    // Empty keeps the standard sibling-file naming policy. A caller that owns
    // a working file (for example Lightroom external editing) may request an
    // exact destination. The exporter writes a temporary sibling first and
    // replaces this path only after encoding and metadata work both succeed.
    std::filesystem::path output_path;
    // The JSON feature report beside the source (diagnostics for the Python/server
    // callers). The desktop app keeps its own records and turns it off.
    bool write_report = true;
};

struct NativeExportResponse {
    bool ok = false;
    std::string filename;
    std::string status;
    std::filesystem::path output_path;
    std::filesystem::path report_path;
    std::string export_format = "tiff";
    std::string format_label;
    // Set when the export succeeded with a caveat, e.g. a JPEG still over its size limit.
    std::string notice;
    NativeError error;
    NativeEngineMetadata engine;
};

}  // namespace dfee
