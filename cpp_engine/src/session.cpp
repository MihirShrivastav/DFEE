#include "dfee/export_container.hpp"
#include "dfee/export_encode.hpp"
#include "dfee/export_finish.hpp"
#include "dfee/export_size.hpp"
#include "dfee/develop_scan.hpp"
#include "dfee/light_character.hpp"
#include "dfee/session.hpp"
#include "dfee/optimizations.hpp"
#include "dfee/tone_controls.hpp"
#include "dfee/color_grading.hpp"

#include "dfee/analyzer.hpp"
#include "dfee/bias.hpp"
#include "dfee/bridge_utils.hpp"
#include "dfee/color_spaces.hpp"
#include "dfee/emulation_analysis.hpp"
#include "dfee/export_memory_budget.hpp"
#include "dfee/mask_sample.hpp"
#include "dfee/native_error.hpp"
#include "dfee/parallel.hpp"
#include "dfee/raw_decode.hpp"
#include "dfee/raw_development.hpp"
#include "dfee/renderer.hpp"
#include "dfee/raw_metadata.hpp"
#include "dfee/solver.hpp"
#include "dfee/spots.hpp"
#include "dfee/version.hpp"

#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string_view>
#include <atomic>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <numbers>
#include <optional>
#include <sstream>
#include <tuple>
#include <unordered_map>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <memoryapi.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

#if DFEE_HAS_OPENCV
#include "dfee/film_character.hpp"
#include "dfee/film_spill.hpp"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#endif

namespace dfee {
namespace {

// File identity and change time detect ordinary replacements even when mtime is restored.
// Unsupported platforms or filesystems fail closed for the experimental cache.
[[nodiscard]] std::optional<std::string> research_file_identity(const std::filesystem::path& path) {
#if defined(_WIN32)
    const HANDLE handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return std::nullopt;
    BY_HANDLE_FILE_INFORMATION info{};
    FILE_BASIC_INFO basic{};
    const bool ok = GetFileInformationByHandle(handle, &info) &&
        GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, sizeof(basic));
    CloseHandle(handle);
    if (!ok || (info.nFileIndexHigh == 0 && info.nFileIndexLow == 0)) return std::nullopt;
    std::ostringstream identity;
    identity << info.dwVolumeSerialNumber << ':' << info.nFileIndexHigh << ':' << info.nFileIndexLow
             << ':' << info.nFileSizeHigh << ':' << info.nFileSizeLow << ':'
             << basic.LastWriteTime.QuadPart << ':' << basic.ChangeTime.QuadPart;
    return identity.str();
#else
    (void)path;
    return std::nullopt;
#endif
}

[[nodiscard]] std::optional<std::string> research_developer_identity(
    const std::filesystem::path& project_root, const std::filesystem::path& source) {
    if (is_tiff_filename(source.string())) return std::string("rendered-input");
    std::vector<std::string> entries;
    const auto add_file = [&](const std::filesystem::path& path) {
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        if (ec) return false;
        std::ostringstream entry;
        entry << std::quoted(path.string()) << ':';
        if (exists) {
            const auto identity = research_file_identity(path);
            if (!identity) return false;
            entry << *identity;
        } else {
            entry << "missing";
        }
        entries.push_back(entry.str());
        return true;
    };
    if (!add_file(project_root / "profiles" / "raw" / "baseline_exposure.yaml")) return std::nullopt;
    for (const char* name : {"ProgramData", "APPDATA"}) {
        const char* root = std::getenv(name);
        if (!root) {
            entries.emplace_back(std::string(name) + ":unset");
            continue;
        }
        const std::filesystem::path base(root);
        if (!add_file(base / "Adobe/CameraRaw/Settings/Adobe/Profiles/Adobe Raw/Adobe Color.xmp")) return std::nullopt;
        const auto directory = base / "Adobe/CameraRaw/CameraProfiles/Adobe Standard";
        std::error_code ec;
        const bool exists = std::filesystem::exists(directory, ec);
        if (ec) return std::nullopt;
        entries.push_back(directory.string() + (exists ? ":present" : ":missing"));
        if (!exists) continue;
        std::filesystem::directory_iterator it(directory, ec), end;
        if (ec) return std::nullopt;
        for (; it != end; it.increment(ec)) {
            if (ec) return std::nullopt;
            if (it->path().extension() == ".dcp" && !add_file(it->path())) return std::nullopt;
        }
        if (ec) return std::nullopt;
    }
    std::sort(entries.begin(), entries.end());
    std::ostringstream signature;
    for (const auto& entry : entries) signature << std::quoted(entry);
    return signature.str();
}

constexpr const char* kDefaultEffectPipelineVersion = "parity_v1";
constexpr const char* kFilmicEffectPipelineVersion = "filmic_v2";
constexpr const char* kSubtractiveEffectPipelineVersion = "filmic_v3";
constexpr const char* kCharacteristicEffectPipelineVersion = "filmic_v4";
// filmic_v4 plus the negative stage: exposure latitude with scan re-centring
// (2026-12-06-negative-scan-separation-design.md).
constexpr const char* kNegativeScanEffectPipelineVersion = "filmic_v5";

#if DFEE_HAS_OPENCV
Image apply_authored_stock_character(const Image& input, const LuminanceImage& exposure,
    const FilmStockProfile& stock, float material_ev, float strength) {
    const auto it = stock.string_values.find("authored_character.default_edit_json");
    if (it == stock.string_values.end() || it->second.empty() || strength <= 0.0F) return input;
    auto profile = character_profile_from_edit_json(it->second);
    const double scale = std::clamp(static_cast<double>(strength) / 100.0, 0.0, 2.0);
    for (auto& zone : profile.zones) {
        zone.chroma_gain = 1.0 + (zone.chroma_gain - 1.0) * scale;
        for (auto& gain : zone.hue_chroma_gain) gain = 1.0 + (gain - 1.0) * scale;
        for (auto& hue : zone.hue_shift_degrees) hue *= scale;
        for (auto& value : zone.hue_lightness_ev) value *= scale;
        for (auto& value : zone.cast_per_lightness) value *= scale;
    }
    return apply_developed_character(input, exposure, profile, material_ev);
}
#endif

NativeEngineMetadata build_engine_metadata() {
    NativeEngineMetadata metadata;
    metadata.engine_version = kEngineVersion;
    metadata.cuda_status = query_cuda_status();
#if DFEE_HAS_LIBRAW
    metadata.libraw_enabled = true;
    metadata.libraw_version = "enabled";
#else
    metadata.libraw_enabled = false;
#endif
    return metadata;
}

[[nodiscard]] std::string normalized_effect_pipeline_version(const std::string& value) {
    return value.empty() ? kDefaultEffectPipelineVersion : value;
}

[[nodiscard]] bool is_filmic_effect_pipeline(const std::string& value) {
    const std::string normalized = normalized_effect_pipeline_version(value);
    return normalized == kFilmicEffectPipelineVersion || normalized == kSubtractiveEffectPipelineVersion ||
           normalized == kCharacteristicEffectPipelineVersion || normalized == kNegativeScanEffectPipelineVersion;
}

[[nodiscard]] bool is_subtractive_effect_pipeline_impl(const std::string& value) {
    const std::string n = normalized_effect_pipeline_version(value);
    return n == kSubtractiveEffectPipelineVersion || n == kCharacteristicEffectPipelineVersion ||
           n == kNegativeScanEffectPipelineVersion;
}

[[nodiscard]] bool is_characteristic_curve_pipeline_impl(const std::string& value) {
    const std::string n = normalized_effect_pipeline_version(value);
    return n == kCharacteristicEffectPipelineVersion || n == kNegativeScanEffectPipelineVersion;
}

[[nodiscard]] bool is_negative_scan_pipeline_impl(const std::string& value) {
    return normalized_effect_pipeline_version(value) == kNegativeScanEffectPipelineVersion;
}

// filmic_v5: the Glow slider drives the exposure-space film spill, applied to the pre-film
// scene buffer (unclipped, before RAW baseline develop and pre-film normalisation).
[[nodiscard]] bool spill_on_negative(const NativePreviewRenderRequest& request) {
    return is_negative_scan_pipeline_impl(request.effect_pipeline_version) && request.bloom > 0.0F;
}

[[nodiscard]] std::optional<NativeError> validate_effect_pipeline_version_impl(const std::string& value) {
    const std::string normalized = normalized_effect_pipeline_version(value);
    if (normalized == kDefaultEffectPipelineVersion || normalized == kFilmicEffectPipelineVersion ||
        normalized == kSubtractiveEffectPipelineVersion || normalized == kCharacteristicEffectPipelineVersion ||
        normalized == kNegativeScanEffectPipelineVersion) {
        return std::nullopt;
    }
    return NativeError{
        .code = "UNSUPPORTED_EFFECT_PIPELINE_VERSION",
        .user_message = "The requested effect pipeline version is not supported by this native engine build.",
        .detail = "Supported effect_pipeline_version values: parity_v1, filmic_v2, filmic_v3, filmic_v4, filmic_v5. Requested: " + normalized,
    };
}

[[nodiscard]] std::optional<NativeError> validate_scene_analysis_version(int version) {
    if (version == 1 || version == 2) return std::nullopt;
    return NativeError{
        .code = "UNSUPPORTED_SCENE_ANALYSIS_VERSION",
        .user_message = "The requested scene analysis version is not supported.",
        .detail = "Supported scene_analysis_version values: 1, 2. Requested: " + std::to_string(version),
    };
}

NativeSelectDiagnostics build_select_diagnostics(const SolverInput& solver_input) {
    NativeSelectDiagnostics diagnostics;
    diagnostics.tonal_skew = solver_input.tonal_distribution.tonal_skew;
    diagnostics.dynamic_range_stops = solver_input.tonal_distribution.dynamic_range_stops;
    diagnostics.midtone_anchor = solver_input.tonal_distribution.midtone_anchor;
    diagnostics.highlight_headroom = solver_input.tonal_distribution.highlight_headroom;
    diagnostics.shadow_depth = solver_input.tonal_distribution.shadow_depth;
    diagnostics.neon_risk = solver_input.hue_saturation_state.neon_risk;
    diagnostics.dominant_hues = solver_input.hue_saturation_state.dominant_hue_bins;
    diagnostics.palette_entropy = solver_input.hue_saturation_state.hue_entropy;
    diagnostics.specular_ratio = solver_input.spatial_frequency.specular_point_ratio;
    // Rendered inputs skip bias estimation (already white-balanced); report full
    // neutral confidence rather than a misleading 0 %.
    diagnostics.neutral_confidence = solver_input.camera_input_bias.has_value()
        ? solver_input.camera_input_bias->neutral_confidence
        : 1.0F;
    return diagnostics;
}

AnalysisProvenance analysis_provenance(const NativeRawMetadata& metadata, int width, int height) {
    AnalysisProvenance result;
    result.input_kind = metadata.input_kind;
    result.light_domain = is_rendered_input(metadata) ? "rendered_linear" : "scene_linear_relative";
    result.proxy_width = width;
    result.proxy_height = height;
    result.scene_cct_k = metadata.scene_cct_k;
    result.scene_tint = metadata.scene_tint;
    return result;
}

void finalize_engine_metadata(NativeEngineMetadata& metadata) {
    metadata.metadata_json = serialize_native_engine_metadata_json(metadata);
}

std::uint32_t fnv1a_append_u32(std::uint32_t state, const std::uint32_t value) {
    constexpr std::uint32_t kPrime = 16777619U;
    state ^= (value & 0xFFU);
    state *= kPrime;
    state ^= ((value >> 8U) & 0xFFU);
    state *= kPrime;
    state ^= ((value >> 16U) & 0xFFU);
    state *= kPrime;
    state ^= ((value >> 24U) & 0xFFU);
    state *= kPrime;
    return state;
}

std::uint32_t fnv1a_append_string(std::uint32_t state, const std::string& value) {
    constexpr std::uint32_t kPrime = 16777619U;
    for (const unsigned char ch : value) {
        state ^= static_cast<std::uint32_t>(ch);
        state *= kPrime;
    }
    return state;
}

std::uint32_t quantize_hash_float(const float value) {
    return static_cast<std::uint32_t>(std::lround(value * 1000.0F));
}

std::uint32_t compute_stable_grain_seed(
    const std::string& filename,
    const std::string& stock,
    const std::string& print_stock,
    const MaterialEffectsPlan& effects) {
    std::uint32_t hash = 2166136261U;
    hash = fnv1a_append_string(hash, filename);
    hash = fnv1a_append_string(hash, stock);
    hash = fnv1a_append_string(hash, print_stock);
    hash = fnv1a_append_u32(hash, quantize_hash_float(effects.grain_size));
    hash = fnv1a_append_u32(hash, quantize_hash_float(effects.grain_roughness));
    hash = fnv1a_append_u32(hash, quantize_hash_float(effects.grain_chroma_strength));
    hash = fnv1a_append_u32(hash, static_cast<std::uint32_t>(effects.grain_strength > 0.0F ? 1U : 0U));
    return hash == 0U ? 1U : hash;
}

[[nodiscard]] std::optional<std::uint64_t> parse_env_memory_budget_bytes(const char* name) {
    const char* raw = std::getenv(name);
    if (raw == nullptr || *raw == '\0') {
        return std::nullopt;
    }
    char* end = nullptr;
    const unsigned long long value_mb = std::strtoull(raw, &end, 10);
    if (end == raw || (end != nullptr && *end != '\0') || value_mb == 0ULL) {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(value_mb) * 1024ULL * 1024ULL;
}

// Temporary instrumentation: current + peak process working set, to locate the export
// memory high-water. Removed once the peak stage is identified.
[[nodiscard]] std::pair<std::uint64_t, std::uint64_t> current_and_peak_working_set_bytes() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return {static_cast<std::uint64_t>(pmc.WorkingSetSize),
                static_cast<std::uint64_t>(pmc.PeakWorkingSetSize)};
    }
#endif
    return {0ULL, 0ULL};
}

[[nodiscard]] std::string format_bytes_human(const std::uint64_t bytes) {
    constexpr std::array<const char*, 5> kUnits{"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (value >= 1024.0 && unit + 1 < kUnits.size()) {
        value /= 1024.0;
        ++unit;
    }
    std::ostringstream out;
    out << std::fixed << std::setprecision(unit == 0 ? 0 : 1) << value << " " << kUnits[unit];
    return out.str();
}

[[nodiscard]] std::size_t vector_bytes(const std::vector<float>& values) {
    return values.size() * sizeof(float);
}

[[nodiscard]] std::size_t vector_bytes(const std::vector<std::uint8_t>& values) {
    return values.size() * sizeof(std::uint8_t);
}

[[nodiscard]] std::size_t image_bytes(const Image& image) {
    return vector_bytes(image.pixels);
}

[[nodiscard]] std::size_t luminance_bytes(const LuminanceImage& image) {
    return vector_bytes(image.values);
}

[[nodiscard]] std::size_t clipping_mask_bytes(const DecodedRawChannelMasks& masks) {
    return vector_bytes(masks.red) + vector_bytes(masks.green) + vector_bytes(masks.blue);
}

[[nodiscard]] std::size_t decoded_raw_bytes(const DecodedRawImage& decoded) {
    return image_bytes(decoded.rgb_linear) +
        luminance_bytes(decoded.luminance) +
        clipping_mask_bytes(decoded.clipping_masks);
}

[[nodiscard]] std::size_t zone_masks_bytes(const ZoneMasks& masks) {
    std::size_t bytes = luminance_bytes(masks.exposure_ev);
    for (const auto& zone : masks.zones) {
        bytes += luminance_bytes(zone);
    }
    return bytes;
}

[[nodiscard]] std::size_t spatial_masks_bytes(const SpatialMasks& masks) {
    return luminance_bytes(masks.grain_receptivity_mask) +
        luminance_bytes(masks.halation_source_mask) +
        luminance_bytes(masks.halation_receiver_mask);
}

std::uint32_t read_be_u32(const unsigned char* data) {
    return (static_cast<std::uint32_t>(data[0]) << 24U) |
        (static_cast<std::uint32_t>(data[1]) << 16U) |
        (static_cast<std::uint32_t>(data[2]) << 8U) |
        static_cast<std::uint32_t>(data[3]);
}

void append_be_u32(std::vector<unsigned char>& bytes, const std::uint32_t value) {
    bytes.push_back(static_cast<unsigned char>((value >> 24U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<unsigned char>(value & 0xFFU));
}

std::uint32_t compute_png_crc32(const unsigned char* data, const std::size_t size) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<std::uint32_t>(data[i]);
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

void append_png_chunk(
    std::vector<unsigned char>& output,
    const std::array<unsigned char, 4>& type,
    const unsigned char* data,
    const std::size_t size) {
    append_be_u32(output, static_cast<std::uint32_t>(size));
    const std::size_t chunk_start = output.size();
    output.insert(output.end(), type.begin(), type.end());
    if (size > 0U) {
        output.insert(output.end(), data, data + size);
    }
    const std::uint32_t crc = compute_png_crc32(output.data() + chunk_start, 4U + size);
    append_be_u32(output, crc);
}

bool patch_png_phys_density(
    const std::filesystem::path& output_path,
    const int dpi,
    std::string& detail) {
    std::ifstream input(output_path, std::ios::binary);
    if (!input) {
        detail = "Could not reopen PNG for metadata patch: " + output_path.string();
        return false;
    }

    std::vector<unsigned char> bytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    constexpr std::array<unsigned char, 8> kPngSignature = {
        0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU,
    };
    if (bytes.size() < kPngSignature.size() + 12U ||
        !std::equal(kPngSignature.begin(), kPngSignature.end(), bytes.begin())) {
        detail = "PNG output did not contain a valid PNG signature: " + output_path.string();
        return false;
    }

    const std::uint32_t pixels_per_meter = static_cast<std::uint32_t>(
        std::max(1L, std::lround(static_cast<double>(dpi) / 0.0254)));
    std::array<unsigned char, 9> phys_payload = {};
    phys_payload[0] = static_cast<unsigned char>((pixels_per_meter >> 24U) & 0xFFU);
    phys_payload[1] = static_cast<unsigned char>((pixels_per_meter >> 16U) & 0xFFU);
    phys_payload[2] = static_cast<unsigned char>((pixels_per_meter >> 8U) & 0xFFU);
    phys_payload[3] = static_cast<unsigned char>(pixels_per_meter & 0xFFU);
    phys_payload[4] = phys_payload[0];
    phys_payload[5] = phys_payload[1];
    phys_payload[6] = phys_payload[2];
    phys_payload[7] = phys_payload[3];
    phys_payload[8] = 1U;

    std::vector<unsigned char> patched;
    patched.insert(patched.end(), kPngSignature.begin(), kPngSignature.end());

    const std::array<unsigned char, 4> kPhysType = {'p', 'H', 'Y', 's'};
    const std::array<unsigned char, 4> kIhdrType = {'I', 'H', 'D', 'R'};
    bool phys_written = false;
    bool saw_ihdr = false;

    std::size_t offset = kPngSignature.size();
    while (offset + 12U <= bytes.size()) {
        const std::uint32_t data_size = read_be_u32(bytes.data() + offset);
        const std::size_t chunk_size = 12U + static_cast<std::size_t>(data_size);
        if (offset + chunk_size > bytes.size()) {
            detail = "PNG chunk bounds were invalid while patching density metadata: " + output_path.string();
            return false;
        }

        const unsigned char* chunk_type = bytes.data() + offset + 4U;
        const bool is_phys = std::equal(kPhysType.begin(), kPhysType.end(), chunk_type);
        const bool is_ihdr = std::equal(kIhdrType.begin(), kIhdrType.end(), chunk_type);

        if (is_phys) {
            append_png_chunk(patched, kPhysType, phys_payload.data(), phys_payload.size());
            phys_written = true;
        } else {
            patched.insert(patched.end(), bytes.begin() + static_cast<std::ptrdiff_t>(offset), bytes.begin() + static_cast<std::ptrdiff_t>(offset + chunk_size));
            if (is_ihdr) {
                saw_ihdr = true;
                if (!phys_written) {
                    append_png_chunk(patched, kPhysType, phys_payload.data(), phys_payload.size());
                    phys_written = true;
                }
            }
        }

        offset += chunk_size;
    }

    if (offset != bytes.size()) {
        detail = "PNG output contained trailing bytes after chunk parsing: " + output_path.string();
        return false;
    }
    if (!saw_ihdr || !phys_written) {
        detail = "PNG output did not contain a writable IHDR/pHYs placement point: " + output_path.string();
        return false;
    }

    std::ofstream output(output_path, std::ios::binary | std::ios::trunc);
    if (!output) {
        detail = "Could not reopen PNG for metadata writeback: " + output_path.string();
        return false;
    }
    output.write(reinterpret_cast<const char*>(patched.data()), static_cast<std::streamsize>(patched.size()));
    if (!output.good()) {
        detail = "Failed while writing patched PNG metadata: " + output_path.string();
        return false;
    }
    return true;
}

bool patch_jpeg_jfif_density(
    const std::filesystem::path& output_path,
    const int dpi,
    std::string& detail) {
    std::ifstream input(output_path, std::ios::binary);
    if (!input) {
        detail = "Could not reopen JPEG for metadata patch: " + output_path.string();
        return false;
    }

    std::vector<unsigned char> bytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (bytes.size() < 20U || bytes[0] != 0xFFU || bytes[1] != 0xD8U) {
        detail = "JPEG output did not contain a valid SOI/JFIF header: " + output_path.string();
        return false;
    }

    const std::uint16_t density = static_cast<std::uint16_t>(std::clamp(dpi, 1, 65535));
    bool patched = false;
    for (std::size_t i = 2; i + 16U < bytes.size(); ++i) {
        if (bytes[i] != 0xFFU || bytes[i + 1U] != 0xE0U) {
            continue;
        }
        if (bytes[i + 4U] != 'J' || bytes[i + 5U] != 'F' || bytes[i + 6U] != 'I' ||
            bytes[i + 7U] != 'F' || bytes[i + 8U] != '\0') {
            continue;
        }
        bytes[i + 11U] = 1U;
        bytes[i + 12U] = static_cast<unsigned char>((density >> 8U) & 0xFFU);
        bytes[i + 13U] = static_cast<unsigned char>(density & 0xFFU);
        bytes[i + 14U] = static_cast<unsigned char>((density >> 8U) & 0xFFU);
        bytes[i + 15U] = static_cast<unsigned char>(density & 0xFFU);
        patched = true;
        break;
    }

    if (!patched) {
        detail = "JPEG output did not contain a writable JFIF APP0 density segment: " + output_path.string();
        return false;
    }

    std::ofstream output(output_path, std::ios::binary | std::ios::trunc);
    if (!output) {
        detail = "Could not reopen JPEG for metadata writeback: " + output_path.string();
        return false;
    }
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!output.good()) {
        detail = "Failed while writing patched JPEG metadata: " + output_path.string();
        return false;
    }
    return true;
}

// Stocks that always export at full render size: the reduced-render parity check failed
// for them (docs/film-look-development/export-measurements.md).
constexpr std::array<std::string_view, 2> kReducedRenderDeny{"cinestill_800t", "superia_400"};

// A smaller output may render at reduced size unless DFEE_EXPORT_FORCE_FULL_RENDER=1, or the
// stock is on the built-in deny list or in DFEE_EXPORT_REDUCED_DENY (comma separated).
bool reduced_render_allowed(const std::string& stock) {
    if (const char* force = std::getenv("DFEE_EXPORT_FORCE_FULL_RENDER"); force != nullptr && std::string(force) == "1") {
        return false;
    }
    if (std::find(kReducedRenderDeny.begin(), kReducedRenderDeny.end(), stock) != kReducedRenderDeny.end()) return false;
    if (const char* deny = std::getenv("DFEE_EXPORT_REDUCED_DENY"); deny != nullptr) {
        std::stringstream list(deny);
        std::string item;
        while (std::getline(list, item, ',')) {
            if (item == stock) return false;
        }
    }
    return true;
}

Image resize_image_to_max_edge(const Image& source, const int max_edge) {
    if (source.empty() || max_edge <= 0) {
        return source;
    }

    const int current_max = std::max(source.width, source.height);
    if (current_max <= max_edge) {
        return source;
    }

    const float scale = static_cast<float>(max_edge) / static_cast<float>(current_max);
    // Round (not truncate) target dims to match cv2.resize(fx,fy) and the codebase's
    // other resize helper, so native preview/analysis sizing matches the reference.
    const int target_width = std::max(1, static_cast<int>(std::lround(source.width * scale)));
    const int target_height = std::max(1, static_cast<int>(std::lround(source.height * scale)));
#if DFEE_HAS_OPENCV
    cv::Mat source_mat(source.height, source.width, CV_32FC3);
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            auto& pixel = source_mat.at<cv::Vec3f>(y, x);
            pixel[0] = source.at(x, y, 0);
            pixel[1] = source.at(x, y, 1);
            pixel[2] = source.at(x, y, 2);
        }
    }

    cv::Mat resized_mat;
    cv::resize(source_mat, resized_mat, cv::Size(target_width, target_height), 0.0, 0.0, cv::INTER_AREA);
    Image resized(target_width, target_height, source.channels);
    for (int y = 0; y < target_height; ++y) {
        for (int x = 0; x < target_width; ++x) {
            const auto& pixel = resized_mat.at<cv::Vec3f>(y, x);
            resized.at(x, y, 0) = pixel[0];
            resized.at(x, y, 1) = pixel[1];
            resized.at(x, y, 2) = pixel[2];
        }
    }
    return resized;
#else
    Image resized(target_width, target_height, source.channels);
    for (int y = 0; y < target_height; ++y) {
        const int source_y = std::min(source.height - 1, static_cast<int>(static_cast<float>(y) / scale));
        for (int x = 0; x < target_width; ++x) {
            const int source_x = std::min(source.width - 1, static_cast<int>(static_cast<float>(x) / scale));
            for (int channel = 0; channel < source.channels; ++channel) {
                resized.at(x, y, channel) = source.at(source_x, source_y, channel);
            }
        }
    }
    return resized;
#endif
}

float gamma_encode_22(const float value) {
    return std::pow(std::max(value, 0.0F), 1.0F / 2.2F);
}

float gamma_decode_22(const float value) {
    return std::pow(clamp01(value), 2.2F);
}

#if DFEE_HAS_OPENCV
float sample_lut(const std::vector<float>& lut, const float normalized) {
    if (lut.empty()) {
        return normalized;
    }
    const float clamped = std::clamp(normalized, 0.0F, 1.0F);
    const float scaled = clamped * static_cast<float>(lut.size() - 1U);
    const std::size_t lower = static_cast<std::size_t>(scaled);
    const std::size_t upper = std::min(lower + 1U, lut.size() - 1U);
    const float mix = scaled - static_cast<float>(lower);
    return lut[lower] * (1.0F - mix) + lut[upper] * mix;
}

cv::Mat image_to_cv32fc3(const Image& image) {
    cv::Mat mat(image.height, image.width, CV_32FC3);
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            auto& pixel = mat.at<cv::Vec3f>(y, x);
            pixel[0] = image.at(x, y, 0);
            pixel[1] = image.at(x, y, 1);
            pixel[2] = image.at(x, y, 2);
        }
    }
    return mat;
}

Image cv32fc3_to_image(const cv::Mat& mat) {
    Image image(mat.cols, mat.rows, 3);
    for (int y = 0; y < mat.rows; ++y) {
        for (int x = 0; x < mat.cols; ++x) {
            const auto& pixel = mat.at<cv::Vec3f>(y, x);
            image.at(x, y, 0) = pixel[0];
            image.at(x, y, 1) = pixel[1];
            image.at(x, y, 2) = pixel[2];
        }
    }
    return image;
}

cv::Mat gamma_encode_image_22(const Image& image) {
    cv::Mat mat(image.height, image.width, CV_32FC3);
    parallel_for_rows(image.height, [&](const int y) {
        const float* src = image.pixels.data() + static_cast<std::size_t>(y) * image.width * 3;
        auto* row = mat.ptr<cv::Vec3f>(y);
        for (int x = 0; x < image.width; ++x) {
            auto& pixel = row[x];
            pixel[0] = gamma_encode_22(src[0]);
            pixel[1] = gamma_encode_22(src[1]);
            pixel[2] = gamma_encode_22(src[2]);
            src += 3;
        }
    });
    return mat;
}

Image gamma_decode_mat_22(const cv::Mat& mat) {
    Image image(mat.cols, mat.rows, 3);
    parallel_for_rows(mat.rows, [&](const int y) {
        float* dst = image.pixels.data() + static_cast<std::size_t>(y) * mat.cols * 3;
        const auto* row = mat.ptr<cv::Vec3f>(y);
        for (int x = 0; x < mat.cols; ++x) {
            const auto& pixel = row[x];
            dst[0] = gamma_decode_22(pixel[0]);
            dst[1] = gamma_decode_22(pixel[1]);
            dst[2] = gamma_decode_22(pixel[2]);
            dst += 3;
        }
    });
    return image;
}

std::vector<std::pair<float, float>> parse_curve_points(const std::string& curves_text) {
    std::vector<float> numbers;
    numbers.reserve(16);
    std::string token;
    token.reserve(32);

    auto flush_token = [&]() {
        if (token.empty()) {
            return;
        }
        numbers.push_back(std::stof(token));
        token.clear();
    };

    for (const char ch : curves_text) {
        if (std::isdigit(static_cast<unsigned char>(ch)) || ch == '-' || ch == '+' || ch == '.' || ch == 'e' || ch == 'E') {
            token.push_back(ch);
        } else {
            flush_token();
        }
    }
    flush_token();

    std::vector<std::pair<float, float>> points;
    if ((numbers.size() % 2U) != 0U) {
        return points;
    }
    for (std::size_t i = 0; i + 1 < numbers.size(); i += 2U) {
        points.emplace_back(numbers[i], numbers[i + 1U]);
    }
    std::ranges::sort(points, [](const auto& lhs, const auto& rhs) { return lhs.first < rhs.first; });
    return points;
}

bool is_identity_curve(const std::vector<std::pair<float, float>>& points) {
    if (points.size() < 2U) {
        return true;
    }
    for (const auto& [x, y] : points) {
        if (std::fabs(x - y) > 1.0e-3F) {
            return false;
        }
    }
    return true;
}

std::vector<float> build_monotone_cubic_lut(const std::vector<std::pair<float, float>>& points, const int size = 4096) {
    if (points.empty()) {
        return {};
    }
    if (points.size() == 1U) {
        return std::vector<float>(static_cast<std::size_t>(size), clamp01(points.front().second));
    }

    std::vector<double> xs;
    std::vector<double> ys;
    xs.reserve(points.size());
    ys.reserve(points.size());
    for (const auto& [x, y] : points) {
        xs.push_back(static_cast<double>(x));
        ys.push_back(static_cast<double>(y));
    }

    if (points.size() == 2U) {
        std::vector<float> lut(static_cast<std::size_t>(size), 0.0F);
        for (int i = 0; i < size; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(size - 1);
            const double denom = std::max(1.0e-10, xs[1] - xs[0]);
            const double w = std::clamp((t - xs[0]) / denom, 0.0, 1.0);
            lut[static_cast<std::size_t>(i)] = clamp01(static_cast<float>(ys[0] * (1.0 - w) + ys[1] * w));
        }
        return lut;
    }

    const std::size_t n = points.size();
    std::vector<double> h(n - 1U, 0.0);
    std::vector<double> delta(n - 1U, 0.0);
    for (std::size_t i = 0; i + 1U < n; ++i) {
        h[i] = xs[i + 1U] - xs[i];
        delta[i] = (ys[i + 1U] - ys[i]) / std::max(h[i], 1.0e-10);
    }

    std::vector<double> m(n, 0.0);
    m.front() = delta.front();
    m.back() = delta.back();
    for (std::size_t i = 1; i + 1U < n; ++i) {
        m[i] = (delta[i - 1U] + delta[i]) / 2.0;
    }

    for (std::size_t i = 0; i + 1U < n; ++i) {
        if (std::fabs(delta[i]) < 1.0e-12) {
            m[i] = 0.0;
            m[i + 1U] = 0.0;
            continue;
        }
        const double alpha = m[i] / delta[i];
        const double beta = m[i + 1U] / delta[i];
        const double r2 = alpha * alpha + beta * beta;
        if (r2 > 9.0) {
            const double tau = 3.0 / std::sqrt(r2);
            m[i] = tau * alpha * delta[i];
            m[i + 1U] = tau * beta * delta[i];
        }
    }

    std::vector<float> lut(static_cast<std::size_t>(size), 0.0F);
    const double x0 = xs.front();
    const double x1 = xs.back();
    const double span = std::max(1.0e-10, x1 - x0);
    for (int i = 0; i < size; ++i) {
        const double t_norm = static_cast<double>(i) / static_cast<double>(size - 1);
        const double x_eval = x0 + t_norm * span;
        auto upper = std::upper_bound(xs.begin(), xs.end(), x_eval);
        std::size_t seg = upper == xs.begin() ? 0U : static_cast<std::size_t>(std::distance(xs.begin(), upper) - 1);
        if (seg >= n - 1U) {
            seg = n - 2U;
        }
        const double seg_h = std::max(h[seg], 1.0e-10);
        const double t = std::clamp((x_eval - xs[seg]) / seg_h, 0.0, 1.0);
        const double t2 = t * t;
        const double t3 = t2 * t;
        const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
        const double h10 = t3 - 2.0 * t2 + t;
        const double h01 = -2.0 * t3 + 3.0 * t2;
        const double h11 = t3 - t2;
        const double y_eval =
            h00 * ys[seg] +
            h10 * seg_h * m[seg] +
            h01 * ys[seg + 1U] +
            h11 * seg_h * m[seg + 1U];
        lut[static_cast<std::size_t>(i)] = clamp01(static_cast<float>(y_eval));
    }
    return lut;
}

