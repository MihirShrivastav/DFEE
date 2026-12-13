// Session-level tests: golden preview references (rendering maths must not change),
// the profile cache, and look proxies. Throwing checks only (Release builds drop
// assert). Record references with DFEE_GOLDEN_RECORD=1.
#include "dfee/bridge_types.hpp"
#include "dfee/dcp_developer.hpp"
#include "dfee/renderer.hpp"
#include "dfee/raw_decode.hpp"
#include "dfee/raw_metadata.hpp"
#include "dfee/session.hpp"
#include <nlohmann/json.hpp>
#include <yaml-cpp/yaml.h>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#if DFEE_HAS_LIBRAW
#include <libraw/libraw.h>
#ifdef small
#undef small
#endif
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

const std::filesystem::path kRepoRoot = DFEE_REPO_ROOT;
const std::filesystem::path kLegacyGoldenDir = kRepoRoot / "cpp_engine" / "tests" / "golden" / "preview";
const std::filesystem::path kGoldenDir = DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT
    ? kRepoRoot / "cpp_engine" / "tests" / "golden" / "preview_grain_structure_v1"
    : kLegacyGoldenDir;
const std::filesystem::path kFixtureDir = kRepoRoot / "raw_files";

void expect(bool ok, const std::string& what) {
    if (!ok) throw std::runtime_error("check failed: " + what);
}

// Empty value removes the variable.
void set_env(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    if (*value) setenv(name, value, 1);
    else unsetenv(name);
#endif
}

constexpr const char* kOptimizationFlags[] = {
    "DFEE_RESEARCH_GEOMETRY_CHECKPOINT", "DFEE_RESEARCH_POST_FILM_CHECKPOINT",
    "DFEE_RESEARCH_RECENT_PHOTO_CACHE", "DFEE_RESEARCH_PARALLEL_SCAN_BALANCE",
    "DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING"};

// Shipping defaults (every optimization on) or the plain reference path (all off).
void set_optimizations(bool enabled) {
    for (const char* name : kOptimizationFlags) set_env(name, enabled ? "" : "0");
}

std::uint16_t to16(double v) {
    return static_cast<std::uint16_t>(std::lround(std::clamp(v, 0.0, 1.0) * 65535.0));
}

// Deterministic display-referred test scenes (16-bit sRGB TIFF, written BGR).
// 0: grey ramp over colour patches; 1: bright sky with a clipped sun over warm
// ground; 2: low key with a point light (halation).
cv::Mat make_scene(int kind, int width, int height) {
    static const double patches[6][3] = {
        {0.80, 0.20, 0.20}, {0.20, 0.70, 0.25}, {0.20, 0.30, 0.80},
        {0.85, 0.62, 0.50}, {0.45, 0.65, 0.90}, {0.30, 0.45, 0.20}};
    cv::Mat img(height, width, CV_16UC3);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double u = x / static_cast<double>(width - 1);
            const double v = y / static_cast<double>(height - 1);
            double r = 0.0, g = 0.0, b = 0.0;
            if (kind == 0) {
                if (v < 0.5) {
                    r = g = b = u;
                } else {
                    const auto& c = patches[std::min(5, static_cast<int>(u * 6.0))];
                    r = c[0]; g = c[1]; b = c[2];
                }
            } else if (kind == 1) {
                const double sky = 0.75 + 0.25 * (1.0 - v);
                if (v < 0.6) {
                    r = sky * 0.92; g = sky * 0.96; b = std::min(1.0, sky * 1.05);
                } else {
                    r = 0.70 - 0.30 * (v - 0.6); g = 0.55 - 0.25 * (v - 0.6); b = 0.35;
                }
                const double dx = u - 0.7, dy = v - 0.2;
                if (dx * dx + dy * dy < 0.006) { r = g = b = 1.0; }
            } else if (kind == 3) {
                // Fine detail where acutance matters: 3 px stripes above, a 12 px
                // checker below, light hash noise everywhere, on a mid grey.
                const unsigned hash = (static_cast<unsigned>(x) * 73856093u) ^ (static_cast<unsigned>(y) * 19349663u);
                const double noise = static_cast<double>((hash >> 8) & 0xFFu) / 255.0 - 0.5;
                const double stripes = ((x / 3) % 2 == 0) ? 0.08 : -0.08;
                const double checker = (((x / 12) + (y / 12)) % 2 == 0) ? 0.10 : -0.10;
                r = g = b = 0.45 + (v < 0.5 ? stripes : checker) + 0.06 * noise;
                r *= 1.05;
                b *= 0.95;
            } else {
                r = g = b = 0.04 + 0.08 * u * v;
                b += 0.02;
                const double dx = u - 0.3, dy = v - 0.4;
                if (dx * dx + dy * dy < 0.004) { r = 1.0; g = 0.95; b = 0.85; }
            }
            img.at<cv::Vec3w>(y, x) = cv::Vec3w(to16(b), to16(g), to16(r));
        }
    }
    return img;
}

std::filesystem::path write_scene(const std::string& name, int kind, int width, int height) {
    std::filesystem::create_directories(kFixtureDir);
    const auto path = kFixtureDir / ("session_test_" + name + ".tif");
    expect(cv::imwrite(path.string(), make_scene(kind, width, height)), "write fixture " + name);
    return path;
}

// The desktop app's request shape (filmic_v4, explicit grain so no auto-resolution).
dfee::NativePreviewRenderRequest base_request(const std::filesystem::path& file, const std::string& stock) {
    dfee::NativePreviewRenderRequest r;
    r.filename = file.string();
    r.stock = stock;
    r.effect_pipeline_version = "filmic_v4";
    r.exposure_placement = "as_shot";
    r.grain = "Custom";
    r.grain_strength = 0.4F;
    r.grain_size = 0.6F;
    r.grain_roughness = 0.5F;
    return r;
}

struct Recipe {
    std::string name;
    std::string stock;
    std::string print_stock = "none";
    bool geometry = false;
};

std::vector<Recipe> golden_recipes() {
    return {
        {"none", "none"},
        {"portra_400", "portra_400"},
        {"ektar_100", "ektar_100"},
        {"velvia_50", "velvia_50"},
        {"tri_x_400", "tri_x_400"},
        {"cinestill_800t", "cinestill_800t"},
        {"portra_400_print_2383", "portra_400", "kodak_2383"},
        {"portra_400_geometry", "portra_400", "none", true},
    };
}

dfee::NativePreviewRenderRequest recipe_request(const std::filesystem::path& file, const Recipe& recipe) {
    auto r = base_request(file, recipe.stock);
    r.print_stock = recipe.print_stock;
    if (recipe.geometry) {
        r.crop_x = 0.10F; r.crop_y = 0.10F; r.crop_w = 0.80F; r.crop_h = 0.70F;
        r.rotate_quadrant = 1;
        r.flip_h = true;
        r.straighten_deg = 3.5F;
    }
    return r;
}

cv::Mat decode_jpeg(const std::vector<std::uint8_t>& bytes) {
    cv::Mat img = cv::imdecode(bytes, cv::IMREAD_COLOR);
    expect(!img.empty(), "decode preview JPEG");
    return img;
}

struct ImageDiff {
    int max_abs = 0;
    double mean_abs = 0.0;
    bool exact = false;
};

ImageDiff compare_images(const cv::Mat& a, const cv::Mat& b) {
    expect(a.size() == b.size() && a.type() == b.type(), "images have the same size and type");
    cv::Mat diff;
    cv::absdiff(a, b, diff);
    double max_value = 0.0;
    cv::minMaxLoc(diff.reshape(1), nullptr, &max_value);
    const cv::Scalar mean = cv::mean(diff);
    ImageDiff d;
    d.max_abs = static_cast<int>(max_value);
    d.mean_abs = (mean[0] + mean[1] + mean[2]) / 3.0;
    d.exact = d.max_abs == 0;
    return d;
}

struct Scene {
    std::string name;
    int kind;
};

const std::vector<Scene>& golden_scenes() {
    static const std::vector<Scene> scenes = {{"ramp", 0}, {"bright", 1}, {"lowkey", 2}};
    return scenes;
}

// Renders every scene × recipe and either records the decoded preview as the
// reference PNG or compares against it. Returns the number of bit-exact matches.
int run_golden(dfee::EngineSession& session, bool record, const std::filesystem::path& audit = {}) {
    std::filesystem::create_directories(kGoldenDir);
    int exact = 0;
    int total = 0;
    for (const auto& scene : golden_scenes()) {
        const auto file = write_scene(scene.name, scene.kind, 240, 160);
        for (const auto& recipe : golden_recipes()) {
            const auto response = session.render_preview(recipe_request(file, recipe));
            expect(response.ok, "render " + scene.name + "/" + recipe.name + ": " + response.error.detail);
            const cv::Mat image = decode_jpeg(response.jpeg_bytes);
            const auto filename = scene.name + "__" + recipe.name + ".png";
            const bool updated_800t = DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT && recipe.stock == "cinestill_800t";
            const auto reference_dir = updated_800t && audit.empty()
                ? kRepoRoot / "cpp_engine/tests/golden/preview_800t_halation_v3" : kGoldenDir;
            const auto ref_path = reference_dir / filename;
            ++total;
            if (record) {
                std::filesystem::create_directories(reference_dir);
                expect(cv::imwrite(ref_path.string(), image), "write reference " + ref_path.string());
                ++exact;
                continue;
            }
            expect(std::filesystem::exists(ref_path), "reference exists: " + ref_path.string()
                + " (record with DFEE_GOLDEN_RECORD=1)");
            const cv::Mat reference = cv::imread(ref_path.string(), cv::IMREAD_COLOR);
            const auto d = compare_images(image, reference);
            if (!audit.empty()) {
                expect(cv::imwrite((audit / filename).string(), image), "save audit candidate");
                std::cout << "  audit " << filename << ": max " << d.max_abs << ", mean " << d.mean_abs << "\n";
            }
            expect((!audit.empty() && updated_800t) || (d.max_abs <= 8 && d.mean_abs <= 0.5),
                   scene.name + "/" + recipe.name + " drifted from its reference (max " +
                   std::to_string(d.max_abs) + ", mean " + std::to_string(d.mean_abs) + ")");
            if (d.exact) ++exact;
            else std::cout << "  preview delta " << scene.name << "/" << recipe.name
                           << ": max " << d.max_abs << ", mean " << d.mean_abs << "\n";
        }
        std::filesystem::remove(file);
    }
    std::cout << "  golden previews: " << exact << "/" << total << (record ? " recorded" : " bit-exact") << "\n";
    return exact;
}

void test_preview_golden() {
    const char* record_env = std::getenv("DFEE_GOLDEN_RECORD");
    const bool record = record_env != nullptr && std::string(record_env) == "1";
    dfee::EngineSession session(kRepoRoot);
    run_golden(session, record);
}

// Preserve old references while independently checking the intentional .80 -> .84
// Velvia onset correction. Write candidates only to a new audit directory.
void audit_halation_goldens(const std::filesystem::path& directory) {
    expect(!DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT,
           "historical halation audit requires DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=OFF");
    expect(!std::filesystem::exists(directory), "golden audit destination must be new");
    std::filesystem::create_directories(directory);
    dfee::EngineSession session(kRepoRoot);
    for (const auto& scene : golden_scenes()) {
        const auto file = write_scene(scene.name, scene.kind, 240, 160);
        for (const auto& recipe : golden_recipes()) {
            auto request = recipe_request(file, recipe);
            const auto response = session.render_preview(request);
            expect(response.ok, "golden audit renders");
            const auto image = decode_jpeg(response.jpeg_bytes);
            const auto name = scene.name + "__" + recipe.name + ".png";
            const auto reference = cv::imread((kGoldenDir / name).string(), cv::IMREAD_COLOR);
            const auto diff = compare_images(image, reference);
            std::cout << "  audit " << name << ": max=" << diff.max_abs << " mean=" << diff.mean_abs << '\n';
            if (recipe.stock == "velvia_50") {
                // Reproduce the previously clipped .80 onset without changing the
                // renderer, profile, strength, grain seed or golden tolerance.
                request.halation_threshold = 50.0F + (0.80F - 0.84F) / 0.0034F;
                const auto legacy = session.render_preview(request);
                expect(legacy.ok, "legacy-onset audit renders");
                const auto legacy_diff = compare_images(decode_jpeg(legacy.jpeg_bytes), reference);
                expect(legacy_diff.exact, "previous Velvia reference is reproduced exactly at old clipped onset");
                expect(cv::imwrite((directory / name).string(), image), "write audited Velvia candidate");
            } else {
                expect(diff.exact, "unaffected default golden must remain byte-exact");
            }
        }
        std::filesystem::remove(file);
    }
}

// A session over a private copy of the profiles, so a test can touch files.
std::filesystem::path make_profile_root() {
    const auto root = std::filesystem::temp_directory_path() / "dfee_session_profile_root";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "profiles");
    for (const char* dir : {"stocks", "print_stocks"}) {
        std::filesystem::copy(kRepoRoot / "profiles" / dir, root / "profiles" / dir,
                              std::filesystem::copy_options::recursive);
    }
    return root;
}

void test_light_character_tiff_is_noop() {
    // A TIFF carries no shooting-light data: Light character must not change it.
    const auto root = make_profile_root();
    const auto file = write_scene("light_character_tiff", 0, 240, 160);
    dfee::EngineSession session(root);
    auto request = base_request(file, "portra_400");
    request.effect_pipeline_version = "filmic_v4";
    request.scene_analysis_version = 2;
    const auto plain = session.render_preview(request);
    request.light_character = 100.0F;
    const auto lit = session.render_preview(request);
    expect(plain.ok && lit.ok, "light character TIFF renders");
    expect(plain.jpeg_bytes == lit.jpeg_bytes, "light character leaves a TIFF unchanged");
    std::cout << "test_light_character_tiff_is_noop passed\n";
}