cv::Mat gaussian_blur_downsampled_rgb(
    const cv::Mat& source,
    const int radius,
    const int max_working_edge) {
    const int kernel = std::max(3, radius * 2 + 1);
    const int current_max = std::max(source.cols, source.rows);
    if (current_max <= max_working_edge) {
        cv::Mat blurred;
        cv::GaussianBlur(source, blurred, cv::Size(kernel, kernel), static_cast<double>(radius) / 2.5);
        return blurred;
    }

    const float scale = static_cast<float>(max_working_edge) / static_cast<float>(current_max);
    const int target_width = std::max(1, static_cast<int>(std::lround(static_cast<float>(source.cols) * scale)));
    const int target_height = std::max(1, static_cast<int>(std::lround(static_cast<float>(source.rows) * scale)));

    cv::Mat reduced;
    cv::resize(source, reduced, cv::Size(target_width, target_height), 0.0, 0.0, cv::INTER_AREA);

    int scaled_radius = std::max(1, static_cast<int>(std::lround(static_cast<float>(radius) * scale)));
    int scaled_kernel = std::max(3, scaled_radius * 2 + 1);
    if ((scaled_kernel % 2) == 0) {
        ++scaled_kernel;
    }

    cv::Mat reduced_blur;
    cv::GaussianBlur(reduced, reduced_blur, cv::Size(scaled_kernel, scaled_kernel), std::max(0.5, static_cast<double>(scaled_radius) / 2.5));

    cv::Mat restored;
    cv::resize(reduced_blur, restored, cv::Size(source.cols, source.rows), 0.0, 0.0, cv::INTER_LINEAR);
    return restored;
}

DecodedRawChannelMasks resize_clipping_masks(
    const DecodedRawChannelMasks& source_masks,
    const int source_width,
    const int source_height,
    const int target_width,
    const int target_height) {
    if (source_width == target_width && source_height == target_height) {
        return source_masks;
    }

    const auto resize_one = [&](const std::vector<std::uint8_t>& source) {
        std::vector<std::uint8_t> resized(static_cast<std::size_t>(target_width) * static_cast<std::size_t>(target_height), 0U);
        for (int y = 0; y < target_height; ++y) {
            const int src_y0 = std::clamp(static_cast<int>(std::floor(static_cast<double>(y) * source_height / target_height)), 0, source_height - 1);
            const int src_y1 = std::clamp(static_cast<int>(std::ceil(static_cast<double>(y + 1) * source_height / target_height)) - 1, src_y0, source_height - 1);
            for (int x = 0; x < target_width; ++x) {
                const int src_x0 = std::clamp(static_cast<int>(std::floor(static_cast<double>(x) * source_width / target_width)), 0, source_width - 1);
                const int src_x1 = std::clamp(static_cast<int>(std::ceil(static_cast<double>(x + 1) * source_width / target_width)) - 1, src_x0, source_width - 1);
                std::uint8_t value = 0U;
                for (int src_y = src_y0; src_y <= src_y1 && value == 0U; ++src_y) {
                    for (int src_x = src_x0; src_x <= src_x1; ++src_x) {
                        if (source[static_cast<std::size_t>(src_y) * static_cast<std::size_t>(source_width) + static_cast<std::size_t>(src_x)] != 0U) {
                            value = 1U;
                            break;
                        }
                    }
                }
                resized[static_cast<std::size_t>(y) * static_cast<std::size_t>(target_width) + static_cast<std::size_t>(x)] = value;
            }
        }
        return resized;
    };

    return {
        .red = resize_one(source_masks.red),
        .green = resize_one(source_masks.green),
        .blue = resize_one(source_masks.blue),
    };
}

#if DFEE_HAS_OPENCV
// Area downscale for proxies (masks and the working image alike).
Image resize_image_area(const Image& source, int width, int height) {
    cv::Mat in(source.height, source.width, CV_32FC3, const_cast<float*>(source.pixels.data()));
    cv::Mat out;
    cv::resize(in, out, cv::Size(width, height), 0, 0, cv::INTER_AREA);
    Image result(width, height, 3);
    std::memcpy(result.pixels.data(), out.ptr<float>(), result.pixels.size() * sizeof(float));
    return result;
}

LuminanceImage resize_luminance_area(const LuminanceImage& source, int width, int height) {
    if (source.empty()) return {};
    cv::Mat in(source.height, source.width, CV_32FC1, const_cast<float*>(source.values.data()));
    cv::Mat out;
    cv::resize(in, out, cv::Size(width, height), 0, 0, cv::INTER_AREA);
    LuminanceImage result(width, height);
    std::memcpy(result.values.data(), out.ptr<float>(), result.values.size() * sizeof(float));
    return result;
}

// Scene-linear -> packed sRGB RGB8, the same transfer and rounding as the preview JPEG.
std::vector<std::uint8_t> to_srgb8_rgb(const Image& image) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(image.width) * image.height * 3);
    const auto convert_row = [&](int y) {
        std::size_t i = static_cast<std::size_t>(y) * image.width * 3;
        for (int x = 0; x < image.width; ++x) {
            for (int c = 0; c < 3; ++c) {
                out[i++] = static_cast<std::uint8_t>(std::clamp(linear_to_srgb_channel(image.at(x, y, c)) * 255.0F, 0.0F, 255.0F));
            }
        }
    };
    if (optimization_enabled("DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING")) {
        parallel_for_rows(image.height, convert_row);
    } else {
        for (int y = 0; y < image.height; ++y) convert_row(y);
    }
    return out;
}
#endif

NativeRawPreviewResponse encode_preview_jpeg_bytes(const Image& preview_rgb, const std::string& filename,
                                                    NativeEngineMetadata* timings = nullptr) {
    NativeRawPreviewResponse response;
    response.filename = filename;

    cv::Mat rgb_u8(preview_rgb.height, preview_rgb.width, CV_8UC3);
    {
        std::optional<ScopedStageTimer> conversion_timer;
        if (timings) conversion_timer.emplace(*timings, "render_preview_encode_srgb8");
        const auto convert_row = [&](int y) {
            for (int x = 0; x < preview_rgb.width; ++x) {
                const float r = linear_to_srgb_channel(preview_rgb.at(x, y, 0));
                const float g = linear_to_srgb_channel(preview_rgb.at(x, y, 1));
                const float b = linear_to_srgb_channel(preview_rgb.at(x, y, 2));
                auto& pixel = rgb_u8.at<cv::Vec3b>(y, x);
                pixel[0] = static_cast<std::uint8_t>(std::clamp(b * 255.0F, 0.0F, 255.0F));
                pixel[1] = static_cast<std::uint8_t>(std::clamp(g * 255.0F, 0.0F, 255.0F));
                pixel[2] = static_cast<std::uint8_t>(std::clamp(r * 255.0F, 0.0F, 255.0F));
            }
        };
        if (optimization_enabled("DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING")) {
            parallel_for_rows(preview_rgb.height, convert_row);
        } else {
            for (int y = 0; y < preview_rgb.height; ++y) convert_row(y);
        }
    }

    std::vector<std::uint8_t> jpeg_bytes;
    bool encoded = false;
    {
        std::optional<ScopedStageTimer> jpeg_timer;
        if (timings) jpeg_timer.emplace(*timings, "render_preview_encode_jpeg_compress");
        encoded = cv::imencode(".jpg", rgb_u8, jpeg_bytes);
    }
    if (!encoded) {
        response.status = "error";
        response.error = {
            .code = "PREVIEW_RENDER_ENCODE_FAILED",
            .user_message = "The native preview render could not be encoded as JPEG.",
            .detail = "cv::imencode returned false for preview render: " + filename,
        };
        return response;
    }

    response.ok = true;
    response.status = "loaded";
    response.content_type = "image/jpeg";
    response.jpeg_bytes = std::move(jpeg_bytes);
    return response;
}

// Debug: when DFEE_STAGE_DUMP=<dir> is set, write the pipeline image at a named
// stage (sRGB-encoded JPEG) so we can see exactly which stage introduces an
// artifact. No-op when the env var is unset. Never used in normal operation.
void dump_stage(const Image& img, const std::string& name) {
    const char* dir = std::getenv("DFEE_STAGE_DUMP");
    if (dir == nullptr || img.channels != 3 || img.width <= 0 || img.height <= 0) {
        return;
    }
    if (std::getenv("DFEE_STAGE_FLOAT_TRACE")) {
        std::array<float, 3> maximum{-1.0e30F, -1.0e30F, -1.0e30F};
        std::array<std::size_t, 3> above{};
        for (std::size_t i = 0; i < img.pixel_count(); ++i) {
            for (int c = 0; c < 3; ++c) {
                maximum[c] = std::max(maximum[c], img.pixels[i * 3 + c]);
                above[c] += img.pixels[i * 3 + c] >= 1.0F;
            }
        }
        std::ofstream trace(std::string(dir) + "/" + name + "_float.json");
        trace << std::setprecision(9) << "{\"width\":" << img.width << ",\"height\":" << img.height
              << ",\"maximum_rgb\":[" << maximum[0] << "," << maximum[1] << "," << maximum[2]
              << "],\"at_or_above_one_rgb\":[" << above[0] << "," << above[1] << "," << above[2]
              << "],\"sample_rgb\":[";
        for (int c = 0; c < 3; ++c) {
            if (c) trace << ',';
            trace << img.at(static_cast<int>(0.55 * (img.width - 1)), static_cast<int>(0.36 * (img.height - 1)), c);
        }
        trace << "],\"samples\":[";
        const std::array<std::array<float, 2>, 4> positions{{
            {{0.87F, 0.29F}}, {{0.46F, 0.61F}}, {{0.56F, 0.30F}}, {{0.75F, 0.47F}}
        }};
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const int x = static_cast<int>(positions[i][0] * (img.width - 1));
            const int y = static_cast<int>(positions[i][1] * (img.height - 1));
            if (i) trace << ',';
            trace << "{\"x\":" << x << ",\"y\":" << y << ",\"rgb\":["
                  << img.at(x, y, 0) << ',' << img.at(x, y, 1) << ',' << img.at(x, y, 2) << "]}";
        }
        trace << "]}";
    }
    const auto enc = encode_preview_jpeg_bytes(img, name);
    if (!enc.ok) {
        return;
    }
    std::ofstream out(std::string(dir) + "/" + name + ".jpg", std::ios::binary);
    out.write(reinterpret_cast<const char*>(enc.jpeg_bytes.data()),
              static_cast<std::streamsize>(enc.jpeg_bytes.size()));
}

struct NativeRenderWorkResult {
    SolverInput solver_input;
    ZoneMasks zone_masks;
    SpatialMasks spatial_masks;
    RenderPlan render_plan;
};

SolverControls build_solver_controls(const NativePreviewRenderRequest& request) {
    if (request.scene_analysis_version != 1 && request.scene_analysis_version != 2)
        throw std::invalid_argument("Unsupported scene_analysis_version (expected 1 or 2)");
    SolverControls controls;
    controls.scene_analysis_v2 = request.scene_analysis_version == 2
        && is_characteristic_curve_pipeline_impl(request.effect_pipeline_version);
    controls.adaptation_strength = request.adaptation;
    if (request.exposure_placement == "auto_balanced") {
        controls.exposure_intent = "Auto";
    } else if (request.exposure_placement == "as_shot") {
        controls.exposure_intent = "Preserve";
    } else {
        throw std::invalid_argument("Unsupported exposure_placement: " + request.exposure_placement);
    }
    controls.grain_amount = request.grain;
    controls.grain_strength = request.grain_strength;
    controls.grain_size = request.grain_size;
    controls.grain_roughness = request.grain_roughness;
    controls.grain_amount_rel = request.grain_amount_rel;
    controls.grain_size_rel = request.grain_size_rel;
    controls.grain_character = request.grain_character;
    controls.grain_correlated = request.grain_correlated;
    controls.grain_model = request.grain_model;
    controls.halation_amount = request.halation;
    controls.sharpness = request.sharpness;
    controls.sharpness_mask = request.sharpness_mask;
    controls.film_color = request.film_color;
    controls.highlight_color_hold = request.highlight_color_hold;
    controls.shadow_color_retention = request.shadow_color_retention;
    controls.palette_range = request.palette_range;
    controls.emulsion_color_density = request.emulsion_color_density;
    controls.film_color_density = request.film_color_density;
    controls.film_color_compression = request.film_color_compression;
    controls.highlight_rolloff = request.highlight_rolloff;
    controls.film_contrast = request.film_contrast;
    controls.crossover = request.crossover;
    controls.develop_push = request.develop_push;
    controls.light_character = request.light_character;
    controls.white_balance_temp = request.temp;
    controls.white_balance_tint = request.tint;
    controls.scan_auto = request.scan_auto;
    controls.scan_punch = request.scan_punch;
    controls.scan_highlights = request.scan_highlights;
    controls.scan_shadows = request.scan_shadows;
    controls.scan_fade = request.scan_fade;
    controls.scan_fade_color = request.scan_fade_color;
    controls.scan_color = request.scan_color;
    controls.scan_palette = request.scan_palette;
    controls.scan_balance_warmth = request.scan_balance_warmth;
    controls.scan_balance_tint = request.scan_balance_tint;
    controls.scan_black = request.scan_black;
    controls.scan_white = request.scan_white;
    controls.profile_strength = request.profile_strength;
    controls.adaptive = request.adaptive;
    controls.subtractive_pipeline = is_subtractive_effect_pipeline_impl(request.effect_pipeline_version);
    controls.characteristic_pipeline = is_characteristic_curve_pipeline_impl(request.effect_pipeline_version);
    controls.negative_stage = is_negative_scan_pipeline_impl(request.effect_pipeline_version);
    controls.film_exposure_ev = request.film_exposure_ev;
    controls.halation_strength = request.halation_strength;
    controls.halation_threshold = request.halation_threshold;
    controls.halation_saturation = request.halation_saturation;
    controls.halation_color = request.halation_color;
    controls.shadow_lift = request.shadow_lift;
    controls.print_strength = request.print_strength;
    controls.print_c = request.print_c;
    controls.print_m = request.print_m;
    controls.print_y = request.print_y;
    controls.print_contrast = request.print_contrast;
    controls.print_black_point = request.print_black_point;
    controls.print_auto_timing = request.print_auto_timing;
    controls.print_density = request.print_density;
    controls.print_light_c = request.print_light_c;
    controls.print_light_m = request.print_light_m;
    controls.print_light_y = request.print_light_y;
    return controls;
}

std::string escape_json_string(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 8U);
    for (const char ch : value) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += ch; break;
        }
    }
    return out;
}

std::string json_number(const float value, const int precision = 6) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(precision) << value;
    return out.str();
}

std::string json_float_array3(const std::array<float, 3>& values) {
    std::ostringstream out;
    out << "[" << json_number(values[0]) << "," << json_number(values[1]) << "," << json_number(values[2]) << "]";
    return out.str();
}

std::string json_string_array(const std::vector<std::string>& values) {
    std::ostringstream out;
    out << "[";
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0U) {
            out << ",";
        }
        out << "\"" << escape_json_string(values[i]) << "\"";
    }
    out << "]";
    return out.str();
}

std::string json_float_map(const std::unordered_map<std::string, float>& values) {
    std::vector<std::pair<std::string, float>> ordered(values.begin(), values.end());
    std::ranges::sort(ordered, [](const auto& lhs, const auto& rhs) { return lhs.first < rhs.first; });
    std::ostringstream out;
    out << "{";
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (i > 0U) {
            out << ",";
        }
        out << "\"" << escape_json_string(ordered[i].first) << "\":" << json_number(ordered[i].second);
    }
    out << "}";
    return out.str();
}

void write_text_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Unable to open file for writing: " + path.string());
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out.good()) {
        throw std::runtime_error("Failed while writing file: " + path.string());
    }
}

[[nodiscard]] bool replace_file_atomically(
    const std::filesystem::path& temporary_path,
    const std::filesystem::path& destination_path,
    std::string& detail) {
#if defined(_WIN32)
    if (MoveFileExW(
            temporary_path.c_str(),
            destination_path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0) {
        detail = "MoveFileExW could not replace " + destination_path.string() +
            " (Win32 error " + std::to_string(GetLastError()) + ").";
        return false;
    }
    return true;
#else
    std::error_code error;
    std::filesystem::rename(temporary_path, destination_path, error);
    if (error) {
        detail = "Could not replace " + destination_path.string() + ": " + error.message();
        return false;
    }
    return true;
#endif
}

[[nodiscard]] std::string temporary_output_suffix() {
#if defined(_WIN32)
    return std::to_string(GetCurrentProcessId());
#else
    static std::atomic_uint64_t sequence = 0;
    return std::to_string(++sequence);
#endif
}

bool export_trace_enabled() {
    const char* value = std::getenv("DFEE_TRACE_EXPORT");
    return value != nullptr && value[0] != '\0' && value[0] != '0';
}

void append_export_trace(const std::filesystem::path& project_root, const std::string& line) {
    if (!export_trace_enabled()) {
        return;
    }
    const auto path = project_root / "cpp_engine" / "out" / "export_trace.log";
    std::ofstream out(path, std::ios::app | std::ios::binary);
    if (!out.is_open()) {
        return;
    }
    out << line << "\n";
}

// Temporary: log current + peak working set at an export boundary (gated by the trace env).
void trace_mem(const std::filesystem::path& project_root, const char* label) {
    const auto [ws, peak] = current_and_peak_working_set_bytes();
    append_export_trace(
        project_root,
        std::string("MEM ") + label + " ws=" + format_bytes_human(ws) + " peak=" + format_bytes_human(peak));
}

// Legacy tone stage (parity_v1 / filmic_v2): additive shifts in gamma-2.2 space.
// Kept byte-identical for reproducibility; filmic_v3 uses the scene-referred model below.
void apply_gamma_additive_tone(
    Image& adjusted,
    float contrast_value, float highlights_value, float shadows_value,
    float whites_value, float blacks_value, float midtones_value) {
    cv::Mat gamma_rgb = gamma_encode_image_22(adjusted);

    if (contrast_value != 0.0F) {
        const float k = std::clamp(contrast_value / 100.0F, -1.0F, 1.0F) * 2.5F;
        if (std::fabs(k) > 0.02F) {
            const float denom = std::tanh(k * 0.5F);
            if (std::fabs(denom) > 1.0e-6F) {
                for (int y = 0; y < gamma_rgb.rows; ++y) {
                    auto* row = gamma_rgb.ptr<cv::Vec3f>(y);
                    for (int x = 0; x < gamma_rgb.cols; ++x) {
                        auto& pixel = row[x];
                        for (int c = 0; c < 3; ++c) {
                            pixel[c] = clamp01(0.5F + std::tanh(k * (pixel[c] - 0.5F)) / (2.0F * denom));
                        }
                    }
                }
            }
        }
    }

    const float highlights_amount = std::clamp(highlights_value / 100.0F, -1.0F, 1.0F) * 0.45F;
    const float shadows_amount = std::clamp(shadows_value / 100.0F, -1.0F, 1.0F) * 0.50F;
    const float whites_amount = std::clamp(whites_value / 100.0F, -1.0F, 1.0F) * 0.30F;
    const float blacks_amount = std::clamp(blacks_value / 100.0F, -1.0F, 1.0F) * 0.25F;
    const bool has_additive_tonal =
        highlights_amount != 0.0F || shadows_amount != 0.0F || whites_amount != 0.0F || blacks_amount != 0.0F;
    const bool has_midtones = midtones_value != 0.0F;
    if (has_additive_tonal || has_midtones) {
        const float midtone_gamma = has_midtones
            ? std::clamp(1.0F / (1.0F + midtones_value * 0.01F), 0.2F, 5.0F)
            : 1.0F;
        constexpr std::size_t kMidtoneLutSize = 4096U;
        std::vector<float> midtone_lut;
        if (has_midtones) {
            midtone_lut.resize(kMidtoneLutSize);
            for (std::size_t i = 0; i < kMidtoneLutSize; ++i) {
                const float sample = static_cast<float>(i) / static_cast<float>(kMidtoneLutSize - 1U);
                midtone_lut[i] = std::pow(std::max(sample, 1.0e-8F), midtone_gamma);
            }
        }

        for (int y = 0; y < gamma_rgb.rows; ++y) {
            auto* row = gamma_rgb.ptr<cv::Vec3f>(y);
            for (int x = 0; x < gamma_rgb.cols; ++x) {
                auto& pixel = row[x];
                float y_value = 0.2126F * pixel[0] + 0.7152F * pixel[1] + 0.0722F * pixel[2];

                const auto apply_tonal_shift = [&](const float amount, const float pivot, const float range, const float power, const bool highlights_side) {
                    if (amount == 0.0F) {
                        return;
                    }
                    const float normalized = highlights_side
                        ? std::clamp((y_value - pivot) / range, 0.0F, 1.0F)
                        : std::clamp((pivot - y_value) / range, 0.0F, 1.0F);
                    float weight = normalized;
                    if (power == 2.0F) {
                        weight *= normalized;
                    } else if (power == 1.5F) {
                        weight *= std::sqrt(normalized);
                    } else {
                        weight = std::pow(normalized, power);
                    }
                    pixel[0] = clamp01(pixel[0] + amount * weight);
                    pixel[1] = clamp01(pixel[1] + amount * weight);
                    pixel[2] = clamp01(pixel[2] + amount * weight);
                    y_value = 0.2126F * pixel[0] + 0.7152F * pixel[1] + 0.0722F * pixel[2];
                };

                apply_tonal_shift(highlights_amount, 0.30F, 0.70F, 1.5F, true);
                apply_tonal_shift(shadows_amount, 0.65F, 0.65F, 1.5F, false);
                apply_tonal_shift(whites_amount, 0.60F, 0.40F, 2.0F, true);
                apply_tonal_shift(blacks_amount, 0.35F, 0.35F, 2.0F, false);

                if (has_midtones) {
                    const float weight = std::clamp(4.0F * y_value * (1.0F - y_value), 0.0F, 1.0F);
                    for (int c = 0; c < 3; ++c) {
                        const float bent = sample_lut(midtone_lut, pixel[c]);
                        pixel[c] = clamp01(pixel[c] * (1.0F - weight) + bent * weight);
                    }
                }
            }
        }
    }

    adjusted = gamma_decode_mat_22(gamma_rgb);
}

// Max attenuation of the film tone response for rendered (TIFF) inputs at control=100.
// A TIFF already carries a baked-in tone curve, so re-applying the stock's full tone
// response double-maps. The "Rendered Input" control (0..100) scales how much we tame
// it: strength = 1 - (control/100) * kMaxToneAtten. Capped below 1.0 so the stock's
// tone character always shows through (we tame, not bypass).
constexpr float kMaxToneAtten = 0.70F;
// Monochrome TIFFs get a much gentler tame: there is no colour to double-map, and a
// B&W stock's whole identity is its tonal rendering. At control=100 the film tone is
// held back far less than for colour negatives, so switching B&W stocks on a TIFF
// actually changes the tonality (previously ~0.44 strength washed them together).
constexpr float kMaxToneAttenMono = 0.45F;

// Adjust a render plan for a rendered (TIFF) input. A Lightroom TIFF is already
// exposed and tone-mapped, so:
//  1) drop the scene-referred AUTO exposure + tone compensations the solver added
//     (they re-expose an already-exposed image, which was lifting/blowing highlights),
//  2) apply the stock's own tone response subtly (control-scaled) so it isn't double-
//     mapped on top of the baked-in curve. The stock's tonal character still shows.
// Manual user exposure/tone sliders still apply on top (added after this).
void apply_rendered_input_adjustments(RenderPlan& plan, const float rendered_input_control, const float film_exposure_ev) {
    const float c = std::clamp(rendered_input_control / 100.0F, 0.0F, 1.0F);
    const float atten = (plan.film_response.stock_type == "monochrome")
        ? kMaxToneAttenMono : kMaxToneAtten;
    plan.film_response.tone_response_strength = std::clamp(1.0F - c * atten, 0.0F, 1.0F);
    const bool preserve_headroom = plan.film_response.exposure_referenced_zones && film_exposure_ev > 0.0F;
    plan.pre_film_normalization.preserve_film_exposure_headroom = preserve_headroom;
    plan.film_response.preserve_film_exposure_headroom = preserve_headroom;

    auto& norm = plan.pre_film_normalization;
    // Scale the auto adjustments down with the control (0 = keep RAW-style auto,
    // 100 = fully trust the TIFF's baked exposure/tone).
    const float keep = 1.0F - c;
    norm.exposure_compensation_stops *= keep;
    norm.contrast_compensation *= keep;
    norm.highlights_compensation *= keep;
    norm.shadows_compensation *= keep;
    norm.blacks_compensation *= keep;
    norm.whites_compensation *= keep;
    norm.midtones_compensation *= keep;
}

// RAW baseline development is implemented in raw_development.cpp so it can be
// independently tested and calibrated against matched rendered references.

Image apply_pre_film_preview_sliders(
    const Image& rgb_input,
    const NativePreviewRenderRequest& request,
    RenderPlan& plan) {
    Image adjusted = rgb_input;

    // True for filmic_v3 and filmic_v4: both route the Light panel post-film.
    // filmic_v2 / parity_v1 keep the legacy pre-film additive tone (byte-identical).
    const bool is_filmic_v3 = is_subtractive_effect_pipeline_impl(request.effect_pipeline_version);

    // filmic_v3: the whole Light panel (Exposure + Contrast/Highlights/Shadows/Whites/
    // Blacks/Midtones) is a POST-film finishing stage (see apply_post_film_light_panel),
    // so its sliders act on the developed image and Highlights/Whites are no longer eaten
    // by the film shoulder. Only Film Exposure — which must drive the film curve — is
    // applied pre-film here. Legacy parity_v1/filmic_v2 keep the original pre-film
    // additive tone, byte-identical.
    plan.pre_film_normalization.exposure_compensation_stops +=
        std::clamp(request.film_exposure_ev, -3.0F, 3.0F) +
        (is_filmic_v3 ? 0.0F : request.exposure);

    if (plan.film_response.exposure_referenced_zones) {
        plan.film_response.material_exposure_ev = plan.pre_film_normalization.exposure_compensation_stops
            + plan.film_response.scene_exposure_shift;
        plan.film_response.scene_exposure_key = std::clamp(plan.film_response.material_exposure_ev, -1.0F, 1.0F);
    }

    if (!is_filmic_v3) {
        const float contrast_value = request.contrast + plan.pre_film_normalization.contrast_compensation;
        const float highlights_value = request.highlights + plan.pre_film_normalization.highlights_compensation;
        const float shadows_value = request.shadows + plan.pre_film_normalization.shadows_compensation;
        const float whites_value = request.whites + plan.pre_film_normalization.whites_compensation;
        const float blacks_value = request.blacks + plan.pre_film_normalization.blacks_compensation;
        const float midtones_value = request.midtones + plan.pre_film_normalization.midtones_compensation;
        apply_gamma_additive_tone(adjusted, contrast_value, highlights_value,
                                  shadows_value, whites_value, blacks_value, midtones_value);
    }

    // Light character joins the white balance here, before the film response, so the stock
    // reacts to the shooting light. It is {0,0} unless the input is a developed RAW.
    const auto& light = plan.film_response.light_cast_ab;
    if (request.temp != 0.0F || request.tint != 0.0F || light[0] != 0.0F || light[1] != 0.0F) {
        Image oklab = rgb_to_oklab(adjusted);
        for (std::size_t i = 0; i < oklab.pixel_count(); ++i) {
            oklab.pixels[i * 3 + 2] += request.temp * kWhiteBalanceOklabPerUnit + light[1];
            oklab.pixels[i * 3 + 1] += request.tint * kWhiteBalanceOklabPerUnit + light[0];
        }
        adjusted = oklab_to_rgb(oklab);
    }

    return adjusted;
}

// Build the geometry transform params from the request (Geometry tab, Phase 1).
[[nodiscard]] GeometryParams make_geometry_params(const NativePreviewRenderRequest& request) {
    GeometryParams g;
    g.crop_x = request.crop_x;
    g.crop_y = request.crop_y;
    g.crop_w = request.crop_w;
    g.crop_h = request.crop_h;
    g.straighten_deg = request.straighten_deg;
    g.rotate_quadrant = request.rotate_quadrant;
    g.flip_h = request.flip_h;
    g.flip_v = request.flip_v;
    return g;
}

// filmic_v3 Light panel — POST-film finishing tone. Runs on the developed image, so
// Highlights/Whites carry real authority (the film shoulder has already run and can no
// longer undo them) and every Light slider behaves predictably, editor-style. Exposure
// here is a brightness grade on the result — distinct from the pre-film Film Exposure
// that drives the film curve. Early-outs when everything is neutral, so default and
// saved-stock renders are byte-unchanged. No-op for legacy pipelines (which apply these
// pre-film instead).
[[nodiscard]] Image apply_post_film_light_panel(
    const Image& rendered,
    const NativePreviewRenderRequest& request) {
    // filmic_v3 and filmic_v4 both use the post-film Light panel.
    // Legacy parity_v1 / filmic_v2 apply the Light panel pre-film instead.
    if (!is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
        return rendered;
    }
    Image adjusted = rendered;

    // Exposure: post-film brightness in stops (a plain gain on the developed image).
    const float exposure_stops = std::clamp(request.exposure, -3.0F, 3.0F);
    if (exposure_stops != 0.0F) {
        const float gain = std::exp2(exposure_stops);
        for (float& p : adjusted.pixels) {
            p = std::max(0.0F, p * gain);
        }
    }

    // Contrast / Highlights / Shadows / Whites / Blacks / Midtones on the developed
    // image. apply_scene_referred_tone early-outs internally when all six are 0.
    apply_scene_referred_tone(adjusted, request.contrast, request.highlights,
                              request.shadows, request.whites, request.blacks,
                              request.midtones);
    return adjusted;
}

Image apply_post_film_color(
    const Image& rendered,
    const NativePreviewRenderRequest& request) {
    if (request.saturation == 0.0F && request.vibrance == 0.0F) {
        return rendered;
    }

    Image oklab = rgb_to_oklab(rendered);
    Image oklch = oklab_to_oklch(oklab);
    constexpr float kSkinHueCenter = 0.55F;
    constexpr float kChromaReference = 0.22F;

    parallel_for_index(static_cast<std::ptrdiff_t>(oklch.pixel_count()), [&](std::ptrdiff_t i) {
        float chroma = oklch.pixels[i * 3 + 1];
        const float hue = oklch.pixels[i * 3 + 2];

        if (request.saturation != 0.0F) {
            chroma *= (1.0F + request.saturation / 100.0F);
        }
        if (request.vibrance != 0.0F) {
            const float dullness = 1.0F - std::clamp(chroma / kChromaReference, 0.0F, 1.0F);
            const float skin_weight = std::pow(std::clamp(std::cos(hue - kSkinHueCenter), 0.0F, 1.0F), 4.0F);
            const float protection = 1.0F - skin_weight * 0.6F;
            const float vibrance_mult = 1.0F + (request.vibrance / 100.0F) * dullness * protection;
            chroma *= std::clamp(vibrance_mult, 0.01F, 4.0F);
        }
        oklch.pixels[i * 3 + 1] = std::max(chroma, 0.0F);
    });

    Image adjusted_oklab = oklch_to_oklab(oklch);
    for (std::size_t i = 0; i < adjusted_oklab.pixel_count(); ++i) {
        adjusted_oklab.pixels[i * 3 + 0] = oklab.pixels[i * 3 + 0];
    }
    return oklab_to_rgb(adjusted_oklab);
}

Image apply_curves(
    const Image& rendered,
    const std::string& curves_text) {
    const auto points = parse_curve_points(curves_text);
    if (points.size() < 2U || is_identity_curve(points)) {
        return rendered;
    }
    const auto lut = build_monotone_cubic_lut(points);
    if (lut.empty()) {
        return rendered;
    }

    cv::Mat gamma = gamma_encode_image_22(rendered);
    cv::Mat curved(gamma.rows, gamma.cols, CV_32FC3);
    parallel_for_rows(gamma.rows, [&](const int y) {
        for (int x = 0; x < gamma.cols; ++x) {
            const auto& src = gamma.at<cv::Vec3f>(y, x);
            auto& dst = curved.at<cv::Vec3f>(y, x);
            for (int c = 0; c < 3; ++c) {
                const int index = std::clamp(static_cast<int>(src[c] * 4095.0F), 0, 4095);
                dst[c] = lut[static_cast<std::size_t>(index)];
            }
        }
    });
    return gamma_decode_mat_22(curved);
}

ColorGradeParams make_color_grade_params(const NativePreviewRenderRequest& r, const FilmResponsePlan& fr) {
    return ColorGradeParams{
        .shadow_hue = r.cg_shadow_hue, .shadow_sat = r.cg_shadow_sat, .shadow_lum = r.cg_shadow_lum,
        .midtone_hue = r.cg_midtone_hue, .midtone_sat = r.cg_midtone_sat, .midtone_lum = r.cg_midtone_lum,
        .highlight_hue = r.cg_highlight_hue, .highlight_sat = r.cg_highlight_sat, .highlight_lum = r.cg_highlight_lum,
        .global_hue = r.cg_global_hue, .global_sat = r.cg_global_sat, .global_lum = r.cg_global_lum,
        .balance = r.cg_balance, .blending = r.cg_blending, .crossbalance = r.cg_crossbalance,
        .cross_shadow_a = fr.crossover_shadow_cast[0], .cross_shadow_b = fr.crossover_shadow_cast[1],
        .cross_highlight_a = fr.crossover_highlight_cast[0], .cross_highlight_b = fr.crossover_highlight_cast[1],
        .cross_exposure_sensitivity = fr.crossover_exposure_sensitivity,
        .scene_exposure_key = fr.scene_exposure_key,
        .crossover_strength = std::clamp(r.crossover / 100.0F, 0.0F, 2.0F),
        .exposure_referenced = fr.exposure_referenced_zones,
        .material_exposure_ev = colour_stage_exposure_ev(fr),
    };
}

// Color mixer, as in Lightroom / Resolve: eight bands centred on the named hues of the
// ordinary (HSV) hue wheel — red 0°, orange 30°, yellow 60°, green 120°, aqua 180°,
// blue 240°, purple 270°, magenta 300° — each fading linearly into its neighbours, so
// every color belongs to one or two bands and their weights sum to one. A band's effect
// fades out as a pixel loses color (greys never move). Hue moves a color towards the
// neighbouring band (±100 = half-way) at the same OKLab lightness; Saturation scales
// OKLCh chroma (−100 = grey, +100 = double); Luminance moves OKLab L.
Image apply_hsl(
    const Image& rendered,
    const NativePreviewRenderRequest& request) {
    constexpr std::size_t kBands = 8;
    constexpr std::array<float, kBands> kCenter{0.0F, 30.0F, 60.0F, 120.0F, 180.0F, 240.0F, 270.0F, 300.0F};
    const std::array<float, kBands> hue_shift{
        request.hsl_red_h, request.hsl_orange_h, request.hsl_yellow_h, request.hsl_green_h,
        request.hsl_aqua_h, request.hsl_blue_h, request.hsl_purple_h, request.hsl_magenta_h};
    const std::array<float, kBands> sat_shift{
        request.hsl_red_s, request.hsl_orange_s, request.hsl_yellow_s, request.hsl_green_s,
        request.hsl_aqua_s, request.hsl_blue_s, request.hsl_purple_s, request.hsl_magenta_s};
    const std::array<float, kBands> lum_shift{
        request.hsl_red_l, request.hsl_orange_l, request.hsl_yellow_l, request.hsl_green_l,
        request.hsl_aqua_l, request.hsl_blue_l, request.hsl_purple_l, request.hsl_magenta_l};
    const auto any = [](const std::array<float, kBands>& v) {
        return std::ranges::any_of(v, [](const float x) { return x != 0.0F; });
    };
    if (!any(hue_shift) && !any(sat_shift) && !any(lum_shift)) {
        return rendered;
    }

    constexpr float kHueReach = 0.5F;      // ±100 moves half-way to the neighbouring band
    constexpr float kLumScale = 0.22F;     // ±100 moves OKLab L by ±0.22
    constexpr float kSatGateRef = 0.20F;   // HSV saturation at which a band acts fully
    const auto band_span = [&](const std::size_t from, const std::size_t to) {
        return std::fmod(kCenter[to] - kCenter[from] + 360.0F, 360.0F);
    };
    const auto to_linear = [](const float v) {
        const float c = clamp01(v);
        return c <= 0.04045F ? c / 12.92F : std::pow((c + 0.055F) / 1.055F, 2.4F);
    };

    const std::size_t count = rendered.pixel_count();
    Image rotated = rendered;                       // hue-rotated colors (linear sRGB)
    std::vector<float> chroma_scale(count, 1.0F);
    std::vector<float> light_delta(count, 0.0F);
    parallel_for_index(static_cast<std::ptrdiff_t>(count), [&](const std::ptrdiff_t index) {
        const auto i = static_cast<std::size_t>(index);
        const float r = linear_to_srgb_channel(rendered.pixels[i * 3 + 0]);
        const float g = linear_to_srgb_channel(rendered.pixels[i * 3 + 1]);
        const float b = linear_to_srgb_channel(rendered.pixels[i * 3 + 2]);
        const float mx = std::max({r, g, b});
        const float mn = std::min({r, g, b});
        const float delta = mx - mn;
        if (delta <= 1e-5F || mx <= 0.0F) {
            return;                                 // grey: no band applies
        }
        float hue = 0.0F;
        if (mx == r) hue = 60.0F * std::fmod((g - b) / delta + 6.0F, 6.0F);
        else if (mx == g) hue = 60.0F * ((b - r) / delta + 2.0F);
        else hue = 60.0F * ((r - g) / delta + 4.0F);
        const float gate = std::clamp((delta / mx) / kSatGateRef, 0.0F, 1.0F);

        // The two bands either side of this hue, weighted linearly.
        std::size_t lo = kBands - 1;
        for (std::size_t k = 0; k < kBands; ++k) {
            if (hue >= kCenter[k]) lo = k;
        }
        const std::size_t hi = (lo + 1) % kBands;
        const float t = std::fmod(hue - kCenter[lo] + 360.0F, 360.0F) / band_span(lo, hi);
        const std::array<std::pair<std::size_t, float>, 2> weights{{{lo, 1.0F - t}, {hi, t}}};

        float hue_deg = 0.0F;
        float sat = 0.0F;
        float lum = 0.0F;
        for (const auto& [band, w] : weights) {
            const float shift = hue_shift[band] / 100.0F;
            const std::size_t toward = shift >= 0.0F ? (band + 1) % kBands : (band + kBands - 1) % kBands;
            const float reach = shift >= 0.0F ? band_span(band, toward) : band_span(toward, band);
            hue_deg += w * shift * reach * kHueReach;
            sat += w * sat_shift[band] / 100.0F;
            lum += w * lum_shift[band] / 100.0F;
        }
        chroma_scale[i] = std::clamp(1.0F + sat * gate, 0.0F, 4.0F);
        light_delta[i] = lum * gate * kLumScale;

        const float rotation = hue_deg * gate;
        if (rotation != 0.0F) {
            const float h = std::fmod(hue + rotation + 360.0F, 360.0F) / 60.0F;
            const float x = delta * (1.0F - std::abs(std::fmod(h, 2.0F) - 1.0F));
            float rr = 0.0F, gg = 0.0F, bb = 0.0F;
            switch (static_cast<int>(h) % 6) {
                case 0: rr = delta; gg = x; break;
                case 1: rr = x; gg = delta; break;
                case 2: gg = delta; bb = x; break;
                case 3: gg = x; bb = delta; break;
                case 4: rr = x; bb = delta; break;
                default: rr = delta; bb = x; break;
            }
            rotated.pixels[i * 3 + 0] = to_linear(rr + mn);
            rotated.pixels[i * 3 + 1] = to_linear(gg + mn);
            rotated.pixels[i * 3 + 2] = to_linear(bb + mn);
        }
    });

    // Lightness comes from the original (a hue move keeps brightness), color from the
    // rotated pixel, then chroma and lightness are adjusted per band.
    const Image original_lab = rgb_to_oklab(rendered);
    Image lab = rgb_to_oklab(rotated);
    parallel_for_index(static_cast<std::ptrdiff_t>(count), [&](const std::ptrdiff_t index) {
        const auto i = static_cast<std::size_t>(index);
        lab.pixels[i * 3 + 0] = std::clamp(original_lab.pixels[i * 3 + 0] + light_delta[i], 0.0F, 1.0F);
        lab.pixels[i * 3 + 1] *= chroma_scale[i];
        lab.pixels[i * 3 + 2] *= chroma_scale[i];
    });
    return oklab_to_rgb(lab);
}

Image apply_post_bloom(
    const Image& rendered,
    const float amount) {
    if (amount <= 0.0F) {
        return rendered;
    }

    const float strength = std::clamp(amount / 100.0F, 0.0F, 1.0F);
    cv::Mat source = image_to_cv32fc3(rendered);
    cv::Mat luminance(rendered.height, rendered.width, CV_32F);
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const auto& pixel = source.at<cv::Vec3f>(y, x);
            luminance.at<float>(y, x) = 0.2126F * pixel[0] + 0.7152F * pixel[1] + 0.0722F * pixel[2];
        }
    }

    cv::Mat bloom_mask(rendered.height, rendered.width, CV_32F);
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const float t = std::clamp((luminance.at<float>(y, x) - 0.70F) / 0.18F, 0.0F, 1.0F);
            bloom_mask.at<float>(y, x) = t * t * (3.0F - 2.0F * t);
        }
    }

    cv::Mat masked_source(rendered.height, rendered.width, CV_32FC3);
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const float mask = bloom_mask.at<float>(y, x);
            const auto& src = source.at<cv::Vec3f>(y, x);
            auto& dst = masked_source.at<cv::Vec3f>(y, x);
            dst[0] = src[0] * mask;
            dst[1] = src[1] * mask;
            dst[2] = src[2] * mask;
        }
    }

    const int short_edge = std::min(rendered.width, rendered.height);
    const int r1 = std::max(3, short_edge / 22);
    const int r2 = std::max(7, short_edge / 11);
    const int r3 = std::max(13, short_edge / 5);

    cv::Mat b1 = gaussian_blur_downsampled_rgb(masked_source, r1, 640);
    cv::Mat b2 = gaussian_blur_downsampled_rgb(masked_source, r2, 640);
    cv::Mat b3 = gaussian_blur_downsampled_rgb(masked_source, r3, 640);

    cv::Mat screen(rendered.height, rendered.width, CV_32FC3);
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const auto bloom = 0.50F * b1.at<cv::Vec3f>(y, x) + 0.30F * b2.at<cv::Vec3f>(y, x) + 0.20F * b3.at<cv::Vec3f>(y, x);
            const cv::Vec3f warm_bloom{
                std::clamp(bloom[0] * 1.06F, 0.0F, 1.0F),
                std::clamp(bloom[1] * 1.02F, 0.0F, 1.0F),
                bloom[2] * 0.88F,
            };
            const auto& base = source.at<cv::Vec3f>(y, x);
            auto& dst = screen.at<cv::Vec3f>(y, x);
            for (int c = 0; c < 3; ++c) {
                dst[c] = std::clamp(1.0F - (1.0F - base[c]) * (1.0F - warm_bloom[c] * strength * 0.75F), 0.0F, 1.0F);
            }
        }
    }

    return cv32fc3_to_image(screen);
}

[[nodiscard]] float smoothstep_unit(const float value) {
    const float t = std::clamp(value, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

Image apply_post_bloom_filmic(
    const Image& rendered,
    const float amount) {
    if (amount <= 0.0F) {
        return rendered;
    }

    const float strength = std::clamp(amount / 100.0F, 0.0F, 1.0F);
    // Read-only view; filtering writes to a separate masked buffer.
    const cv::Mat source(rendered.height, rendered.width, CV_32FC3,
        const_cast<float*>(rendered.pixels.data()));
    cv::Mat masked_source(rendered.height, rendered.width, CV_32FC3);
    const auto source_weight = [](const cv::Vec3f& pixel) {
        const float y_luma = 0.2126F * pixel[0] + 0.7152F * pixel[1] + 0.0722F * pixel[2];
        const float highlight = smoothstep_unit((y_luma - 0.52F) / 0.34F);
        const float excess = std::max(0.0F, y_luma - 0.45F);
        return std::clamp(highlight * (0.55F + excess), 0.0F, 1.0F);
    };

    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const auto& pixel = source.at<cv::Vec3f>(y, x);
            const float mask = source_weight(pixel);

            auto& dst = masked_source.at<cv::Vec3f>(y, x);
            dst[0] = pixel[0] * mask;
            dst[1] = pixel[1] * mask;
            dst[2] = pixel[2] * mask;
        }
    }

    const int short_edge = std::min(rendered.width, rendered.height);
    const int r1 = std::max(3, short_edge / 28);
    const int r2 = std::max(7, short_edge / 12);
    const int r3 = std::max(13, short_edge / 5);

    // Accumulate in the original arithmetic order, retaining only one restored
    // blur at a time rather than three full-frame RGB images.
    cv::Mat bloom = gaussian_blur_downsampled_rgb(masked_source, r1, 720);
    for (int y = 0; y < rendered.height; ++y) {
        auto* row = bloom.ptr<cv::Vec3f>(y);
        for (int x = 0; x < rendered.width; ++x) row[x] = 0.48F * row[x];
    }
    for (const auto [radius, edge, weight] : {
            std::tuple{r2, 640, 0.33F}, std::tuple{r3, 560, 0.19F}}) {
        const cv::Mat blurred = gaussian_blur_downsampled_rgb(masked_source, radius, edge);
        for (int y = 0; y < rendered.height; ++y) {
            auto* row = bloom.ptr<cv::Vec3f>(y);
            const auto* next = blurred.ptr<cv::Vec3f>(y);
            for (int x = 0; x < rendered.width; ++x) row[x] = row[x] + weight * next[x];
        }
    }
    masked_source.release();

    Image result(rendered.width, rendered.height, 3);
    cv::Mat out(rendered.height, rendered.width, CV_32FC3, result.pixels.data());
    for (int y = 0; y < rendered.height; ++y) {
        for (int x = 0; x < rendered.width; ++x) {
            const cv::Vec3f glow = bloom.at<cv::Vec3f>(y, x);
            const cv::Vec3f warm_bloom{
                glow[0] * 1.05F,
                glow[1] * 1.01F,
                glow[2] * 0.88F,
            };

            const auto& base = source.at<cv::Vec3f>(y, x);
            auto& dst = out.at<cv::Vec3f>(y, x);
            const float mask = source_weight(base);
            const float shoulder_loss = mask * strength * 0.13F;
            const float gain = strength * 0.60F;
            for (int channel = 0; channel < 3; ++channel) {
                float value = base[channel] * (1.0F - shoulder_loss) + warm_bloom[channel] * gain;
                if (value > 0.92F) {
                    const float over = value - 0.92F;
                    value = 0.92F + over / (1.0F + over * 3.0F);
                }
                dst[channel] = std::clamp(value, 0.0F, 1.0F);
            }
        }
    }

    return result;
}

std::string serialize_feature_report_json(
    const SolverInput& input,
    const RenderPlan& render_plan,
    const FilmStockProfile& stock_profile,
    const PrintStockProfile* print_stock,
    const std::string& effect_pipeline_version,
    const std::string& input_filename,
    const std::string& output_filename) {
    std::ostringstream out;
    out << "{\n";
    out << "  \"engine_version\": \"" << escape_json_string(kEngineVersion) << "\",\n";
    out << "  \"effect_pipeline_version\": \"" << escape_json_string(normalized_effect_pipeline_version(effect_pipeline_version)) << "\",\n";
    out << "  \"input_file\": \"" << escape_json_string(input_filename) << "\",\n";
    out << "  \"output_file\": \"" << escape_json_string(output_filename) << "\",\n";
    out << "  \"stock_profile\": \"" << escape_json_string(stock_profile.stock_id) << "\",\n";
    out << "  \"print_stock\": \"" << escape_json_string(print_stock != nullptr ? print_stock->print_stock_id : "none") << "\",\n";
    out << "  \"image_diagnosis\": {"
        << "\"tonal_state\": \"" << escape_json_string(render_plan.input_diagnosis.tonal_state) << "\","
        << "\"dynamic_range_stops\": " << json_number(render_plan.input_diagnosis.dynamic_range_stops) << ","
        << "\"shadow_cast\": \"" << escape_json_string(render_plan.input_diagnosis.shadow_cast) << "\","
        << "\"midtone_anchor\": " << json_number(render_plan.input_diagnosis.midtone_anchor) << ","
        << "\"highlight_headroom\": " << json_number(render_plan.input_diagnosis.highlight_headroom) << ","
        << "\"neon_risk\": " << json_number(render_plan.input_diagnosis.neon_risk) << ","
        << "\"specular_candidate_strength\": " << json_number(render_plan.input_diagnosis.specular_candidate_strength)
        << "},\n";
    out << "  \"feature_summary\": {\n";
    const auto& provenance = input.provenance;
    out << "    \"measurement_contract\": {"
        << "\"schema_version\": " << provenance.schema_version << ","
        << "\"input_kind\": \"" << escape_json_string(provenance.input_kind) << "\","
        << "\"light_domain\": \"" << escape_json_string(provenance.light_domain) << "\","
        << "\"working_space\": \"" << provenance.working_space << "\","
        << "\"clipping_origin\": \"" << provenance.clipping_origin << "\","
        << "\"sensor_headroom_known\": " << (provenance.sensor_headroom_known ? "true" : "false") << ","
        << "\"proxy_width\": " << provenance.proxy_width << ","
        << "\"proxy_height\": " << provenance.proxy_height << "},\n";
    out << "    \"tonal_distribution\": {";
    const auto& tonal = input.tonal_distribution;
    out << "\"luma_p01\": " << json_number(tonal.luma_p01) << ","
        << "\"luma_p05\": " << json_number(tonal.luma_p05) << ","
        << "\"luma_p25\": " << json_number(tonal.luma_p25) << ","
        << "\"luma_p50\": " << json_number(tonal.luma_p50) << ","
        << "\"luma_p75\": " << json_number(tonal.luma_p75) << ","
        << "\"luma_p95\": " << json_number(tonal.luma_p95) << ","
        << "\"luma_p98\": " << json_number(tonal.luma_p98) << ","
        << "\"luma_p99\": " << json_number(tonal.luma_p99) << ","
        << "\"luma_p995\": " << json_number(tonal.luma_p995) << ","
        << "\"dynamic_range_stops\": " << json_number(tonal.dynamic_range_stops) << ","
        << "\"midtone_anchor\": " << json_number(tonal.midtone_anchor) << ","
        << "\"highlight_headroom\": " << json_number(tonal.highlight_headroom) << ","
        << "\"shadow_depth\": " << json_number(tonal.shadow_depth) << ","
        << "\"tonal_skew\": \"" << escape_json_string(tonal.tonal_skew) << "\","
        << "\"contrast_index\": " << json_number(tonal.contrast_index) << ","
        << "\"black_point_actual\": " << json_number(tonal.black_point_actual) << ","
        << "\"white_point_actual\": " << json_number(tonal.white_point_actual)
        << ",\"occupied_range_stops\": " << json_number(tonal.occupied_range_stops)
        << ",\"image_key_ev\": " << json_number(tonal.image_key_ev)
        << ",\"low_key\": " << (tonal.low_key ? "true" : "false")
        << ",\"high_key\": " << (tonal.high_key ? "true" : "false")
        << ",\"highlight_stressed\": " << (tonal.highlight_stressed ? "true" : "false")
        << "},\n";
    out << "    \"hue_saturation_state\": {";
    const auto& color = input.hue_saturation_state;
    out << "\"sat_shadow_mean\": " << json_number(color.sat_shadow_mean) << ","
        << "\"sat_mid_mean\": " << json_number(color.sat_mid_mean) << ","
        << "\"sat_highlight_mean\": " << json_number(color.sat_highlight_mean) << ","
        << "\"sat_p95\": " << json_number(color.sat_p95) << ","
        << "\"neon_risk\": " << json_number(color.neon_risk) << ","
        << "\"dominant_hue_bins\": " << json_string_array({color.dominant_hue_bins[0], color.dominant_hue_bins[1], color.dominant_hue_bins[2]}) << ","
        << "\"hue_entropy\": " << json_number(color.hue_entropy) << ","
        << "\"red_orange_density\": " << json_number(color.red_orange_density) << ","
        << "\"green_yellow_density\": " << json_number(color.green_yellow_density) << ","
        << "\"warm_cool_ratio\": " << json_number(color.warm_cool_ratio) << ","
        << "\"cyan_blue_ratio\": " << json_number(color.cyan_blue_ratio) << ","
        << "\"mean_chroma\": " << json_number(color.mean_chroma) << ","
        << "\"chroma_shadow_mean\": " << json_number(color.sat_shadow_mean) << ","
        << "\"chroma_mid_mean\": " << json_number(color.sat_mid_mean) << ","
        << "\"chroma_highlight_mean\": " << json_number(color.sat_highlight_mean) << ","
        << "\"chroma_p95\": " << json_number(color.sat_p95) << ","
        << "\"relative_chroma_mean\": " << json_number(color.relative_chroma_mean) << ","
        << "\"relative_chroma_p95\": " << json_number(color.relative_chroma_p95) << ","
        << "\"neutral_ratio\": " << json_number(color.neutral_ratio) << ","
        << "\"unreliable_hue_ratio\": " << json_number(color.unreliable_hue_ratio) << ","
        << "\"nonpositive_lightness_ratio\": " << json_number(color.nonpositive_lightness_ratio) << ","
        << "\"high_chroma_ratio\": " << json_number(color.high_chroma_ratio)
        << "},\n";
    out << "    \"joint_color_exposure\": {\"reference_luminance\": 0.18,"
        << "\"exposure_min_ev\": " << ColorAnalysis::exposure_min_ev << ","
        << "\"exposure_max_ev\": " << ColorAnalysis::exposure_max_ev << ","
        << "\"relative_chroma_max\": " << ColorAnalysis::chroma_max << ","
        << "\"shape\": [" << ColorAnalysis::exposure_bins << "," << ColorAnalysis::hue_bins
        << "," << ColorAnalysis::chroma_bins << "],\"neutral_hue_bin\": 12,\"occupancy\": [";
    for (std::size_t i = 0; i < color.exposure_hue_chroma.size(); ++i) {
        if (i != 0) out << ",";
        out << json_number(color.exposure_hue_chroma[i]);
    }
    out << "]},\n";
    out << "    \"spatial_frequency\": {";
    const auto& spatial = input.spatial_frequency;
    out << "\"texture_density\": " << json_number(spatial.texture_density) << ","
        << "\"smooth_area_ratio\": " << json_number(spatial.smooth_area_ratio) << ","
        << "\"edge_density\": " << json_number(spatial.edge_density) << ","
        << "\"digital_sharpness_score\": " << json_number(spatial.digital_sharpness_score) << ","
        << "\"specular_point_ratio\": " << json_number(spatial.specular_point_ratio) << ","
        << "\"large_highlight_area_ratio\": " << json_number(spatial.large_highlight_area_ratio)
        << ",\"fine_detail_energy\": " << json_number(spatial.fine_detail_energy)
        << ",\"coarse_structure_energy\": " << json_number(spatial.coarse_structure_energy)
        << ",\"noise_sigma_estimate\": " << json_number(spatial.noise_sigma_estimate)
        << ",\"noise_evidence_confidence\": " << json_number(spatial.noise_evidence_confidence)
        << ",\"bright_pixel_ratio\": " << json_number(spatial.bright_pixel_ratio)
        << ",\"compact_bright_ratio\": " << json_number(spatial.compact_bright_ratio)
        << ",\"broad_bright_ratio\": " << json_number(spatial.broad_bright_ratio)
        << ",\"bright_region_count\": " << spatial.bright_region_count
        << "},\n";
    out << "    \"bright_regions\": [";
    for (std::size_t i = 0; i < spatial.bright_regions.size(); ++i) {
        if (i != 0) out << ",";
        const auto& region = spatial.bright_regions[i];
        out << "{\"bounds\": [" << json_number(region.left) << "," << json_number(region.top) << ","
            << json_number(region.right) << "," << json_number(region.bottom) << "],"
            << "\"area_fraction\": " << json_number(region.area_fraction) << ","
            << "\"peak_luminance\": " << json_number(region.peak_luminance) << ","
            << "\"excess_energy_per_pixel\": " << json_number(region.excess_energy_per_pixel) << "}";
    }
    out << "],\n";
    out << "    \"channel_behavior\": {\"clipping_ratios\": " << json_float_map(input.clipping_ratios) << "}";
    if (input.camera_input_bias.has_value()) {
        const auto& bias = *input.camera_input_bias;
        out << ",\n    \"camera_input_bias\": {"
            << "\"neutral_confidence\": " << json_number(bias.neutral_confidence) << ","
            << "\"global_cast_lab\": " << json_float_array3(bias.global_cast_lab) << ","
            << "\"shadow_cast_lab\": " << json_float_array3(bias.shadow_cast_lab) << ","
            << "\"midtone_cast_lab\": " << json_float_array3(bias.midtone_cast_lab) << ","
            << "\"highlight_cast_lab\": " << json_float_array3(bias.highlight_cast_lab) << ","
            << "\"blue_excess_index\": " << json_number(bias.blue_excess_index) << ","
            << "\"green_magenta_bias\": " << json_number(bias.green_magenta_bias) << ","
            << "\"warm_cool_bias\": " << json_number(bias.warm_cool_bias) << ","
            << "\"neutral_candidate_ratio\": " << json_number(bias.neutral_candidate_ratio) << ","
            << "\"neutral_spatial_coverage\": " << json_number(bias.neutral_spatial_coverage) << ","
            << "\"neutral_consistency\": " << json_number(bias.neutral_consistency) << ","
            << "\"correction_supported\": " << (bias.correction_supported ? "true" : "false")
            << "}";
    }
    out << "\n  },\n";
    out << "  \"render_plan\": {\n";
    out << "    \"pre_film_normalization\": {"
        << "\"exposure_compensation_stops\": " << json_number(render_plan.pre_film_normalization.exposure_compensation_stops) << ","
        << "\"shadow_blue_normalization\": " << json_number(render_plan.pre_film_normalization.shadow_blue_normalization) << ","
        << "\"green_magenta_stabilization\": " << json_number(render_plan.pre_film_normalization.green_magenta_stabilization) << ","
        << "\"highlight_channel_recovery\": " << json_number(render_plan.pre_film_normalization.highlight_channel_recovery) << ","
        << "\"contrast_compensation\": " << json_number(render_plan.pre_film_normalization.contrast_compensation) << ","
        << "\"highlights_compensation\": " << json_number(render_plan.pre_film_normalization.highlights_compensation) << ","
        << "\"shadows_compensation\": " << json_number(render_plan.pre_film_normalization.shadows_compensation) << ","
        << "\"blacks_compensation\": " << json_number(render_plan.pre_film_normalization.blacks_compensation) << ","
        << "\"whites_compensation\": " << json_number(render_plan.pre_film_normalization.whites_compensation) << ","
        << "\"midtones_compensation\": " << json_number(render_plan.pre_film_normalization.midtones_compensation)
        << "},\n";
    out << "    \"film_response\": {"
        << "\"scene_analysis_version\": " << (render_plan.film_response.exposure_referenced_zones ? 2 : 1) << ","
        << "\"material_exposure_ev\": " << json_number(render_plan.film_response.material_exposure_ev) << ","
        << "\"toe_strength\": " << json_number(render_plan.film_response.toe_strength) << ","
        << "\"toe_length\": " << json_number(render_plan.film_response.toe_length) << ","
        << "\"midtone_density\": " << json_number(render_plan.film_response.midtone_density) << ","
        << "\"shoulder_strength\": " << json_number(render_plan.film_response.shoulder_strength) << ","
        << "\"highlight_rolloff_start\": " << json_number(render_plan.film_response.highlight_rolloff_start) << ","
        << "\"black_density_floor\": " << json_number(render_plan.film_response.black_density_floor) << ","
        << "\"highlight_desaturation\": " << json_number(render_plan.film_response.highlight_desaturation) << ","
        << "\"blue_cyan_compression\": " << json_number(render_plan.film_response.blue_cyan_compression) << ","
        << "\"red_orange_compression\": " << json_number(render_plan.film_response.red_orange_compression) << ","
        << "\"yellow_green_muting\": " << json_number(render_plan.film_response.yellow_green_muting) << ","
        << "\"neon_compression\": " << json_number(render_plan.film_response.neon_compression) << ","
        << "\"chroma_boost\": " << json_number(render_plan.film_response.chroma_boost) << ","
        << "\"channel_toe_mult\": " << json_float_array3(render_plan.film_response.channel_toe_mult) << ","
        << "\"channel_shoulder_mult\": " << json_float_array3(render_plan.film_response.channel_shoulder_mult) << ","
        << "\"channel_midtone_mult\": " << json_float_array3(render_plan.film_response.channel_midtone_mult) << ","
        << "\"shadow_bias_lab\": " << json_float_array3(render_plan.film_response.shadow_bias_lab) << ","
        << "\"midtone_bias_lab\": " << json_float_array3(render_plan.film_response.midtone_bias_lab) << ","
        << "\"highlight_bias_lab\": " << json_float_array3(render_plan.film_response.highlight_bias_lab) << ","
        << "\"pan_weight_r\": " << json_number(render_plan.film_response.pan_weight_r) << ","
        << "\"pan_weight_g\": " << json_number(render_plan.film_response.pan_weight_g) << ","
        << "\"pan_weight_b\": " << json_number(render_plan.film_response.pan_weight_b) << ","
        << "\"chroma_coupling\": " << json_float_map(render_plan.film_response.chroma_coupling) << ","
        << "\"dye_contamination\": " << json_float_map(render_plan.film_response.dye_contamination) << ","
        << "\"stock_type\": \"" << escape_json_string(render_plan.film_response.stock_type) << "\","
        << "\"film_color\": " << json_number(render_plan.film_response.film_color) << ",\n"
        << "\"highlight_color_hold\": " << json_number(render_plan.film_response.highlight_color_hold) << ",\n"
        << "\"shadow_color_retention\": " << json_number(render_plan.film_response.shadow_color_retention) << ",\n"
        << "\"palette_range\": " << json_number(render_plan.film_response.palette_range) << ",\n"
        << "\"emulsion_color_density\": " << json_number(render_plan.film_response.emulsion_color_density) << ",\n"
        << "\"highlight_hold_sensitivity\": " << json_number(render_plan.film_response.highlight_hold_sensitivity) << ",\n"
        << "\"shadow_retention_sensitivity\": " << json_number(render_plan.film_response.shadow_retention_sensitivity) << ",\n"
        << "\"emulsion_density_sensitivity\": " << json_number(render_plan.film_response.emulsion_density_sensitivity) << ",\n"
        << "\"palette_range_sensitivity\": " << json_number(render_plan.film_response.palette_range_sensitivity) << ",\n"
        << "\"film_color_density\": " << json_number(render_plan.film_response.film_color_density) << ",\n"
        << "\"density_strength\": " << json_number(render_plan.film_response.density_strength) << ",\n"
        << "\"density_low_luma_limit\": " << json_number(render_plan.film_response.density_low_luma_limit) << ",\n"
        << "\"film_color_compression\": " << json_number(render_plan.film_response.film_color_compression) << ",\n"
        << "\"compression_strength\": " << json_number(render_plan.film_response.compression_strength) << ",\n"
        << "\"compression_threshold\": " << json_number(render_plan.film_response.compression_threshold) << ",\n"
        << "\"compression_crosstalk\": " << json_number(render_plan.film_response.compression_crosstalk) << ",\n"
        << "\"highlight_rolloff\": " << json_number(render_plan.film_response.highlight_rolloff) << ",\n"
        << "\"film_contrast\": " << json_number(render_plan.film_response.film_contrast) << ",\n"
        << "\"profile_strength\": " << json_number(render_plan.film_response.profile_strength) << ",\n"
        << "\"tone_adaptive_factor\": " << json_number(render_plan.film_response.tone_adaptive_factor)
        << "},\n";
    out << "    \"material_effects\": {"
        << "\"grain_strength\": " << json_number(render_plan.material_effects.grain_strength) << ","
        << "\"grain_size\": " << json_number(render_plan.material_effects.grain_size) << ","
        << "\"grain_roughness\": " << json_number(render_plan.material_effects.grain_roughness) << ","
        << "\"grain_correlated\": " << (render_plan.material_effects.grain_correlated ? "true" : "false") << ","
        << "\"grain_chroma_strength\": " << json_number(render_plan.material_effects.grain_chroma_strength) << ","
        << "\"grain_family\": \"" << escape_json_string(render_plan.material_effects.grain_family) << "\","
        << "\"grain_target_pgi\": " << json_number(render_plan.material_effects.grain_target_pgi) << ","
        << "\"grain_clumpiness\": " << json_number(render_plan.material_effects.grain_clumpiness) << ","
        << "\"grain_micro_grit\": " << json_number(render_plan.material_effects.grain_micro_grit) << ","
        << "\"grain_layer_correlation\": " << json_number(render_plan.material_effects.grain_layer_correlation) << ","
        << "\"grain_shadow_response\": " << json_number(render_plan.material_effects.grain_shadow_response) << ","
        << "\"grain_midtone_response\": " << json_number(render_plan.material_effects.grain_midtone_response) << ","
        << "\"grain_highlight_response\": " << json_number(render_plan.material_effects.grain_highlight_response) << ","
        << "\"grain_underexposure_coarsening\": " << json_number(render_plan.material_effects.grain_underexposure_coarsening) << ","
        << "\"grain_overexposure_smoothing\": " << json_number(render_plan.material_effects.grain_overexposure_smoothing) << ","
        << "\"grain_peak_zone\": \"" << escape_json_string(render_plan.material_effects.grain_peak_zone) << "\","
        << "\"grain_texture_masking\": " << json_number(render_plan.material_effects.grain_texture_masking) << ","
        << "\"halation_strength\": " << json_number(render_plan.material_effects.halation_strength) << ","
        << "\"halation_threshold\": " << json_number(render_plan.material_effects.halation_threshold) << ","
        << "\"halation_saturation\": " << json_number(render_plan.material_effects.halation_saturation) << ","
        << "\"halation_color\": " << json_number(render_plan.material_effects.halation_color) << ","
        << "\"halation_core_weight\": " << json_number(render_plan.material_effects.halation_core_weight) << ","
        << "\"halation_fringe_weight\": " << json_number(render_plan.material_effects.halation_fringe_weight) << ","
        << "\"halation_scene_response\": " << (render_plan.material_effects.halation_scene_response ? "true" : "false") << ","
        << "\"halation_exposure_gain\": " << json_number(render_plan.material_effects.halation_exposure_gain) << ","
        << "\"halation_trigger\": \"" << escape_json_string(render_plan.material_effects.halation_trigger) << "\","
        << "\"halation_radius_inner\": " << json_number(render_plan.material_effects.halation_radius_inner) << ","
        << "\"halation_radius_outer\": " << json_number(render_plan.material_effects.halation_radius_outer) << ","
        << "\"halation_warm_core\": " << json_float_array3(render_plan.material_effects.halation_warm_core) << ","
        << "\"halation_red_fringe\": " << json_float_array3(render_plan.material_effects.halation_red_fringe) << ","
        << "\"bloom_strength\": " << json_number(render_plan.material_effects.bloom_strength) << ","
        << "\"edge_softening\": " << json_number(render_plan.material_effects.edge_softening) << ","
        << "\"sharpness\": " << json_number(render_plan.material_effects.sharpness) << ","
        << "\"sharpness_mask\": " << json_number(render_plan.material_effects.sharpness_mask)
        << "},\n";
    out << "    \"print_finish\": ";
    if (render_plan.print_finish.has_value()) {
        const auto& print_finish = *render_plan.print_finish;
        out << "{"
            << "\"pipeline\": \"" << (print_finish.use_print_density ? "print_density_v1" : print_finish.use_print_v2 ? "print_v2" : "legacy") << "\","
            << "\"auto_timing\": " << (print_finish.auto_timing ? "true" : "false") << ","
            << "\"density_points\": " << json_number(print_finish.density_points) << ","
            << "\"light_c\": " << json_number(print_finish.light_c) << ","
            << "\"light_m\": " << json_number(print_finish.light_m) << ","
            << "\"light_y\": " << json_number(print_finish.light_y) << ","
            << "\"strength\": " << json_number(print_finish.strength) << ","
            << "\"print_c\": " << json_number(print_finish.print_c) << ","
            << "\"print_m\": " << json_number(print_finish.print_m) << ","
            << "\"print_y\": " << json_number(print_finish.print_y) << ","
            << "\"print_contrast\": " << json_number(print_finish.print_contrast) << ","
            << "\"print_black_point\": " << json_number(print_finish.print_black_point) << ","
            << "\"shadow_lift\": " << json_number(print_finish.shadow_lift) << ","
            << "\"contrast_boost\": " << json_number(print_finish.contrast_boost) << ","
            << "\"highlight_rolloff\": " << json_number(print_finish.highlight_rolloff) << ","
            << "\"highlight_rolloff_rate\": " << json_number(print_finish.highlight_rolloff_rate) << ","
            << "\"toe_depth\": " << json_number(print_finish.toe_depth) << ","
            << "\"shadow_bias_lab\": " << json_float_array3(print_finish.shadow_bias_lab) << ","
            << "\"midtone_bias_lab\": " << json_float_array3(print_finish.midtone_bias_lab) << ","
            << "\"highlight_bias_lab\": " << json_float_array3(print_finish.highlight_bias_lab) << ","
            << "\"blue_suppression\": " << json_number(print_finish.blue_suppression) << ","
            << "\"red_boost\": " << json_number(print_finish.red_boost) << ","
            << "\"green_shift\": " << json_number(print_finish.green_shift) << ","
            << "\"saturation_scale\": " << json_number(print_finish.saturation_scale) << ","
            << "\"characteristic_curve\": {"
            << "\"gamma\": " << json_number(print_finish.characteristic_curve.gamma) << ","
            << "\"latitude_stops\": " << json_number(print_finish.characteristic_curve.latitude_stops) << ","
            << "\"toe_onset\": " << json_number(print_finish.characteristic_curve.toe_onset) << ","
            << "\"toe_hardness\": " << json_number(print_finish.characteristic_curve.toe_hardness) << ","
            << "\"shoulder_onset\": " << json_number(print_finish.characteristic_curve.shoulder_onset) << ","
            << "\"shoulder_hardness\": " << json_number(print_finish.characteristic_curve.shoulder_hardness) << ","
            << "\"d_min\": " << json_number(print_finish.characteristic_curve.d_min) << ","
            << "\"d_max\": " << json_number(print_finish.characteristic_curve.d_max)
            << "},"
            << "\"neutral_balance_lab\": " << json_float_array3(print_finish.neutral_balance_lab) << ","
            << "\"chroma_scale\": " << json_number(print_finish.chroma_scale) << ","
            << "\"shadow_chroma_scale\": " << json_number(print_finish.shadow_chroma_scale) << ","
            << "\"highlight_chroma_scale\": " << json_number(print_finish.highlight_chroma_scale) << ","
            << "\"grain_strength\": " << json_number(print_finish.grain_strength) << ","
            << "\"grain_size\": " << json_number(print_finish.grain_size)
            << "}";
    } else {
        out << "null";
    }
    out << "\n  },\n";
    out << "  \"warnings\": " << json_string_array(render_plan.warnings) << "\n";
    out << "}\n";
    return out.str();
}