void test_profile_cache() {
    const auto root = make_profile_root();
    const auto file = write_scene("profile_cache", 0, 240, 160);
    {
        dfee::EngineSession session(root);
        auto request = base_request(file, "portra_400");
        expect(session.render_preview(request).ok, "first render");
        expect(session.cache_state().cache.profile_loads == 1, "portra parsed once");
        expect(session.render_preview(request).ok, "second render");
        expect(session.cache_state().cache.profile_loads == 1, "second render reuses the parsed profile");
        request.print_stock = "kodak_2383";
        expect(session.render_preview(request).ok, "render with print");
        expect(session.cache_state().cache.profile_loads == 2, "print stock parsed once");
        expect(session.cache_state().cache.profile_cache_entries == 2, "two cached profiles");
        const auto yaml = root / "profiles" / "stocks" / "portra_400.yaml";
        std::filesystem::last_write_time(yaml, std::filesystem::last_write_time(yaml) + std::chrono::seconds(5));
        expect(session.render_preview(request).ok, "render after edit");
        expect(session.cache_state().cache.profile_loads == 3, "an edited profile is re-read");
    }
    {
        auto request = base_request(file, "portra_400");
        request.scene_analysis_version = 2;
        request.grain_strength = 0;
        dfee::EngineSession before(root);
        const auto plain = before.render_preview(request);
        expect(plain.ok, "stock character baseline");
        request.profile_strength = 0;
        const auto zero_before = before.render_preview(request);
        expect(zero_before.ok, "zero-strength stock character baseline");
        const auto yaml = root / "profiles" / "stocks" / "portra_400.yaml";
        std::ofstream stream(yaml, std::ios::app);
        stream << "\nauthored_character:\n  default_edit_json: '{\"version\":2,\"palette\":{\"red\":{\"chroma\":0.35}}}'\n";
        stream.close();
        dfee::EngineSession after(root);
        const auto zero_after = after.render_preview(request);
        expect(zero_after.ok, "stock character zero render: " + zero_after.error.detail);
        expect(zero_before.jpeg_bytes == zero_after.jpeg_bytes,
            "zero profile strength bypasses authored stock character");
        request.profile_strength = 100;
        const auto authored = after.render_preview(request);
        expect(authored.ok && authored.jpeg_bytes != plain.jpeg_bytes,
            "authored stock character affects v2 rendering");
        request.film_character_edit = R"({"version":2,"palette":{"blue":{"chroma":0.2}}})";
        const auto edited = after.render_preview(request);
        expect(edited.ok && edited.jpeg_bytes != authored.jpeg_bytes,
            "user character edit remains active after the authored stock character");
        dfee::NativeExportRequest export_request;
        static_cast<dfee::NativePreviewRenderRequest&>(export_request) = request;
        export_request.export_format = "png16";
        export_request.output_path = root / "authored_character.png";
        const auto exported = after.export_image(export_request);
        expect(exported.ok, "authored stock character export: " + exported.error.detail);
        cv::Mat export8;
        cv::imread(export_request.output_path.string(), cv::IMREAD_UNCHANGED).convertTo(export8, CV_8UC3, 1.0 / 257.0);
        expect(compare_images(decode_jpeg(edited.jpeg_bytes), export8).mean_abs < 3.0,
            "stock and user character stages agree between preview and export");
    }
    std::filesystem::remove(file);
    std::filesystem::remove_all(root);
}

cv::Mat proxy_to_bgr(const dfee::NativeLookProxyResponse& proxy) {
    expect(proxy.width > 0 && proxy.height > 0, "proxy has a size");
    expect(proxy.rgb8.size() == static_cast<std::size_t>(proxy.width) * proxy.height * 3, "proxy rgb8 is width*height*3");
    cv::Mat rgb(proxy.height, proxy.width, CV_8UC3, const_cast<std::uint8_t*>(proxy.rgb8.data()));
    cv::Mat bgr;
    cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
    return bgr;
}

// The preview, area-downscaled to the proxy's size: what a tile should look like.
cv::Mat preview_at(dfee::EngineSession& session, const dfee::NativePreviewRenderRequest& request, cv::Size size) {
    const auto preview = session.render_preview(request);
    expect(preview.ok, "preview renders: " + preview.error.detail);
    cv::Mat small;
    cv::resize(decode_jpeg(preview.jpeg_bytes), small, size, 0, 0, cv::INTER_AREA);
    return small;
}

dfee::NativeLookProxyRequest proxy_request(const dfee::NativePreviewRenderRequest& look) {
    dfee::NativeLookProxyRequest r;
    r.look = look;
    r.max_edge = 256;
    return r;
}

// Grain is off in proxies, so compare against a grain-free preview.
dfee::NativePreviewRenderRequest grain_free(dfee::NativePreviewRenderRequest r) {
    r.grain_strength = 0.0F;
    return r;
}

void test_proxy_matches_preview() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy", 0, 1200, 800);
    for (const std::string stock : {"none", "portra_400", "tri_x_400", "velvia_50"}) {
        const auto look = grain_free(base_request(file, stock));
        const auto proxy = session.render_look_proxy(proxy_request(look));
        expect(proxy.ok, "proxy " + stock + ": " + proxy.error.detail);
        expect(std::max(proxy.width, proxy.height) == 256, "proxy " + stock + " fits 256");
        const auto d = compare_images(proxy_to_bgr(proxy), preview_at(session, look, {proxy.width, proxy.height}));
        std::cout << "  proxy vs preview " << stock << ": mean " << d.mean_abs << ", max " << d.max_abs << "\n";
        expect(d.mean_abs <= 6.0, "proxy " + stock + " looks like the preview (mean " + std::to_string(d.mean_abs) + ")");
    }
    std::filesystem::remove(file);
}

void test_detail_preview_grain() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("detail_grain", 0, 2400, 1600);
    dfee::NativeLookProxyRequest detail;
    detail.look = base_request(file, "portra_400");
    detail.look.grain_strength = 2.0F;
    detail.look.grain_size = 2.0F;
    detail.look.grain_roughness = 1.0F;
    detail.max_edge = 2048;
    detail.include_grain = true;
    detail.use_draft_source = true;
    const auto on = session.render_look_proxy(detail);
    expect(on.ok && std::max(on.width, on.height) == 2048,
           "detail preview uses decoded pixels beyond the 1024px analysis image");
    detail.look.grain_strength = 0.0F;
    const auto off = session.render_look_proxy(detail);
    expect(off.ok, "detail grain-off renders");
    const auto difference = compare_images(proxy_to_bgr(on), proxy_to_bgr(off));
    std::cout << "  detail extreme-grain mean RGB difference: " << difference.mean_abs << "\n";
    expect(difference.mean_abs > 2.0, "extreme grain remains visible in lossless detail pixels");
    detail.look.grain_strength = 2.0F;
    detail.use_draft_source = false;
    const auto thumbnail_source = session.render_look_proxy(detail);
    expect(thumbnail_source.ok && std::max(thumbnail_source.width, thumbnail_source.height) == 1024,
           "ordinary proxy source stays at analysis resolution");
    detail.use_draft_source = true;
    const auto repeated = session.render_look_proxy(detail);
    expect(repeated.ok && repeated.rgb8 == on.rgb8,
           "detail cache source kind is isolated and deterministic");
    std::filesystem::remove(file);
}

void test_post_bloom_reference() {
    // References captured from the pre-BLOOM-01 executable, not this renderer.
    for (const int width : {512, 2048}) {
        const int height = width * 2 / 3;
        const auto fixture = kFixtureDir / ("session_test_post_bloom_" + std::to_string(width) + ".tif");
        cv::Mat source(height, width, CV_16UC3);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const float ramp = static_cast<float>(x) / (width - 1);
                source.at<cv::Vec3w>(y, x) = y < height / 2
                    ? cv::Vec3w(ramp * 65535, ramp * 65535, ramp * 65535)
                    : cv::Vec3w(x % 67 < 4 ? 65535 : 12000,
                        y % 53 < 4 ? 65535 : 18000, 60000);
            }
        expect(cv::imwrite(fixture.string(), source), "write post-bloom fixture");
        source.release();
        dfee::EngineSession session(kRepoRoot);
        dfee::NativeLookProxyRequest request;
        request.look.filename = fixture.string();
        request.look.stock = "none";
        request.look.effect_pipeline_version = "filmic_v4";
        request.look.scene_analysis_version = 2;
        request.max_edge = width;
        request.use_draft_source = true;
        const auto off = session.render_look_proxy(request);
        expect(off.ok, "bloom-off reference renders");
        request.look.bloom = 100;
        const auto rendered = session.render_look_proxy(request);
        expect(rendered.ok, "post-bloom reference renders");
        const auto reference = cv::imread((kRepoRoot / "cpp_engine/tests/golden/post_bloom_v1" /
            (std::to_string(width) + "_bloom_100.png")).string(), cv::IMREAD_COLOR);
        expect(!reference.empty(), "frozen post-bloom reference exists");
        expect(compare_images(proxy_to_bgr(rendered), reference).exact,
            "streamed bloom must preserve the pre-optimization pixels exactly");
        request.look.bloom = 0;
        const auto repeated_off = session.render_look_proxy(request);
        expect(repeated_off.ok && repeated_off.rgb8 == off.rgb8,
            "read-only bloom input view must not mutate the cached source");
        request.look.bloom = 100;
        const auto repeated_on = session.render_look_proxy(request);
        expect(repeated_on.ok && repeated_on.rgb8 == rendered.rgb8,
            "repeated bloom renders must remain deterministic");
        std::filesystem::remove(fixture);
    }
}

void test_proxy_geometry_framing() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy_geometry", 1, 1200, 800);
    auto look = grain_free(base_request(file, "portra_400"));
    look.crop_x = 0.1F; look.crop_y = 0.2F; look.crop_w = 0.5F; look.crop_h = 0.7F;
    look.rotate_quadrant = 1;
    const auto proxy = session.render_look_proxy(proxy_request(look));
    expect(proxy.ok, "geometry proxy: " + proxy.error.detail);
    const auto preview = decode_jpeg(session.render_preview(look).jpeg_bytes);
    const double proxy_aspect = static_cast<double>(proxy.width) / proxy.height;
    const double preview_aspect = static_cast<double>(preview.cols) / preview.rows;
    expect(std::abs(proxy_aspect - preview_aspect) < 0.03, "proxy framing follows the crop and rotation");
    std::filesystem::remove(file);
}

void test_proxy_follows_the_photo() {
    dfee::EngineSession session(kRepoRoot);
    const auto file_a = write_scene("proxy_a", 0, 1200, 800);
    const auto file_b = write_scene("proxy_b", 2, 1200, 800);
    expect(session.render_look_proxy(proxy_request(grain_free(base_request(file_a, "portra_400")))).ok, "proxy A");
    const auto look_b = grain_free(base_request(file_b, "portra_400"));
    const auto proxy_b = session.render_look_proxy(proxy_request(look_b));
    expect(proxy_b.ok, "proxy B");
    const auto d = compare_images(proxy_to_bgr(proxy_b), preview_at(session, look_b, {proxy_b.width, proxy_b.height}));
    expect(d.mean_abs <= 6.0, "photo B's proxy is photo B (mean " + std::to_string(d.mean_abs) + ")");
    std::filesystem::remove(file_a);
    std::filesystem::remove(file_b);
}

void test_proxy_errors() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy_errors", 0, 600, 400);
    const auto bad_stock = session.render_look_proxy(proxy_request(base_request(file, "no_such_stock")));
    expect(!bad_stock.ok && bad_stock.error.code == "PROFILE_LOAD_FAILED", "unknown stock is a profile error");
    auto tiny = proxy_request(base_request(file, "portra_400"));
    tiny.max_edge = 4;
    const auto too_small = session.render_look_proxy(tiny);
    expect(!too_small.ok && too_small.error.code == "PROXY_SIZE_INVALID", "max_edge below 16 is refused");
    std::filesystem::remove(file);
}

void test_proxy_speed_and_preview_untouched() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy_speed", 0, 1800, 1200);
    expect(session.render_look_proxy(proxy_request(base_request(file, "portra_400"))).ok, "warm-up proxy");
    for (int version : {1, 2}) {
        std::vector<double> ms;
        for (const auto& recipe : golden_recipes()) {
            auto request = recipe_request(file, recipe);
            request.scene_analysis_version = version;
            const auto start = std::chrono::steady_clock::now();
            const auto proxy = session.render_look_proxy(proxy_request(request));
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            expect(proxy.ok, "proxy " + recipe.name);
        }
        std::sort(ms.begin(), ms.end());
        const double p50 = ms[ms.size() / 2];
        std::cout << "  proxy v" << version << " p50 " << p50 << " ms (target <= 60), max " << ms.back() << " ms\n";
        expect(p50 <= 250.0, "proxy p50 within 250 ms");
    }
    expect(session.cache_state().cache.proxy_source_cached, "proxy source is cached");
    std::filesystem::remove(file);
    // Proxies must not disturb previews: the golden references still match.
    run_golden(session, false);
}

// The same file rewritten on disk (e.g. a Lightroom save-back) and decoded again:
// its tiles must show the new pixels, not the old cached downscale.
void test_proxy_refreshes_after_redecode() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy_redecode", 0, 1200, 800);
    const auto look = grain_free(base_request(file, "portra_400"));
    expect(session.render_look_proxy(proxy_request(look)).ok, "proxy before rewrite");
    expect(cv::imwrite(file.string(), make_scene(2, 1200, 800)), "rewrite fixture");
    // A tiny cache budget evicts the draft and preview after this render, as an export
    // or memory pressure does; the next request re-reads the rewritten file.
#if defined(_WIN32)
    expect(_putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "1") == 0, "set cache budget");
#else
    expect(setenv("DFEE_NATIVE_CACHE_BUDGET_MB", "1", 1) == 0, "set cache budget");
#endif
    expect(session.render_preview(look).ok, "render that triggers eviction");
#if defined(_WIN32)
    expect(_putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "") == 0, "clear cache budget");
#else
    unsetenv("DFEE_NATIVE_CACHE_BUDGET_MB");
#endif
    expect(!session.cache_state().cache.draft_decode_cached, "draft was evicted");
    const auto proxy = session.render_look_proxy(proxy_request(look));
    expect(proxy.ok, "proxy after rewrite");
    const auto d = compare_images(proxy_to_bgr(proxy), preview_at(session, look, {proxy.width, proxy.height}));
    expect(d.mean_abs <= 6.0, "proxy shows the rewritten file (mean " + std::to_string(d.mean_abs) + ")");
    std::filesystem::remove(file);
}

// A proxy is ~1/4 of the preview's size: fixed-pixel detail shaping must scale with
// it, or tiles over-state sharpening on textured photos.
void test_proxy_fidelity_textured() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_scene("proxy_texture", 3, 1600, 1066);
    auto look = grain_free(base_request(file, "portra_400"));
    look.sharpness = 1.0F;
    auto scaled = proxy_request(look);
    auto unscaled = proxy_request(look);
    unscaled.scale_pixel_effects = false;
    const auto proxy_scaled = session.render_look_proxy(scaled);
    const auto proxy_unscaled = session.render_look_proxy(unscaled);
    expect(proxy_scaled.ok && proxy_unscaled.ok, "textured proxies render");
    const cv::Mat preview = preview_at(session, look, {proxy_scaled.width, proxy_scaled.height});
    const auto d_scaled = compare_images(proxy_to_bgr(proxy_scaled), preview);
    const auto d_unscaled = compare_images(proxy_to_bgr(proxy_unscaled), preview);
    std::cout << "  textured proxy vs preview: scaled mean " << d_scaled.mean_abs
              << ", unscaled mean " << d_unscaled.mean_abs << "\n";
    expect(d_scaled.mean_abs < d_unscaled.mean_abs, "scaling pixel effects brings tiles closer to the preview");
    expect(d_scaled.mean_abs <= 6.0, "textured proxy looks like the preview");
    std::filesystem::remove(file);
}

// The desktop app picks the file and keeps no JSON report beside the photo; the
// Python/server callers keep today's report. No temp file survives an export.
void test_export_destination_and_report() {
    const auto file = write_scene("export", 0, 240, 160);
    const auto out_dir = std::filesystem::temp_directory_path() / "dfee_session_export_test";
    std::filesystem::remove_all(out_dir);
    std::filesystem::create_directories(out_dir);
    const auto report = file.parent_path() / (file.stem().string() + "_portra_400_report.json");
    std::filesystem::remove(report);
    dfee::EngineSession session(kRepoRoot);

    dfee::NativeExportRequest r;
    static_cast<dfee::NativePreviewRenderRequest&>(r) = base_request(file, "portra_400");
    r.export_format = "jpeg";
    r.output_path = out_dir / "chosen name.jpg";
    r.write_report = false;
    auto res = session.export_image(r);
    expect(res.ok, "export to a chosen path: " + res.error.detail);
    expect(std::filesystem::exists(out_dir / "chosen name.jpg"), "file lands at output_path");
    expect(!std::filesystem::exists(report), "no report when write_report=false");
    const cv::Mat img = cv::imread((out_dir / "chosen name.jpg").string(), cv::IMREAD_UNCHANGED);
    expect(img.cols == 240 && img.rows == 160, "full-size export");

    r.write_report = true;
    res = session.export_image(r);
    expect(res.ok, "second export: " + res.error.detail);
    expect(std::filesystem::exists(report), "report still written by default");
    std::ifstream report_file(report);
    const auto payload = nlohmann::json::parse(report_file);
    const auto& features = payload.at("feature_summary");
    expect(features.at("measurement_contract").at("schema_version") == 2, "analysis report schema");
    expect(features.at("measurement_contract").at("light_domain") == "rendered_linear", "TIFF provenance");
    expect(features.at("measurement_contract").at("sensor_headroom_known") == false, "sensor headroom stays unknown");
    const auto& occupancy = features.at("joint_color_exposure").at("occupancy");
    double mass = 0.0;
    for (const auto& value : occupancy) mass += value.get<double>();
    expect(std::abs(mass - 1.0) < 1.0e-4, "serialized joint histogram conserves mass");
    report_file.close();
    for (const auto& e : std::filesystem::directory_iterator(out_dir)) {
        expect(e.path().filename().string().find(".dfee-writing-") == std::string::npos,
               "no temp file left: " + e.path().string());
    }
    std::filesystem::remove(report);
    std::filesystem::remove_all(out_dir);
    std::filesystem::remove(file);
}

// The desktop app lets people pick any folder and type any name: a folder and file
// name outside the system code page (here Japanese) must export like any other.
void test_export_unicode_destination() {
    const auto file = write_scene("export_unicode", 0, 240, 160);
    const auto out_dir = std::filesystem::temp_directory_path() / std::filesystem::path(u8"dfee_写真");
    std::filesystem::remove_all(out_dir);
    std::filesystem::create_directories(out_dir);
    const auto target = out_dir / std::filesystem::path(u8"東京 ロール.jpg");
    dfee::EngineSession session(kRepoRoot);

    dfee::NativeExportRequest r;
    static_cast<dfee::NativePreviewRenderRequest&>(r) = base_request(file, "portra_400");
    r.export_format = "jpeg";
    r.output_path = target;
    r.write_report = false;
    dfee::NativeExportResponse res;
    try {
        res = session.export_image(r);
    } catch (const std::exception& ex) {
        expect(false, std::string("unicode export threw: ") + ex.what());
    }
    expect(res.ok, "unicode export: " + res.error.code);
    expect(std::filesystem::exists(target), "file lands at the unicode path");
    expect(res.output_path == target, "response reports the unicode path");
    for (const auto& e : std::filesystem::directory_iterator(out_dir)) {
        expect(e.path().filename().wstring().find(L".dfee-writing-") == std::wstring::npos, "no temp file left");
    }
    std::filesystem::remove_all(out_dir);
    std::filesystem::remove(file);
}

// Color mixer, Lightroom-style: bands sit at the named hues of the ordinary hue wheel,
// greys never move, hue nudges a color towards its neighbour, and only the chosen
// band responds. Scene: nine flat patches (grey, then the eight band colors).
struct HsvSample { double h, s, v; };

const std::vector<std::array<double, 3>>& mixer_patches() {
    static const std::vector<std::array<double, 3>> p{
        {0.50, 0.50, 0.50},   // grey
        {0.80, 0.15, 0.15},   // red
        {0.85, 0.48, 0.15},   // orange
        {0.82, 0.78, 0.18},   // yellow
        {0.20, 0.70, 0.22},   // green
        {0.18, 0.72, 0.72},   // aqua
        {0.18, 0.28, 0.82},   // blue
        {0.50, 0.22, 0.80},   // purple
        {0.80, 0.20, 0.70},   // magenta
    };
    return p;
}

std::filesystem::path write_mixer_scene() {
    const auto& p = mixer_patches();
    const int cell = 40;
    cv::Mat img(cell, cell * static_cast<int>(p.size()), CV_16UC3);
    for (int i = 0; i < static_cast<int>(p.size()); ++i) {
        img(cv::Rect(i * cell, 0, cell, cell)).setTo(cv::Scalar(to16(p[i][2]), to16(p[i][1]), to16(p[i][0])));
    }
    std::filesystem::create_directories(kFixtureDir);
    const auto path = kFixtureDir / "session_test_mixer.tif";
    expect(cv::imwrite(path.string(), img), "write mixer scene");
    return path;
}

// HSV (hue in degrees) of each patch centre in a rendered preview.
std::vector<HsvSample> mixer_samples(dfee::EngineSession& session, const dfee::NativePreviewRenderRequest& r) {
    const auto& p = mixer_patches();
    const cv::Mat bgr = preview_at(session, r, {40 * static_cast<int>(p.size()), 40});
    std::vector<HsvSample> out;
    for (int i = 0; i < static_cast<int>(p.size()); ++i) {
        const cv::Vec3b c = bgr.at<cv::Vec3b>(20, i * 40 + 20);
        const double b = c[0] / 255.0, g = c[1] / 255.0, rr = c[2] / 255.0;
        const double mx = std::max({rr, g, b}), mn = std::min({rr, g, b}), d = mx - mn;
        double h = 0.0;
        if (d > 1e-6) {
            if (mx == rr) h = 60.0 * std::fmod((g - b) / d, 6.0);
            else if (mx == g) h = 60.0 * ((b - rr) / d + 2.0);
            else h = 60.0 * ((rr - g) / d + 4.0);
            if (h < 0.0) h += 360.0;
        }
        out.push_back({h, mx > 0.0 ? d / mx : 0.0, mx});
    }
    return out;
}

double hue_delta(double from, double to) {
    double d = std::fmod(to - from + 540.0, 360.0) - 180.0;
    return d;
}

void test_color_mixer_like_lightroom() {
    dfee::EngineSession session(kRepoRoot);
    const auto file = write_mixer_scene();
    auto base = grain_free(base_request(file, "none"));
    const auto ref = mixer_samples(session, base);
    enum { kGrey, kRed, kOrange, kYellow, kGreen, kAqua, kBlue, kPurple, kMagenta };

    auto yellow_desat = base;
    yellow_desat.hsl_yellow_s = -100.0F;
    const auto ys = mixer_samples(session, yellow_desat);
    std::cout << "  mixer yellow -100 sat: yellow " << ref[kYellow].s << " -> " << ys[kYellow].s << "\n";
    expect(ys[kYellow].s < ref[kYellow].s * 0.25, "Yellow saturation -100 greys out yellow");
    expect(std::abs(ys[kBlue].s - ref[kBlue].s) < 0.03 && std::abs(hue_delta(ref[kBlue].h, ys[kBlue].h)) < 3.0,
           "Yellow saturation leaves blue alone");

    auto yellow_hue = base;
    yellow_hue.hsl_yellow_h = 100.0F;
    const auto yh = mixer_samples(session, yellow_hue);
    std::cout << "  mixer yellow +100 hue: " << ref[kYellow].h << " -> " << yh[kYellow].h << "\n";
    expect(hue_delta(ref[kYellow].h, yh[kYellow].h) > 15.0, "Yellow hue +100 moves yellow towards green");
    expect(std::abs(hue_delta(ref[kRed].h, yh[kRed].h)) < 3.0, "Yellow hue leaves red alone");

    auto red_hue = base;
    red_hue.hsl_red_h = 100.0F;
    const auto rh = mixer_samples(session, red_hue);
    expect(hue_delta(ref[kRed].h, rh[kRed].h) > 8.0, "Red hue +100 moves red towards orange");

    auto orange_lum = base;
    orange_lum.hsl_orange_l = 100.0F;
    const auto ol = mixer_samples(session, orange_lum);
    std::cout << "  mixer orange +100 lum: grey " << ref[kGrey].v << " -> " << ol[kGrey].v
              << ", orange " << ref[kOrange].v << " -> " << ol[kOrange].v << "\n";
    expect(std::abs(ol[kGrey].v - ref[kGrey].v) < 0.01, "Orange luminance leaves grey alone");
    expect(ol[kOrange].v > ref[kOrange].v + 0.03, "Orange luminance +100 brightens orange");

    auto green_desat = base;
    green_desat.hsl_green_s = -100.0F;
    const auto gs = mixer_samples(session, green_desat);
    expect(gs[kGreen].s < ref[kGreen].s * 0.25, "Green saturation -100 greys out green");
    expect(std::abs(gs[kYellow].s - ref[kYellow].s) < 0.05, "Green saturation leaves yellow alone");
    std::filesystem::remove(file);
}

dfee::NativePreviewRenderRequest develop_scan_request(const std::filesystem::path& file) {
    auto request = grain_free(base_request(file, "portra_400"));
    request.scene_analysis_version = 2;
    request.halation = "Off";
    return request;
}

void set_develop_scan_look(dfee::NativePreviewRenderRequest& r) {
    r.scan_auto = true;
    r.scan_punch = 40.0F;
    r.scan_fade = 30.0F;
    r.scan_color = 30.0F;
    r.scan_palette = -50.0F;
    r.scan_balance_warmth = 20.0F;
}

void test_develop_scan_session_identity_and_effect() {
    const auto file = write_scene("develop_scan_identity", 0, 240, 160);
    dfee::EngineSession session(kRepoRoot);
    const auto plain_request = develop_scan_request(file);
    auto neutral_request = plain_request;
    neutral_request.scan_auto = false;
    neutral_request.scan_punch = neutral_request.scan_highlights = neutral_request.scan_shadows = 0.0F;
    neutral_request.scan_fade = neutral_request.scan_color = neutral_request.scan_palette = 0.0F;
    neutral_request.scan_balance_warmth = neutral_request.scan_balance_tint = 0.0F;
    neutral_request.scan_fade_color = "stock";
    const auto plain = session.render_preview(plain_request);
    const auto neutral = session.render_preview(neutral_request);
    expect(plain.ok && neutral.ok, "develop scan identity renders");
    expect(plain.jpeg_bytes == neutral.jpeg_bytes, "neutral Develop & Scan is an exact bypass");
    auto punchy = plain_request;
    punchy.scan_punch = 60.0F;
    const auto punched = session.render_preview(punchy);
    expect(punched.ok, "punch renders: " + punched.error.detail);
    const auto diff = compare_images(decode_jpeg(plain.jpeg_bytes), decode_jpeg(punched.jpeg_bytes));
    std::cout << "  develop scan punch 60: mean " << diff.mean_abs << ", max " << diff.max_abs << '\n';
    expect(diff.mean_abs > 1.0, "scan_punch must change the render");
    std::filesystem::remove(file);
    std::cout << "test_develop_scan_session_identity_and_effect passed\n";
}

// The preview reports Auto scan's grey balance in Scan color units, so the pad can mark it.
void test_scan_auto_balance_reported() {
    const auto file = write_scene("scan_auto_balance", 0, 160, 120);
    dfee::EngineSession session(kRepoRoot);
    auto request = develop_scan_request(file);
    request.scan_auto = false;
    const auto off = session.render_preview(request);
    expect(off.ok && !off.scan_auto_balance.measured, "no Auto scan, no reported balance");
    request.scan_auto = true;
    const auto on = session.render_preview(request);
    expect(on.ok && on.scan_auto_balance.measured, "Auto scan reports its balance");
    expect(std::abs(on.scan_auto_balance.warmth) <= 67.0F && std::abs(on.scan_auto_balance.tint) <= 67.0F,
           "reported balance stays within Auto scan's clamp");
    request.scan_balance_warmth = 40.0F;
    const auto manual = session.render_preview(request);
    expect(std::abs(manual.scan_auto_balance.warmth - on.scan_auto_balance.warmth) < 1e-4F,
           "the manual Scan color does not move the Auto point");
    // Auto's levels in Black point / White point units (0..100), unmoved by the offsets.
    expect(on.scan_auto_balance.black >= 0.0F && on.scan_auto_balance.black <= 100.0F &&
               on.scan_auto_balance.white >= 0.0F && on.scan_auto_balance.white <= 100.0F,
           "Auto's black and white points are reported in slider units");
    request.scan_black = 30.0F;
    request.scan_white = -20.0F;
    const auto levels = session.render_preview(request);
    expect(levels.ok && std::abs(levels.scan_auto_balance.black - on.scan_auto_balance.black) < 1e-4F &&
               std::abs(levels.scan_auto_balance.white - on.scan_auto_balance.white) < 1e-4F,
           "Black point / White point do not move Auto's levels");
    expect(levels.jpeg_bytes != on.jpeg_bytes, "Black point / White point change the picture");
    std::filesystem::remove(file);
    std::cout << "test_scan_auto_balance_reported passed\n";
}