NativeRenderWorkResult render_native_image(
    const std::filesystem::path& project_root,
    const Image& source_rgb,
    const LuminanceImage& source_luminance,
    const DecodedRawChannelMasks& clipping_masks,
    const NativeRawMetadata& metadata,
    const std::unordered_map<std::string, float>& clipping_ratios,
    const NativePreviewRenderRequest& request,
    const FilmStockProfile& stock_profile,
    const PrintStockProfile* print_stock) {
    NativeRenderWorkResult result;
    result.solver_input.provenance = analysis_provenance(metadata, source_rgb.width, source_rgb.height);
    append_export_trace(project_root, "render_native_image:analyze:start");
    ImageStateAnalyzer analyzer;
    result.solver_input.clipping_ratios = clipping_ratios;
    append_export_trace(project_root, "render_native_image:analyze_tonal:start");
    result.solver_input.tonal_distribution = analyzer.analyze_tonal(source_luminance, clipping_ratios);
    append_export_trace(project_root, "render_native_image:analyze_tonal:done");
    append_export_trace(project_root, "render_native_image:zone_masks:start");
    result.zone_masks = analyzer.generate_zone_masks(source_luminance, result.solver_input.tonal_distribution.midtone_anchor);
    append_export_trace(project_root, "render_native_image:zone_masks:done");
    append_export_trace(project_root, "render_native_image:analyze_color:start");
    result.solver_input.hue_saturation_state = analyzer.analyze_color(source_rgb, result.zone_masks);
    append_export_trace(project_root, "render_native_image:analyze_color:done");
    append_export_trace(project_root, "render_native_image:analyze_spatial:start");
    auto spatial = analyzer.analyze_spatial(source_luminance);
    result.solver_input.spatial_frequency = spatial.first;
    result.spatial_masks = std::move(spatial.second);
    append_export_trace(project_root, "render_native_image:analyze_spatial:done");
    append_export_trace(project_root, "render_native_image:bias:start");
    // Rendered inputs (TIFF) are already white-balanced/cast-corrected upstream, so
    // estimating and applying a camera cast is both wasted compute and a wrong re-
    // correction. Leaving camera_input_bias unset makes the solver apply zero cast
    // correction (shadow_blue_norm / green_mag_stab gate on bias.has_value()).
    if (!is_rendered_input(metadata)) {
        result.solver_input.camera_input_bias = CameraBiasEstimator().estimate_bias(source_rgb, clipping_masks, result.zone_masks);
    }
    append_export_trace(project_root, "render_native_image:bias:done");
    // A developed RAW keeps its real ISO in metadata, but like a Lightroom TIFF it does not
    // drive Auto grain: the stocks' grain is calibrated on the rendered-image path.
    if (metadata.iso > 0 && !is_rendered_input(metadata)) {
        result.solver_input.raw_iso = metadata.iso;
    }
    append_export_trace(project_root, "render_native_image:analyze:done");

    const SolverControls controls = build_solver_controls(request);

    append_export_trace(project_root, "render_native_image:solve:start");
    result.render_plan = RenderPlanSolver().solve(result.solver_input, stock_profile, controls, print_stock);
    append_export_trace(project_root, "render_native_image:solve:done");
    return result;
}
#endif

}  // namespace

// ---------------------------------------------------------------------------
// Public pipeline classification helpers (declared in session.hpp).
// Thin wrappers over the anonymous-namespace _impl functions so that tests
// and other translation units can call them without accessing internal detail.
// ---------------------------------------------------------------------------

bool is_subtractive_effect_pipeline(const std::string& value) {
    return is_subtractive_effect_pipeline_impl(value);
}

bool is_characteristic_curve_pipeline(const std::string& value) {
    return is_characteristic_curve_pipeline_impl(value);
}

std::optional<NativeError> validate_effect_pipeline_version(const std::string& value) {
    return validate_effect_pipeline_version_impl(value);
}

// Scene-referred EV-masked tone stage (filmic_v3). See tone_controls.hpp and
// documentation/planning/tone-controls-rebuild-spec.md.
// Lightroom-style parametric tone. The six Basic controls (Contrast/Highlights/Shadows/
// Whites/Blacks/Midtones) are composed into a SINGLE MONOTONIC luminance tone curve in a
// perceptual (gamma) domain, then applied to luminance with colour preserved by ratio.
//
// This replaces the old per-pixel stack of overlapping-Gaussian EV gains + an additive
// black offset, which leaked ~20% of a Shadows push into the midtones (flattening/greying
// the whole image) and floated the black point off zero. Here each control is a smooth,
// endpoint-behaved deformation of one curve:
//   - Shadows  : a bump pinned at black, peaking in the dark region, ZERO by mid-grey
//                (brightens shadows without touching mids/highlights or lifting true black).
//   - Highlights: mirror bump pinned at white, zero below mid.
//   - Midtones : bump centred on mid-grey, zero at both ends.
//   - Blacks   : moves the black ENDPOINT (the one control that lifts/deepens true black).
//   - Whites   : moves the white endpoint.
//   - Contrast : an endpoint-pinned S about mid-grey.
// The composed curve is forced monotonic (cumulative max) so no combination can invert or
// flatten. Reference: Lightroom Basic sliders build tonal-range masks that peak at their
// end and taper toward the opposite end (digital-photography-school.com tone-curve guide).
void apply_scene_referred_tone(
    Image& adjusted,
    float contrast_value, float highlights_value, float shadows_value,
    float whites_value, float blacks_value, float midtones_value) {
    constexpr float kInvGamma = 1.0F / 2.2F;
    constexpr float kGamma    = 2.2F;
    // Per-control amplitudes at +/-100, in perceptual (gamma) units.
    constexpr float kShadowAmp    = 0.18F; // shadow-region lift at the bump peak
    constexpr float kMidtoneAmp   = 0.14F; // midtone lift at mid-grey
    constexpr float kHighlightAmp = 0.18F; // highlight-region move at the bump peak
    constexpr float kBlackAmp     = 0.10F; // black-endpoint move
    constexpr float kWhiteAmp     = 0.17F; // white-endpoint move
    constexpr float kContrastAmp  = 0.12F; // S-curve amplitude (< 1/2pi keeps it monotonic)

    const float sh  = std::clamp(shadows_value    / 100.0F, -1.0F, 1.0F) * kShadowAmp;
    const float mid = std::clamp(midtones_value   / 100.0F, -1.0F, 1.0F) * kMidtoneAmp;
    const float hi  = std::clamp(highlights_value / 100.0F, -1.0F, 1.0F) * kHighlightAmp;
    const float blk = std::clamp(blacks_value     / 100.0F, -1.0F, 1.0F) * kBlackAmp;
    const float wht = std::clamp(whites_value     / 100.0F, -1.0F, 1.0F) * kWhiteAmp;
    const float con = std::clamp(contrast_value   / 100.0F, -1.0F, 1.0F) * kContrastAmp;

    if (sh == 0.0F && mid == 0.0F && hi == 0.0F && blk == 0.0F && wht == 0.0F && con == 0.0F) {
        return;
    }

    constexpr float kPi = std::numbers::pi_v<float>;
    // Raised-sine bump: 0 at lo and hi (pinned), 1 at the midpoint. Region-localized.
    const auto bump = [](float x, float lo, float hi_) -> float {
        if (x <= lo || x >= hi_) { return 0.0F; }
        return std::sin(kPi * (x - lo) / (hi_ - lo));
    };
    // Smoothstep 0->1 across [e0,e1].
    const auto smoothstep = [](float e0, float e1, float x) -> float {
        const float t = std::clamp((x - e0) / (e1 - e0), 0.0F, 1.0F);
        return t * t * (3.0F - 2.0F * t);
    };

    // Build the monotonic tone-curve LUT in perceptual space.
    constexpr int kLut = 1024;
    std::array<float, kLut> lut{};
    for (int i = 0; i < kLut; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(kLut - 1);
        float y = x;
        // Region deformations (well-separated so a Shadows push cannot reach the midtones).
        y += sh  * bump(x, 0.00F, 0.45F);          // shadows: pinned at black, zero by 0.45
        y += mid * bump(x, 0.20F, 0.80F);          // midtones: centred on mid-grey
        y += hi  * bump(x, 0.55F, 1.00F);          // highlights: pinned at white, zero below 0.55
        // Endpoint moves.
        y += blk * (1.0F - smoothstep(0.0F, 0.25F, x)); // blacks: moves the black endpoint
        y += wht * smoothstep(0.62F, 1.0F, x);          // whites: expands the upper highlights toward the white endpoint
        // Contrast: endpoint-pinned S about mid-grey (steepens mids, darks down / lights up).
        y += con * (-std::sin(2.0F * kPi * std::clamp(y, 0.0F, 1.0F)));
        lut[static_cast<std::size_t>(i)] = y;
    }
    // Force monotonic non-decreasing, then clamp — no slider combination can invert/flatten.
    for (int i = 1; i < kLut; ++i) {
        lut[static_cast<std::size_t>(i)] = std::max(lut[static_cast<std::size_t>(i)],
                                                    lut[static_cast<std::size_t>(i - 1)]);
    }
    for (float& v : lut) { v = std::clamp(v, 0.0F, 1.0F); }

    const auto curve = [&lut](float x) -> float {
        const float fx = std::clamp(x, 0.0F, 1.0F) * static_cast<float>(kLut - 1);
        const int i0 = static_cast<int>(fx);
        const int i1 = std::min(i0 + 1, kLut - 1);
        const float f = fx - static_cast<float>(i0);
        return lut[static_cast<std::size_t>(i0)] * (1.0F - f) + lut[static_cast<std::size_t>(i1)] * f;
    };

    parallel_for_index(static_cast<std::ptrdiff_t>(adjusted.pixel_count()), [&](std::ptrdiff_t i) {
        float r = adjusted.pixels[i * 3 + 0];
        float g = adjusted.pixels[i * 3 + 1];
        float b = adjusted.pixels[i * 3 + 2];
        const float luma = std::max(0.0F, 0.2126F * r + 0.7152F * g + 0.0722F * b);
        const float lx = std::clamp(luma, 0.0F, 1.0F);
        const float x = std::pow(lx, kInvGamma);             // perceptual luminance
        const float y = curve(x);                            // reshaped perceptual luminance
        const float luma_out = std::pow(y, kGamma);          // back to linear
        // Preserve colour: scale RGB by the luminance ratio (chroma-preserving), capped so a
        // deep-shadow lift can't explode a near-black pixel. luma>1 (from Exposure) is handled
        // via lx clamped to 1, so blown highlights follow the top of the curve.
        const float scale = std::min(luma_out / std::max(lx, 1.0e-3F), 16.0F);
        adjusted.pixels[i * 3 + 0] = std::max(0.0F, r * scale);
        adjusted.pixels[i * 3 + 1] = std::max(0.0F, g * scale);
        adjusted.pixels[i * 3 + 2] = std::max(0.0F, b * scale);
    });
}

// Perceptual 3-way + global colour grading. See dfee/color_grading.hpp and
// documentation/planning/color-grading-spec.md.
void apply_color_grading(Image& rendered, const ColorGradeParams& params, const LuminanceImage* exposure_proxy) {
    const float cross = std::clamp(params.crossbalance / 100.0F, -1.0F, 1.0F);
    // Per-stock authored cast directions, borrowed by Split Toning.
    const float cs_a = params.cross_shadow_a, cs_b = params.cross_shadow_b;
    const float ch_a = params.cross_highlight_a, ch_b = params.cross_highlight_b;
    const bool cast_present = cs_a != 0.0F || cs_b != 0.0F || ch_a != 0.0F || ch_b != 0.0F;
    // Generic teal-shadow/warm-highlight direction for the manual Split Toning control
    // when the stock has no authored cast of its own.
    float gs_a = cs_a, gs_b = cs_b, gh_a = ch_a, gh_b = ch_b;
    if (!cast_present) { gs_a = -0.40F; gs_b = -0.60F; gh_a = 0.45F; gh_b = 0.60F; }

    const bool any_color =
        params.shadow_sat != 0.0F || params.midtone_sat != 0.0F ||
        params.highlight_sat != 0.0F || params.global_sat != 0.0F;
    const bool any_lum =
        params.shadow_lum != 0.0F || params.midtone_lum != 0.0F ||
        params.highlight_lum != 0.0F || params.global_lum != 0.0F;
    // Split Toning (crossbalance) is a manual cast in the stock's directions. The stock's
    // own cast (Tonal cast) is a film-stage effect: apply_stock_tonal_cast.
    const bool has_cross = cross != 0.0F;
    if (!any_color && !any_lum && !has_cross) {
        return;
    }
    if (params.exposure_referenced && has_cross && (exposure_proxy == nullptr || exposure_proxy->empty()))
        throw std::invalid_argument("Exposure-referenced crossover requires an exposure proxy");
    std::optional<EmulationExposureV2> exposure;
    if (params.exposure_referenced && has_cross)
        exposure.emplace(*exposure_proxy, rendered.width, rendered.height, params.material_exposure_ev);

    constexpr float kSat = 0.10F;      // max OKLab a/b offset at sat = 100
    constexpr float kLum = 0.15F;      // max OKLab L offset at lum = 100
    constexpr float kCrossover = 0.115F; // crossover / split-tone cast scale
    const float deg2rad = std::numbers::pi_v<float> / 180.0F;

    const float key = std::clamp(params.scene_exposure_key, -1.0F, 1.0F);
    const float sh_exp_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, -key);
    const float hi_exp_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, key);

    const auto zone_offset = [&](float hue_deg, float sat, float& a_off, float& b_off) {
        const float h = hue_deg * deg2rad;
        const float mag = (sat / 100.0F) * kSat;
        a_off = mag * std::cos(h);
        b_off = mag * std::sin(h);
    };
    float a_sh, b_sh, a_mid, b_mid, a_hi, b_hi, a_g, b_g;
    zone_offset(params.shadow_hue, params.shadow_sat, a_sh, b_sh);
    zone_offset(params.midtone_hue, params.midtone_sat, a_mid, b_mid);
    zone_offset(params.highlight_hue, params.highlight_sat, a_hi, b_hi);
    zone_offset(params.global_hue, params.global_sat, a_g, b_g);

    const float lum_sh = std::clamp(params.shadow_lum / 100.0F, -1.0F, 1.0F) * kLum;
    const float lum_mid = std::clamp(params.midtone_lum / 100.0F, -1.0F, 1.0F) * kLum;
    const float lum_hi = std::clamp(params.highlight_lum / 100.0F, -1.0F, 1.0F) * kLum;
    const float lum_g = std::clamp(params.global_lum / 100.0F, -1.0F, 1.0F) * kLum;

    // Smooth Gaussian luminance zones (balance shifts the midtone centre, blending widens).
    const float mid_c = std::clamp(0.5F + 0.25F * std::clamp(params.balance / 100.0F, -1.0F, 1.0F), 0.25F, 0.75F);
    const float sigma = 0.16F * (0.7F + 0.9F * std::clamp(params.blending / 100.0F, 0.0F, 1.0F));
    const float inv_two_sigma_sq = 1.0F / (2.0F * sigma * sigma);
    const auto gauss = [&](float lightness, float center) {
        const float d = lightness - center;
        return std::exp(-d * d * inv_two_sigma_sq);
    };

    Image oklab = rgb_to_oklab(rendered);
    parallel_for_index(static_cast<std::ptrdiff_t>(oklab.pixel_count()), [&](const std::ptrdiff_t index) {
        const auto i = static_cast<std::size_t>(index);
        float shadow_exposure_gain = sh_exp_gain, highlight_exposure_gain = hi_exp_gain;
        if (params.exposure_referenced && has_cross) {
            const float local_key = std::clamp(exposure->at(
                static_cast<int>(i % rendered.width), static_cast<int>(i / rendered.width)), -1.0F, 1.0F);
            shadow_exposure_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, -local_key);
            highlight_exposure_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, local_key);
        }
        const float l = oklab.pixels[i * 3 + 0]; // OKLab lightness = perceptual luminance
        const float ws = gauss(l, 0.25F);
        const float wm = gauss(l, mid_c);
        const float wh = gauss(l, 0.75F);
        float a = oklab.pixels[i * 3 + 1] + ws * a_sh + wm * a_mid + wh * a_hi + a_g;
        float b = oklab.pixels[i * 3 + 2] + ws * b_sh + wm * b_mid + wh * b_hi + b_g;
        // Split Toning (manual cross): shadow/highlight OKLab casts modulated by exposure.
        a += kCrossover * cross * (ws * gs_a * shadow_exposure_gain + wh * gh_a * highlight_exposure_gain);
        b += kCrossover * cross * (ws * gs_b * shadow_exposure_gain + wh * gh_b * highlight_exposure_gain);
        oklab.pixels[i * 3 + 0] = std::clamp(l + ws * lum_sh + wm * lum_mid + wh * lum_hi + lum_g, 0.0F, 1.0F);
        oklab.pixels[i * 3 + 1] = a;
        oklab.pixels[i * 3 + 2] = b;
    });
    rendered = oklab_to_rgb(oklab);
}

void apply_stock_tonal_cast(Image& rendered, const ColorGradeParams& params, const LuminanceImage* exposure_proxy) {
    const float xover = std::clamp(params.crossover_strength, 0.0F, 2.0F);
    const float cs_a = params.cross_shadow_a, cs_b = params.cross_shadow_b;
    const float ch_a = params.cross_highlight_a, ch_b = params.cross_highlight_b;
    if (xover <= 0.0F || (cs_a == 0.0F && cs_b == 0.0F && ch_a == 0.0F && ch_b == 0.0F)) return;
    if (params.exposure_referenced && (exposure_proxy == nullptr || exposure_proxy->empty()))
        throw std::invalid_argument("Exposure-referenced tonal cast requires an exposure proxy");
    std::optional<EmulationExposureV2> exposure;
    if (params.exposure_referenced)
        exposure.emplace(*exposure_proxy, rendered.width, rendered.height, params.material_exposure_ev);
    constexpr float kCrossover = 0.115F;        // same scale as Split Toning
    constexpr float kSigma = 0.16F * 0.7F;      // grading zones at Blending 0
    constexpr float kInvTwoSigmaSq = 1.0F / (2.0F * kSigma * kSigma);
    const auto gauss = [](float lightness, float center) {
        const float d = lightness - center;
        return std::exp(-d * d * kInvTwoSigmaSq);
    };
    const float key = std::clamp(params.scene_exposure_key, -1.0F, 1.0F);
    Image oklab = rgb_to_oklab(rendered);
    parallel_for_index(static_cast<std::ptrdiff_t>(oklab.pixel_count()), [&](const std::ptrdiff_t index) {
        const auto i = static_cast<std::size_t>(index);
        float k = key;
        if (exposure.has_value())
            k = std::clamp(exposure->at(static_cast<int>(i % rendered.width), static_cast<int>(i / rendered.width)), -1.0F, 1.0F);
        const float sh_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, -k);
        const float hi_gain = 1.0F + params.cross_exposure_sensitivity * std::max(0.0F, k);
        const float l = oklab.pixels[i * 3 + 0];
        const float ws = gauss(l, 0.25F) * sh_gain, wh = gauss(l, 0.75F) * hi_gain;
        oklab.pixels[i * 3 + 1] += kCrossover * xover * (ws * cs_a + wh * ch_a);
        oklab.pixels[i * 3 + 2] += kCrossover * xover * (ws * cs_b + wh * ch_b);
    });
    rendered = oklab_to_rgb(oklab);
}

EngineSession::EngineSession(std::filesystem::path project_root)
    : project_root_(std::filesystem::absolute(std::move(project_root))),
      raw_dir_(project_root_ / "raw_files"),
      stocks_dir_(project_root_ / "profiles" / "stocks"),
      print_stocks_dir_(project_root_ / "profiles" / "print_stocks"),
      paper_finishes_dir_(project_root_ / "profiles" / "paper_finishes") {
    if (!std::filesystem::is_directory(project_root_)) {
        throw make_native_exception(
            "PROJECT_ROOT_NOT_FOUND",
            "The DFEE project root could not be found.",
            "Expected project root directory does not exist: " + project_root_.string());
    }
    // Resolve the render thread count once (env DFEE_NATIVE_THREADS; default = all cores).
    set_thread_count(configured_thread_count());
}

const std::filesystem::path& EngineSession::project_root() const noexcept {
    return project_root_;
}

NativeProfilesResponse EngineSession::list_profiles() const {
    NativeProfilesResponse response;
    response.engine = build_engine_metadata();

    {
        ScopedStageTimer total(response.engine, "list_profiles_total");
        {
            ScopedStageTimer stage(response.engine, "list_stock_profiles");
            for (const auto& stock : list_film_stock_profiles(stocks_dir_)) {
                response.stocks.push_back({
                    .stock_id = stock.stock_id,
                    .stock_name = stock.stock_name,
                    .stock_type = to_string(stock.stock_type),
                    .path = stock.path,
                    .design_illuminant_k = [&stock]() {
                        const auto it = stock.numeric_values.find("adaptation.design_illuminant_k");
                        return it == stock.numeric_values.end() ? 5500.0F : static_cast<float>(it->second);
                    }(),
                    .green_light_rejection = [&stock]() {
                        const auto it = stock.numeric_values.find("adaptation.green_light_rejection");
                        return it == stock.numeric_values.end() ? 0.0F : static_cast<float>(it->second);
                    }(),
                });
            }
        }

        {
            ScopedStageTimer stage(response.engine, "list_print_stock_profiles");
            for (const auto& print_stock : list_print_stock_profiles(print_stocks_dir_)) {
                response.print_stocks.push_back({
                    .print_stock_id = print_stock.print_stock_id,
                    .print_stock_name = print_stock.print_stock_name,
                    .path = print_stock.path,
                    .pipeline = [&] {
                        const auto it = print_stock.string_values.find("print_pipeline");
                        return it == print_stock.string_values.end() ? std::string{} : it->second;
                    }(),
                    .default_timing = [&] {
                        std::array<float, 4> timing{};
                        const char* keys[4] = {"default_timing.density", "default_timing.c", "default_timing.m", "default_timing.y"};
                        for (std::size_t i = 0; i < 4; ++i) {
                            const auto it = print_stock.numeric_values.find(keys[i]);
                            if (it != print_stock.numeric_values.end()) timing[i] = static_cast<float>(it->second);
                        }
                        return timing;
                    }(),
                });
            }
        }
    }
    finalize_engine_metadata(response.engine);
    return response;
}