// Slides (reversal stage, Kodachrome 64): the film exposure shows instead of being printed
// back, Auto scan sets levels but keeps the slide's colour, and export matches the preview.
void test_reversal_slide_session() {
    const auto file = write_scene("reversal_slide", 0, 160, 120);
    dfee::EngineSession session(kRepoRoot);
    const auto request_for = [&](const std::string& stock, float ev) {
        auto r = develop_scan_request(file);
        r.stock = stock;
        r.effect_pipeline_version = "filmic_v5";
        r.scan_auto = true;
        r.film_exposure_ev = ev;
        return r;
    };
    const auto mean_of = [](const auto& result) {
        const auto m = cv::mean(decode_jpeg(result.jpeg_bytes));
        return (m[0] + m[1] + m[2]) / 3.0;
    };
    const auto slide0 = session.render_preview(request_for("kodachrome_64", 0.0F));
    const auto slide1 = session.render_preview(request_for("kodachrome_64", 1.0F));
    const auto neg0 = session.render_preview(request_for("portra_400", 0.0F));
    const auto neg1 = session.render_preview(request_for("portra_400", 1.0F));
    expect(slide0.ok && slide1.ok && neg0.ok && neg1.ok, "slide and negative render");
    std::cout << "  +1 EV mean change: slide " << mean_of(slide1) - mean_of(slide0)
              << ", negative " << mean_of(neg1) - mean_of(neg0) << '\n';
    expect(mean_of(slide1) - mean_of(slide0) > 12.0, "a slide a stop over is thinner and brighter");
    expect(std::abs(mean_of(neg1) - mean_of(neg0)) < 6.0, "a negative a stop over is printed back");
    expect(slide1.scan_auto_balance.measured && slide1.scan_auto_balance.warmth == 0.0F &&
               slide1.scan_auto_balance.tint == 0.0F && slide1.scan_auto_balance.print_back_ev == 0.0F,
           "Auto scan keeps a slide's colour and does not print it back");
    expect(neg1.scan_auto_balance.print_back_ev > 0.5F, "Auto scan prints a negative back");

    const auto output = kFixtureDir / "session_test_reversal_slide_output.png";
    auto look = request_for("kodachrome_64", 0.5F);
    auto proxy_req = proxy_request(look);
    proxy_req.max_edge = 160;
    const auto proxy = session.render_look_proxy(proxy_req);
    expect(proxy.ok, "slide proxy: " + proxy.error.detail);
    dfee::NativeExportRequest export_request;
    static_cast<dfee::NativePreviewRenderRequest&>(export_request) = look;
    export_request.export_format = "png16";
    export_request.output_path = output;
    const auto exported = session.export_image(export_request);
    expect(exported.ok, "slide export: " + exported.error.detail);
    cv::Mat exported8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
    const auto diff = compare_images(proxy_to_bgr(proxy), exported8);
    std::cout << "  slide preview/export: mean " << diff.mean_abs << ", max " << diff.max_abs << '\n';
    expect(diff.mean_abs < 1.0 && diff.max_abs <= 8, "slide preview/export agreement");
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::filesystem::remove(file);
    std::cout << "test_reversal_slide_session passed\n";
}

void test_develop_scan_preview_export_parity() {
    const auto file = write_scene("develop_scan_parity", 0, 128, 96);
    const auto output = kFixtureDir / "session_test_develop_scan_output.png";
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    set_develop_scan_look(look);
    auto proxy_req = proxy_request(look);
    proxy_req.max_edge = 128;
    const auto proxy = session.render_look_proxy(proxy_req);
    expect(proxy.ok, "develop scan proxy: " + proxy.error.detail);
    dfee::NativeExportRequest export_request;
    static_cast<dfee::NativePreviewRenderRequest&>(export_request) = look;
    export_request.export_format = "png16";
    export_request.output_path = output;
    const auto exported = session.export_image(export_request);
    expect(exported.ok, "develop scan export: " + exported.error.detail);
    cv::Mat exported8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
    const auto diff = compare_images(proxy_to_bgr(proxy), exported8);
    std::cout << "  develop scan preview/export: mean " << diff.mean_abs << ", max " << diff.max_abs << '\n';
    expect(diff.mean_abs < 1.0 && diff.max_abs <= 8, "Develop & Scan preview/export agreement");
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::filesystem::remove(file);
    std::cout << "test_develop_scan_preview_export_parity passed\n";
}

void test_develop_scan_crop_uses_full_frame() {
    const auto file = write_scene("develop_scan_crop", 0, 480, 320);
    dfee::EngineSession session(kRepoRoot);
    auto full = develop_scan_request(file);
    set_develop_scan_look(full);
    auto cropped = full;
    cropped.crop_x = 0.0F; cropped.crop_y = 0.0F; cropped.crop_w = 0.5F; cropped.crop_h = 1.0F;
    const auto a = session.render_preview(full);
    const auto b = session.render_preview(cropped);
    expect(a.ok && b.ok, "develop scan crop renders");
    const cv::Mat whole = decode_jpeg(a.jpeg_bytes);
    const cv::Mat left = whole(cv::Rect(0, 0, whole.cols / 2, whole.rows)).clone();
    cv::Mat part;
    cv::resize(decode_jpeg(b.jpeg_bytes), part, left.size(), 0, 0, cv::INTER_AREA);
    const auto diff = compare_images(left, part);
    std::cout << "  develop scan crop vs full frame: mean " << diff.mean_abs << ", max " << diff.max_abs << '\n';
    expect(diff.mean_abs < 1.0, "a crop keeps the full-frame Auto scan baseline");
    std::filesystem::remove(file);
    std::cout << "test_develop_scan_crop_uses_full_frame passed\n";
}

void test_analysis_v2_exposure_and_export() {
    const auto original = kFixtureDir / "session_test_analysis_v2.tif";
    const auto doubled = kFixtureDir / "session_test_analysis_v2_doubled.tif";
    const auto output = kFixtureDir / "session_test_analysis_v2_output.png";
    const auto report = kFixtureDir / "session_test_analysis_v2_portra_400_report.json";
    struct Cleanup {
        std::array<std::filesystem::path, 4> paths;
        ~Cleanup() { for (const auto& path : paths) { std::error_code error; std::filesystem::remove(path, error); } }
    } cleanup{{original, doubled, output, report}};
    for (int variant = 0; variant < 2; ++variant) {
        cv::Mat image(96, 128, CV_16UC3);
        for (int y = 0; y < image.rows; ++y) {
            for (int x = 0; x < image.cols; ++x) {
                const float base = 0.025F + 0.10F * x / (image.cols - 1);
                const float gain = variant == 0 ? 1.0F : 2.0F;
                const auto encode = [&](float linear) {
                    const float encoded = linear <= 0.0031308F ? 12.92F * linear
                        : 1.055F * std::pow(linear, 1.0F / 2.4F) - 0.055F;
                    return to16(encoded);
                };
                image.at<cv::Vec3w>(y, x) = cv::Vec3w(encode(base * gain * 0.8F), encode(base * gain), encode(base * gain * 1.2F));
            }
        }
        expect(cv::imwrite((variant == 0 ? original : doubled).string(), image), "write exposure fixture");
    }
    dfee::EngineSession session(kRepoRoot);
    auto exposure = grain_free(base_request(original, "portra_400"));
    exposure.scene_analysis_version = 2;
    exposure.halation = "Off";
    exposure.film_exposure_ev = 1.0F;
    auto doubled_request = exposure;
    doubled_request.filename = doubled.string();
    doubled_request.film_exposure_ev = 0.0F;
    const auto a = preview_at(session, exposure, {128, 96});
    const auto b = preview_at(session, doubled_request, {128, 96});
    const auto exposure_diff = compare_images(a, b);
    std::cout << "  analysis v2 +1 EV vs doubled input: mean " << exposure_diff.mean_abs << ", max " << exposure_diff.max_abs << '\n';
    expect(exposure_diff.mean_abs < 0.5 && exposure_diff.max_abs <= 4, "Film Exposure must be applied exactly once");
    auto proxy_request_v2 = proxy_request(exposure);
    proxy_request_v2.max_edge = 128;
    const auto proxy = session.render_look_proxy(proxy_request_v2);
    expect(proxy.ok, "analysis v2 proxy: " + proxy.error.detail);
    expect(compare_images(proxy_to_bgr(proxy), a).mean_abs < 1.0, "analysis v2 proxy follows preview");

    dfee::NativeExportRequest export_request;
    static_cast<dfee::NativePreviewRenderRequest&>(export_request) = exposure;
    export_request.export_format = "png16";
    export_request.output_path = output;
    export_request.write_report = true;
    const auto exported = session.export_image(export_request);
    expect(exported.ok, "analysis v2 export: " + exported.error.detail);
    cv::Mat exported8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
    // Compare uncompressed outputs so JPEG chroma subsampling cannot hide a render mismatch.
    const auto export_diff = compare_images(proxy_to_bgr(proxy), exported8);
    std::cout << "  analysis v2 preview/export: mean " << export_diff.mean_abs << ", max " << export_diff.max_abs << '\n';
    expect(export_diff.mean_abs < 1.0 && export_diff.max_abs <= 8, "analysis v2 preview/export agreement");
    auto superia = grain_free(base_request(original, "superia_400"));
    superia.scene_analysis_version = 2;
    superia.halation = "Off";
    superia.film_exposure_ev = 1.0F;
    superia.film_color = 200.0F;
    auto superia_proxy_request = proxy_request(superia);
    superia_proxy_request.max_edge = 128;
    const auto superia_proxy = session.render_look_proxy(superia_proxy_request);
    expect(superia_proxy.ok, "Superia dye-stage preview: " + superia_proxy.error.detail);
    dfee::NativeExportRequest superia_export;
    static_cast<dfee::NativePreviewRenderRequest&>(superia_export) = superia;
    superia_export.export_format = "png16";
    superia_export.output_path = output;
    const auto superia_result = session.export_image(superia_export);
    expect(superia_result.ok, "Superia dye-stage export: " + superia_result.error.detail);
    cv::Mat superia8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(superia8, CV_8UC3, 1.0 / 257.0);
    const auto superia_diff = compare_images(proxy_to_bgr(superia_proxy), superia8);
    std::cout << "  Superia preview/export: mean " << superia_diff.mean_abs << ", max " << superia_diff.max_abs << '\n';
    expect(superia_diff.mean_abs < 1.0 && superia_diff.max_abs <= 8,
        "Superia preview and export must both apply stock dye interaction");
    auto grain_look = superia;
    grain_look.grain_strength = 0.7F;
    grain_look.grain_size = 0.8F;
    auto grain_request = proxy_request(grain_look);
    grain_request.max_edge = 128;
    grain_request.include_grain = true;
    const auto ordinary_grain = session.render_look_proxy(grain_request);
    grain_request.look.grain_correlated = true;
    const auto correlated_grain = session.render_look_proxy(grain_request);
    expect(ordinary_grain.ok && correlated_grain.ok && ordinary_grain.rgb8 != correlated_grain.rgb8,
        "grain model selection changes the rendered texture");
    const auto correlated_repeat = session.render_look_proxy(grain_request);
    expect(correlated_repeat.ok && correlated_repeat.rgb8 == correlated_grain.rgb8,
        "correlated grain selection remains deterministic");
    dfee::NativeExportRequest grain_export;
    static_cast<dfee::NativePreviewRenderRequest&>(grain_export) = grain_request.look;
    grain_export.export_format = "png16";
    grain_export.output_path = output;
    grain_export.write_report = true;
    const auto grain_result = session.export_image(grain_export);
    expect(grain_result.ok, "correlated grain export: " + grain_result.error.detail);
    cv::Mat grain8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(grain8, CV_8UC3, 1.0 / 257.0);
    expect(compare_images(proxy_to_bgr(correlated_grain), grain8).mean_abs < 1.0,
        "correlated grain preview and export use the same model");
    std::ifstream grain_report(grain_result.report_path);
    expect(nlohmann::json::parse(grain_report).at("render_plan").at("material_effects").at("grain_correlated") == true,
        "export report records selected grain model");
    for (const auto* stock : {"velvia_50", "tri_x_400"}) {
        auto control = superia;
        control.stock = stock;
        auto control_proxy_request = proxy_request(control);
        control_proxy_request.max_edge = 128;
        const auto control_proxy = session.render_look_proxy(control_proxy_request);
        expect(control_proxy.ok, std::string(stock) + " control preview");
        dfee::NativeExportRequest control_export;
        static_cast<dfee::NativePreviewRenderRequest&>(control_export) = control;
        control_export.export_format = "png16";
        control_export.output_path = output;
        const auto control_result = session.export_image(control_export);
        expect(control_result.ok, std::string(stock) + " control export: " + control_result.error.detail);
        cv::Mat control8;
        cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(control8, CV_8UC3, 1.0 / 257.0);
        const auto difference = compare_images(proxy_to_bgr(control_proxy), control8);
        expect(difference.mean_abs < 1.0 && difference.max_abs <= 8,
            std::string(stock) + " preview/export agreement");
    }
#if DFEE_HAS_OPENCV
    auto character = exposure;
    character.film_character_edit = R"({"version":2,"crossover":{"neutral":{"midtone":{"a":-0.03}}}})";
    auto character_proxy_request = proxy_request(character);
    character_proxy_request.max_edge = 128;
    const auto character_proxy = session.render_look_proxy(character_proxy_request);
    expect(character_proxy.ok, "character proxy: " + character_proxy.error.detail);
    expect(compare_images(proxy_to_bgr(proxy), proxy_to_bgr(character_proxy)).mean_abs > 0.5,
        "character edit changes preview");
    dfee::NativeExportRequest character_export;
    static_cast<dfee::NativePreviewRenderRequest&>(character_export) = character;
    character_export.export_format = "png16";
    character_export.output_path = output;
    const auto rendered_character = session.export_image(character_export);
    expect(rendered_character.ok, "character export: " + rendered_character.error.detail);
    cv::Mat character8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(character8, CV_8UC3, 1.0 / 257.0);
    expect(compare_images(proxy_to_bgr(character_proxy), character8).mean_abs < 1.0,
        "character preview/export agreement");
    auto identity = exposure;
    identity.film_character_edit = R"({"version":2})";
    auto identity_request = proxy_request(identity);
    identity_request.max_edge = 128;
    const auto identity_proxy = session.render_look_proxy(identity_request);
    expect(identity_proxy.ok && proxy.rgb8 == identity_proxy.rgb8, "neutral character exact proxy bypass");
    auto mono = grain_free(base_request(original, "tri_x_400"));
    mono.scene_analysis_version = 2;
    auto mono_request = proxy_request(mono);
    mono_request.max_edge = 128;
    const auto mono_original = session.render_look_proxy(mono_request);
    mono_request.look.film_character_edit = character.film_character_edit;
    const auto mono_dormant = session.render_look_proxy(mono_request);
    expect(mono_original.ok && mono_dormant.ok && mono_original.rgb8 == mono_dormant.rgb8,
        "color character edit must be dormant for monochrome stocks");
#endif
    std::ifstream input(exported.report_path);
    const auto json = nlohmann::json::parse(input);
    expect(json.at("render_plan").at("film_response").at("scene_analysis_version") == 2, "export uses analysis v2");
    expect(json.at("feature_summary").at("measurement_contract").at("input_kind") == "rendered", "report identifies TIFF input");
    expect(session.resolve_auto_grain(exposure).ok, "analysis v2 auto grain resolution");
    auto invalid = exposure;
    invalid.scene_analysis_version = 99;
    expect(session.render_preview(invalid).error.code == "UNSUPPORTED_SCENE_ANALYSIS_VERSION", "unsupported preview analysis version");
    expect(session.resolve_auto_grain(invalid).error.code == "UNSUPPORTED_SCENE_ANALYSIS_VERSION", "unsupported grain analysis version");
    invalid.stock = "none";
    expect(!session.render_preview(invalid).ok, "neutral preview also validates analysis version");
    expect(session.render_look_proxy(proxy_request(invalid)).error.code == "UNSUPPORTED_SCENE_ANALYSIS_VERSION", "unsupported proxy analysis version");
    export_request.scene_analysis_version = 99;
    expect(session.export_image(export_request).error.code == "UNSUPPORTED_SCENE_ANALYSIS_VERSION", "unsupported export analysis version");
}