NativeSelectResponse EngineSession::select_file(const NativeSelectRequest& request) {
    NativeSelectResponse result;
    result.filename = request.filename;
    result.engine = build_engine_metadata();

    {
        ScopedStageTimer total(result.engine, "select_file_total");
        // A cancel requested for an earlier open must not stop this one.
        open_cancel_.reset();
        const auto cancelled = [&] {
            if (!open_cancel_.cancelled()) return false;
            result.status = "cancelled";
            result.message = "Opening the photo was cancelled.";
            finalize_engine_metadata(result.engine);
            return true;
        };
        const std::filesystem::path raw_path = raw_dir_ / request.filename;
        {
            ScopedStageTimer stage(result.engine, "select_validate_request");
            if (request.filename.empty()) {
                result.status = "error";
                result.message = "No RAW filename was provided.";
                result.error = {
                    .code = "RAW_FILENAME_MISSING",
                    .user_message = "Select a RAW file before continuing.",
                    .detail = "select_file received an empty filename.",
                };
                finalize_engine_metadata(result.engine);
                return result;
            }
        }
        {
            ScopedStageTimer stage(result.engine, "select_locate_raw_file");
            if (!std::filesystem::is_regular_file(raw_path)) {
                result.status = "not_found";
                result.message = "RAW file was not found under raw_files.";
                result.error = {
                    .code = "RAW_FILE_NOT_FOUND",
                    .user_message = "The requested RAW file was not found.",
                    .detail = "Expected RAW file at: " + raw_path.string(),
                };
                finalize_engine_metadata(result.engine);
                return result;
            }
        }
        {
            ScopedStageTimer stage(result.engine, "select_cache_session_state");
            const bool research = optimization_enabled("DFEE_RESEARCH_RECENT_PHOTO_CACHE") &&
                !parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB");
            std::error_code ec;
            const auto incoming_time = std::filesystem::last_write_time(raw_path, ec);
            const bool incoming_time_ok = !ec;
            const auto incoming_size = incoming_time_ok ? std::filesystem::file_size(raw_path, ec) : 0;
            const auto incoming_identity = research ? research_file_identity(raw_path) : std::nullopt;
            const auto incoming_developer = research ? developer_identity_for(raw_path) : std::nullopt;
            const bool active_changed = research && selected_filename_ == request.filename &&
                (!research_selected_modified_ || !research_selected_identity_ || !incoming_identity ||
                 !research_selected_developer_identity_ || !incoming_developer ||
                 *research_selected_developer_identity_ != *incoming_developer ||
                 *research_selected_identity_ != *incoming_identity || !incoming_time_ok || ec ||
                 *research_selected_modified_ != incoming_time || research_selected_size_ != incoming_size ||
                 research_selected_color_space_ != request.color_space);
            if (selected_filename_ != request.filename || active_changed) {
                std::optional<ResearchRecentPhoto> incoming;
                if (research && incoming_time_ok && !ec && incoming_identity && incoming_developer && research_recent_photo_ &&
                    research_recent_photo_->filename == request.filename &&
                    research_recent_photo_->file_identity == *incoming_identity &&
                    research_recent_photo_->developer_identity == *incoming_developer &&
                    research_recent_photo_->modified == incoming_time &&
                    research_recent_photo_->size == incoming_size &&
                    research_recent_photo_->color_space == request.color_space) {
                    incoming = std::move(research_recent_photo_);
                }
                research_recent_photo_.reset();
                if (!incoming && research && incoming_time_ok && !ec && incoming_identity && incoming_developer &&
                    prefetched_photo_ && prefetched_photo_->filename == request.filename) {
                    if (prefetched_photo_->file_identity == *incoming_identity &&
                        prefetched_photo_->developer_identity == *incoming_developer &&
                        prefetched_photo_->modified == incoming_time &&
                        prefetched_photo_->size == incoming_size &&
                        prefetched_photo_->color_space == request.color_space) {
                        incoming = std::move(prefetched_photo_);
                        result.from_prefetch = true;
                    }
                    prefetched_photo_.reset();   // used, or stale: never kept for this file
                }
                if (research && research_selected_modified_ && research_selected_identity_ &&
                    research_selected_developer_identity_ && draft_decode_cache_ && preview_cache_ &&
                    preview_analysis_cache_ && !selected_filename_.empty()) {
                    const auto previous_path = raw_dir_ / selected_filename_;
                    std::error_code old_ec;
                    const auto old_time = std::filesystem::last_write_time(previous_path, old_ec);
                    const auto old_size = !old_ec ? std::filesystem::file_size(previous_path, old_ec) : 0;
                    const auto old_identity = research_file_identity(previous_path);
                    const auto old_developer = is_tiff_filename(previous_path.string()) == is_tiff_filename(raw_path.string())
                        ? incoming_developer : developer_identity_for(previous_path);
                    const auto bytes = decoded_raw_bytes(draft_decode_cache_->decoded) +
                        image_bytes(preview_cache_->rgb_linear) + luminance_bytes(preview_cache_->luminance) +
                        zone_masks_bytes(preview_analysis_cache_->zone_masks) +
                        spatial_masks_bytes(preview_analysis_cache_->spatial_masks) +
                        (raw_preview_jpeg_cache_ ? raw_preview_jpeg_cache_->jpeg_bytes.size() : 0);
                    // Research-only: a single previous draft with a strict per-entry limit.
                    if (!old_ec && old_identity && old_developer && *old_identity == *research_selected_identity_ &&
                        *old_developer == *research_selected_developer_identity_ &&
                        old_time == *research_selected_modified_ && old_size == research_selected_size_ &&
                        bytes <= 256ULL * 1024 * 1024) {
                        research_recent_photo_ = ResearchRecentPhoto{selected_filename_, old_time, old_size,
                            *old_identity, *old_developer, research_selected_color_space_,
                            std::move(draft_decode_cache_), std::move(preview_cache_),
                            std::move(raw_preview_jpeg_cache_), std::move(preview_analysis_cache_)};
                    }
                }
                clear_decode_caches();
                if (incoming) {
                    draft_decode_cache_ = std::move(incoming->draft);
                    preview_cache_ = std::move(incoming->preview);
                    raw_preview_jpeg_cache_ = std::move(incoming->raw_preview);
                    preview_analysis_cache_ = std::move(incoming->analysis);
                }
                research_selected_modified_ = research && incoming_time_ok && !ec
                    ? std::optional(incoming_time) : std::nullopt;
                research_selected_size_ = incoming_size;
                research_selected_identity_ = incoming_identity;
                research_selected_developer_identity_ = incoming_developer;
                research_selected_color_space_ = request.color_space;
            }
            if (!research) {
                research_recent_photo_.reset();
                prefetched_photo_.reset();
            }
            selected_filename_ = request.filename;
        }
        {
            ScopedStageTimer stage(result.engine, "select_decode_draft");
            if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != request.filename) {
                const auto file_response = decode_raw_image_from_file({
                    .filename = raw_path.string(),
                    .draft_mode = true,
                    .color_space = request.color_space,
                    .raw_profiles_dir = (project_root_ / "profiles" / "raw").string(),
                    .cancel = &open_cancel_,
                });
                if (!file_response.ok) {
                    result.status = file_response.status;
                    result.message = file_response.error.user_message;
                    result.error = file_response.error;
                    finalize_engine_metadata(result.engine);
                    return result;
                }
                draft_decode_cache_ = CachedDecode{
                    .filename = request.filename,
                    .draft_mode = true,
                    .decoded = file_response.decoded,
                };
                refresh_preview_cache_from_draft();
            }
        }
        // A completed draft decode stays cached (it is valid); only later stages stop.
        if (cancelled()) return result;
        {
            ScopedStageTimer stage(result.engine, "select_prepare_raw_preview");
            if (!raw_preview_jpeg_cache_.has_value() ||
                raw_preview_jpeg_cache_->filename != request.filename ||
                raw_preview_jpeg_cache_->max_edge != 1024) {
                const auto encoded = encode_raw_preview(request.filename, 1024);
                if (!encoded.ok) {
                    result.status = encoded.status;
                    result.message = encoded.error.user_message;
                    result.error = encoded.error;
                    finalize_engine_metadata(result.engine);
                    return result;
                }
                raw_preview_jpeg_cache_ = CachedRawPreviewJpeg{
                    .filename = request.filename,
                    .max_edge = 1024,
                    .jpeg_bytes = encoded.jpeg_bytes,
                };
            }
        }
        if (cancelled()) return result;
        {
            ScopedStageTimer stage(result.engine, "select_analyze_preview");
            SolverInput solver_input;
            ZoneMasks zone_masks;
            SpatialMasks spatial_masks;
            populate_preview_analysis_cache(request.filename, solver_input, zone_masks, spatial_masks);
            result.metadata = draft_decode_cache_->decoded.metadata;
            result.diagnostics = build_select_diagnostics(solver_input);
        }
        {
            ScopedStageTimer stage(result.engine, "select_enforce_cache_budget");
            enforce_session_cache_budget();
        }
    }

    result.ok = true;
    result.status = "loaded";
    result.message = "Native session warmed draft decode, preview cache, and diagnostics for the selected RAW file.";
    finalize_engine_metadata(result.engine);
    return result;
}

NativeRawMetadataResponse EngineSession::read_raw_metadata(const NativeRawMetadataRequest& request) const {
    NativeRawMetadataResponse response;
    response.filename = request.filename;
    response.engine = build_engine_metadata();

    {
        ScopedStageTimer total(response.engine, "read_raw_metadata_total");
        {
            ScopedStageTimer stage(response.engine, "read_raw_metadata_file");
            const auto file_response = read_raw_metadata_from_file({
                .filename = (raw_dir_ / request.filename).string(),
            });
            response.ok = file_response.ok;
            response.status = file_response.status;
            response.metadata = file_response.metadata;
            response.error = file_response.error;
        }
    }

    finalize_engine_metadata(response.engine);
    return response;
}

NativeRawDecodeResponse EngineSession::decode_raw(const NativeRawDecodeRequest& request) {
    return decode_raw_impl(request, false);
}

NativeRawDecodeResponse EngineSession::decode_raw_impl(const NativeRawDecodeRequest& request, bool defer_budget) {
    NativeRawDecodeResponse response;
    response.filename = resolve_filename(request.filename);
    response.engine = build_engine_metadata();

    {
        ScopedStageTimer total(response.engine, request.draft_mode ? "decode_raw_draft_total" : "decode_raw_full_total");
        {
            ScopedStageTimer stage(response.engine, "decode_raw_resolve_session");
            if (response.filename.empty()) {
                response.status = "error";
                response.error = {
                    .code = "RAW_FILENAME_MISSING",
                    .user_message = "Select a RAW file before continuing.",
                    .detail = "decode_raw received an empty filename and no session file is currently selected.",
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
        }
        {
            ScopedStageTimer stage(response.engine, "decode_raw_cache_lookup");
            const auto& cache = request.draft_mode ? draft_decode_cache_ : full_decode_cache_;
            if (cache.has_value() && cache->filename == response.filename) {
                if (request.draft_mode && (!preview_cache_ || preview_cache_->filename != response.filename)) {
                    refresh_preview_cache_from_draft();
                }
                response.ok = true;
                response.status = "cached";
                response.summary = cache->decoded.summary;
                response.metadata = cache->decoded.metadata;
                if (!defer_budget) enforce_session_cache_budget();
                finalize_engine_metadata(response.engine);
                return response;
            }
        }
        {
            ScopedStageTimer stage(response.engine, "decode_raw_file");
            const auto file_response = decode_raw_image_from_file({
                .filename = (raw_dir_ / response.filename).string(),
                .draft_mode = request.draft_mode,
                .color_space = request.color_space,
                .raw_developer = request.raw_developer,
                .raw_profiles_dir = request.raw_profiles_dir.empty()
                    ? (project_root_ / "profiles" / "raw").string()
                    : request.raw_profiles_dir,
            });
            response.ok = file_response.ok;
            response.status = file_response.status;
            response.summary = file_response.decoded.summary;
            response.metadata = file_response.decoded.metadata;
            response.error = file_response.error;
            if (file_response.ok) {
                CachedDecode cache_entry{
                    .filename = response.filename,
                    .draft_mode = request.draft_mode,
                    .decoded = file_response.decoded,
                };
                if (request.draft_mode) {
                    draft_decode_cache_ = std::move(cache_entry);
                    raw_preview_jpeg_cache_.reset();
                } else {
                    full_decode_cache_ = std::move(cache_entry);
                }
                if (!defer_budget) enforce_session_cache_budget();
            }
        }
        {
            ScopedStageTimer stage(response.engine, "decode_raw_refresh_preview_cache");
            if (response.ok && request.draft_mode) {
                refresh_preview_cache_from_draft();
            }
        }
    }

    finalize_engine_metadata(response.engine);
    return response;
}

NativeRawPreviewResponse EngineSession::raw_preview(const NativeRawPreviewRequest& request) {
    NativeRawPreviewResponse response;
    response.filename = resolve_filename(request.filename);
    response.engine = build_engine_metadata();

    {
        ScopedStageTimer total(response.engine, "raw_preview_total");
        {
            ScopedStageTimer stage(response.engine, "raw_preview_resolve_session");
            if (response.filename.empty()) {
                response.status = "error";
                response.error = {
                    .code = "RAW_FILENAME_MISSING",
                    .user_message = "Select a RAW file before continuing.",
                    .detail = "raw_preview received an empty filename and no session file is currently selected.",
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
        }
        {
            ScopedStageTimer stage(response.engine, "raw_preview_cache_lookup");
            if (raw_preview_jpeg_cache_.has_value() &&
                raw_preview_jpeg_cache_->filename == response.filename &&
                raw_preview_jpeg_cache_->max_edge == request.max_edge) {
                response.ok = true;
                response.status = "cached";
                response.jpeg_bytes = raw_preview_jpeg_cache_->jpeg_bytes;
                finalize_engine_metadata(response.engine);
                return response;
            }
        }
        {
            ScopedStageTimer stage(response.engine, "raw_preview_build");
            const auto encoded = encode_raw_preview(response.filename, request.max_edge);
            response.ok = encoded.ok;
            response.status = encoded.status;
            response.content_type = encoded.content_type;
            response.jpeg_bytes = encoded.jpeg_bytes;
            response.error = encoded.error;
            if (encoded.ok) {
                raw_preview_jpeg_cache_ = CachedRawPreviewJpeg{
                    .filename = response.filename,
                    .max_edge = request.max_edge,
                    .jpeg_bytes = response.jpeg_bytes,
                };
                enforce_session_cache_budget();
            }
        }
    }

    finalize_engine_metadata(response.engine);
    return response;
}

NativeGrainResolutionResponse EngineSession::resolve_auto_grain(const NativePreviewRenderRequest& request) {
    const auto cleanup = [this](EngineSession*) { enforce_session_cache_budget(); };
    const std::unique_ptr<EngineSession, decltype(cleanup)> budget_guard(this, cleanup);
    NativeGrainResolutionResponse response;
    response.engine = build_engine_metadata();
    response.filename = request.filename.empty() ? selected_filename_ : resolve_filename(request.filename);
    response.stock = request.stock;
    if (const auto error = validate_scene_analysis_version(request.scene_analysis_version)) {
        response.status = "error";
        response.error = *error;
        finalize_engine_metadata(response.engine);
        return response;
    }

    ScopedStageTimer total(response.engine, "resolve_auto_grain_total");
    if (response.filename.empty()) {
        response.status = "error";
        response.error = {
            .code = "RAW_FILENAME_MISSING",
            .user_message = "Select a RAW file before resolving grain.",
            .detail = "resolve_auto_grain received an empty filename and no session file is currently selected.",
        };
        finalize_engine_metadata(response.engine);
        return response;
    }
    if (request.stock.empty() || request.stock == "none") {
        response.status = "error";
        response.error = {
            .code = "FILM_STOCK_REQUIRED",
            .user_message = "Choose a film stock before resolving Auto grain.",
            .detail = "Auto grain defaults are defined by the selected camera film profile.",
        };
        finalize_engine_metadata(response.engine);
        return response;
    }
    if (const auto version_error = validate_effect_pipeline_version_impl(request.effect_pipeline_version)) {
        response.status = "error";
        response.error = *version_error;
        finalize_engine_metadata(response.engine);
        return response;
    }

    {
        ScopedStageTimer stage(response.engine, "resolve_auto_grain_ensure_preview_cache");
        if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != response.filename ||
            !preview_cache_.has_value() || preview_cache_->filename != response.filename) {
            const auto decode = decode_raw_impl({
                .filename = response.filename,
                .draft_mode = true,
            }, true);
            if (!decode.ok) {
                response.status = decode.status;
                response.error = decode.error;
                finalize_engine_metadata(response.engine);
                return response;
            }
        }
    }

    FilmStockProfile stock_profile;
    try {
        ScopedStageTimer stage(response.engine, "resolve_auto_grain_load_profile");
        stock_profile = film_profile(request.stock);
    } catch (const std::exception& ex) {
        response.status = "error";
        response.error = {
            .code = "PROFILE_LOAD_FAILED",
            .user_message = "The selected film profile could not be loaded.",
            .detail = ex.what(),
        };
        finalize_engine_metadata(response.engine);
        return response;
    }

    SolverInput solver_input;
    ZoneMasks zone_masks;
    SpatialMasks spatial_masks;
    {
        ScopedStageTimer stage(response.engine, "resolve_auto_grain_analyze");
        populate_preview_analysis_cache(response.filename, solver_input, zone_masks, spatial_masks);
    }

    {
        ScopedStageTimer stage(response.engine, "resolve_auto_grain_solve_plan");
        SolverControls controls = build_solver_controls(request);
        controls.grain_amount = "Auto";
        controls.grain_strength = -1.0F;
        controls.grain_size = -1.0F;
        controls.grain_roughness = -1.0F;
        controls.grain_amount_rel = -1.0F;
        controls.grain_size_rel = -1.0F;
        controls.grain_character = -1.0F;
        const RenderPlan plan = RenderPlanSolver().solve(solver_input, stock_profile, controls, nullptr);
        response.grain_strength = plan.material_effects.grain_custom_strength;
        response.grain_size = plan.material_effects.grain_custom_size;
        response.grain_roughness = plan.material_effects.grain_custom_roughness;
    }

    response.ok = true;
    response.status = "resolved";
    finalize_engine_metadata(response.engine);
    return response;
}

namespace {

// Canonical serialisation of a spot list: every field, numbers at 6 decimals.
std::string spots_key(const std::vector<Spot>& spots) {
    std::string key;
    char numbers[160];
    for (const Spot& s : spots) {
        std::snprintf(numbers, sizeof(numbers), "|%.6f|%.6f|%.6f|%d|%.6f|%.6f|%.6f|%.6f;", s.x, s.y, s.radius,
                      static_cast<int>(s.mode), s.source_dx, s.source_dy, s.feather, s.opacity);
        key += s.id;
        key += '|';
        key += s.origin;
        key += numbers;
        for (const Point2& p : s.path) {
            std::snprintf(numbers, sizeof(numbers), "%.6f,%.6f/", p.x, p.y);
            key += numbers;
        }
    }
    return key;
}

// FNV-1a over a sparse 32 x 32 grid of samples: tells sources of one size apart
// (another photo, or the same photo re-developed) without hashing every pixel.
std::uint64_t source_fingerprint(const Image& img) {
    std::uint64_t h = 1469598103934665603ULL;
    const auto mix = [&h](const std::uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            h ^= (v >> (8 * i)) & 0xFFU;
            h *= 1099511628211ULL;
        }
    };
    mix(static_cast<std::uint32_t>(img.width));
    mix(static_cast<std::uint32_t>(img.height));
    if (img.empty()) return h;
    for (int gy = 0; gy < 32; ++gy) {
        const int y = std::min(img.height - 1, (2 * gy + 1) * img.height / 64);
        for (int gx = 0; gx < 32; ++gx) {
            const int x = std::min(img.width - 1, (2 * gx + 1) * img.width / 64);
            for (int c = 0; c < img.channels; ++c) {
                std::uint32_t bits = 0;
                const float v = img.at(x, y, c);
                std::memcpy(&bits, &v, sizeof(bits));
                mix(bits);
            }
        }
    }
    return h;
}

// Ring pixels at or above this are treated as clipped by the dust estimate.
float spot_clip_level(const Image& img) {
    if (img.pixels.empty()) return 1.0F;
    return 0.98F * *std::max_element(img.pixels.begin(), img.pixels.end());
}

// Visualize Spots: local contrast of luma, normalised by its own local strength,
// shown as neutral grey so dust and specks stand out on any subject.
Image spot_visualization(const Image& src, const float threshold) {
    Image out(src.width, src.height, 3);
    if (src.empty()) return out;
    const cv::Mat view(src.height, src.width, CV_32FC3, const_cast<float*>(src.pixels.data()));
    cv::Mat luma;
    cv::transform(view, luma, cv::Matx13f(0.2126F, 0.7152F, 0.0722F));
    const double sigma = std::max(1.0, 0.01 * std::max(src.width, src.height));
    cv::Mat low;
    cv::GaussianBlur(luma, low, cv::Size(0, 0), sigma, sigma, cv::BORDER_REPLICATE);
    const cv::Mat hp = luma - low;
    cv::Mat strength;
    cv::GaussianBlur(cv::abs(hp), strength, cv::Size(0, 0), sigma, sigma, cv::BORDER_REPLICATE);
    const float gain = 0.5F + 4.0F * std::clamp(threshold, 0.0F, 1.0F);
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            const float v = 0.5F + 0.5F * std::tanh(hp.at<float>(y, x) / (strength.at<float>(y, x) + 1.0e-4F) * gain);
            const float lin = v <= 0.04045F ? v / 12.92F : std::pow((v + 0.055F) / 1.055F, 2.4F);
            for (int c = 0; c < 3; ++c) out.at(x, y, c) = lin;
        }
    }
    return out;
}

}  // namespace

const EngineSession::HealedSource& EngineSession::healed_source(const Image& source, const std::vector<Spot>& spots) {
    const std::string key = std::to_string(source.width) + 'x' + std::to_string(source.height) + '#' +
                            std::to_string(source_fingerprint(source)) + '#' + spots_key(spots);
    for (auto it = healed_source_cache_.begin(); it != healed_source_cache_.end(); ++it) {
        if (it->key != key) continue;
        healed_source_cache_.splice(healed_source_cache_.begin(), healed_source_cache_, it);
        return healed_source_cache_.front();
    }
    HealedSource healed{key, source, {}};
    healed.modes = apply_spots(healed.image, spots, spot_clip_level(source)).modes;
    healed_source_cache_.push_front(std::move(healed));
    while (healed_source_cache_.size() > 3) healed_source_cache_.pop_back();
    return healed_source_cache_.front();
}

EngineSession::PipelineSource EngineSession::with_spots(const NativePreviewRenderRequest& request, const PipelineSource& source) {
    if (request.spots.empty() || source.rgb_linear == nullptr) return source;
    PipelineSource out = source;
    out.rgb_linear = &healed_source(*source.rgb_linear, request.spots).image;
    return out;
}

NativeSpotSourceResponse EngineSession::suggest_spot_source(const NativeSpotSourceRequest& request) {
    NativeSpotSourceResponse response;
    const std::string filename = resolve_filename(request.filename);
    try {
        if (filename.empty()) {
            response.error = {
                .code = "RAW_FILENAME_MISSING",
                .user_message = "Select a photo before removing spots.",
                .detail = "suggest_spot_source received an empty filename and no session file is currently selected.",
            };
            return response;
        }
        if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != filename ||
            !preview_cache_.has_value() || preview_cache_->filename != filename) {
            const auto decode = decode_raw_impl({.filename = filename, .draft_mode = true}, true);
            if (!decode.ok) {
                response.error = decode.error;
                return response;
            }
        }
        const Image& source = preview_cache_->rgb_linear;
        SpotPx px = spot_to_pixels(request.spot, source.width, source.height);
        const float long_edge = static_cast<float>(std::max(1, std::max(source.width, source.height)));
        // The click's circle is where to look; the spot itself fits the speck found there.
        if (const SpeckFit fit = request.snap && px.path.empty() ? find_speck(source, px) : SpeckFit{}; fit.found) {
            px.cx = fit.cx;
            px.cy = fit.cy;
            px.r = fit.r;
            response.speck_found = true;
        }
        response.x = (px.cx + 0.5F) / static_cast<float>(source.width);
        response.y = (px.cy + 0.5F) / static_cast<float>(source.height);
        response.radius = px.r / long_edge;
        std::vector<Point2> tried;
        for (const Point2& t : request.tried) tried.push_back({t.x * long_edge, t.y * long_edge});
        const Point2 offset = find_spot_source(source, px, tried);
        response.source_dx = offset.x / long_edge;
        response.source_dy = offset.y / long_edge;
        response.ok = true;
    } catch (const std::exception& ex) {
        response.error = {
            .code = "SPOT_SOURCE_FAILED",
            .user_message = "A source for this spot could not be chosen.",
            .detail = ex.what(),
        };
    }
    enforce_session_cache_budget();
    return response;
}

NativeFindDustResponse EngineSession::find_dust(const NativeFindDustRequest& request) {
    NativeFindDustResponse response;
    const std::string filename = resolve_filename(request.filename);
    try {
        if (filename.empty()) {
            response.error = {
                .code = "RAW_FILENAME_MISSING",
                .user_message = "Select a photo before finding dust.",
                .detail = "find_dust received an empty filename and no session file is currently selected.",
            };
            return response;
        }
        if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != filename ||
            !preview_cache_.has_value() || preview_cache_->filename != filename) {
            const auto decode = decode_raw_impl({.filename = filename, .draft_mode = true}, true);
            if (!decode.ok) {
                response.error = decode.error;
                return response;
            }
        }
        // The draft decode (half the RAW's size) keeps small specks several pixels wide;
        // the 1024 px preview would shrink them to a pixel or two.
        const Image& source = draft_decode_cache_->decoded.rgb_linear;
        const float long_edge = static_cast<float>(std::max(1, std::max(source.width, source.height)));
        std::vector<SpotPx> covered;
        for (const Spot& s : request.existing) covered.push_back(spot_to_pixels(s, source.width, source.height));
        for (const SpeckFit& fit : dfee::find_dust(source, request.sensitivity)) {
            // Dust whose centre an existing spot already covers is left alone.
            if (std::any_of(covered.begin(), covered.end(), [&](const SpotPx& c) {
                    return spot_shape_distance(c, fit.cx, fit.cy) < c.r;
                })) continue;
            const SpotPx px{fit.cx, fit.cy, fit.r, 0.5F, {}};
            Spot spot;
            spot.origin = "detected";
            spot.x = (fit.cx + 0.5F) / static_cast<float>(source.width);
            spot.y = (fit.cy + 0.5F) / static_cast<float>(source.height);
            spot.radius = fit.r / long_edge;
            const Point2 offset = find_spot_source(source, px);
            spot.source_dx = offset.x / long_edge;
            spot.source_dy = offset.y / long_edge;
            response.spots.push_back(std::move(spot));
        }
        response.ok = true;
    } catch (const std::exception& ex) {
        response.error = {
            .code = "FIND_DUST_FAILED",
            .user_message = "Dust could not be searched for on this photo.",
            .detail = ex.what(),
        };
    }
    enforce_session_cache_budget();
    return response;
}

Image EngineSession::run_neutral_pipeline(
    const NativePreviewRenderRequest& request,
    const PipelineSource& source_in,
    const PipelineOptions& options,
    NativeEngineMetadata& engine) {
    // Spots heal the scene-linear source before anything else sees it.
    const PipelineSource source = with_spots(request, source_in);
    const std::string& p = options.stage_prefix;
    RenderPlan render_plan;
    {
        ScopedStageTimer stage(engine, p + "_neutral_scene_placement");
        render_plan = RenderPlanSolver().solve_neutral(*source.solver_input, build_solver_controls(request));
    }
    FilmRenderer renderer;
    Image rendered;
    {
        ScopedStageTimer stage(engine, p + "_neutral_pre_film");
        rendered = apply_pre_film_preview_sliders(*source.rgb_linear, request, render_plan);
        if (spill_on_negative(request)) {
            ScopedStageTimer spill(engine, p + "_film_stage_spill");
            rendered = apply_film_spill(std::move(rendered), film_spill_params(request.bloom));
        }
        rendered = renderer.apply_pre_film_normalization(rendered, *source.zone_masks, render_plan.pre_film_normalization);
        // RAW baseline develop: give flat scene-linear RAW a camera-standard
        // tone so a no-stock preview looks like a developed photo, not linear.
        if (!source.rendered_input && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
            rendered = apply_raw_baseline_develop(rendered);
        }
    }
    {
        ScopedStageTimer stage(engine, p + "_neutral_post");
        rendered = apply_post_film_light_panel(rendered, request);
        rendered = apply_post_film_color(rendered, request);
        rendered = apply_curves(rendered, request.curves);
        rendered = apply_hsl(rendered, request);
        apply_color_grading(rendered, make_color_grade_params(request, render_plan.film_response));
        rendered = renderer.apply_clarity(rendered, request.clarity);
        rendered = renderer.apply_texture(rendered, request.texture);
        rendered = renderer.apply_dehaze(rendered, request.dehaze);
        if (!is_negative_scan_pipeline_impl(request.effect_pipeline_version)) {   // v5: film spill instead
            rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                ? apply_post_bloom_filmic(rendered, request.bloom)
                : apply_post_bloom(rendered, request.bloom);
        }
        if (options.apply_geometry) {
            rendered = apply_geometry(rendered, make_geometry_params(request));
        }
    }
    return rendered;
}

std::optional<Image> EngineSession::run_film_pipeline(
    const NativePreviewRenderRequest& request,
    const std::string& filename,
    const PipelineSource& source_in,
    const PipelineOptions& options,
    NativeEngineMetadata& engine,
    NativeError& error) {
    // Spots heal the scene-linear source before anything else sees it.
    const PipelineSource source = with_spots(request, source_in);
    const std::string& p = options.stage_prefix;
    FilmStockProfile stock_profile;
    std::optional<PrintStockProfile> print_stock_profile;
    std::optional<PrintStockProfile> paper_stock_profile;
    {
        ScopedStageTimer stage(engine, p + "_load_profiles");
        try {
            stock_profile = film_profile(request.stock);
            if (request.print_stock != "none") {
                print_stock_profile = print_profile(request.print_stock);
            }
            if (request.paper_finish != "none") {
                paper_stock_profile = paper_profile(request.paper_finish);
            }
        } catch (const std::exception& ex) {
            error = {
                .code = "PROFILE_LOAD_FAILED",
                .user_message = "The selected film or print profile could not be loaded.",
                .detail = ex.what(),
            };
            return std::nullopt;
        }
    }

    RenderPlan render_plan;
    {
        ScopedStageTimer stage(engine, p + "_solve_plan");
        SolverControls controls;
        controls.adaptation_strength = request.adaptation;
        if (request.exposure_placement == "auto_balanced") {
            controls.exposure_intent = "Auto";
        } else if (request.exposure_placement == "as_shot") {
            controls.exposure_intent = "Preserve";
        } else {
            throw std::invalid_argument("Unsupported exposure_placement: " + request.exposure_placement);
        }
        controls.grain_amount = request.grain;
        controls.grain_strength = request.grain_strength;
        controls.grain_size = request.grain_size;
        controls.grain_roughness = request.grain_roughness;
        controls.grain_amount_rel = request.grain_amount_rel;
        controls.grain_size_rel = request.grain_size_rel;
        controls.grain_character = request.grain_character;
        controls.grain_correlated = request.grain_correlated;
        controls.grain_model = request.grain_model;
        controls.halation_amount = request.halation;
        controls.sharpness = request.sharpness;
        controls.sharpness_mask = request.sharpness_mask;
        controls.film_color = request.film_color;
        controls.highlight_color_hold = request.highlight_color_hold;
        controls.shadow_color_retention = request.shadow_color_retention;
        controls.palette_range = request.palette_range;
        controls.emulsion_color_density = request.emulsion_color_density;
        controls.film_color_density = request.film_color_density;
        controls.film_color_compression = request.film_color_compression;
        controls.highlight_rolloff = request.highlight_rolloff;
        controls.film_contrast = request.film_contrast;
        controls.crossover = request.crossover;
        controls.develop_push = request.develop_push;
        controls.light_character = request.light_character;
        controls.white_balance_temp = request.temp;
        controls.white_balance_tint = request.tint;
        controls.scan_auto = request.scan_auto;
        controls.scan_punch = request.scan_punch;
        controls.scan_highlights = request.scan_highlights;
        controls.scan_shadows = request.scan_shadows;
        controls.scan_fade = request.scan_fade;
        controls.scan_fade_color = request.scan_fade_color;
        controls.scan_color = request.scan_color;
        controls.scan_palette = request.scan_palette;
        controls.scan_balance_warmth = request.scan_balance_warmth;
        controls.scan_balance_tint = request.scan_balance_tint;
        controls.scan_black = request.scan_black;
        controls.scan_white = request.scan_white;
        controls.profile_strength = request.profile_strength;
        controls.adaptive = request.adaptive;
        controls.subtractive_pipeline = is_subtractive_effect_pipeline_impl(request.effect_pipeline_version);
        controls.characteristic_pipeline = is_characteristic_curve_pipeline_impl(request.effect_pipeline_version);
        controls.negative_stage = is_negative_scan_pipeline_impl(request.effect_pipeline_version);
        if (request.scene_analysis_version != 1 && request.scene_analysis_version != 2)
            throw std::invalid_argument("Unsupported scene_analysis_version (expected 1 or 2)");
        controls.scene_analysis_v2 = request.scene_analysis_version == 2 && controls.characteristic_pipeline;
        controls.film_exposure_ev = request.film_exposure_ev;
        controls.halation_strength = request.halation_strength;
        controls.halation_threshold = request.halation_threshold;
        controls.halation_saturation = request.halation_saturation;
        controls.halation_color = request.halation_color;
        controls.shadow_lift = request.shadow_lift;
        controls.print_strength = request.print_strength;
        controls.print_c = request.print_c;
        controls.print_m = request.print_m;
        controls.print_y = request.print_y;
        controls.print_contrast = request.print_contrast;
        controls.print_black_point = request.print_black_point;
        controls.print_auto_timing = request.print_auto_timing;
        controls.print_density = request.print_density;
        controls.print_light_c = request.print_light_c;
        controls.print_light_m = request.print_light_m;
        controls.print_light_y = request.print_light_y;

        RenderPlanSolver solver;
        render_plan = solver.solve(
            *source.solver_input,
            stock_profile,
            controls,
            print_stock_profile.has_value() ? &*print_stock_profile : nullptr);
        if (paper_stock_profile.has_value()) {
            render_plan.paper_finish = solver.paper_finish_plan(*paper_stock_profile);
        }
        render_plan.material_effects.grain_seed = compute_stable_grain_seed(
            filename,
            request.stock,
            request.print_stock,
            render_plan.material_effects);
    }

    const auto& zone_masks = *source.zone_masks;
    const auto& spatial_masks = *source.spatial_masks;
    Image rendered;
    FilmRenderer renderer;
    FilmicHalationSource halation_source;
    bool research_early_halation = false;
    // The checkpoint is taken before geometry, so it also serves the geometry checkpoint's misses.
    bool post_checkpoint_enabled = optimization_enabled("DFEE_RESEARCH_POST_FILM_CHECKPOINT") &&
        p == "render_preview" && options.include_grain && options.pixel_scale == 1.0F &&
        options.scan_auto_out && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version) &&
        !parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB");
    for (const char* name : {"DFEE_STAGE_DUMP", "DFEE_STAGE_FLOAT_TRACE", "DFEE_HALATION_AUDIT_DIR",
             "DFEE_RESEARCH_HALATION_EARLY",
             "DFEE_RESEARCH_HALATION_LUMINANCE", "DFEE_RESEARCH_HALATION_SOURCE_GAIN",
             "DFEE_RESEARCH_HALATION_SOFT_CONTRAST", "DFEE_RESEARCH_HALATION_BRIGHT_RESPONSE",
             "DFEE_RESEARCH_HALATION_TIGHT", "DFEE_RESEARCH_HALATION_MULTISCALE"}) {
        if (std::getenv(name)) post_checkpoint_enabled = false;
    }
    NativePreviewRenderRequest post_key = request;
    post_key.filename = filename;
    post_key.saturation = post_key.vibrance = 0.0F;
    post_key.exposure = post_key.contrast = post_key.highlights = post_key.shadows = 0.0F;
    post_key.whites = post_key.blacks = post_key.midtones = 0.0F;
    post_key.crop_x = post_key.crop_y = 0.0F;
    post_key.crop_w = post_key.crop_h = 1.0F;
    post_key.straighten_deg = 0.0F;
    post_key.rotate_quadrant = 0;
    post_key.flip_h = post_key.flip_v = false;
    std::vector<std::string> post_identities;
    const auto add_post_identity = [&](const std::filesystem::path& path) {
        const auto identity = research_file_identity(path);
        if (!identity) return false;
        post_identities.push_back(*identity);
        return true;
    };
    const auto developer_identity = post_checkpoint_enabled
        ? (options.research_developer_identity ? options.research_developer_identity
            : developer_identity_for(raw_dir_ / filename)) : std::nullopt;
    const bool post_identities_ok = post_checkpoint_enabled && developer_identity &&
        (options.research_source_identity
            ? (post_identities.push_back(*options.research_source_identity), true)
            : add_post_identity(raw_dir_ / filename)) && add_post_identity(stocks_dir_ / (request.stock + ".yaml")) &&
        (request.print_stock == "none" || add_post_identity(print_stocks_dir_ / (request.print_stock + ".yaml"))) &&
        (request.paper_finish == "none" || add_post_identity(paper_finishes_dir_ / (request.paper_finish + ".yaml")));
    if (post_identities_ok) post_identities.push_back(*developer_identity);
    const bool post_hit = post_identities_ok && research_post_film_checkpoint_ &&
        research_post_film_checkpoint_->request == post_key &&
        research_post_film_checkpoint_->identities == post_identities;
    if (post_hit) {
        ScopedStageTimer stage(engine, p + "_research_post_film_checkpoint_hit");
        rendered = research_post_film_checkpoint_->image;
        render_plan = research_post_film_checkpoint_->render_plan;
        *options.scan_auto_out = research_post_film_checkpoint_->scan_auto_balance;
    } else {
    // Only a checkpoint-eligible preview replaces the checkpoint. Look proxies (Films strip
    // tiles, the detail view) run between edits and must not discard it.
    if (post_checkpoint_enabled) research_post_film_checkpoint_.reset();
    {
        ScopedStageTimer stage(engine, p + "_apply_pre_film_sliders");
        if (options.dump_stages && std::getenv("DFEE_STAGE_FLOAT_TRACE")) dump_stage(*source.rgb_linear, "00_source");
        if (source.rendered_input) {
            apply_rendered_input_adjustments(render_plan, request.rendered_input, request.film_exposure_ev);
        }
        rendered = apply_pre_film_preview_sliders(*source.rgb_linear, request, render_plan);
        sync_print_inversion(render_plan);   // the print inverts the film stage as adjusted above
        if (spill_on_negative(request)) {
            ScopedStageTimer spill(engine, p + "_film_stage_spill");
            rendered = apply_film_spill(std::move(rendered), film_spill_params(request.bloom));
        }
        if (options.dump_stages && std::getenv("DFEE_STAGE_FLOAT_TRACE")) dump_stage(rendered, "00_prefilm");
    }
    {
        ScopedStageTimer stage(engine, p + "_film_pipeline");
        {
            ScopedStageTimer substage(engine, p + "_film_stage_pre_film_normalization");
            const bool scene_emitter = is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                render_plan.material_effects.halation_scene_response && render_plan.material_effects.halation_strength > 0;
            // Halation is a fixed fraction of the light on the film; under filmic_v5 the scan
            // prints it back down with the image, so every halation source subtracts the
            // scan's re-centring (scan_recentre_ev is 0 under filmic_v4 and with Auto scan off).
            if (scene_emitter) {
                ScopedStageTimer emitter_stage(engine, p + "_film_stage_scene_emitter");
                auto emitter_effects = render_plan.material_effects;
                emitter_effects.bloom_strength = 0;
                halation_source = renderer.build_filmic_halation_source(rendered,
                    render_plan.pre_film_normalization.exposure_compensation_stops +
                    render_plan.film_response.scene_exposure_shift -
                    scan_recentre_ev(render_plan.film_response), emitter_effects);
            }
            rendered = renderer.apply_pre_film_normalization(rendered, zone_masks, render_plan.pre_film_normalization);
            // RAW baseline develop establishes the working baseline, but RAW has
            // no baked display curve to protect. The stock must therefore retain
            // its full tone response. `rendered_input` applies to display-referred
            // inputs only (TIFF, developed RAW).
            if (!source.rendered_input && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
                rendered = apply_raw_baseline_develop(rendered);
            }
            if (is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                (!scene_emitter || render_plan.material_effects.bloom_strength > 0)) {
                ScopedStageTimer source_stage(engine, p + "_film_stage_halation_source");
                auto bloom_effects = render_plan.material_effects;
                if (scene_emitter) bloom_effects.halation_strength = 0;
                auto developed_source = renderer.build_filmic_halation_source(
                    rendered, render_plan.film_response.scene_exposure_shift -
                    scan_recentre_ev(render_plan.film_response), bloom_effects);
                if (scene_emitter) halation_source.bloom_rgb = std::move(developed_source.bloom_rgb);
                else halation_source = std::move(developed_source);
            }
            const char* early_env = std::getenv("DFEE_RESEARCH_HALATION_EARLY");
            research_early_halation = scene_emitter && (render_plan.material_effects.halation_reference_v2 ||
                (early_env && std::string(early_env) == "1"));
            if (research_early_halation) {
                auto effects = render_plan.material_effects;
                effects.bloom_strength = 0;
                rendered = renderer.apply_filmic_halation_bloom(rendered,
                    exposed_halation_source(halation_source, render_plan.film_response), zone_masks, spatial_masks, effects);
            }
            if (options.dump_stages) dump_stage(rendered, "10_baseline");
        }
        // Auto scan's grey balance is measured on the developed scene, before the stock acts,
        // so it removes the source cast and keeps the stock's own neutral cast.
        std::optional<std::array<float, 2>> scan_scene_balance;
        if (render_plan.develop_scan.auto_scan) {
            ScopedStageTimer substage(engine, p + "_film_stage_auto_scan_balance");
            scan_scene_balance = estimate_scan_balance(rendered, render_plan.develop_scan);
        }
        if (render_plan.stock_type == "monochrome") {
            ScopedStageTimer substage(engine, p + "_film_stage_panchromatic");
            rendered = renderer.apply_panchromatic_conversion(rendered, render_plan.film_response);
        }
        // filmic_v5: grain is generated in the negative inside the tone stage, from the same
        // full-frame field the display grain used, projected to the rendered size.
        const bool grain_on_negative = options.include_grain &&
            is_filmic_effect_pipeline(request.effect_pipeline_version) &&
            render_plan.material_effects.grain_on_negative;
        NegativeGrain negative_grain;
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
        GrainField negative_grain_view;
        if (grain_on_negative && render_plan.material_effects.grain_granularity > 0.0F) {
            if (!preview_cache_ || preview_cache_->source_width < rendered.width ||
                preview_cache_->source_height < rendered.height)
                throw std::runtime_error("grain preview source extent is missing or smaller than the view");
            GrainField field;
            {
                ScopedStageTimer sampling(engine, p + "_grain_source_field");
                field = renderer.prepare_filmic_grain_field(
                    preview_cache_->source_width, preview_cache_->source_height,
                    {GrainIdentityPolicy::Legacy, render_plan.material_effects.grain_seed, 0},
                    render_plan.material_effects);
            }
            {
                ScopedStageTimer sampling(engine, p + "_grain_area_projection");
                negative_grain_view = renderer.project_filmic_grain_field(field, rendered.width, rendered.height);
            }
            negative_grain = {&negative_grain_view, 0, 0, &render_plan.material_effects};
        }
#endif
        {
            ScopedStageTimer substage(engine, p + "_film_stage_tone_response");
            rendered = renderer.apply_film_tone_response(rendered, render_plan.film_response, negative_grain);
        }
        if (options.dump_stages) dump_stage(rendered, "20_tone");
        {
            ScopedStageTimer substage(engine, p + "_film_stage_dye_contamination");
            rendered = renderer.apply_dye_contamination(rendered, render_plan.film_response);
        }
        if (render_plan.stock_type != "monochrome") {
            const std::string color_stage = p + "_film_stage_color_response";
            ScopedStageTimer substage(engine, color_stage);
            rendered = renderer.apply_color_response_and_coupling(
                rendered,
                zone_masks,
                render_plan.film_response,
                &engine,
                color_stage.c_str(), source.rgb_linear);
        }
        if (options.dump_stages) dump_stage(rendered, "30_color");
        if (render_plan.stock_type != "monochrome" && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
            ScopedStageTimer substage(engine, p + "_film_stage_density");
            rendered = renderer.apply_subtractive_density(rendered, render_plan.film_response);
        }
        if (options.dump_stages) dump_stage(rendered, "31_density");
        if (render_plan.stock_type != "monochrome" && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
            // Before compression, so its chroma shoulder self-limits any hue over-boost.
            ScopedStageTimer substage(engine, p + "_film_stage_hue_saturation");
            rendered = renderer.apply_hue_saturation(rendered, render_plan.film_response);
        }
        if (options.dump_stages) dump_stage(rendered, "32_hue_saturation");
        if (render_plan.stock_type != "monochrome" && is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
            ScopedStageTimer substage(engine, p + "_film_stage_compression");
            rendered = renderer.apply_color_compression(rendered, render_plan.film_response);
        }
        if (options.dump_stages) dump_stage(rendered, "33_compression");
#if DFEE_HAS_OPENCV
        if (render_plan.stock_type != "monochrome" && render_plan.film_response.exposure_referenced_zones) {
            ScopedStageTimer substage(engine, p + "_film_stage_authored_character");
            rendered = apply_authored_stock_character(rendered, zone_masks.exposure_ev, stock_profile,
                colour_stage_exposure_ev(render_plan.film_response), render_plan.film_response.profile_strength);
        }
        if (!request.film_character_edit.empty() && render_plan.stock_type != "monochrome" &&
            render_plan.film_response.exposure_referenced_zones) {
            ScopedStageTimer substage(engine, p + "_film_stage_character_edit");
            rendered = apply_developed_character(rendered, zone_masks.exposure_ev,
                character_profile_from_edit_json(request.film_character_edit), colour_stage_exposure_ev(render_plan.film_response));
        }
#else
        if (!request.film_character_edit.empty())
            throw std::invalid_argument("Film character edits require OpenCV support");
#endif
        if (render_plan.stock_type != "monochrome") {
            ScopedStageTimer substage(engine, p + "_film_stage_tonal_cast");
            apply_stock_tonal_cast(rendered, make_color_grade_params(request, render_plan.film_response), &zone_masks.exposure_ev);
        }
        {
            ScopedStageTimer substage(engine, p + "_film_stage_acutance");
            rendered = renderer.apply_acutance_shaping(rendered, render_plan.material_effects, options.pixel_scale);
        }
        {
            ScopedStageTimer substage(engine, p + "_film_stage_halation_bloom");
            auto effects = render_plan.material_effects;
            if (research_early_halation) effects.halation_strength = 0;
            rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                ? renderer.apply_filmic_halation_bloom(rendered, halation_source, zone_masks, spatial_masks, effects)
                : renderer.apply_halation_bloom(rendered, zone_masks, spatial_masks, render_plan.material_effects);
        }
        // Auto scan measures the whole, grain-free film frame (crop and geometry come later),
        // so preview, proxy and export agree.
        const bool develop_scan = !develop_scan_is_identity(render_plan.develop_scan);
        const ScanBaseline scan_base = develop_scan ? estimate_scan_baseline(rendered, render_plan.develop_scan, scan_scene_balance) : ScanBaseline{};
        if (options.scan_auto_out != nullptr && render_plan.develop_scan.auto_scan) {
            // Auto scan subtracts its measured cast; in slider units that is -balance / 0.03.
            *options.scan_auto_out = {
                .measured = true,
                .warmth = -scan_base.balance_b / 0.03F * 100.0F,
                .tint = -scan_base.balance_a / 0.03F * 100.0F,
                .black = scan_base.auto_black_l / kScanLevelRange * 100.0F,
                .white = (1.0F - scan_base.auto_white_l) / kScanLevelRange * 100.0F,
                .print_back_ev = render_plan.film_response.recentre_ref_ev,
            };
        }
        if (options.include_grain && !grain_on_negative) {
            ScopedStageTimer substage(engine, p + "_film_stage_grain");
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
            if (is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                render_plan.material_effects.grain_strength != 0.0F) {
                if (!preview_cache_ || preview_cache_->source_width < rendered.width ||
                    preview_cache_->source_height < rendered.height)
                    throw std::runtime_error("grain preview source extent is missing or smaller than the view");
                GrainField field;
                {
                    ScopedStageTimer sampling(engine, p + "_grain_source_field");
                    field = renderer.prepare_filmic_grain_field(
                        preview_cache_->source_width, preview_cache_->source_height,
                        {GrainIdentityPolicy::Legacy, render_plan.material_effects.grain_seed, 0},
                        render_plan.material_effects);
                }
                GrainField view;
                {
                    ScopedStageTimer sampling(engine, p + "_grain_area_projection");
                    view = renderer.project_filmic_grain_field(field, rendered.width, rendered.height);
                }
                rendered = renderer.apply_filmic_grain_region(rendered, view, 0, 0, render_plan.material_effects);
            } else
#endif
            rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                ? renderer.apply_filmic_grain(rendered, spatial_masks, render_plan.material_effects)
                : renderer.apply_film_grain(rendered, spatial_masks, render_plan.material_effects);
        }
        if (develop_scan) {
            ScopedStageTimer substage(engine, p + "_film_stage_develop_scan");
            rendered = apply_develop_scan(rendered, render_plan.develop_scan, scan_base, &zone_masks.exposure_ev);
        }
        if (options.dump_stages && develop_scan) dump_stage(rendered, "34a_develop_scan");
        if (render_plan.print_finish.has_value()) {
            ScopedStageTimer substage(engine, p + "_film_stage_print_finish");
            rendered = renderer.apply_print_finish(rendered, *render_plan.print_finish);
        }
        if (render_plan.paper_finish.has_value()) {
            ScopedStageTimer substage(engine, p + "_film_stage_paper_finish");
            rendered = renderer.apply_print_finish(rendered, *render_plan.paper_finish);
        }
    }
    if (post_identities_ok && image_bytes(rendered) <= 16ULL * 1024 * 1024) {
        research_post_film_checkpoint_ = ResearchPostFilmCheckpoint{
            std::move(post_key), rendered, render_plan, *options.scan_auto_out, std::move(post_identities)};
    }
    }
    if (options.dump_stages) dump_stage(rendered, "34_material_end");
    {
        ScopedStageTimer stage(engine, p + "_post_color");
        rendered = apply_post_film_light_panel(rendered, request);
        rendered = apply_post_film_color(rendered, request);
    }
    if (options.dump_stages) dump_stage(rendered, "35_post_color");
    {
        ScopedStageTimer stage(engine, p + "_post_effects");
        rendered = apply_curves(rendered, request.curves);
        rendered = apply_hsl(rendered, request);
        if (options.dump_stages) dump_stage(rendered, "35b_curves_hsl");
        apply_color_grading(rendered, make_color_grade_params(request, render_plan.film_response), &zone_masks.exposure_ev);
        if (options.dump_stages) dump_stage(rendered, "36_color_grading");
        {
            ScopedStageTimer substage(engine, p + "_post_stage_clarity");
            rendered = renderer.apply_clarity(rendered, request.clarity);
        }
        {
            ScopedStageTimer substage(engine, p + "_post_stage_texture");
            rendered = renderer.apply_texture(rendered, request.texture);
        }
        {
            ScopedStageTimer substage(engine, p + "_post_stage_dehaze");
            rendered = renderer.apply_dehaze(rendered, request.dehaze);
        }
        {
            ScopedStageTimer substage(engine, p + "_post_stage_bloom");
            if (!is_negative_scan_pipeline_impl(request.effect_pipeline_version)) {   // v5: film spill instead
                rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                    ? apply_post_bloom_filmic(rendered, request.bloom)
                    : apply_post_bloom(rendered, request.bloom);
            }
        }
    }
    if (options.apply_geometry) {
        ScopedStageTimer stage(engine, p + "_geometry");
        rendered = apply_geometry(rendered, make_geometry_params(request));
    }
    if (options.dump_stages) dump_stage(rendered, "40_final");
    return rendered;
}

NativeLookProxyResponse EngineSession::render_look_proxy(const NativeLookProxyRequest& request) {
    const auto cleanup = [this](EngineSession*) { enforce_session_cache_budget(); };
    const std::unique_ptr<EngineSession, decltype(cleanup)> budget_guard(this, cleanup);
    NativeLookProxyResponse response;
    response.engine = build_engine_metadata();
    if (const auto error = validate_scene_analysis_version(request.look.scene_analysis_version)) {
        response.status = "error";
        response.error = *error;
        finalize_engine_metadata(response.engine);
        return response;
    }
#if !DFEE_HAS_OPENCV
    response.status = "unavailable";
    response.error = {
        .code = "OPENCV_UNAVAILABLE",
        .user_message = "Look previews are not available in this build.",
        .detail = "DFEE was built without OpenCV discovery.",
    };
    finalize_engine_metadata(response.engine);
    return response;
#else
    const auto fail = [&](NativeError error, std::string status = "error") {
        response.ok = false;
        response.status = std::move(status);
        response.error = std::move(error);
        finalize_engine_metadata(response.engine);
        return response;
    };
    try {
        ScopedStageTimer total(response.engine, "render_look_proxy_total");
        const std::string filename = resolve_filename(request.look.filename);
        if (filename.empty()) {
            return fail({.code = "RAW_FILENAME_MISSING", .user_message = "Select a photo before continuing.",
                         .detail = "render_look_proxy received an empty filename."});
        }
        if (request.max_edge < 16) {
            return fail({.code = "PROXY_SIZE_INVALID", .user_message = "The look preview size is too small.",
                         .detail = "max_edge must be at least 16, got " + std::to_string(request.max_edge)});
        }
        if (const auto version_error = validate_effect_pipeline_version_impl(request.look.effect_pipeline_version)) {
            return fail(*version_error);
        }
        {
            ScopedStageTimer stage(response.engine, "render_look_proxy_ensure_source");
            if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != filename ||
                !preview_cache_.has_value() || preview_cache_->filename != filename) {
                const auto decode = decode_raw_impl({.filename = filename, .draft_mode = true}, true);
                if (!decode.ok) return fail(decode.error, decode.status);
            }
            SolverInput solver_input;
            ZoneMasks zone_masks;
            SpatialMasks spatial_masks;
            populate_preview_analysis_cache(filename, solver_input, zone_masks, spatial_masks);
            if (!proxy_source_cache_.has_value() || proxy_source_cache_->filename != filename ||
                proxy_source_cache_->max_edge != request.max_edge ||
                proxy_source_cache_->use_draft_source != request.use_draft_source) {
                const Image& full = request.use_draft_source
                    ? draft_decode_cache_->decoded.rgb_linear : preview_cache_->rgb_linear;
                const double scale = std::min(1.0, static_cast<double>(request.max_edge) / std::max(full.width, full.height));
                const int width = std::max(1, static_cast<int>(std::lround(full.width * scale)));
                const int height = std::max(1, static_cast<int>(std::lround(full.height * scale)));
                CachedProxySource cached;
                cached.filename = filename;
                cached.max_edge = request.max_edge;
                cached.use_draft_source = request.use_draft_source;
                cached.rgb_linear = scale < 1.0 ? resize_image_area(full, width, height) : full;
                for (std::size_t z = 0; z < zone_masks.zones.size(); ++z) {
                    cached.zone_masks.zones[z] = resize_luminance_area(zone_masks.zones[z], width, height);
                }
                cached.zone_masks.exposure_ev = compute_luminance(cached.rgb_linear);
                for (float& value : cached.zone_masks.exposure_ev.values)
                    value = std::log2(std::max(value, 1.0e-10F) / 0.18F);
                cached.spatial_masks.grain_receptivity_mask = resize_luminance_area(spatial_masks.grain_receptivity_mask, width, height);
                cached.spatial_masks.halation_source_mask = resize_luminance_area(spatial_masks.halation_source_mask, width, height);
                cached.spatial_masks.halation_receiver_mask = resize_luminance_area(spatial_masks.halation_receiver_mask, width, height);
                proxy_source_cache_ = std::move(cached);
            }
        }
        const auto& cached = *proxy_source_cache_;
        const PipelineSource source{
            .rgb_linear = &cached.rgb_linear,
            .rendered_input = preview_cache_->rendered_input,
            .solver_input = &preview_analysis_cache_->solver_input,
            .zone_masks = &cached.zone_masks,
            .spatial_masks = &cached.spatial_masks,
        };
        PipelineOptions options;
        options.stage_prefix = "render_look_proxy";
        options.include_grain = request.include_grain;
        options.apply_geometry = request.apply_geometry;
        options.dump_stages = false;
        if (request.scale_pixel_effects && preview_cache_->rgb_linear.width > 0) {
            options.pixel_scale = static_cast<float>(cached.rgb_linear.width) /
                                  static_cast<float>(preview_cache_->rgb_linear.width);
        }

        Image rendered;
        if (request.look.stock == "none") {
            rendered = run_neutral_pipeline(request.look, source, options, response.engine);
        } else {
            NativeError error;
            const bool enabled = optimization_enabled("DFEE_RESEARCH_GEOMETRY_CHECKPOINT") && request.apply_geometry &&
                request.use_draft_source && request.max_edge > 1024 &&
                !parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB");
            auto checkpoint_request = request.look;
            checkpoint_request.filename = filename;
            checkpoint_request.crop_x = checkpoint_request.crop_y = 0.0F;
            checkpoint_request.crop_w = checkpoint_request.crop_h = 1.0F;
            checkpoint_request.straighten_deg = 0.0F;
            checkpoint_request.rotate_quadrant = 0;
            checkpoint_request.flip_h = checkpoint_request.flip_v = false;
            std::vector<std::pair<std::filesystem::file_time_type, std::uintmax_t>> stamps;
            const auto add_stamp = [&](const std::filesystem::path& path) {
                std::error_code ec;
                const auto modified = std::filesystem::last_write_time(path, ec);
                if (ec) return false;
                const auto size = std::filesystem::file_size(path, ec);
                if (ec) return false;
                stamps.emplace_back(modified, size);
                return true;
            };
            const bool stamps_ok = enabled && add_stamp(raw_dir_ / filename) &&
                add_stamp(stocks_dir_ / (request.look.stock + ".yaml")) &&
                (request.look.print_stock == "none" || add_stamp(print_stocks_dir_ / (request.look.print_stock + ".yaml"))) &&
                (request.look.paper_finish == "none" || add_stamp(paper_finishes_dir_ / (request.look.paper_finish + ".yaml")));
            std::optional<Image> out;
            if (stamps_ok && research_proxy_geometry_checkpoint_ &&
                research_proxy_geometry_checkpoint_->request == checkpoint_request &&
                research_proxy_geometry_checkpoint_->stamps == stamps &&
                research_proxy_geometry_checkpoint_->max_edge == request.max_edge &&
                research_proxy_geometry_checkpoint_->include_grain == request.include_grain &&
                research_proxy_geometry_checkpoint_->scale_pixel_effects == request.scale_pixel_effects &&
                research_proxy_geometry_checkpoint_->use_draft_source == request.use_draft_source) {
                ScopedStageTimer stage(response.engine, "render_look_proxy_research_geometry_checkpoint_hit");
                out = apply_geometry(research_proxy_geometry_checkpoint_->image, make_geometry_params(request.look));
            } else {
                research_proxy_geometry_checkpoint_.reset();
                if (stamps_ok) options.apply_geometry = false;
                out = run_film_pipeline(request.look, filename, source, options, response.engine, error);
                if (out && stamps_ok) {
                    if (image_bytes(*out) <= 32ULL * 1024 * 1024) {
                        if (research_geometry_checkpoint_ &&
                            image_bytes(*out) + image_bytes(research_geometry_checkpoint_->image) > 32ULL * 1024 * 1024) {
                            research_geometry_checkpoint_.reset();
                        }
                        research_proxy_geometry_checkpoint_ = ResearchProxyGeometryCheckpoint{
                            std::move(checkpoint_request), *out, std::move(stamps), request.max_edge,
                            request.include_grain, request.scale_pixel_effects, request.use_draft_source};
                    }
                    out = apply_geometry(*out, make_geometry_params(request.look));
                }
            }
            if (!out.has_value()) return fail(error);
            rendered = std::move(*out);
        }
        {
            ScopedStageTimer stage(response.engine, "render_look_proxy_encode_rgb8");
            response.width = rendered.width;
            response.height = rendered.height;
            response.rgb8 = to_srgb8_rgb(rendered);
        }
        enforce_session_cache_budget();
        response.ok = true;
        response.status = "rendered";
    } catch (const NativeException& ex) {
        return fail(ex.error());
    } catch (const std::exception& ex) {
        return fail({.code = "PROXY_RENDER_FAILED", .user_message = "The look preview could not be rendered.",
                     .detail = ex.what()});
    }
    finalize_engine_metadata(response.engine);
    return response;
#endif
}