void test_halation_desktop_control_path() {
    const auto file = write_scene("halation_controls", 2, 160, 160);
    const auto output = kFixtureDir / "session_test_halation_controls.png";
    const auto report = kFixtureDir / "session_test_halation_controls.png.dfee.json";
    struct Cleanup {
        std::vector<std::filesystem::path> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup{{file, output, report}};
    dfee::EngineSession session(kRepoRoot);
    auto look = grain_free(base_request(file, "cinestill_800t"));
    look.scene_analysis_version = 2;
    look.adaptive = false;
    auto proxy_request_v2 = proxy_request(look);
    proxy_request_v2.max_edge = 160;
    cv::Mat easy;
    cv::Mat hard;
    for (int threshold : {0, 100, 0}) {
        proxy_request_v2.look.halation_threshold = static_cast<float>(threshold);
        const auto response = session.render_look_proxy(proxy_request_v2);
        expect(response.ok, "halation proxy: " + response.error.detail);
        const auto proxy = proxy_to_bgr(response);
        if (threshold == 100) hard = proxy;
        else if (easy.empty()) easy = proxy;
        else expect(compare_images(easy, proxy).exact, "halation cached source must not retain old threshold");
        const auto preview = preview_at(session, proxy_request_v2.look, {160, 160});
        expect(compare_images(preview, proxy).mean_abs < 1.0, "halation preview follows same controls");

        dfee::NativeExportRequest request;
        static_cast<dfee::NativePreviewRenderRequest&>(request) = proxy_request_v2.look;
        request.export_format = "png16";
        request.output_path = output;
        request.write_report = true;
        const auto exported = session.export_image(request);
        expect(exported.ok, "halation export: " + exported.error.detail);
        cleanup.paths.push_back(exported.report_path);
        cv::Mat exported8;
        cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
        const auto difference = compare_images(proxy, exported8);
        expect(difference.mean_abs < 1.0 && difference.max_abs <= 8,
            "halation controls agree between uncompressed preview proxy and export");
        std::ifstream stream(exported.report_path);
        const auto json = nlohmann::json::parse(stream);
        const auto onset = json.at("render_plan").at("material_effects").at("halation_threshold").get<float>();
        expect(std::fabs(onset - (threshold == 0 ? 0.425F : 0.765F)) < 1e-5F,
            "export report records the effective halation onset");
    }
    const auto easy_red = cv::sum(easy)[2];
    const auto hard_red = cv::sum(hard)[2];
    std::cout << "  desktop halation low/high threshold red sums: " << easy_red << '/' << hard_red << '\n';
    expect(easy_red > hard_red + 20, "lower halation threshold must visibly increase red halo through session");

    cv::Mat red;
    cv::Mat amber;
    for (const float color : {-100.0F, 100.0F}) {
        proxy_request_v2.look.halation_color = color;
        proxy_request_v2.look.halation_saturation = 150;
        const auto response = session.render_look_proxy(proxy_request_v2);
        expect(response.ok, "colored halation proxy");
        const auto proxy = proxy_to_bgr(response);
        if (color < 0) red = proxy;
        else amber = proxy;
        const auto preview = preview_at(session, proxy_request_v2.look, {160, 160});
        expect(compare_images(preview, proxy).mean_abs < 1.0, "halation color reaches preview");
        dfee::NativeExportRequest request;
        static_cast<dfee::NativePreviewRenderRequest&>(request) = proxy_request_v2.look;
        request.export_format = "png16";
        request.output_path = output;
        const auto exported = session.export_image(request);
        expect(exported.ok, "colored halation export: " + exported.error.detail);
        cleanup.paths.push_back(exported.report_path);
        cv::Mat exported8;
        cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
        const auto difference = compare_images(proxy, exported8);
        expect(difference.mean_abs < 1.0 && difference.max_abs <= 8, "halation color export parity");
        std::ifstream stream(exported.report_path);
        const auto json = nlohmann::json::parse(stream);
        const auto& material = json.at("render_plan").at("material_effects");
        expect(material.at("halation_color").get<float>() == color &&
               material.at("halation_saturation").get<float>() == 150, "report retains halation controls");
        expect(std::fabs(material.at("halation_fringe_weight").get<float>() - 1.70F) < 1e-5F,
               "800T stock fringe default reaches export");
        expect(material.at("halation_scene_response").get<bool>() &&
               material.at("halation_exposure_gain").get<float>() == 3,
               "800T scene emitter response reaches export");
    }
    expect(!compare_images(red, amber).exact, "red and amber halation must differ through session");
    // An engine property, measured at a fixed physical setup independent of 800T's tuned
    // defaults: onset 0.51 (0.595 - 25 x 0.0034) and strength 0.40 (0.32 x 1.25).
    proxy_request_v2.look.halation_threshold = 25;
    std::vector<double> spill_by_exposure;
    for (float stops : {0.0F, 1.0F, 2.0F}) {
        proxy_request_v2.look.film_exposure_ev = stops;
        proxy_request_v2.look.halation_color = -100;
        proxy_request_v2.look.halation_strength = 125;
        const auto on = session.render_look_proxy(proxy_request_v2);
        proxy_request_v2.look.halation_strength = 0;
        const auto off = session.render_look_proxy(proxy_request_v2);
        expect(on.ok && off.ok, "exposure-driven halation proxy pair");
        const auto with_halo = proxy_to_bgr(on), without_halo = proxy_to_bgr(off);
        double spill = 0;
        for (int y = 0; y < with_halo.rows; ++y)
            for (int x = 0; x < with_halo.cols; ++x)
                spill += std::max(0, int(with_halo.at<cv::Vec3b>(y, x)[2]) - int(without_halo.at<cv::Vec3b>(y, x)[2]));
        spill_by_exposure.push_back(spill);
    }
    std::cout << "  scene emitter red spill at 0/+1/+2 EV: " << spill_by_exposure[0] << '/'
              << spill_by_exposure[1] << '/' << spill_by_exposure[2] << '\n';
    expect(spill_by_exposure[2] > spill_by_exposure[1] && spill_by_exposure[1] > spill_by_exposure[0],
        "film exposure must grow halo beyond normalization/display clamps");
}

void benchmark_geometry_checkpoint(const std::filesystem::path& dir, bool encoding_comparison = false) {
    std::filesystem::create_directories(dir);
    const auto file = std::filesystem::absolute(dir / "geometry_benchmark.tif");
    expect(cv::imwrite(file.string(), make_scene(1, 1024, 683)), "write geometry benchmark fixture");
    dfee::EngineSession baseline(kRepoRoot), candidate(kRepoRoot);
    auto request = base_request(file, "portra_160");
    request.effect_pipeline_version = "filmic_v5";
    request.scan_auto = true;
    std::ofstream report(dir / "timings.csv");
    expect(report.good(), "open geometry benchmark report");
    report << "iteration,angle,baseline_ms,candidate_ms,matching_jpeg\n";
    const auto set_flag = [encoding_comparison](const char* value) {
#ifdef _WIN32
        _putenv_s("DFEE_RESEARCH_GEOMETRY_CHECKPOINT", encoding_comparison ? "1" : value);
        if (encoding_comparison) _putenv_s("DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING", value);
#else
        setenv("DFEE_RESEARCH_GEOMETRY_CHECKPOINT", encoding_comparison ? "1" : value, 1);
        if (encoding_comparison) setenv("DFEE_RESEARCH_PARALLEL_PREVIEW_ENCODING", value, 1);
#endif
    };
    for (int i = -1; i < 12; ++i) {
        request.straighten_deg = i < 0 ? 0.0F : static_cast<float>(i - 6) * 2.0F;
        const auto render = [&](dfee::EngineSession& session, const char* flag) {
            set_flag(flag);
            const auto start = std::chrono::steady_clock::now();
            auto result = session.render_preview(request);
            const double elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();
            return std::make_pair(std::move(result), elapsed);
        };
        std::pair<dfee::NativePreviewRenderResponse, double> reference, trial;
        if (i % 2 == 0) {
            reference = render(baseline, "0");
            trial = render(candidate, "1");
        } else {
            trial = render(candidate, "1");
            reference = render(baseline, "0");
        }
        expect(reference.first.ok && trial.first.ok, "geometry benchmark render");
        const bool matching = reference.first.jpeg_bytes == trial.first.jpeg_bytes;
        expect(matching, "geometry benchmark parity");
        if (i >= 0) report << i << ',' << request.straighten_deg << ',' << reference.second << ','
                           << trial.second << ',' << matching << '\n';
    }
    expect(report.good(), "write geometry benchmark report");
    set_flag("0");
    std::cout << "Geometry benchmark complete: " << (dir / "timings.csv").string() << '\n';
}

void test_geometry_checkpoint(const std::filesystem::path& dir) {
    std::filesystem::create_directories(dir);
    const auto file = std::filesystem::absolute(dir / "geometry_checkpoint.tif");
    expect(cv::imwrite(file.string(), make_scene(1, 240, 160)), "write geometry fixture");
    const auto set_experiment = [](bool enabled) { set_optimizations(enabled); };
    dfee::EngineSession baseline(kRepoRoot);
    dfee::EngineSession candidate(kRepoRoot);
    auto request = base_request(file, "portra_160");
    request.effect_pipeline_version = "filmic_v5";
    request.scan_auto = true;
    const auto compare = [&](bool hit_expected) {
        set_optimizations(false);
        const auto expected = baseline.render_preview(request);
        set_optimizations(true);
        const auto actual = candidate.render_preview(request);
        expect(expected.ok && actual.ok, "geometry comparison renders");
        expect(expected.jpeg_bytes == actual.jpeg_bytes, "geometry checkpoint JPEG parity");
        expect(expected.scan_auto_balance.measured == actual.scan_auto_balance.measured &&
               expected.scan_auto_balance.warmth == actual.scan_auto_balance.warmth &&
               expected.scan_auto_balance.tint == actual.scan_auto_balance.tint &&
               expected.scan_auto_balance.black == actual.scan_auto_balance.black &&
               expected.scan_auto_balance.white == actual.scan_auto_balance.white &&
               expected.scan_auto_balance.print_back_ev == actual.scan_auto_balance.print_back_ev,
               "geometry checkpoint scan metadata parity");
        const bool hit = std::any_of(actual.engine.timings.begin(), actual.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_preview_research_geometry_checkpoint_hit";
        });
        expect(hit == hit_expected, "geometry checkpoint hit state");
    };
    compare(false);
    request.straighten_deg = 12.0F;
    compare(true);
    request.flip_h = true;
    request.rotate_quadrant = 1;
    request.crop_x = 0.1F; request.crop_y = 0.1F;
    request.crop_w = 0.7F; request.crop_h = 0.7F;
    compare(true);
    request.exposure = 0.25F;
    compare(false);
    request.straighten_deg = -7.0F;
    compare(true);
    request.stock = "cinestill_800t";
    compare(false);
    request.straighten_deg = 20.0F;
    compare(true);
    request.stock = "gold_200";
    compare(false);
    request.flip_v = true;
    compare(true);
    request.print_stock = "kodak_2383";
    request.paper_finish = "matte";
    compare(false);
    request.rotate_quadrant = 3;
    compare(true);
    const auto original_time = std::filesystem::last_write_time(file);
    std::filesystem::last_write_time(file, original_time + std::chrono::seconds(2));
    compare(false);
    request.straighten_deg = 3.0F;
    compare(true);
    dfee::NativeExportRequest baseline_export;
    static_cast<dfee::NativePreviewRenderRequest&>(baseline_export) = request;
    baseline_export.export_format = "png16";
    baseline_export.output_path = std::filesystem::absolute(dir / "baseline_export.png");
    baseline_export.write_report = false;
    const auto export_reference = baseline.export_image(baseline_export);
    expect(export_reference.ok, "reference export: " + export_reference.error.detail);
    const cv::Mat reference_pixels = cv::imread(baseline_export.output_path.string(), cv::IMREAD_UNCHANGED);
    expect(!reference_pixels.empty(), "read reference export");
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "1");
#else
    setenv("DFEE_NATIVE_CACHE_BUDGET_MB", "1", 1);
#endif
    compare(false);
    compare(false);
    auto neutral = request;
    neutral.stock = "none";
    const auto neutral_first = candidate.render_preview(neutral);
    const auto neutral_second = candidate.render_preview(neutral);
    expect(neutral_first.ok && neutral_second.ok && neutral_first.jpeg_bytes == neutral_second.jpeg_bytes,
           "neutral preview succeeds repeatedly after budget eviction");
    const auto grain = candidate.resolve_auto_grain(request);
    expect(grain.ok, "auto grain succeeds after budget eviction");
    dfee::NativeLookProxyRequest budget_proxy;
    budget_proxy.look = request;
    budget_proxy.max_edge = 2048;
    budget_proxy.use_draft_source = true;
    const auto proxy_first = candidate.render_look_proxy(budget_proxy);
    const auto proxy_second = candidate.render_look_proxy(budget_proxy);
    expect(proxy_first.ok && proxy_second.ok && proxy_first.rgb8 == proxy_second.rgb8,
           "detail proxy succeeds repeatedly after budget eviction");
    dfee::NativeExportRequest budget_export;
    static_cast<dfee::NativePreviewRenderRequest&>(budget_export) = request;
    budget_export.export_format = "png16";
    budget_export.output_path = std::filesystem::absolute(dir / "budget_export.png");
    budget_export.write_report = false;
    const auto export_first = candidate.export_image(budget_export);
    expect(export_first.ok, "export succeeds after budget eviction: " + export_first.error.detail);
    const cv::Mat first_export = cv::imread(budget_export.output_path.string(), cv::IMREAD_UNCHANGED);
    expect(!first_export.empty(), "read first budget export");
    expect(cv::norm(reference_pixels, first_export, cv::NORM_INF) == 0,
           "budget export matches unrestricted export");
    const auto export_second = candidate.export_image(budget_export);
    expect(export_second.ok, "repeated export succeeds after budget eviction: " + export_second.error.detail);
    const cv::Mat second_export = cv::imread(budget_export.output_path.string(), cv::IMREAD_UNCHANGED);
    expect(!second_export.empty() && cv::norm(first_export, second_export, cv::NORM_INF) == 0,
           "repeated budget exports are pixel identical");
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "");
#else
    unsetenv("DFEE_NATIVE_CACHE_BUDGET_MB");
#endif
    compare(false);
    request.straighten_deg = 4.0F;
    compare(true);
    const auto second_file = std::filesystem::absolute(dir / "geometry_checkpoint_night.tif");
    expect(cv::imwrite(second_file.string(), make_scene(2, 240, 160)), "write second geometry fixture");
    request.filename = second_file.string();
    compare(false);
    request.straighten_deg = -4.0F;
    compare(true);
    request.filename = file.string();
    compare(false);
    dfee::NativeLookProxyRequest proxy;
    proxy.look = request;
    proxy.max_edge = 2048;
    proxy.include_grain = true;
    proxy.use_draft_source = true;
    const auto compare_proxy = [&](bool hit_expected) {
        set_optimizations(false);
        const auto expected = baseline.render_look_proxy(proxy);
        set_optimizations(true);
        const auto actual = candidate.render_look_proxy(proxy);
        expect(expected.ok && actual.ok && expected.width == actual.width && expected.height == actual.height &&
               expected.rgb8 == actual.rgb8, "detail proxy RGB parity");
        const bool hit = std::any_of(actual.engine.timings.begin(), actual.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_look_proxy_research_geometry_checkpoint_hit";
        });
        expect(hit == hit_expected, "detail proxy checkpoint hit state");
    };
    compare_proxy(false);
    proxy.look.straighten_deg = 9.0F;
    compare_proxy(true);
    proxy.max_edge = 1536;
    compare_proxy(false);
    proxy.look.flip_h = !proxy.look.flip_h;
    compare_proxy(true);
    proxy.include_grain = false;
    compare_proxy(false);
    const auto isolated_root = std::filesystem::absolute(dir / "profile_root");
    const auto isolated_stocks = isolated_root / "profiles" / "stocks";
    std::filesystem::create_directories(isolated_stocks);
    const auto isolated_profile = isolated_stocks / "portra_160.yaml";
    std::filesystem::copy_file(kRepoRoot / "profiles" / "stocks" / "portra_160.yaml", isolated_profile);
    dfee::EngineSession isolated(isolated_root);
    auto profile_request = base_request(file, "portra_160");
    set_experiment(true);
    const auto initial = isolated.render_preview(profile_request);
    expect(initial.ok, "isolated profile initial render");
    profile_request.straighten_deg = 5.0F;
    const auto warm = isolated.render_preview(profile_request);
    const auto is_hit = [](const auto& result) {
        return std::any_of(result.engine.timings.begin(), result.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_preview_research_geometry_checkpoint_hit";
        });
    };
    expect(warm.ok && is_hit(warm), "isolated profile warm hit");
    const auto profile_time = std::filesystem::last_write_time(isolated_profile);
    {
        auto profile_data = YAML::LoadFile(isolated_profile.string());
        profile_data["tone_response"]["midtone_contrast"] = 0.45F;
        profile_data["hue_saturation_response"]["saturation_boost"] = 0.1F;
        std::ofstream profile(isolated_profile, std::ios::trunc);
        profile << profile_data;
        expect(profile.good(), "modify copied profile");
    }
    std::filesystem::last_write_time(isolated_profile, profile_time + std::chrono::seconds(2));
    const auto changed_profile = isolated.render_preview(profile_request);
    dfee::EngineSession changed_fresh(isolated_root);
    const auto fresh_profile = changed_fresh.render_preview(profile_request);
    expect(changed_profile.ok && fresh_profile.ok, "changed profile renders");
    expect(!is_hit(changed_profile), "changed profile invalidates checkpoint");
    expect(changed_profile.jpeg_bytes == fresh_profile.jpeg_bytes, "changed profile matches fresh session");
    expect(changed_profile.jpeg_bytes != warm.jpeg_bytes, "changed profile changes look");
    set_optimizations(true);
}

void test_post_film_checkpoint(const std::filesystem::path& dir, const std::filesystem::path& source = {}) {
    std::filesystem::create_directories(dir);
    const auto file = std::filesystem::absolute(source.empty() ? dir / "post_film.tif" : source);
    if (source.empty()) expect(cv::imwrite(file.string(), make_scene(1, 1024, 683)), "write post-film fixture");
    dfee::EngineSession baseline(kRepoRoot), candidate(kRepoRoot);
    auto request = base_request(file, "portra_160");
    request.effect_pipeline_version = "filmic_v5";
    request.scan_auto = true;
    std::ofstream report(dir / "timings.csv");
    report << "setting,baseline_ms,candidate_ms,hit,matching_jpeg\n";
    // "0" is the plain reference path; "1" is the shipping defaults (all optimizations on).
    const auto set_flag = [](const char* value) {
        if (std::string(value) == "0") set_optimizations(false);
        else set_optimizations(true);
    };
    const auto compare = [&](const char* name, bool expected_hit) {
        const auto start = std::chrono::steady_clock::now();
        set_flag("0");
        const auto expected = baseline.render_preview(request);
        const auto middle = std::chrono::steady_clock::now();
        set_flag("1");
        const auto actual = candidate.render_preview(request);
        const auto end = std::chrono::steady_clock::now();
        expect(expected.ok && actual.ok, std::string("post-film renders: ") + name);
        const bool matches = expected.jpeg_bytes == actual.jpeg_bytes;
        const bool hit = std::any_of(actual.engine.timings.begin(), actual.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_preview_research_post_film_checkpoint_hit";
        });
        report << name << ',' << std::chrono::duration<double, std::milli>(middle - start).count() << ','
               << std::chrono::duration<double, std::milli>(end - middle).count() << ',' << hit << ',' << matches << '\n';
        expect(matches, std::string("post-film exact JPEG parity: ") + name);
        expect(hit == expected_hit, std::string("post-film hit state: ") + name);
        expect(expected.scan_auto_balance.measured == actual.scan_auto_balance.measured &&
               expected.scan_auto_balance.warmth == actual.scan_auto_balance.warmth &&
               expected.scan_auto_balance.tint == actual.scan_auto_balance.tint &&
               expected.scan_auto_balance.black == actual.scan_auto_balance.black &&
               expected.scan_auto_balance.white == actual.scan_auto_balance.white &&
               expected.scan_auto_balance.print_back_ev == actual.scan_auto_balance.print_back_ev,
               std::string("post-film scan metadata parity: ") + name);
    };
    compare("initial", false);
    request.saturation = 30.0F; compare("saturation_up", true);
    request.saturation = -30.0F; compare("saturation_down", true);
    request.vibrance = 35.0F; compare("vibrance_up", true);
    request.vibrance = -35.0F; compare("vibrance_down", true);
    request.exposure = 0.75F; compare("brightness", true);
    request.contrast = 35.0F; compare("contrast", true);
    request.highlights = -35.0F; compare("highlights", true);
    request.shadows = 35.0F; compare("shadows", true);
    request.whites = -35.0F; compare("whites", true);
    request.blacks = 35.0F; compare("blacks", true);
    request.midtones = -35.0F; compare("midtones", true);
    // Geometry comes after the post-film stages, so a straighten or crop keeps the checkpoint.
    request.straighten_deg = 6.0F; compare("straighten", false);
    request.saturation = 12.0F; compare("after_straighten", true);
    request.crop_x = 0.1F; request.crop_w = 0.8F; compare("crop", false);
    request.contrast = 10.0F; compare("after_crop", true);
    request.film_exposure_ev = 1.0F; compare("film_exposure", false);
    request.saturation = 10.0F; compare("after_exposure", true);
    request.stock = "gold_200"; compare("stock_change", false);
    request.vibrance = 10.0F; compare("gold_vibrance", true);
    request.grain_strength += 10.0F; compare("grain_change", false);
    request.contrast = -20.0F; compare("after_grain", true);
    request.scan_auto = false; compare("scan_change", false);
    request.shadows = -20.0F; compare("after_scan", true);
    request.effect_pipeline_version = "filmic_v4"; compare("pipeline_v4", false);
    request.vibrance = 20.0F; compare("v4_vibrance", true);
    request.effect_pipeline_version = "filmic_v2"; compare("legacy_pipeline", false);
    request.vibrance = -20.0F; compare("legacy_vibrance", false);
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "1");
#else
    setenv("DFEE_NATIVE_CACHE_BUDGET_MB", "1", 1);
#endif
    request.effect_pipeline_version = "filmic_v5"; compare("budget_enabled", false);
    request.saturation = 20.0F; compare("budget_remains_enabled", false);
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "");
#else
    unsetenv("DFEE_NATIVE_CACHE_BUDGET_MB");
#endif
    compare("budget_removed", false);
    request.saturation = 25.0F; compare("after_budget_removed", true);
    if (source.empty()) {
        for (int i = 0; i < 6; ++i) {
            request.saturation = static_cast<float>((i - 3) * 15);
            request.contrast = static_cast<float>((3 - i) * 12);
            compare("rapid_slider_sequence", true);
        }
        // The Films strip renders look-proxy tiles between edits. A tile must not discard
        // the preview's checkpoint, or no downstream edit after it can hit.
        set_flag("1");
        dfee::NativeLookProxyRequest tile;
        tile.look = request;
        tile.look.stock = "gold_200";
        tile.max_edge = 256;
        expect(candidate.render_look_proxy(tile).ok, "film tile between edits");
        request.saturation = 5.0F; compare("after_film_tile", true);
        const auto other = std::filesystem::absolute(dir / "second_photo.tif");
        expect(cv::imwrite(other.string(), make_scene(0, 1024, 683)), "write second checkpoint fixture");
        request.filename = other.string(); compare("switch_photo", false);
        request.vibrance = 15.0F; compare("second_photo_hit", true);
        request.filename = file.string(); compare("switch_back", false);
        request.vibrance = 20.0F; compare("original_photo_hit", true);

        const auto isolated_root = std::filesystem::absolute(dir / "profile_root");
        const auto isolated_stocks = isolated_root / "profiles" / "stocks";
        std::filesystem::create_directories(isolated_stocks);
        const auto profile_path = isolated_stocks / "portra_160.yaml";
        std::filesystem::copy_file(kRepoRoot / "profiles" / "stocks" / "portra_160.yaml", profile_path);
        dfee::EngineSession isolated(isolated_root);
        auto isolated_uncached = std::make_unique<dfee::EngineSession>(isolated_root);
        auto profile_request = base_request(file, "portra_160");
        profile_request.effect_pipeline_version = "filmic_v5";
        set_flag("0");
        expect(isolated_uncached->render_preview(profile_request).ok, "uncached profile initial render");
        set_flag("1");
        expect(isolated.render_preview(profile_request).ok, "isolated profile initial render");
        profile_request.saturation = 10.0F;
        const auto warm_profile = isolated.render_preview(profile_request);
        expect(warm_profile.ok, "isolated profile warm render");
        const auto profile_time = std::filesystem::last_write_time(profile_path);
        {
            auto profile_data = YAML::LoadFile(profile_path.string());
            profile_data["tone_response"]["midtone_contrast"] = 0.45F;
            profile_data["hue_saturation_response"]["saturation_boost"] = 0.1F;
            std::ofstream profile(profile_path, std::ios::trunc);
            profile << profile_data;
            expect(profile.good(), "modify isolated profile");
        }
        std::filesystem::last_write_time(profile_path, profile_time);
        const auto changed_profile = isolated.render_preview(profile_request);
        dfee::EngineSession fresh_profile(isolated_root);
        set_flag("0");
        const auto expected_profile = fresh_profile.render_preview(profile_request);
        const auto changed_uncached = isolated_uncached->render_preview(profile_request);
        const bool profile_hit = std::any_of(changed_profile.engine.timings.begin(), changed_profile.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_preview_research_post_film_checkpoint_hit";
        });
        expect(changed_profile.ok && expected_profile.ok && !profile_hit &&
               changed_profile.jpeg_bytes == expected_profile.jpeg_bytes &&
               changed_profile.jpeg_bytes != warm_profile.jpeg_bytes, "profile change matches fresh session");
        expect(changed_uncached.ok && changed_uncached.jpeg_bytes == expected_profile.jpeg_bytes,
               "ordinary profile cache refreshes when timestamp is restored");

        const auto old_time = std::filesystem::last_write_time(file);
        expect(cv::imwrite(file.string(), make_scene(2, 1024, 683)), "replace checkpoint source");
        std::filesystem::last_write_time(file, old_time);
        set_flag("1");
        const auto changed = candidate.render_preview(request);
        dfee::EngineSession fresh(kRepoRoot);
        set_flag("0");
        const auto expected = fresh.render_preview(request);
        expect(changed.ok && expected.ok && changed.jpeg_bytes == expected.jpeg_bytes,
               "changed source matches fresh session");
        const bool hit = std::any_of(changed.engine.timings.begin(), changed.engine.timings.end(), [](const auto& t) {
            return t.stage == "render_preview_research_post_film_checkpoint_hit";
        });
        expect(!hit, "changed source invalidates checkpoint");
    }
    set_flag("");
}