NativePreviewRenderResponse EngineSession::render_preview(const NativePreviewRenderRequest& request) {
    const auto cleanup = [this](EngineSession*) { enforce_session_cache_budget(); };
    const std::unique_ptr<EngineSession, decltype(cleanup)> budget_guard(this, cleanup);
    NativePreviewRenderResponse response;
    response.filename = resolve_filename(request.filename);
    response.engine = build_engine_metadata();
    if (const auto error = validate_scene_analysis_version(request.scene_analysis_version)) {
        response.status = "error";
        response.error = *error;
        finalize_engine_metadata(response.engine);
        return response;
    }

#if !DFEE_HAS_OPENCV
    response.status = "unavailable";
    response.error = {
        .code = "OPENCV_UNAVAILABLE",
        .user_message = "Native preview rendering is not available in this build.",
        .detail = "DFEE was built without OpenCV discovery; configure with the windows-msvc-vcpkg preset.",
    };
    finalize_engine_metadata(response.engine);
    return response;
#else
    {
        ScopedStageTimer total(response.engine, "render_preview_total");
        {
            ScopedStageTimer stage(response.engine, "render_preview_resolve_session");
            if (response.filename.empty()) {
                response.status = "error";
                response.error = {
                    .code = "RAW_FILENAME_MISSING",
                    .user_message = "Select a RAW file before continuing.",
                    .detail = "render_preview received an empty filename and no session file is currently selected.",
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
            if (const auto version_error = validate_effect_pipeline_version_impl(request.effect_pipeline_version)) {
                response.status = "error";
                response.error = *version_error;
                finalize_engine_metadata(response.engine);
                return response;
            }
            {
                const bool has_color_character =
                    request.highlight_color_hold != 0.0F ||
                    request.shadow_color_retention != 0.0F ||
                    request.palette_range != 0.0F ||
                    request.emulsion_color_density != 0.0F;
                if (has_color_character && request.effect_pipeline_version == "parity_v1") {
                    throw std::invalid_argument(
                        "Color Character controls require effect_pipeline_version=filmic_v2");
                }
            }
        }

        // Visualize Spots replaces the render with a grey map of the healed source.
        const auto render_spot_visualization = [&]() {
            const Image& source = request.spots.empty()
                ? preview_cache_->rgb_linear
                : healed_source(preview_cache_->rgb_linear, request.spots).image;
            if (!request.spots.empty()) response.spot_modes = healed_source(preview_cache_->rgb_linear, request.spots).modes;
            ScopedStageTimer stage(response.engine, "render_preview_visualize_spots");
            const Image shown = apply_geometry(spot_visualization(source, request.visualize_spots_threshold), make_geometry_params(request));
            const auto encoded = encode_preview_jpeg_bytes(shown, response.filename, &response.engine);
            response.ok = encoded.ok;
            response.status = encoded.status;
            response.content_type = encoded.content_type;
            response.jpeg_bytes = encoded.jpeg_bytes;
            response.error = encoded.error;
            finalize_engine_metadata(response.engine);
        };
        const auto report_spot_modes = [&]() {
            if (!request.spots.empty()) response.spot_modes = healed_source(preview_cache_->rgb_linear, request.spots).modes;
        };

        if (request.stock == "none") {
            // "None" is a neutral RAW development path, not a JPEG passthrough.
            // The old passthrough skipped Auto Balanced scene placement and every
            // manual correction, making normal overcast RAWs appear materially
            // darker than the Film Lab's actual working baseline.
            {
                ScopedStageTimer stage(response.engine, "render_preview_neutral_ensure_preview_cache");
                if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != response.filename ||
                    !preview_cache_.has_value() || preview_cache_->filename != response.filename) {
                    const auto decode = decode_raw_impl({
                        .filename = response.filename,
                        .draft_mode = true,
                    }, true);
                    if (!decode.ok) {
                        response.status = decode.status;
                        response.error = decode.error;
                        finalize_engine_metadata(response.engine);
                        return response;
                    }
                }
            }

            if (request.visualize_spots) {
                render_spot_visualization();
                return response;
            }
            SolverInput solver_input;
            ZoneMasks zone_masks;
            SpatialMasks spatial_masks;
            {
                ScopedStageTimer stage(response.engine, "render_preview_neutral_analyze");
                populate_preview_analysis_cache(response.filename, solver_input, zone_masks, spatial_masks);
            }

            const PipelineSource source{
                .rgb_linear = &preview_cache_->rgb_linear,
                .rendered_input = preview_cache_->rendered_input,
                .solver_input = &solver_input,
                .zone_masks = &zone_masks,
                .spatial_masks = &spatial_masks,
            };
            const Image rendered = run_neutral_pipeline(request, source, PipelineOptions{}, response.engine);
            report_spot_modes();
            {
                ScopedStageTimer stage(response.engine, "render_preview_neutral_encode_jpeg");
                const auto encoded = encode_preview_jpeg_bytes(rendered, response.filename, &response.engine);
                response.ok = encoded.ok;
                response.status = encoded.status;
                response.content_type = encoded.content_type;
                response.jpeg_bytes = encoded.jpeg_bytes;
                response.error = encoded.error;
            }
            finalize_engine_metadata(response.engine);
            return response;
        }

        std::optional<std::string> checked_source_identity;
        std::optional<std::string> checked_developer_identity;
        {
            ScopedStageTimer stage(response.engine, "render_preview_ensure_preview_cache");
            if (research_post_film_checkpoint_ &&
                research_post_film_checkpoint_->request.filename == response.filename) {
                checked_source_identity = research_file_identity(raw_dir_ / response.filename);
                checked_developer_identity = developer_identity_for(raw_dir_ / response.filename);
                const auto& identities = research_post_film_checkpoint_->identities;
                if (!checked_source_identity || !checked_developer_identity || identities.size() < 2 ||
                    identities.front() != *checked_source_identity || identities.back() != *checked_developer_identity) {
                    clear_decode_caches();
                }
            }
            if (!draft_decode_cache_.has_value() || draft_decode_cache_->filename != response.filename ||
                !preview_cache_.has_value() || preview_cache_->filename != response.filename) {
                const auto decode = decode_raw_impl({
                    .filename = response.filename,
                    .draft_mode = true,
                }, true);
                if (!decode.ok) {
                    response.status = decode.status;
                    response.error = decode.error;
                    finalize_engine_metadata(response.engine);
                    return response;
                }
            }
        }

        if (request.visualize_spots) {
            render_spot_visualization();
            return response;
        }
        const auto& preview = *preview_cache_;

        SolverInput solver_input;
        ZoneMasks zone_masks;
        SpatialMasks spatial_masks;
        {
            ScopedStageTimer stage(response.engine, "render_preview_analyze");
            populate_preview_analysis_cache(response.filename, solver_input, zone_masks, spatial_masks);
        }

        const PipelineSource source{
            .rgb_linear = &preview.rgb_linear,
            .rendered_input = preview.rendered_input,
            .solver_input = &solver_input,
            .zone_masks = &zone_masks,
            .spatial_masks = &spatial_masks,
        };
        NativeError pipeline_error;
        PipelineOptions pipeline_options;
        pipeline_options.scan_auto_out = &response.scan_auto_balance;
        pipeline_options.research_source_identity = std::move(checked_source_identity);
        pipeline_options.research_developer_identity = std::move(checked_developer_identity);
        const bool checkpoint_enabled = optimization_enabled("DFEE_RESEARCH_GEOMETRY_CHECKPOINT") &&
            !parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB") &&
            !std::getenv("DFEE_STAGE_DUMP") && !std::getenv("DFEE_STAGE_FLOAT_TRACE");
        NativePreviewRenderRequest checkpoint_request = request;
        checkpoint_request.filename = response.filename;
        checkpoint_request.crop_x = checkpoint_request.crop_y = 0.0F;
        checkpoint_request.crop_w = checkpoint_request.crop_h = 1.0F;
        checkpoint_request.straighten_deg = 0.0F;
        checkpoint_request.rotate_quadrant = 0;
        checkpoint_request.flip_h = checkpoint_request.flip_v = false;
        std::vector<std::pair<std::filesystem::file_time_type, std::uintmax_t>> stamps;
        const auto add_stamp = [&](const std::filesystem::path& path) {
            std::error_code ec;
            const auto modified = std::filesystem::last_write_time(path, ec);
            if (ec) return false;
            const auto size = std::filesystem::file_size(path, ec);
            if (ec) return false;
            stamps.emplace_back(modified, size);
            return true;
        };
        const bool stamps_ok = checkpoint_enabled && add_stamp(raw_dir_ / response.filename) &&
            add_stamp(stocks_dir_ / (request.stock + ".yaml")) &&
            (request.print_stock == "none" || add_stamp(print_stocks_dir_ / (request.print_stock + ".yaml"))) &&
            (request.paper_finish == "none" || add_stamp(paper_finishes_dir_ / (request.paper_finish + ".yaml")));
        std::optional<Image> pipeline;
        if (stamps_ok && research_geometry_checkpoint_ &&
            research_geometry_checkpoint_->request == checkpoint_request &&
            research_geometry_checkpoint_->stamps == stamps) {
            ScopedStageTimer stage(response.engine, "render_preview_research_geometry_checkpoint_hit");
            response.scan_auto_balance = research_geometry_checkpoint_->scan_auto_balance;
            pipeline = apply_geometry(research_geometry_checkpoint_->image, make_geometry_params(request));
        } else {
            research_geometry_checkpoint_.reset();
            pipeline_options.apply_geometry = !stamps_ok;
            pipeline = run_film_pipeline(request, response.filename, source, pipeline_options, response.engine, pipeline_error);
            if (pipeline && stamps_ok) {
                if (image_bytes(*pipeline) <= 32ULL * 1024 * 1024) {
                    if (research_proxy_geometry_checkpoint_ &&
                        image_bytes(*pipeline) + image_bytes(research_proxy_geometry_checkpoint_->image) > 32ULL * 1024 * 1024) {
                        research_proxy_geometry_checkpoint_.reset();
                    }
                    research_geometry_checkpoint_ = ResearchGeometryCheckpoint{
                        std::move(checkpoint_request), *pipeline, response.scan_auto_balance, std::move(stamps)};
                }
                pipeline = apply_geometry(*pipeline, make_geometry_params(request));
            }
        }
        if (!pipeline.has_value()) {
            response.status = "error";
            response.error = pipeline_error;
            finalize_engine_metadata(response.engine);
            return response;
        }
        report_spot_modes();
        const Image rendered = std::move(*pipeline);
        {
            ScopedStageTimer stage(response.engine, "render_preview_encode_jpeg");
            const auto encoded = encode_preview_jpeg_bytes(rendered, response.filename, &response.engine);
            response.ok = encoded.ok;
            response.status = encoded.status;
            response.content_type = encoded.content_type;
            response.jpeg_bytes = encoded.jpeg_bytes;
            response.error = encoded.error;
            enforce_session_cache_budget();
        }
    }

    finalize_engine_metadata(response.engine);
    return response;
#endif
}

NativeExportResponse EngineSession::export_image(const NativeExportRequest& request) {
    const auto cleanup = [this](EngineSession*) { enforce_session_cache_budget(); };
    const std::unique_ptr<EngineSession, decltype(cleanup)> budget_guard(this, cleanup);
    NativeExportResponse response;
    response.filename = resolve_filename(request.filename);
    response.engine = build_engine_metadata();
    response.export_format = request.export_format;
    if (const auto error = validate_scene_analysis_version(request.scene_analysis_version)) {
        response.status = "error";
        response.error = *error;
        finalize_engine_metadata(response.engine);
        return response;
    }

#if !DFEE_HAS_OPENCV
    response.status = "unavailable";
    response.error = {
        .code = "OPENCV_UNAVAILABLE",
        .user_message = "Native export is not available in this build.",
        .detail = "DFEE was built without OpenCV discovery; configure with the windows-msvc-vcpkg preset.",
    };
    finalize_engine_metadata(response.engine);
    return response;
#else
    {
        ScopedStageTimer total(response.engine, "export_image_total");
        append_export_trace(project_root_, "export_image:start");
        {
            ScopedStageTimer stage(response.engine, "export_image_resolve_session");
            append_export_trace(project_root_, "export_image:resolve_session:start");
            if (response.filename.empty()) {
                response.status = "error";
                response.error = {
                    .code = "RAW_FILENAME_MISSING",
                    .user_message = "Select a RAW file before continuing.",
                    .detail = "export_image received an empty filename and no session file is currently selected.",
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
            if (const auto version_error = validate_effect_pipeline_version_impl(request.effect_pipeline_version)) {
                response.status = "error";
                response.error = *version_error;
                finalize_engine_metadata(response.engine);
                return response;
            }
            {
                const bool has_color_character =
                    request.highlight_color_hold != 0.0F ||
                    request.shadow_color_retention != 0.0F ||
                    request.palette_range != 0.0F ||
                    request.emulsion_color_density != 0.0F;
                if (has_color_character && request.effect_pipeline_version == "parity_v1") {
                    throw std::invalid_argument(
                        "Color Character controls require effect_pipeline_version=filmic_v2");
                }
            }
            append_export_trace(project_root_, "export_image:resolve_session:done");
        }

        const auto raw_path = raw_dir_ / response.filename;
        const std::string basename = raw_path.stem().string();
        std::string canonical_format = request.export_format;
        std::ranges::transform(canonical_format, canonical_format.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (canonical_format == "jpg") {
            canonical_format = "jpeg";
        }
        if (canonical_format == "tiff16") {
            canonical_format = "tiff";
        }
        if (canonical_format != "tiff" && canonical_format != "tiff8" && canonical_format != "png16" && canonical_format != "png8" && canonical_format != "jpeg") {
            canonical_format = "tiff";
        }
        response.export_format = canonical_format;

        Image rendered;
        std::optional<SolverInput> solver_input;
        std::optional<RenderPlan> render_plan;
        std::optional<FilmStockProfile> stock_profile;
        // Kept for the EXIF block: the decode cache is released before the file is written.
        NativeRawMetadata source_metadata;
        // Output size and render plan, decided in the preflight from the cropped frame.
        ExportSize planned_output;
        ExportRenderPlan export_render_plan;
        float export_pixel_scale = 1.0F;
        std::optional<PrintStockProfile> print_stock_profile;
        std::optional<PrintStockProfile> paper_stock_profile;

        {
            {
                ScopedStageTimer stage(response.engine, "export_image_ensure_full_cache");
                append_export_trace(project_root_, "export_image:ensure_full_cache:start");
                if (!full_decode_cache_.has_value() || full_decode_cache_->filename != response.filename) {
                    const auto decode = decode_raw_impl({
                        .filename = response.filename,
                        .draft_mode = false,
                    }, true);
                    if (!decode.ok) {
                        response.status = decode.status;
                        response.error = decode.error;
                        finalize_engine_metadata(response.engine);
                        return response;
                    }
                }
                append_export_trace(project_root_, "export_image:ensure_full_cache:done");
                trace_mem(project_root_, "after_decode(cache-alive)");
            }
            {
                ScopedStageTimer stage(response.engine, "export_image_load_profiles");
                append_export_trace(project_root_, "export_image:load_profiles:start");
                try {
                    if (request.stock == "none") {
                        stock_profile = FilmStockProfile{
                            .stock_id = "none",
                            .stock_name = "No Film Stock",
                            .stock_type = StockType::ColorNegative,
                        };
                    } else {
                        stock_profile = film_profile(request.stock);
                        if (request.print_stock != "none") {
                            print_stock_profile = print_profile(request.print_stock);
                        }
                        if (request.paper_finish != "none") {
                            paper_stock_profile = paper_profile(request.paper_finish);
                        }
                    }
                } catch (const std::exception& ex) {
                    response.status = "error";
                    response.error = {
                        .code = "PROFILE_LOAD_FAILED",
                        .user_message = "The selected film or print profile could not be loaded.",
                        .detail = ex.what(),
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
                append_export_trace(project_root_, "export_image:load_profiles:done");
            }
            {
                ScopedStageTimer stage(response.engine, "export_image_memory_preflight");
                draft_decode_cache_.reset();
                preview_cache_.reset();
                raw_preview_jpeg_cache_.reset();
                preview_analysis_cache_.reset();
                healed_source_cache_.clear();

                const auto budget_override = parse_env_memory_budget_bytes("DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB");
                const auto memory_snapshot = query_native_memory_snapshot();
                const auto& decoded = full_decode_cache_->decoded;
                // The output size comes from the cropped and rotated frame at full resolution.
                const auto [frame_w, frame_h] = geometry_output_size(
                    decoded.rgb_linear.width, decoded.rgb_linear.height, make_geometry_params(request));
                planned_output = resolve_export_size(frame_w, frame_h, request.size);
                export_render_plan = reduced_render_allowed(request.stock)
                    ? plan_export_render(frame_w, frame_h, planned_output)
                    : ExportRenderPlan{};
                const double render_scale = export_render_plan.reduced ? export_render_plan.scale : 1.0;
                const int render_w = std::max(1, static_cast<int>(std::lround(decoded.rgb_linear.width * render_scale)));
                const int render_h = std::max(1, static_cast<int>(std::lround(decoded.rgb_linear.height * render_scale)));
                append_export_trace(project_root_, "export_image:render_scale=" + std::to_string(render_scale));
                std::uint64_t estimated_peak = estimate_export_peak_bytes(
                    render_w, render_h, planned_output.cover_width, planned_output.cover_height, canonical_format, true,
                    request.sharpening.medium != SharpenMedium::None);
                // Spots heal the decode before the render, one at a time.
                estimated_peak += spot_heal_working_bytes(request.spots, decoded.rgb_linear.width, decoded.rgb_linear.height);
                if (stock_profile.has_value() && request.scene_analysis_version == 2 &&
                    stock_profile->numeric_values.contains("hue_saturation_response.red_source_chroma_protection") &&
                    stock_profile->numeric_values.at("hue_saturation_response.red_source_chroma_protection") > 0.0F) {
                    const auto pixels = static_cast<std::uint64_t>(decoded.rgb_linear.width) * decoded.rgb_linear.height;
                    estimated_peak += std::min<std::uint64_t>(pixels, 2048ULL * 2048ULL) * 5ULL * sizeof(float);
                }
                const std::uint64_t safe_budget = budget_override.has_value()
                    ? *budget_override
                    : compute_safe_export_budget_bytes(memory_snapshot);
                // A high-memory export must be rejected before allocations begin,
                // not only after Windows has already entered low-memory state.
                // Available commit headroom includes page-file capacity, while the
                // safe budget retains a fixed reserve for Lightroom, Qt, and the
                // operating system. An explicit environment override remains for
                // controlled QA and diagnostic runs.
                const bool enforce_budget = budget_override.has_value() || memory_snapshot.available;
                if (enforce_budget && safe_budget > 0ULL && estimated_peak > safe_budget) {
                    response.status = "error";
                    std::ostringstream detail;
                    detail
                        << "Estimated native export peak " << format_bytes_human(estimated_peak)
                        << " exceeds safe memory budget " << format_bytes_human(safe_budget);
                    if (memory_snapshot.available) {
                        detail
                            << " (available physical " << format_bytes_human(memory_snapshot.available_physical)
                            << ", total physical " << format_bytes_human(memory_snapshot.total_physical)
                            << ", commit headroom " << format_bytes_human(memory_snapshot.available_page_file)
                            << ", page file growth " << format_bytes_human(memory_snapshot.page_file_growth) << ")";
                        if (memory_snapshot.low_memory_signal) {
                            detail << "; system low-memory notification is active";
                        }
                    }
                    if (budget_override.has_value()) {
                        detail << "; budget overridden by DFEE_NATIVE_EXPORT_MEMORY_BUDGET_MB";
                    }
                    response.error = {
                        .code = "EXPORT_MEMORY_BUDGET_EXCEEDED",
                        .user_message = "The export was stopped before rendering because it would exceed the current safe memory budget.",
                        .detail = detail.str(),
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
            }
            {
                ScopedStageTimer stage(response.engine, "export_image_render");
                append_export_trace(project_root_, "export_image:render:start");
                const auto& decoded = full_decode_cache_->decoded;
                source_metadata = decoded.metadata;
                Image analysis_rgb;
                LuminanceImage analysis_luminance;
                DecodedRawChannelMasks analysis_clipping_masks;
                {
                    ScopedStageTimer substage(response.engine, "export_image_render_prepare_analysis");
                    // Neutral development only meters global scene placement. Match the
                    // 1024px preview analysis proxy rather than sorting a 4x larger image;
                    // stock renders retain the 2048px proxy for material/spatial analysis.
                    const int analysis_max_edge = request.stock == "none" ? 1024 : 2048;
                    analysis_rgb = resize_image_to_max_edge(decoded.rgb_linear, analysis_max_edge);
                    analysis_luminance = compute_luminance(analysis_rgb);
                    analysis_clipping_masks = resize_clipping_masks(
                        decoded.clipping_masks,
                        decoded.rgb_linear.width,
                        decoded.rgb_linear.height,
                        analysis_rgb.width,
                        analysis_rgb.height);
                }
                const auto clipping_ratio_map = std::unordered_map<std::string, float>{
                    {"R", decoded.summary.clipping_ratio_r},
                    {"G", decoded.summary.clipping_ratio_g},
                    {"B", decoded.summary.clipping_ratio_b},
                    {"RAW", decoded.summary.raw_clipping_ratio},
                };
                ZoneMasks working_zone_masks;
                SpatialMasks working_spatial_masks;
                bool used_cached_analysis = false;
                if (request.stock != "none") {
                    ScopedStageTimer cache_lookup(response.engine, "export_image_render_working_analysis_cache_lookup");
                    if (export_analysis_cache_.has_value() && export_analysis_cache_->filename == response.filename) {
                        solver_input = export_analysis_cache_->solver_input;
                        working_zone_masks = export_analysis_cache_->zone_masks;
                        working_spatial_masks = export_analysis_cache_->spatial_masks;
                        used_cached_analysis = true;
                    }
                }
                if (!used_cached_analysis) {
                    if (request.stock == "none") {
                        // Neutral development needs only tonal metering and zone masks for
                        // pre-film placement. Spatial, colour, and camera-bias analysis are
                        // film-stage inputs, so skipping them avoids needless full-export work.
                        ScopedStageTimer substage(response.engine, "export_image_render_neutral_analysis");
                        ImageStateAnalyzer analyzer;
                        SolverInput neutral_input;
                        neutral_input.provenance = analysis_provenance(
                            decoded.metadata, analysis_rgb.width, analysis_rgb.height);
                        neutral_input.clipping_ratios = clipping_ratio_map;
                        neutral_input.tonal_distribution = analyzer.analyze_tonal(
                            analysis_luminance,
                            clipping_ratio_map);
                        if (decoded.metadata.iso > 0 && !is_rendered_input(decoded.metadata)) {
                            neutral_input.raw_iso = decoded.metadata.iso;
                        }
                        working_zone_masks = analyzer.generate_zone_masks(
                            analysis_luminance,
                            neutral_input.tonal_distribution.midtone_anchor);
                        solver_input = std::move(neutral_input);
                    } else {
                        NativeRenderWorkResult work;
                        {
                            ScopedStageTimer substage(response.engine, "export_image_render_working_analysis");
                            work = render_native_image(
                                project_root_,
                                analysis_rgb,
                                analysis_luminance,
                                analysis_clipping_masks,
                                decoded.metadata,
                                clipping_ratio_map,
                                request,
                                *stock_profile,
                                print_stock_profile.has_value() ? &*print_stock_profile : nullptr);
                        }
                        solver_input = work.solver_input;
                        working_zone_masks = std::move(work.zone_masks);
                        working_spatial_masks = std::move(work.spatial_masks);
                        export_analysis_cache_ = CachedExportAnalysis{
                            .filename = response.filename,
                            .solver_input = *solver_input,
                            .zone_masks = working_zone_masks,
                            .spatial_masks = working_spatial_masks,
                        };
                    }
                }
                {
                    ScopedStageTimer substage(response.engine, "export_image_render_solve_plan");
                    const SolverControls controls = build_solver_controls(request);
                    render_plan = request.stock == "none"
                        ? RenderPlanSolver().solve_neutral(*solver_input, controls)
                        : RenderPlanSolver().solve(
                            *solver_input,
                            *stock_profile,
                            controls,
                            print_stock_profile.has_value() ? &*print_stock_profile : nullptr);
                    if (paper_stock_profile.has_value()) {
                        render_plan->paper_finish = RenderPlanSolver().paper_finish_plan(*paper_stock_profile);
                    }
                }
                render_plan->material_effects.grain_seed = compute_stable_grain_seed(
                    response.filename,
                    request.stock,
                    request.print_stock,
                    render_plan->material_effects);

                // No full-res mask upsample: the film stages sample the low-res proxy masks
                // directly (scale-aware), so we never materialize the ~1.8 GB of full-res
                // mask channels. The small proxy masks (working_*) stay alive through the
                // render; free only the now-unused analysis image buffers.
                if (!render_plan->film_response.exposure_referenced_zones ||
                    render_plan->film_response.red_source_chroma_protection <= 0.0F)
                    analysis_rgb = Image();
                analysis_luminance = LuminanceImage();
                analysis_clipping_masks = DecodedRawChannelMasks();

                append_export_trace(project_root_, "export_image:fullres_prefilm:start");
                // Read before the full decode is freed below.
                const bool rendered_input = is_rendered_input(decoded.metadata);
                struct DropHealedDecode {
                    std::optional<CachedDecode>& cache;
                    bool armed = false;
                    ~DropHealedDecode() {
                        if (armed) cache.reset();
                    }
                } spot_healed_decode{full_decode_cache_};
                Image fullres_prefilm;
                {
                    ScopedStageTimer substage(response.engine, "export_image_render_prefilm_fullres");
                    if (rendered_input) {
                        apply_rendered_input_adjustments(*render_plan, request.rendered_input, request.film_exposure_ev);
                    }
                    if (export_render_plan.reduced) {
                        // Reduced render: the film stages size their effects to the frame, and
                        // the output is resampled to its exact size afterwards.
                        const int source_long = std::max(decoded.rgb_linear.width, decoded.rgb_linear.height);
                        const int max_edge = std::max(1, static_cast<int>(std::lround(source_long * export_render_plan.scale)));
                        Image reduced_source = resize_image_to_max_edge(decoded.rgb_linear, max_edge);
                        export_pixel_scale = static_cast<float>(reduced_source.width) /
                                             static_cast<float>(std::max(1, decoded.rgb_linear.width));
                        if (!request.spots.empty()) {
                            ScopedStageTimer spots_stage(response.engine, "export_image_spots");
                            (void)apply_spots(reduced_source, request.spots, spot_clip_level(reduced_source));
                        }
                        fullres_prefilm = apply_pre_film_preview_sliders(reduced_source, request, *render_plan);
                    } else if (!request.spots.empty()) {
                        // Heal the full decode in place (no second full-size copy). It is freed
                        // right after this stage; the guard drops it on any early exit too, so a
                        // healed decode is never reused.
                        spot_healed_decode.armed = true;
                        Image& healed = full_decode_cache_->decoded.rgb_linear;
                        {
                            ScopedStageTimer spots_stage(response.engine, "export_image_spots");
                            (void)apply_spots(healed, request.spots, spot_clip_level(healed));
                        }
                        fullres_prefilm = apply_pre_film_preview_sliders(healed, request, *render_plan);
                    } else {
                        fullres_prefilm = apply_pre_film_preview_sliders(decoded.rgb_linear, request, *render_plan);
                    }
                    sync_print_inversion(*render_plan);
                }
                append_export_trace(project_root_, "export_image:fullres_prefilm:done");
                trace_mem(project_root_, "after_prefilm(decode-still-alive)");
                export_analysis_cache_.reset();
                // The full-res decoded image (rgb + luminance + clipping masks, ~19 B/px)
                // is no longer needed once fullres_prefilm exists — the film stages work on
                // `rendered`. Free the decode cache so it isn't held through the render peak.
                // (`decoded` must not be referenced after this point; a later export re-decodes.)
                full_decode_cache_.reset();
                trace_mem(project_root_, "after_decode_freed");
                // After the decode is freed: the spill's own peak (the image, its scatter
                // accumulator and one blur buffer) stays within the preflight's 3 full images.
                if (spill_on_negative(request)) {
                    ScopedStageTimer spill(response.engine, "export_image_render_stage_spill");
                    fullres_prefilm = apply_film_spill(std::move(fullres_prefilm), film_spill_params(request.bloom));
                    trace_mem(project_root_, "after_spill");
                }

                append_export_trace(project_root_, "export_image:fullres_renderer:start");
                FilmRenderer renderer;
                FilmicHalationSource halation_source;
                bool research_early_halation = false;
                LuminanceImage grading_exposure;
                {
                    ScopedStageTimer substage(response.engine, "export_image_render_film_fullres");
                    const bool scene_emitter = request.stock != "none" && is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                        render_plan->material_effects.halation_scene_response && render_plan->material_effects.halation_strength > 0;
                    if (scene_emitter) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_scene_emitter");
                        auto emitter_effects = render_plan->material_effects;
                        emitter_effects.bloom_strength = 0;
                        halation_source = renderer.build_filmic_halation_source(fullres_prefilm,
                            render_plan->pre_film_normalization.exposure_compensation_stops +
                            render_plan->film_response.scene_exposure_shift -
                            scan_recentre_ev(render_plan->film_response), emitter_effects);
                    }
                    {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_pre_film_normalization");
                        rendered = renderer.apply_pre_film_normalization(
                            fullres_prefilm,
                            working_zone_masks,
                            render_plan->pre_film_normalization);
                    }
                    fullres_prefilm = Image();
                    // RAW baseline develop (matches the preview path). The full stock
                    // curve stays active; only already-rendered TIFF inputs attenuate
                    // it through the rendered-input control.
                    if (!rendered_input &&
                        is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_raw_baseline_develop");
                        rendered = apply_raw_baseline_develop(rendered);
                    }
                    if (request.stock != "none" && is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                        (!scene_emitter || render_plan->material_effects.bloom_strength > 0)) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_halation_source");
                        auto bloom_effects = render_plan->material_effects;
                        if (scene_emitter) bloom_effects.halation_strength = 0;
                        auto developed_source = renderer.build_filmic_halation_source(
                            rendered, render_plan->film_response.scene_exposure_shift -
                            scan_recentre_ev(render_plan->film_response), bloom_effects);
                        if (scene_emitter) halation_source.bloom_rgb = std::move(developed_source.bloom_rgb);
                        else halation_source = std::move(developed_source);
                    }
                    const char* early_env = std::getenv("DFEE_RESEARCH_HALATION_EARLY");
                    research_early_halation = scene_emitter && (render_plan->material_effects.halation_reference_v2 ||
                        (early_env && std::string(early_env) == "1"));
                    if (research_early_halation) {
                        auto effects = render_plan->material_effects;
                        effects.bloom_strength = 0;
                        rendered = renderer.apply_filmic_halation_bloom(rendered,
                            exposed_halation_source(halation_source, render_plan->film_response),
                            working_zone_masks, working_spatial_masks, effects);
                    }
                    // Auto scan's grey balance: measured on the developed scene (see the preview path).
                    std::optional<std::array<float, 2>> scan_scene_balance;
                    if (request.stock != "none" && render_plan->develop_scan.auto_scan) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_scan_balance");
                        scan_scene_balance = estimate_scan_balance(rendered, render_plan->develop_scan);
                    }
                    if (request.stock != "none" && render_plan->stock_type == "monochrome") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_panchromatic");
                        rendered = renderer.apply_panchromatic_conversion(rendered, render_plan->film_response);
                    }
                    // filmic_v5: grain in the negative, generated at the export size (origin 0).
                    const bool export_grain_on_negative = request.stock != "none" &&
                        is_filmic_effect_pipeline(request.effect_pipeline_version) &&
                        render_plan->material_effects.grain_on_negative;
                    if (request.stock != "none") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_tone_response");
                        NegativeGrain negative_grain;
#if DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
                        GrainField negative_grain_field;
                        if (export_grain_on_negative && render_plan->material_effects.grain_granularity > 0.0F) {
                            negative_grain_field = renderer.prepare_filmic_grain_field(
                                rendered.width, rendered.height,
                                {GrainIdentityPolicy::Legacy, render_plan->material_effects.grain_seed, 0},
                                render_plan->material_effects);
                            negative_grain = {&negative_grain_field, 0, 0, &render_plan->material_effects};
                        }
#endif
                        rendered = renderer.apply_film_tone_response(rendered, render_plan->film_response, negative_grain);
                    }
                    if (request.stock != "none") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_dye_contamination");
                        rendered = renderer.apply_dye_contamination(rendered, render_plan->film_response);
                    }
                    if (request.stock != "none") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_color_response");
                        if (render_plan->stock_type != "monochrome") {
                            rendered = renderer.apply_color_response_and_coupling(
                                rendered,
                                working_zone_masks,
                                render_plan->film_response,
                                &response.engine,
                                "export_image_render_stage_color_response", &analysis_rgb);
                            analysis_rgb = Image();
                        }
                    }
                    trace_mem(project_root_, "after_color_response");
                    if (request.stock != "none" && render_plan->stock_type != "monochrome" &&
                        is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_density");
                        rendered = renderer.apply_subtractive_density(rendered, render_plan->film_response);
                    }
                    if (request.stock != "none" && render_plan->stock_type != "monochrome" &&
                        is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
                        // Before compression, so its chroma shoulder self-limits any hue over-boost.
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_hue_saturation");
                        rendered = renderer.apply_hue_saturation(rendered, render_plan->film_response);
                    }
                    if (request.stock != "none" && render_plan->stock_type != "monochrome" &&
                        is_subtractive_effect_pipeline_impl(request.effect_pipeline_version)) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_compression");
                        rendered = renderer.apply_color_compression(rendered, render_plan->film_response);
                    }
#if DFEE_HAS_OPENCV
                    if (stock_profile.has_value() && render_plan->stock_type != "monochrome" &&
                        render_plan->film_response.exposure_referenced_zones) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_stock_character");
                        rendered = apply_authored_stock_character(rendered, working_zone_masks.exposure_ev, *stock_profile,
                            colour_stage_exposure_ev(render_plan->film_response), render_plan->film_response.profile_strength);
                    }
                    if (request.stock != "none" && !request.film_character_edit.empty() &&
                        render_plan->stock_type != "monochrome" && render_plan->film_response.exposure_referenced_zones) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_character_edit");
                        rendered = apply_developed_character(rendered, working_zone_masks.exposure_ev,
                            character_profile_from_edit_json(request.film_character_edit), colour_stage_exposure_ev(render_plan->film_response));
                    }
#else
                    if (request.stock != "none" && !request.film_character_edit.empty())
                        throw std::invalid_argument("Film character edits require OpenCV support");
#endif
                    if (request.stock != "none" && render_plan->stock_type != "monochrome") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_tonal_cast");
                        apply_stock_tonal_cast(rendered, make_color_grade_params(request, render_plan->film_response),
                            &working_zone_masks.exposure_ev);
                    }
                    if (request.stock != "none") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_acutance");
                        rendered = renderer.apply_acutance_shaping(rendered, render_plan->material_effects, export_pixel_scale);
                    }
                    if (request.stock != "none") {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_halation_bloom");
                        auto effects = render_plan->material_effects;
                        if (research_early_halation) effects.halation_strength = 0;
                        rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                            ? renderer.apply_filmic_halation_bloom(
                                rendered,
                                halation_source,
                                working_zone_masks,
                                working_spatial_masks,
                                effects)
                            : renderer.apply_halation_bloom(
                                rendered,
                                working_zone_masks,
                                working_spatial_masks,
                                render_plan->material_effects);
                    }
                    const bool develop_scan = request.stock != "none" && !develop_scan_is_identity(render_plan->develop_scan);
                    ScanBaseline scan_base{};
                    if (develop_scan) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_scan_baseline");
                        scan_base = estimate_scan_baseline(rendered, render_plan->develop_scan, scan_scene_balance);
                    }
                    if (render_plan->film_response.exposure_referenced_zones)
                        grading_exposure = std::move(working_zone_masks.exposure_ev);
                    LuminanceImage scan_exposure;   // Palette's exposure proxy when grading has none
                    if (develop_scan && render_plan->develop_scan.palette != 0.0F && grading_exposure.empty())
                        scan_exposure = std::move(working_zone_masks.exposure_ev);
                    working_zone_masks = ZoneMasks();
                    trace_mem(project_root_, "after_acutance+halation");
                    if (request.stock != "none" && !export_grain_on_negative) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_grain");
                        rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                            ? renderer.apply_filmic_grain(rendered, working_spatial_masks, render_plan->material_effects)
                            : renderer.apply_film_grain(rendered, working_spatial_masks, render_plan->material_effects);
                    }
                    working_spatial_masks = SpatialMasks();
                    trace_mem(project_root_, "after_grain");
                    if (develop_scan) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_develop_scan");
                        rendered = apply_develop_scan(rendered, render_plan->develop_scan, scan_base,
                            grading_exposure.empty() ? &scan_exposure : &grading_exposure);
                    }
                    if (request.stock != "none" && render_plan->print_finish.has_value()) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_print_finish");
                        rendered = renderer.apply_print_finish(rendered, *render_plan->print_finish);
                    }
                    if (request.stock != "none" && render_plan->paper_finish.has_value()) {
                        ScopedStageTimer film_stage(response.engine, "export_image_render_stage_paper_finish");
                        rendered = renderer.apply_print_finish(rendered, *render_plan->paper_finish);
                    }
                }
                append_export_trace(project_root_, "export_image:fullres_renderer:done");

                append_export_trace(project_root_, "export_image:fullres_post:start");
                {
                    ScopedStageTimer substage(response.engine, "export_image_render_post_fullres");
                    rendered = apply_post_film_light_panel(rendered, request);
                    rendered = apply_post_film_color(rendered, request);
                    rendered = apply_curves(rendered, request.curves);
                    rendered = apply_hsl(rendered, request);
                    apply_color_grading(rendered, make_color_grade_params(request, render_plan->film_response), &grading_exposure);
                    rendered = renderer.apply_clarity(rendered, request.clarity);
                    rendered = renderer.apply_texture(rendered, request.texture);
                    rendered = renderer.apply_dehaze(rendered, request.dehaze);
                    if (!is_negative_scan_pipeline_impl(request.effect_pipeline_version)) {   // v5: film spill instead
                        rendered = is_filmic_effect_pipeline(request.effect_pipeline_version)
                            ? apply_post_bloom_filmic(rendered, request.bloom)
                            : apply_post_bloom(rendered, request.bloom);
                    }
                    rendered = apply_geometry(rendered, make_geometry_params(request));
                }
                append_export_trace(project_root_, "export_image:fullres_post:done");
                append_export_trace(project_root_, "export_image:render:done");
            }
        }

        {
            ScopedStageTimer stage(response.engine, "export_image_write_output");
            append_export_trace(project_root_, "export_image:write_output:start");
            const std::string stock_label = request.stock.empty() ? "none" : request.stock;
            // Write exports next to the source file. raw_path collapses to the
            // absolute source path when an absolute filename is supplied, so its
            // parent is the source folder; for a bare legacy filename it stays raw_dir_.
            const std::filesystem::path output_dir = raw_path.parent_path();
            if (canonical_format == "tiff") {
                response.output_path = output_dir / (basename + "_" + stock_label + "_dfee.tif");
                response.format_label = "16-bit TIFF";
            } else if (canonical_format == "tiff8") {
                response.output_path = output_dir / (basename + "_" + stock_label + "_dfee_8.tif");
                response.format_label = "8-bit TIFF";
            } else if (canonical_format == "png16") {
                response.output_path = output_dir / (basename + "_" + stock_label + "_dfee_16.png");
                response.format_label = "16-bit PNG";
            } else if (canonical_format == "jpeg") {
                response.output_path = output_dir / (basename + "_" + stock_label + "_dfee.jpg");
                response.format_label = "JPEG";
            } else {
                response.output_path = output_dir / (basename + "_" + stock_label + "_dfee.png");
                response.format_label = "8-bit PNG";
            }

            if (!request.output_path.empty()) {
                const std::filesystem::path requested_output = request.output_path.lexically_normal();
                if (!requested_output.is_absolute()) {
                    response.status = "error";
                    response.error = {
                        .code = "EXPORT_OUTPUT_PATH_INVALID",
                        .user_message = "The requested export destination must be an absolute path.",
                        .detail = "output_path was relative: " + requested_output.string(),
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
                if (requested_output.parent_path().empty() ||
                    !std::filesystem::is_directory(requested_output.parent_path())) {
                    response.status = "error";
                    response.error = {
                        .code = "EXPORT_OUTPUT_DIRECTORY_INVALID",
                        .user_message = "The requested export folder does not exist.",
                        .detail = "output_path parent is unavailable: " + requested_output.parent_path().string(),
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
                std::string suffix = requested_output.extension().string();
                std::ranges::transform(suffix, suffix.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
                const bool matching_extension =
                    ((canonical_format == "tiff" || canonical_format == "tiff8") && (suffix == ".tif" || suffix == ".tiff")) ||
                    (canonical_format == "png16" && suffix == ".png") ||
                    (canonical_format == "png8" && suffix == ".png") ||
                    (canonical_format == "jpeg" && (suffix == ".jpg" || suffix == ".jpeg"));
                if (!matching_extension) {
                    response.status = "error";
                    response.error = {
                        .code = "EXPORT_OUTPUT_EXTENSION_MISMATCH",
                        .user_message = "The requested export filename does not match the selected format.",
                        .detail = "output_path=" + requested_output.string() + ", format=" + canonical_format,
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
                response.output_path = requested_output;
            }

            const std::filesystem::path temporary_output =
                response.output_path.parent_path() /
                (response.output_path.stem().string() + ".dfee-writing-" +
                 temporary_output_suffix() + response.output_path.extension().string());
            std::error_code cleanup_error;
            std::filesystem::remove(temporary_output, cleanup_error);
            // Every exit below (encode or metadata failure, or success after the atomic
            // replace has moved the file away) leaves no half-written temp file behind.
            struct TemporaryOutputCleanup {
                const std::filesystem::path& path;
                ~TemporaryOutputCleanup() {
                    std::error_code ec;
                    std::filesystem::remove(path, ec);
                }
            } temporary_output_cleanup{temporary_output};

            trace_mem(project_root_, "before_output_alloc");
            // Output size, from the rendered (cropped and rotated) frame. At the defaults
            // (original size, no sharpening) the render passes through untouched.
            // A reduced render resamples to the size planned from the full-resolution frame.
            const ExportSize output_size = export_render_plan.reduced
                ? planned_output
                : resolve_export_size(rendered.width, rendered.height, request.size);
            const int effective_dpi =
                request.size.mode == ExportSizeMode::Print ? output_size.effective_dpi : request.export_dpi;
            if (output_size.cover_width != rendered.width || output_size.cover_height != rendered.height) {
                rendered = resample_linear(rendered, output_size.cover_width, output_size.cover_height);
            }
            if (output_size.width != rendered.width || output_size.height != rendered.height) {
                rendered = crop_center(rendered, output_size.width, output_size.height);  // Exact size
            }
            if (request.sharpening.medium != SharpenMedium::None) {
                apply_output_sharpening(rendered, request.sharpening, std::max(rendered.width, rendered.height), effective_dpi);
            }
            if (const char* gamut_report = std::getenv("DFEE_EXPORT_GAMUT_REPORT"); gamut_report != nullptr && std::string(gamut_report) == "1") {
                // Research measurement (docs/film-look-development/export-measurements.md).
                const auto [lo, hi] = std::minmax_element(rendered.pixels.begin(), rendered.pixels.end());
                append_export_trace(project_root_, "export_image:gamut_excess=" + std::to_string(gamut_excess_fraction(rendered)) +
                                                       " min=" + std::to_string(rendered.pixels.empty() ? 0.0F : *lo) +
                                                       " max=" + std::to_string(rendered.pixels.empty() ? 0.0F : *hi));
            }
            const bool eight_bit_output = (canonical_format == "png8" || canonical_format == "jpeg" || canonical_format == "tiff8");
            const cv::Mat output_mat = quantize_srgb_bgr(rendered, eight_bit_output);
            // The pixels are sRGB, so the embedded profile is sRGB.
            const std::vector<std::uint8_t> icc =
                request.embed_color_profile ? icc_profile_bytes(ExportColorSpace::SRGB) : std::vector<std::uint8_t>{};
            const std::string film_name =
                (stock_profile && stock_profile->stock_id != "none") ? stock_profile->stock_name : std::string{};
            const std::string software =
                request.software.empty() ? std::string("FilmLab ") + kEngineVersion : request.software;
            const ExportExifFields exif_fields =
                exif_fields_for(source_metadata, request.metadata, film_name, software, effective_dpi);
            // embed_metadata = false (older callers) writes no EXIF at all.
            const std::vector<std::uint8_t> exif =
                request.embed_metadata ? build_exif_tiff(exif_fields) : std::vector<std::uint8_t>{};
            bool written = false;
            std::string write_detail = "the encoder or file write failed for " + temporary_output.string();
            if (canonical_format == "jpeg") {
                std::vector<std::uint8_t> bytes;
                if (request.jpeg_max_kb > 0) {
                    // Counted against the limit: the spliced EXIF and ICC segments and their headers.
                    const std::size_t overhead = exif.size() + icc.size() + 64;
                    JpegFit fitted = encode_jpeg_within(output_mat, static_cast<std::size_t>(request.jpeg_max_kb) * 1024,
                                                        request.jpeg_quality, 40, overhead);
                    if (!fitted.fit) {
                        response.notice = "Exported at quality " + std::to_string(fitted.quality) +
                                          "; the file is still over the size limit.";
                    }
                    bytes = std::move(fitted.bytes);
                } else {
                    bytes = encode_jpeg(output_mat, request.jpeg_quality);
                }
                written = splice_jpeg(bytes, exif, icc) && write_bytes_file(temporary_output, bytes);
            } else if (canonical_format == "png8" || canonical_format == "png16") {
                std::vector<std::uint8_t> bytes = encode_png(output_mat);
                written = splice_png(bytes, exif, icc) && write_bytes_file(temporary_output, bytes);
            } else {
                TiffWriteOptions tiff_options;
                tiff_options.dpi = effective_dpi;
                tiff_options.compression = request.tiff_compression;
                tiff_options.icc = icc;
                tiff_options.exif = request.embed_metadata ? &exif_fields : nullptr;
                written = write_tiff(temporary_output, output_mat, tiff_options, write_detail);
            }
            trace_mem(project_root_, "after_output_encode_write");
            if (!written) {
                response.status = "error";
                response.error = {
                    .code = "EXPORT_WRITE_FAILED",
                    .user_message = "The native export could not be written to disk.",
                    .detail = write_detail,
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
            if ((canonical_format == "png8" || canonical_format == "png16") && request.embed_metadata) {
                std::string png_metadata_error;
                if (!patch_png_phys_density(temporary_output, effective_dpi, png_metadata_error)) {
                    response.status = "error";
                        response.error = {
                        .code = "EXPORT_METADATA_WRITE_FAILED",
                        .user_message = "The native PNG export could not write DPI metadata.",
                        .detail = png_metadata_error,
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
            }
            if (canonical_format == "jpeg" && request.embed_metadata) {
                std::string jpeg_metadata_error;
                if (!patch_jpeg_jfif_density(temporary_output, effective_dpi, jpeg_metadata_error)) {
                    response.status = "error";
                    response.error = {
                        .code = "EXPORT_METADATA_WRITE_FAILED",
                        .user_message = "The native JPEG export could not write DPI metadata.",
                        .detail = jpeg_metadata_error,
                    };
                    finalize_engine_metadata(response.engine);
                    return response;
                }
            }
            std::string replace_error;
            if (!replace_file_atomically(temporary_output, response.output_path, replace_error)) {
                std::filesystem::remove(temporary_output, cleanup_error);
                response.status = "error";
                response.error = {
                    .code = "EXPORT_ATOMIC_REPLACE_FAILED",
                    .user_message = "The export was written safely but could not replace the destination file.",
                    .detail = replace_error,
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
            append_export_trace(project_root_, "export_image:write_output:done");
        }

        if (request.write_report && render_plan.has_value() && solver_input.has_value() &&
            stock_profile.has_value()) {
            ScopedStageTimer stage(response.engine, "export_image_write_report");
            append_export_trace(project_root_, "export_image:write_report:start");
            response.report_path = raw_path.parent_path() / (basename + "_" + request.stock + "_report.json");
            try {
                write_text_file(
                    response.report_path,
                    serialize_feature_report_json(
                        *solver_input,
                        *render_plan,
                        *stock_profile,
                        print_stock_profile.has_value() ? &*print_stock_profile : nullptr,
                        request.effect_pipeline_version,
                        response.filename,
                        response.output_path.filename().string()));
            } catch (const std::exception& ex) {
                response.status = "error";
                response.error = {
                    .code = "EXPORT_REPORT_WRITE_FAILED",
                    .user_message = "The native export report could not be written.",
                    .detail = ex.what(),
                };
                finalize_engine_metadata(response.engine);
                return response;
            }
            append_export_trace(project_root_, "export_image:write_report:done");
        }

        response.ok = true;
        response.status = "success";
        append_export_trace(project_root_, "export_image:done");
    }

    finalize_engine_metadata(response.engine);
    return response;
#endif
}

FilmStockProfile EngineSession::film_profile(const std::string& stock_id) {
    const auto path = stocks_dir_ / (stock_id + ".yaml");
    const auto mtime = std::filesystem::last_write_time(path);  // throws when missing, like the loader
    auto it = film_profile_cache_.find(stock_id);
    const auto identity = research_file_identity(path);
    if (it == film_profile_cache_.end() || it->second.mtime != mtime ||
        (identity && it->second.identity != identity)
#ifdef _WIN32
        || !identity
#endif
    ) {
        auto profile = load_film_stock_profile(path);
        ++profile_loads_;
        it = film_profile_cache_.insert_or_assign(
            stock_id, CachedProfile<FilmStockProfile>{mtime, std::move(profile), identity}).first;
    }
    return it->second.profile;
}

PrintStockProfile EngineSession::paper_profile(const std::string& paper_finish_id) {
    const auto path = paper_finishes_dir_ / (paper_finish_id + ".yaml");
    const auto mtime = std::filesystem::last_write_time(path);
    auto it = paper_profile_cache_.find(paper_finish_id);
    const auto identity = research_file_identity(path);
    if (it == paper_profile_cache_.end() || it->second.mtime != mtime ||
        (identity && it->second.identity != identity)
#ifdef _WIN32
        || !identity
#endif
    ) {
        auto profile = load_print_stock_profile(path);
        ++profile_loads_;
        it = paper_profile_cache_.insert_or_assign(
            paper_finish_id, CachedProfile<PrintStockProfile>{mtime, std::move(profile), identity}).first;
    }
    return it->second.profile;
}

PrintStockProfile EngineSession::print_profile(const std::string& print_stock_id) {
    const auto path = print_stocks_dir_ / (print_stock_id + ".yaml");
    const auto mtime = std::filesystem::last_write_time(path);
    auto it = print_profile_cache_.find(print_stock_id);
    const auto identity = research_file_identity(path);
    if (it == print_profile_cache_.end() || it->second.mtime != mtime ||
        (identity && it->second.identity != identity)
#ifdef _WIN32
        || !identity
#endif
    ) {
        auto profile = load_print_stock_profile(path);
        ++profile_loads_;
        it = print_profile_cache_.insert_or_assign(
            print_stock_id, CachedProfile<PrintStockProfile>{mtime, std::move(profile), identity}).first;
    }
    return it->second.profile;
}

NativeSessionCacheStateResponse EngineSession::cache_state() const {
    NativeSessionCacheStateResponse response;
    response.ok = true;
    response.engine = build_engine_metadata();
    response.cache.selected_filename = selected_filename_;
    if (draft_decode_cache_.has_value()) {
        response.cache.draft_decode_cached = true;
        response.cache.draft_width = draft_decode_cache_->decoded.summary.image_width;
        response.cache.draft_height = draft_decode_cache_->decoded.summary.image_height;
        response.cache.draft_decode_bytes = decoded_raw_bytes(draft_decode_cache_->decoded);
    }
    if (preview_cache_.has_value()) {
        response.cache.preview_cached = true;
        response.cache.preview_width = preview_cache_->rgb_linear.width;
        response.cache.preview_height = preview_cache_->rgb_linear.height;
        response.cache.preview_bytes = image_bytes(preview_cache_->rgb_linear) + luminance_bytes(preview_cache_->luminance);
    }
    if (raw_preview_jpeg_cache_.has_value()) {
        response.cache.raw_preview_jpeg_cached = true;
        response.cache.raw_preview_jpeg_bytes = raw_preview_jpeg_cache_->jpeg_bytes.size();
    }
    if (preview_analysis_cache_.has_value()) {
        response.cache.preview_analysis_cached = true;
        response.cache.preview_analysis_bytes =
            zone_masks_bytes(preview_analysis_cache_->zone_masks) +
            spatial_masks_bytes(preview_analysis_cache_->spatial_masks);
    }
    if (full_decode_cache_.has_value()) {
        response.cache.full_decode_cached = true;
        response.cache.full_width = full_decode_cache_->decoded.summary.image_width;
        response.cache.full_height = full_decode_cache_->decoded.summary.image_height;
        response.cache.full_decode_bytes = decoded_raw_bytes(full_decode_cache_->decoded);
    }
    if (export_analysis_cache_.has_value()) {
        response.cache.export_analysis_cached = true;
        response.cache.export_analysis_bytes =
            zone_masks_bytes(export_analysis_cache_->zone_masks) +
            spatial_masks_bytes(export_analysis_cache_->spatial_masks);
    }
    response.cache.total_estimated_bytes = estimated_session_cache_bytes();
    if (prefetched_photo_) {
        response.cache.prefetched_filename = prefetched_photo_->filename;
        response.cache.prefetched_bytes = recent_photo_bytes(*prefetched_photo_);
    }
    if (const auto cache_budget = parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB")) {
        response.cache.cache_budget_bytes = static_cast<std::size_t>(*cache_budget);
    }
    if (proxy_source_cache_.has_value()) {
        response.cache.proxy_source_cached = true;
        response.cache.proxy_width = proxy_source_cache_->rgb_linear.width;
        response.cache.proxy_height = proxy_source_cache_->rgb_linear.height;
    }
    response.cache.profile_cache_entries =
        film_profile_cache_.size() + print_profile_cache_.size() + paper_profile_cache_.size();
    response.cache.profile_loads = profile_loads_;
    finalize_engine_metadata(response.engine);
    return response;
}

CudaStatus EngineSession::cuda_status() const noexcept {
    return query_cuda_status();
}

bool EngineSession::is_effect_pipeline_supported(const std::string& version) {
    return !validate_effect_pipeline_version_impl(version).has_value();
}

std::string EngineSession::resolve_filename(const std::string& filename) const {
    if (!filename.empty()) {
        return filename;
    }
    return selected_filename_;
}

void EngineSession::populate_preview_analysis_cache(
    const std::string& filename,
    SolverInput& solver_input,
    ZoneMasks& zone_masks,
    SpatialMasks& spatial_masks) {
    if (!preview_cache_.has_value() || !draft_decode_cache_.has_value()) {
        throw NativeException({
            .code = "PREVIEW_ANALYSIS_NOT_READY",
            .user_message = "A draft RAW decode is required before preview analysis can run.",
            .detail = "populate_preview_analysis_cache requires both draft and preview caches for filename: " + filename,
        });
    }

    if (preview_analysis_cache_.has_value() && preview_analysis_cache_->filename == filename) {
        solver_input = preview_analysis_cache_->solver_input;
        zone_masks = preview_analysis_cache_->zone_masks;
        spatial_masks = preview_analysis_cache_->spatial_masks;
        return;
    }

    preview_analysis_cache_ = analyze_preview_caches(filename, *draft_decode_cache_, *preview_cache_);
    solver_input = preview_analysis_cache_->solver_input;
    zone_masks = preview_analysis_cache_->zone_masks;
    spatial_masks = preview_analysis_cache_->spatial_masks;
}

EngineSession::CachedPreviewAnalysis EngineSession::analyze_preview_caches(
    const std::string& filename, const CachedDecode& draft, const CachedPreview& preview) {
    SolverInput solver_input;
    ZoneMasks zone_masks;
    SpatialMasks spatial_masks;
    ImageStateAnalyzer analyzer;
    solver_input.provenance = analysis_provenance(draft.decoded.metadata, preview.rgb_linear.width, preview.rgb_linear.height);
    solver_input.clipping_ratios = {
        {"R", draft.decoded.summary.clipping_ratio_r},
        {"G", draft.decoded.summary.clipping_ratio_g},
        {"B", draft.decoded.summary.clipping_ratio_b},
        {"RAW", draft.decoded.summary.raw_clipping_ratio},
    };
    solver_input.tonal_distribution = analyzer.analyze_tonal(preview.luminance, solver_input.clipping_ratios);
    zone_masks = analyzer.generate_zone_masks(preview.luminance, solver_input.tonal_distribution.midtone_anchor);
    solver_input.hue_saturation_state = analyzer.analyze_color(preview.rgb_linear, zone_masks);
    auto spatial_result = analyzer.analyze_spatial(preview.luminance);
    solver_input.spatial_frequency = spatial_result.first;
    spatial_masks = std::move(spatial_result.second);

    // Rendered inputs (TIFF) are already white-balanced upstream — skip camera-cast
    // estimation entirely (saves the mask resize + estimator pass, and avoids re-
    // correcting an already-neutral image). Unset bias => zero cast correction.
    if (!is_rendered_input(draft.decoded.metadata)) {
        const auto preview_masks = resize_clipping_masks(
            draft.decoded.clipping_masks,
            draft.decoded.rgb_linear.width,
            draft.decoded.rgb_linear.height,
            preview.rgb_linear.width,
            preview.rgb_linear.height);
        CameraBiasEstimator bias_estimator;
        solver_input.camera_input_bias = bias_estimator.estimate_bias(preview.rgb_linear, preview_masks, zone_masks);
    }
    if (draft.decoded.metadata.iso > 0 && !is_rendered_input(draft.decoded.metadata)) {
        solver_input.raw_iso = draft.decoded.metadata.iso;
    }

    return CachedPreviewAnalysis{
        .filename = filename,
        .solver_input = std::move(solver_input),
        .zone_masks = std::move(zone_masks),
        .spatial_masks = std::move(spatial_masks),
    };
}

std::optional<std::string> EngineSession::developer_identity_for(const std::filesystem::path& source) {
    // TIFFs have no RAW developer; the identity does not depend on which RAW it is.
    if (is_tiff_filename(source.string())) return research_developer_identity(project_root_, source);
    constexpr auto kReuse = std::chrono::seconds(2);
    const auto now = std::chrono::steady_clock::now();
    if (!developer_identity_reading_ || now - developer_identity_reading_->read_at >= kReuse) {
        developer_identity_reading_ = DeveloperIdentityReading{research_developer_identity(project_root_, source), now};
    }
    return developer_identity_reading_->identity;
}

std::uint64_t EngineSession::estimated_session_cache_bytes() const {
    std::uint64_t total = 0;
    if (draft_decode_cache_) total += decoded_raw_bytes(draft_decode_cache_->decoded);
    if (preview_cache_) total += image_bytes(preview_cache_->rgb_linear) + luminance_bytes(preview_cache_->luminance);
    if (raw_preview_jpeg_cache_) total += raw_preview_jpeg_cache_->jpeg_bytes.size();
    if (preview_analysis_cache_) {
        total += zone_masks_bytes(preview_analysis_cache_->zone_masks);
        total += spatial_masks_bytes(preview_analysis_cache_->spatial_masks);
    }
    if (full_decode_cache_) total += decoded_raw_bytes(full_decode_cache_->decoded);
    if (export_analysis_cache_) {
        total += zone_masks_bytes(export_analysis_cache_->zone_masks);
        total += spatial_masks_bytes(export_analysis_cache_->spatial_masks);
    }
    if (proxy_source_cache_) {
        total += image_bytes(proxy_source_cache_->rgb_linear);
        total += zone_masks_bytes(proxy_source_cache_->zone_masks);
        total += spatial_masks_bytes(proxy_source_cache_->spatial_masks);
    }
    if (research_geometry_checkpoint_) total += image_bytes(research_geometry_checkpoint_->image);
    for (const auto& healed : healed_source_cache_) total += image_bytes(healed.image);
    if (research_post_film_checkpoint_) total += image_bytes(research_post_film_checkpoint_->image);
    if (research_proxy_geometry_checkpoint_) total += image_bytes(research_proxy_geometry_checkpoint_->image);
    if (research_recent_photo_) total += recent_photo_bytes(*research_recent_photo_);
    if (prefetched_photo_) total += recent_photo_bytes(*prefetched_photo_);
    return total;
}

std::uint64_t EngineSession::recent_photo_bytes(const ResearchRecentPhoto& photo) {
    std::uint64_t total = 0;
    if (photo.draft) total += decoded_raw_bytes(photo.draft->decoded);
    if (photo.preview) total += image_bytes(photo.preview->rgb_linear) + luminance_bytes(photo.preview->luminance);
    if (photo.raw_preview) total += photo.raw_preview->jpeg_bytes.size();
    if (photo.analysis) {
        total += zone_masks_bytes(photo.analysis->zone_masks) + spatial_masks_bytes(photo.analysis->spatial_masks);
    }
    return total;
}

void EngineSession::enforce_session_cache_budget() {
    const auto cache_budget = parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB");
    if (!cache_budget) {
        // The research recent-photo cache shares its limit with all session caches.
        // A prefetched photo is a guess, so it goes first.
        if (prefetched_photo_ && estimated_session_cache_bytes() > kPrefetchSessionLimitBytes) {
            prefetched_photo_.reset();
        }
        if (research_recent_photo_ && estimated_session_cache_bytes() > 256ULL * 1024 * 1024) {
            research_recent_photo_.reset();
        }
        return;
    }

    // Research caches are disabled under an explicit session budget.
    research_geometry_checkpoint_.reset();
    healed_source_cache_.clear();
    research_post_film_checkpoint_.reset();
    research_proxy_geometry_checkpoint_.reset();
    research_recent_photo_.reset();
    prefetched_photo_.reset();

    const auto over_budget = [this, &cache_budget]() {
        return estimated_session_cache_bytes() > *cache_budget;
    };

    if (!over_budget()) {
        return;
    }

    proxy_source_cache_.reset();
    if (!over_budget()) {
        return;
    }

    export_analysis_cache_.reset();
    if (!over_budget()) {
        return;
    }

    full_decode_cache_.reset();
    if (!over_budget()) {
        return;
    }

    raw_preview_jpeg_cache_.reset();
    if (!over_budget()) {
        return;
    }

    preview_analysis_cache_.reset();
    if (!over_budget()) {
        return;
    }

    preview_cache_.reset();
    if (!over_budget()) {
        return;
    }

    draft_decode_cache_.reset();
}

void EngineSession::clear_decode_caches() {
    healed_source_cache_.clear();
    research_geometry_checkpoint_.reset();
    research_post_film_checkpoint_.reset();
    research_proxy_geometry_checkpoint_.reset();
    draft_decode_cache_.reset();
    full_decode_cache_.reset();
    preview_cache_.reset();
    raw_preview_jpeg_cache_.reset();
    preview_analysis_cache_.reset();
    export_analysis_cache_.reset();
    proxy_source_cache_.reset();
}

void EngineSession::refresh_preview_cache_from_draft() {
    research_post_film_checkpoint_.reset();
    // Proxies are a downscale of the preview source: never outlive it (a re-decode of
    // the same file after an export or eviction may carry new pixels).
    proxy_source_cache_.reset();
    if (!draft_decode_cache_.has_value()) {
        preview_cache_.reset();
        raw_preview_jpeg_cache_.reset();
        preview_analysis_cache_.reset();
        return;
    }

    preview_cache_ = make_preview_cache(*draft_decode_cache_);
    raw_preview_jpeg_cache_.reset();
    preview_analysis_cache_.reset();
}

EngineSession::CachedPreview EngineSession::make_preview_cache(const CachedDecode& draft) {
    CachedPreview preview;
    preview.filename = draft.filename;
    preview.source_width = draft.decoded.source_width;
    preview.source_height = draft.decoded.source_height;
    preview.rgb_linear = resize_image_to_max_edge(draft.decoded.rgb_linear, 1024);
    preview.luminance = compute_luminance(preview.rgb_linear);
    preview.rendered_input = is_rendered_input(draft.decoded.metadata);
    return preview;
}

NativeRawPreviewResponse EngineSession::encode_raw_preview(const std::string& filename, const int max_edge) const {
    NativeRawPreviewResponse response;
    response.filename = filename;

#if !DFEE_HAS_OPENCV
    response.status = "unavailable";
    response.error = {
        .code = "OPENCV_UNAVAILABLE",
        .user_message = "Native RAW preview encoding is not available in this build.",
        .detail = "DFEE was built without OpenCV discovery; configure with the windows-msvc-vcpkg preset.",
    };
    return response;
#else
    if (!preview_cache_.has_value() || preview_cache_->filename != filename) {
        response.status = "error";
        response.error = {
            .code = "RAW_PREVIEW_NOT_CACHED",
            .user_message = "A draft RAW decode is required before serving the native RAW preview.",
            .detail = "No preview cache was present for filename: " + filename,
        };
        return response;
    }

    return encode_preview_cache(*preview_cache_, filename, max_edge);
#endif
}

NativeRawPreviewResponse EngineSession::encode_preview_cache(
    const CachedPreview& preview, const std::string& filename, const int max_edge) {
    NativeRawPreviewResponse response;
    response.filename = filename;
#if !DFEE_HAS_OPENCV
    (void)preview;
    (void)max_edge;
    response.status = "unavailable";
    return response;
#else
    const Image preview_rgb = (max_edge > 0 && std::max(preview.rgb_linear.width, preview.rgb_linear.height) > max_edge)
        ? resize_image_to_max_edge(preview.rgb_linear, max_edge)
        : preview.rgb_linear;

    response = encode_preview_jpeg_bytes(preview_rgb, filename);
    if (!response.ok && response.error.code == "PREVIEW_RENDER_ENCODE_FAILED") {
        response.error.code = "RAW_PREVIEW_ENCODE_FAILED";
        response.error.user_message = "The native RAW preview could not be encoded as JPEG.";
    }
    return response;
#endif
}

namespace {
bool prefetch_enabled() {
    return optimization_enabled("DFEE_RESEARCH_PREFETCH_NEXT") &&
        optimization_enabled("DFEE_RESEARCH_RECENT_PHOTO_CACHE") &&
        !parse_env_memory_budget_bytes("DFEE_NATIVE_CACHE_BUDGET_MB");
}
}  // namespace

NativePrefetchResponse EngineSession::prefetch_file(const NativeSelectRequest& request) {
    if (prefetch_enabled() && (request.filename.empty() || request.filename == selected_filename_)) {
        NativePrefetchResponse response;
        response.filename = request.filename;
        response.engine = build_engine_metadata();
        response.ok = true;
        response.status = "current";
        finalize_engine_metadata(response.engine);
        return response;
    }
    return install_prefetch(build_prefetch(request));
}

const std::string& EngineSession::prefetch_build_status(const PrefetchBuild& build) {
    return build.status;
}

// Thread-safe: touches no mutable session state. raw_dir_ and project_root_ are fixed
// at construction; prefetch_cancel_ is a thread-safe token; the decode, developer and
// analysis functions keep no shared mutable state.
std::shared_ptr<EngineSession::PrefetchBuild> EngineSession::build_prefetch(const NativeSelectRequest& request) const {
    auto build = std::make_shared<PrefetchBuild>();
    build->filename = request.filename;
    build->color_space = request.color_space;
    const auto fail = [&build](std::string status) {
        build->status = std::move(status);
        build->photo.reset();
        return build;
    };
    if (!prefetch_enabled()) return fail("disabled");
    if (request.filename.empty()) return fail("error");
    try {
        const auto raw_path = raw_dir_ / request.filename;
        std::error_code ec;
        const auto modified = std::filesystem::last_write_time(raw_path, ec);
        const auto size = !ec ? std::filesystem::file_size(raw_path, ec) : 0;
        const auto identity = !ec ? research_file_identity(raw_path) : std::nullopt;
        const auto developer = identity ? research_developer_identity(project_root_, raw_path) : std::nullopt;
        if (ec || !identity || !developer) return fail("error");
        if (prefetch_cancel_.cancelled()) return fail("cancelled");

        auto decoded = decode_raw_image_from_file({
            .filename = raw_path.string(),
            .draft_mode = true,
            .color_space = request.color_space,
            .raw_profiles_dir = (project_root_ / "profiles" / "raw").string(),
            .cancel = &prefetch_cancel_,
        });
        if (decoded.status == "cancelled" || prefetch_cancel_.cancelled()) return fail("cancelled");
        if (!decoded.ok) {
            build->error = decoded.error;
            return fail("error");
        }
        CachedDecode draft{.filename = request.filename, .draft_mode = true, .decoded = std::move(decoded.decoded)};
        CachedPreview preview = make_preview_cache(draft);
        if (prefetch_cancel_.cancelled()) return fail("cancelled");
        auto encoded = encode_preview_cache(preview, request.filename, 1024);
        if (!encoded.ok) {
            build->error = encoded.error;
            return fail("error");
        }
        if (prefetch_cancel_.cancelled()) return fail("cancelled");
        auto analysis = analyze_preview_caches(request.filename, draft, preview);
        build->photo = ResearchRecentPhoto{request.filename, modified, size, *identity, *developer, request.color_space,
            std::move(draft), std::move(preview),
            CachedRawPreviewJpeg{.filename = request.filename, .max_edge = 1024, .jpeg_bytes = std::move(encoded.jpeg_bytes)},
            std::move(analysis)};
        build->status = "built";
    } catch (const NativeException& error) {
        build->error = error.error();
        return fail("error");
    } catch (const std::exception& error) {
        build->error = {.code = "PREFETCH_FAILED", .user_message = "", .detail = error.what()};
        return fail("error");
    }
    return build;
}

NativePrefetchResponse EngineSession::install_prefetch(std::shared_ptr<PrefetchBuild> build) {
    NativePrefetchResponse response;
    response.engine = build_engine_metadata();
    const auto finish = [&response](const bool ok, std::string status) {
        response.ok = ok;
        response.status = std::move(status);
        finalize_engine_metadata(response.engine);
        return response;
    };
    if (!build) return finish(false, "error");
    response.filename = build->filename;
    response.error = build->error;
    if (build->status != "built" || !build->photo) return finish(false, build->status);
    if (!prefetch_enabled()) {
        prefetched_photo_.reset();
        return finish(false, "disabled");
    }
    // The user opened it while it was being built: the open decoded it already.
    if (build->filename == selected_filename_) return finish(true, "current");
    const auto& photo = *build->photo;
    const auto same = [&photo](const std::optional<ResearchRecentPhoto>& held) {
        return held && held->filename == photo.filename && held->file_identity == photo.file_identity &&
            held->developer_identity == photo.developer_identity && held->modified == photo.modified &&
            held->size == photo.size && held->color_space == photo.color_space;
    };
    if (same(research_recent_photo_)) return finish(true, "recent");
    prefetched_photo_.reset();
    if (estimated_session_cache_bytes() + recent_photo_bytes(photo) > kPrefetchSessionLimitBytes) {
        return finish(false, "over_budget");
    }
    prefetched_photo_ = std::move(build->photo);
    build->photo.reset();
    return finish(true, "prefetched");
}

}  // namespace dfee