void test_recent_photo_cache(const std::filesystem::path& dir) {
    std::filesystem::create_directories(dir);
    const auto a = std::filesystem::absolute(dir / "recent_a.tif");
    const auto b = std::filesystem::absolute(dir / "recent_b.tif");
    const std::vector<int> uncompressed{cv::IMWRITE_TIFF_COMPRESSION, 1};
    expect(cv::imwrite(a.string(), make_scene(0, 96, 64), uncompressed), "write recent A");
    expect(cv::imwrite(b.string(), make_scene(1, 96, 64), uncompressed), "write recent B");
#ifdef _WIN32
    _putenv_s("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "1");
#else
    setenv("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "1", 1);
#endif
    dfee::EngineSession session(kRepoRoot);
    const auto select = [&](const std::filesystem::path& path, const std::string& space = "srgb") {
        dfee::NativeSelectRequest request;
        request.filename = path.string();
        request.color_space = space;
        const auto result = session.select_file(request);
        expect(result.ok, "select recent fixture: " + result.message + " " + result.error.detail);
    };
    const auto render = [&](const std::filesystem::path& path) {
        const auto result = session.render_preview(base_request(path, "none"));
        expect(result.ok, "render recent fixture");
        return result.jpeg_bytes;
    };
    select(a);
    const auto original = render(a);
    select(b);
    auto only_b = std::make_unique<dfee::EngineSession>(kRepoRoot);
    dfee::NativeSelectRequest b_request;
    b_request.filename = b.string();
    b_request.color_space = "srgb";
    expect(only_b->select_file(b_request).ok, "select comparison fixture");
#ifdef _WIN32
    expect(session.cache_state().cache.total_estimated_bytes > only_b->cache_state().cache.total_estimated_bytes,
           "cache accounting includes retained previous photo");
#endif
    only_b.reset();
    select(a);
    expect(render(a) == original, "revisited preview matches original");
    select(b);
    const auto old_time = std::filesystem::last_write_time(a);
    const auto old_size = std::filesystem::file_size(a);
    expect(cv::imwrite(a.string(), make_scene(2, 96, 64), uncompressed), "replace cached source");
    expect(std::filesystem::file_size(a) == old_size, "replacement retains size");
    std::filesystem::last_write_time(a, old_time);
    select(a);
    const auto changed = render(a);
    expect(changed != original, "changed cached source is re-decoded");
    dfee::EngineSession fresh(kRepoRoot);
    const auto fresh_changed = fresh.render_preview(base_request(a, "none"));
    expect(fresh_changed.ok && changed == fresh_changed.jpeg_bytes, "changed source matches fresh session");
    const auto second_time = std::filesystem::last_write_time(a);
    expect(cv::imwrite(a.string(), make_scene(1, 96, 64), uncompressed), "replace active source");
    std::filesystem::last_write_time(a, second_time);
    select(a);
    expect(render(a) != changed, "changed active source is re-decoded");
    select(a, "adobe_rgb");
    dfee::NativeSelectRequest check;
    check.filename = a.string();
    check.color_space = "adobe_rgb";
    dfee::EngineSession fresh_space(kRepoRoot);
    expect(fresh_space.select_file(check).ok, "select fresh alternate color space");
    const auto expected = fresh_space.render_preview(base_request(a, "none"));
    expect(expected.ok && render(a) == expected.jpeg_bytes, "alternate input space matches fresh session");
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "1");
#else
    setenv("DFEE_NATIVE_CACHE_BUDGET_MB", "1", 1);
#endif
    expect(session.render_preview(base_request(a, "none")).ok, "render after enabling explicit cache budget");
    expect(session.cache_state().cache.total_estimated_bytes <= 1024ULL * 1024, "explicit budget includes research caches");
#ifdef _WIN32
    _putenv_s("DFEE_NATIVE_CACHE_BUDGET_MB", "");
    _putenv_s("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "");
#else
    unsetenv("DFEE_NATIVE_CACHE_BUDGET_MB");
    unsetenv("DFEE_RESEARCH_RECENT_PHOTO_CACHE");
#endif
}

#if DFEE_HAS_LIBRAW
void test_recent_raw_profile_change(const std::filesystem::path& dir, const std::filesystem::path& source) {
    const auto root = std::filesystem::absolute(dir / "project");
    const char* old_program_data = std::getenv("ProgramData");
    const char* old_appdata = std::getenv("APPDATA");
    const std::string saved_program_data = old_program_data ? old_program_data : "";
    const std::string saved_appdata = old_appdata ? old_appdata : "";
    const auto set_env = [](const char* name, const std::string& value) {
#ifdef _WIN32
        _putenv_s(name, value.c_str());
#else
        if (value.empty()) unsetenv(name); else setenv(name, value.c_str(), 1);
#endif
    };
    set_env("ProgramData", root.string());
    set_env("APPDATA", root.string());
    const auto profile_dir = root / "Adobe/CameraRaw/CameraProfiles/Adobe Standard";
    std::filesystem::create_directories(profile_dir);
    const auto camera_profile = profile_dir / "DFEE TestCamera Adobe Standard v2.dcp";
    expect(!dfee::dcp::find_adobe_standard("DFEE TestCamera", "", "", nullptr, "v2"),
           "new camera profile initially missing");
    { std::ofstream file(camera_profile); file << "test"; }
    expect(dfee::dcp::find_adobe_standard("DFEE TestCamera", "", "", nullptr, "v2").has_value(),
           "new camera profile discovered without restart");
    expect(std::filesystem::remove(camera_profile), "remove temporary camera profile");
    expect(!dfee::dcp::find_adobe_standard("DFEE TestCamera", "", "", nullptr, "v2"),
           "removed camera profile no longer discovered");
    set_env("ProgramData", saved_program_data);
    set_env("APPDATA", saved_appdata);
    const auto profile = root / "profiles" / "raw" / "baseline_exposure.yaml";
    std::filesystem::create_directories(profile.parent_path());
    const auto set_exposure = [&](float exposure) {
        std::ofstream file(profile, std::ios::trunc);
        file << "default_proprietary: " << exposure << '\n';
        expect(file.good(), "write isolated exposure table");
    };
    set_exposure(0.0F);
    const auto other = std::filesystem::absolute(dir / "other.tif");
    expect(cv::imwrite(other.string(), make_scene(0, 96, 64)), "write alternate image");
#ifdef _WIN32
    _putenv_s("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "1");
#else
    setenv("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "1", 1);
#endif
    auto session = std::make_unique<dfee::EngineSession>(root);
    const auto select = [&](const std::filesystem::path& path) {
        dfee::NativeSelectRequest request;
        request.filename = std::filesystem::absolute(path).string();
        const auto result = session->select_file(request);
        expect(result.ok, "select RAW profile fixture: " + result.error.detail);
    };
    const auto render = [&](dfee::EngineSession& current) {
        const auto result = current.render_preview(base_request(std::filesystem::absolute(source), "none"));
        expect(result.ok, "render RAW profile fixture: " + result.error.detail);
        return result.jpeg_bytes;
    };
    select(source);
    const auto before = render(*session);
    select(other);
    set_exposure(1.0F);
    select(source);
    const auto changed = render(*session);
    auto fresh = std::make_unique<dfee::EngineSession>(root);
    expect(changed == render(*fresh), "revisited RAW matches fresh session after profile change");
    expect(changed != before, "changed exposure profile changes RAW output");
    set_exposure(-1.0F);
    select(source);
    const auto active_changed = render(*session);
    fresh = std::make_unique<dfee::EngineSession>(root);
    expect(active_changed == render(*fresh), "active RAW matches fresh session after profile change");
    expect(active_changed != changed, "active profile change changes RAW output");
#ifdef _WIN32
    _putenv_s("DFEE_RESEARCH_RECENT_PHOTO_CACHE", "");
#else
    unsetenv("DFEE_RESEARCH_RECENT_PHOTO_CACHE");
#endif
}

void benchmark_raw_open(const std::filesystem::path& output, const std::filesystem::path& source) {
    using Clock = std::chrono::steady_clock;
    std::filesystem::create_directories(output);
    std::ofstream report(output / "timings.csv");
    expect(report.good(), "open RAW timing report");
    report << "iteration,metadata_ms,draft_decode_ms,unpack_ms,process_ms,develop_including_decode_ms,app_draft_ms\n";
    const auto elapsed = [](Clock::time_point start) {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    };
    dfee::dcp::DeveloperSettings settings;
    settings.exposure_table = kRepoRoot / "profiles" / "raw" / "baseline_exposure.yaml";
    for (int i = 0; i < 3; ++i) {
        auto start = Clock::now();
        const auto metadata = dfee::read_raw_metadata_from_file({.filename = source.string()});
        const double metadata_ms = elapsed(start);
        expect(metadata.ok, "RAW metadata: " + metadata.error.detail);
        std::string error;
        start = Clock::now();
        auto draft = dfee::dcp::decode_raw(source, true, error);
        const double decode_ms = elapsed(start);
        expect(draft.has_value(), "RAW draft decode: " + error);
        const double unpack_ms = draft->unpack_ms;
        const double process_ms = draft->process_ms;
        draft.reset();
        start = Clock::now();
        auto developed = dfee::dcp::develop_raw_file(source, settings, true, error);
        const double develop_ms = elapsed(start);
        expect(developed.has_value(), "RAW development: " + error);
        developed.reset();
        start = Clock::now();
        const auto app = dfee::decode_raw_image_from_file({
            .filename = source.string(), .draft_mode = true,
            .raw_profiles_dir = (kRepoRoot / "profiles" / "raw").string()});
        const double app_ms = elapsed(start);
        expect(app.ok, "app draft decode: " + app.error.detail);
        report << i << ',' << metadata_ms << ',' << decode_ms << ',' << unpack_ms << ',' << process_ms
               << ',' << develop_ms << ',' << app_ms << '\n';
    }
}
#endif

}  // namespace

// ---- Spot removal --------------------------------------------------------------

dfee::Spot session_spot(const std::string& id, float x, float y, float r, dfee::SpotMode mode, float dx = 0.0F, float dy = 0.0F) {
    dfee::Spot s;
    s.id = id;
    s.x = x;
    s.y = y;
    s.radius = r;
    s.mode = mode;
    s.source_dx = dx;
    s.source_dy = dy;
    return s;
}

// An uncompressed render at the source's own size (look proxy, no JPEG).
cv::Mat spot_render(dfee::EngineSession& session, const dfee::NativePreviewRenderRequest& look, int max_edge) {
    auto req = proxy_request(look);
    req.max_edge = max_edge;
    req.scale_pixel_effects = false;
    const auto proxy = session.render_look_proxy(req);
    expect(proxy.ok, "spot render: " + proxy.error.detail);
    return proxy_to_bgr(proxy);
}

// Mean absolute difference (8-bit) over pixels whose distance from (cx, cy) is in [d0, d1).
std::pair<double, int> disk_diff(const cv::Mat& a, const cv::Mat& b, double cx, double cy, double d0, double d1) {
    double sum = 0.0;
    int max_abs = 0;
    int n = 0;
    for (int y = 0; y < a.rows; ++y) {
        for (int x = 0; x < a.cols; ++x) {
            const double d = std::hypot(x - cx, y - cy);
            if (d < d0 || d >= d1) continue;
            const auto pa = a.at<cv::Vec3b>(y, x);
            const auto pb = b.at<cv::Vec3b>(y, x);
            for (int c = 0; c < 3; ++c) {
                const int e = std::abs(static_cast<int>(pa[c]) - static_cast<int>(pb[c]));
                sum += e;
                max_abs = std::max(max_abs, e);
            }
            n += 3;
        }
    }
    return {n > 0 ? sum / n : 0.0, max_abs};
}

void test_spot_heals_locally() {
    constexpr int w = 480, h = 320;
    const auto file = write_scene("spot_local", 3, w, h);
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    const cv::Mat plain = spot_render(session, look, w);
    look.spots = {session_spot("a", 0.3F, 0.25F, 0.02F, dfee::SpotMode::Clone, 0.06F)};
    const cv::Mat spotted = spot_render(session, look, w);
    const double cx = 0.3 * w - 0.5, cy = 0.25 * h - 0.5, r = 0.02 * w;
    const auto outside = disk_diff(plain, spotted, cx, cy, 1.3 * r, 1.0e9);
    const auto inside = disk_diff(plain, spotted, cx, cy, 0.0, r);
    std::cout << "  spot locality: outside max " << outside.second << ", inside mean " << inside.first << '\n';
    expect(outside.second <= 1, "a spot leaves the rest of the photo alone");
    expect(inside.first > 3.0, "a spot changes its own disk");
    std::filesystem::remove(file);
    std::cout << "test_spot_heals_locally passed\n";
}

void test_spots_apply_in_order() {
    constexpr int w = 480, h = 320;
    const auto file = write_scene("spot_order", 3, w, h);
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    // A at P copies from Q; B at Q copies from R. With [B, A], A sees Q already healed from R.
    const float py = 0.3F, px = 0.2F, qx = 0.35F, rx = 0.5F, r = 0.02F;
    const auto spot_b = session_spot("b", qx, py, r, dfee::SpotMode::Clone, rx - qx);
    const auto spot_a = session_spot("a", px, py, r, dfee::SpotMode::Clone, qx - px);
    look.spots = {spot_b, spot_a};
    const cv::Mat out = spot_render(session, look, w);
    const int core = static_cast<int>(0.5F * r * w);
    const int pcx = static_cast<int>(std::lround(px * w - 0.5F)), rcx = static_cast<int>(std::lround(rx * w - 0.5F));
    const int cy = static_cast<int>(std::lround(py * h - 0.5F));
    int worst = 0;
    for (int dy = -core; dy <= core; ++dy) {
        for (int dx = -core; dx <= core; ++dx) {
            if (dx * dx + dy * dy > core * core) continue;
            const auto a = out.at<cv::Vec3b>(cy + dy, pcx + dx);
            const auto b = out.at<cv::Vec3b>(cy + dy, rcx + dx);
            for (int c = 0; c < 3; ++c) worst = std::max(worst, std::abs(static_cast<int>(a[c]) - static_cast<int>(b[c])));
        }
    }
    std::cout << "  spot order: A core vs R core max " << worst << '\n';
    expect(worst <= 2, "spots apply in list order, each on the image healed so far");
    std::filesystem::remove(file);
    std::cout << "test_spots_apply_in_order passed\n";
}

void test_spot_geometry_invariance() {
    constexpr int w = 480, h = 320;
    const auto file = write_scene("spot_geometry", 3, w, h);
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    look.spots = {session_spot("a", 0.45F, 0.4F, 0.03F, dfee::SpotMode::Heal, 0.09F)};
    const cv::Mat flat = spot_render(session, look, w);
    auto turned = look;
    turned.crop_x = 0.1F; turned.crop_y = 0.1F; turned.crop_w = 0.8F; turned.crop_h = 0.8F;
    turned.straighten_deg = 5.0F;
    const cv::Mat with_geometry = spot_render(session, turned, w);
    // Apply the same geometry to the flat render (BGR 8-bit -> float RGB -> geometry -> 8-bit).
    dfee::Image img(flat.cols, flat.rows, 3);
    for (int y = 0; y < flat.rows; ++y)
        for (int x = 0; x < flat.cols; ++x)
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = flat.at<cv::Vec3b>(y, x)[2 - c] / 255.0F;
    dfee::GeometryParams g;
    g.crop_x = 0.1F; g.crop_y = 0.1F; g.crop_w = 0.8F; g.crop_h = 0.8F;
    g.straighten_deg = 5.0F;
    const dfee::Image moved = dfee::apply_geometry(img, g);
    cv::Mat expected(moved.height, moved.width, CV_8UC3);
    for (int y = 0; y < moved.height; ++y)
        for (int x = 0; x < moved.width; ++x)
            for (int c = 0; c < 3; ++c)
                expected.at<cv::Vec3b>(y, x)[2 - c] = cv::saturate_cast<std::uint8_t>(moved.at(x, y, c) * 255.0F + 0.5F);
    cv::Mat actual = with_geometry;
    if (actual.size() != expected.size()) cv::resize(actual, actual, expected.size(), 0, 0, cv::INTER_AREA);
    const auto diff = compare_images(actual, expected);
    std::cout << "  spot geometry invariance: mean " << diff.mean_abs << '\n';
    expect(diff.mean_abs < 1.0, "a spot is fixed to the photo and moves with crop and straighten");
    std::filesystem::remove(file);
    std::cout << "test_spot_geometry_invariance passed\n";
}

void test_spot_preview_export_parity() {
    const auto file = write_scene("spot_parity", 3, 160, 120);
    const auto output = kFixtureDir / "session_test_spot_parity_output.png";
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    look.spots = {
        session_spot("a", 0.3F, 0.3F, 0.04F, dfee::SpotMode::Auto),
        session_spot("b", 0.6F, 0.4F, 0.04F, dfee::SpotMode::Heal, 0.15F),
        session_spot("c", 0.5F, 0.75F, 0.04F, dfee::SpotMode::Repair),
    };
    auto proxy_req = proxy_request(look);
    proxy_req.max_edge = 160;
    const auto proxy = session.render_look_proxy(proxy_req);
    expect(proxy.ok, "spot proxy: " + proxy.error.detail);
    dfee::NativeExportRequest export_request;
    static_cast<dfee::NativePreviewRenderRequest&>(export_request) = look;
    export_request.export_format = "png16";
    export_request.output_path = output;
    const auto exported = session.export_image(export_request);
    expect(exported.ok, "spot export: " + exported.error.detail);
    cv::Mat exported8;
    cv::imread(output.string(), cv::IMREAD_UNCHANGED).convertTo(exported8, CV_8UC3, 1.0 / 257.0);
    const auto diff = compare_images(proxy_to_bgr(proxy), exported8);
    std::cout << "  spot preview/export: mean " << diff.mean_abs << ", max " << diff.max_abs << '\n';
    expect(diff.mean_abs < 1.0 && diff.max_abs <= 8, "spots agree between preview and export");
    const auto preview = session.render_preview(look);
    expect(preview.ok && preview.spot_modes.size() == 3, "the preview reports each spot's mode");
    expect(preview.spot_modes[1] == "heal" && (preview.spot_modes[2] == "repair" || preview.spot_modes[2] == "heal"),
           "reported modes follow the spots");
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    std::filesystem::remove(file);
    std::cout << "test_spot_preview_export_parity passed\n";
}

void test_visualize_spots() {
    const auto file = write_scene("spot_visualize", 3, 240, 160);
    dfee::EngineSession session(kRepoRoot);
    auto look = develop_scan_request(file);
    look.visualize_spots = true;
    look.visualize_spots_threshold = 0.5F;
    const auto preview = session.render_preview(look);
    expect(preview.ok, "visualize spots renders: " + preview.error.detail);
    const cv::Mat img = decode_jpeg(preview.jpeg_bytes);
    int worst = 0;
    for (int y = 0; y < img.rows; ++y)
        for (int x = 0; x < img.cols; ++x) {
            const auto p = img.at<cv::Vec3b>(y, x);
            worst = std::max(worst, std::abs(static_cast<int>(p[2]) - static_cast<int>(p[1])));
        }
    const cv::Scalar m = cv::mean(img);
    std::cout << "  visualize spots: |R-G| max " << worst << ", mean " << m[1] << '\n';
    expect(worst <= 1, "visualize spots is neutral grey");
    expect(m[1] >= 118.0 && m[1] <= 138.0, "visualize spots centres on mid grey");
    std::filesystem::remove(file);
    std::cout << "test_visualize_spots passed\n";
}

void test_suggest_spot_source() {
    constexpr int w = 240, h = 160;
    const auto file = write_scene("spot_source", 3, w, h);
    dfee::EngineSession session(kRepoRoot);
    dfee::NativeSpotSourceRequest req;
    req.filename = file.string();
    req.spot = session_spot("a", 0.15F, 0.2F, 0.04F, dfee::SpotMode::Heal);
    const auto res = session.suggest_spot_source(req);
    expect(res.ok, "suggest spot source: " + res.error.detail);
    const double long_edge = std::max(w, h);
    const double sx = req.spot.x * w + res.source_dx * long_edge;
    const double sy = req.spot.y * h + res.source_dy * long_edge;
    const double r = req.spot.radius * long_edge;
    std::cout << "  suggested source offset " << res.source_dx << ", " << res.source_dy << '\n';
    expect(res.source_dx != 0.0F || res.source_dy != 0.0F, "a source is suggested");
    expect(sx - r >= -1.0 && sy - r >= -1.0 && sx + r <= w + 1.0 && sy + r <= h + 1.0, "the source disk stays in frame");
    std::filesystem::remove(file);
    std::cout << "test_suggest_spot_source passed\n";
}


// A click near a small speck, with a circle much larger than it, snaps the spot to
// the speck: the user never has to size the circle to the dust.
void test_suggest_spot_snaps_to_speck() {
    constexpr int w = 240, h = 160;
    cv::Mat img(h, w, CV_16UC3);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const double base = 30000.0 + 40.0 * x;
            const double d = std::hypot(x - 150.0, y - 60.0);
            const double shade = d < 2.0 ? 0.35 : (d < 4.0 ? 0.35 + 0.65 * (d - 2.0) / 2.0 : 1.0);
            const auto v = static_cast<std::uint16_t>(std::min(65535.0, base * shade));
            img.at<cv::Vec3w>(y, x) = cv::Vec3w(v, v, v);
        }
    std::filesystem::create_directories(kFixtureDir);
    const auto file = kFixtureDir / "session_test_spot_snap.tif";
    expect(cv::imwrite(file.string(), img), "write speck fixture");
    dfee::EngineSession session(kRepoRoot);
    dfee::NativeSpotSourceRequest req;
    req.filename = file.string();
    req.spot = session_spot("a", (156.0F + 0.5F) / w, (66.0F + 0.5F) / h, 0.1F, dfee::SpotMode::Auto);
    const auto res = session.suggest_spot_source(req);
    expect(res.ok, "suggest spot source: " + res.error.detail);
    expect(res.speck_found, "the speck under the click is found");
    const double cx = res.x * w - 0.5, cy = res.y * h - 0.5, r = res.radius * w;
    std::cout << "  snapped to " << cx << ", " << cy << " r " << r << '\n';
    expect(std::hypot(cx - 150.0, cy - 60.0) < 1.5, "the spot is centred on the speck");
    expect(r >= 3.0 && r <= 10.0, "the spot is sized to the speck, not the click circle");
    expect(res.source_dx != 0.0F || res.source_dy != 0.0F, "a source is chosen for the snapped spot");
    std::filesystem::remove(file);
    std::cout << "test_suggest_spot_snaps_to_speck passed\n";
}


// Find dust on a sky with three soft specks, one already covered by a spot: the
// other two come back as detected spots, each with a source.
void test_find_dust_session() {
    constexpr int w = 480, h = 320;
    const double specks[3][3] = {{120.0, 80.0, 14.0}, {300.0, 120.0, 18.0}, {400.0, 230.0, 12.0}};
    cv::Mat img(h, w, CV_16UC3);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double v = 24000.0 + 20.0 * x + 10.0 * y;
            for (const auto& sp : specks) {
                const double d = std::hypot(x - sp[0], y - sp[1]);
                v *= 1.0 - 0.2 * std::max(0.0, 1.0 - d / sp[2]);
            }
            const auto q = static_cast<std::uint16_t>(std::min(65535.0, v));
            img.at<cv::Vec3w>(y, x) = cv::Vec3w(q, q, q);
        }
    std::filesystem::create_directories(kFixtureDir);
    const auto file = kFixtureDir / "session_test_find_dust.tif";
    expect(cv::imwrite(file.string(), img), "write dust fixture");
    dfee::EngineSession session(kRepoRoot);
    dfee::NativeFindDustRequest req;
    req.filename = file.string();
    req.sensitivity = 0.5F;
    req.existing = {session_spot("old", (120.0F + 0.5F) / w, (80.0F + 0.5F) / h, 16.0F / w, dfee::SpotMode::Auto)};
    const auto res = session.find_dust(req);
    expect(res.ok, "find dust: " + res.error.detail);
    std::cout << "  found " << res.spots.size() << " dust spots\n";
    expect(res.spots.size() == 2, "the two uncovered specks are found");
    for (const dfee::Spot& s : res.spots) {
        expect(s.origin == "detected", "found dust is marked detected");
        expect(s.source_dx != 0.0F || s.source_dy != 0.0F, "found dust has a source");
        expect(std::hypot(s.x * w - 0.5 - 120.0, s.y * h - 0.5 - 80.0) > 10.0, "the covered speck is skipped");
    }
    std::filesystem::remove(file);
    std::cout << "test_find_dust_session passed\n";
}

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string(argv[1]) == "--post-film-checkpoint") {
            test_post_film_checkpoint(argv[2]);
            std::cout << "Post-film checkpoint tests passed\n";
            return 0;
        }
        if (argc == 4 && std::string(argv[1]) == "--post-film-checkpoint") {
            test_post_film_checkpoint(argv[2], argv[3]);
            std::cout << "Post-film checkpoint tests passed\n";
            return 0;
        }
#if DFEE_HAS_LIBRAW
        if (argc == 4 && std::string(argv[1]) == "--recent-raw-profile") {
            test_recent_raw_profile_change(argv[2], argv[3]);
            std::cout << "Recent RAW profile tests passed\n";
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--raw-decoder-info") {
            auto raw = std::make_unique<LibRaw>();
            expect(raw->open_file(argv[2]) == LIBRAW_SUCCESS, "open RAW for decoder inspection");
            const char* decoder = raw->unpack_function_name();
            std::cout << "version=" << LibRaw::version() << " capabilities=" << LibRaw::capabilities()
                      << " decoder=" << (decoder ? decoder : "unknown")
                      << " make=" << raw->imgdata.idata.make << " model=" << raw->imgdata.idata.model << '\n';
            expect(raw->unpack() == LIBRAW_SUCCESS, "unpack RAW for decoder inspection");
            std::cout << "process_warnings=" << raw->imgdata.process_warnings << '\n';
            return 0;
        }
        if (argc == 4 && std::string(argv[1]) == "--raw-open-benchmark") {
            benchmark_raw_open(argv[2], argv[3]);
            return 0;
        }
#endif
        if (argc == 3 && std::string(argv[1]) == "--geometry-benchmark") {
            benchmark_geometry_checkpoint(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--encoding-benchmark") {
            benchmark_geometry_checkpoint(argv[2], true);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--geometry-checkpoint") {
            test_geometry_checkpoint(argv[2]);
            std::cout << "Geometry checkpoint tests passed\n";
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--recent-cache") {
            test_recent_photo_cache(argv[2]);
            std::cout << "Recent photo cache tests passed\n";
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--800t-golden-audit") {
            expect(DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT, "800T audit requires current grain structure");
            expect(std::filesystem::create_directory(argv[2]), "audit directory must be new");
            dfee::EngineSession session(kRepoRoot);
            run_golden(session, false, argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--halation-golden-audit") {
            audit_halation_goldens(argv[2]);
            return 0;
        }
        if (argc > 1 && std::string(argv[1]) == "--spatial") {
            test_halation_desktop_control_path();
            std::cout << "Spatial session tests passed\n";
            return 0;
        }
        if (argc > 1 && std::string(argv[1]) == "--analysis-v2") {
            test_analysis_v2_exposure_and_export();
            test_export_destination_and_report();
            std::cout << "Analysis v2 session tests passed\n";
            return 0;
        }
        {
            // Interactive optimizations ship on: prove each matches the plain path exactly.
            const auto dir = std::filesystem::temp_directory_path() / "dfee_session_optimizations";
            std::filesystem::remove_all(dir);
            test_geometry_checkpoint(dir / "geometry");
            test_post_film_checkpoint(dir / "post_film");
            test_recent_photo_cache(dir / "recent");
            std::filesystem::remove_all(dir);
        }
        test_develop_scan_session_identity_and_effect();
        test_scan_auto_balance_reported();
        test_reversal_slide_session();
        test_develop_scan_preview_export_parity();
        test_develop_scan_crop_uses_full_frame();
        test_spot_heals_locally();
        test_spots_apply_in_order();
        test_spot_geometry_invariance();
        test_spot_preview_export_parity();
        test_visualize_spots();
        test_suggest_spot_source();
        test_suggest_spot_snaps_to_speck();
        test_find_dust_session();
        test_light_character_tiff_is_noop();
        test_analysis_v2_exposure_and_export();
        test_halation_desktop_control_path();
        test_preview_golden();
        test_profile_cache();
        test_proxy_matches_preview();
        test_detail_preview_grain();
        test_post_bloom_reference();
        test_proxy_fidelity_textured();
        test_proxy_geometry_framing();
        test_proxy_follows_the_photo();
        test_proxy_errors();
        test_proxy_refreshes_after_redecode();
        test_proxy_speed_and_preview_untouched();
        test_export_destination_and_report();
        test_export_unicode_destination();
        test_color_mixer_like_lightroom();
    } catch (const std::exception& ex) {
        std::cerr << "FAILED: " << ex.what() << "\n";
        return 1;
    }
    std::cout << "dfee_session_tests: all passed\n";
    return 0;
}
