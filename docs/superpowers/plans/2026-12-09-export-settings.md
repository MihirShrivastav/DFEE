# Export Settings Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Give FilmLab's single-photo export the standard options for posting
online and printing. The work stays efficient:

- **Image size:** resize, plus a fast reduced-size render.
- **Output sharpening.**
- **Colour:** an embedded profile.
- **Metadata:** EXIF.
- **JPEG size limit.**
- **TIFF options:** 8-bit output and compression.
- **Presets.**

**Architecture:**

- The engine owns every pixel step, after the film render and before
  quantisation:
  1. Resolve the output size.
  2. Render at reduced scale when that is allowed.
  3. Resample.
  4. Sharpen.
  5. Quantise (the same expression as today).
  6. Encode once.
- **JPEG and PNG:** OpenCV still encodes, now to memory, so default pixels stay
  bit-identical. The EXIF and ICC segments are spliced into the encoded bytes.
- **TIFF:** written by libtiff, to carry ICC, EXIF and compression.
- **Desktop:** owns settings, presets and the dialog.

**Tech Stack:**

- C++20 engine (`dfee_core`), with OpenCV imgcodecs/imgproc, libtiff, LittleCMS 2
  and LibRaw.
- Qt 6.8 / QML desktop (`desktop/`).

**Spec:** `docs/superpowers/specs/2026-12-09-export-settings-design.md`

## Global Constraints

- **Dependencies:** permissive licences only; no Exiv2 or any GPL library.
  Add vcpkg `lcms` to `cpp_engine/vcpkg.json`. Link libtiff explicitly
  (`find_package(TIFF REQUIRED)`, `TIFF::TIFF`).
- **Pixel identity:** with default settings (original size, no sharpening, sRGB),
  exported pixels must be bit-identical to today's path.
- **Speed:** a full-size export at defaults must not get measurably slower.
- **Encode once:** never encode twice. The JPEG size-limit search encodes to
  memory and keeps the winning buffer.
- **Lightroom round trip** (`lightroomRoundTrip_`) is unchanged.
  - **Ruling:** no profile or EXIF is added to the Lightroom working TIFF, because
    we cannot verify how Lightroom reacts. It keeps today's 16-bit, uncompressed,
    full-size output.
- **Engine tests** use the throwing `check()` style, never `assert`. New engine
  tests go in a new `cpp_engine/tests/test_export_settings.cpp`, registered as
  test `dfee_export_settings_tests`.
- **Builds:**
  - Engine: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release`.
  - Desktop: `cmake --build desktop/out/build --config Release`.
  - Desktop ctest needs `PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH"`.
- **Known failures:** dfee_scene_input_tests, dfee_scene_linear_tests,
  dfee_session_tests and dfee_spatial_session_tests fail before this work. Leave
  them.
- **Copy:** tooltips are one or two short, plain sentences.
- **Commits:** no Co-Authored-By lines. Commit on branch `film-stage-completion`;
  never push.
- **RAW renders:**
  - Run them only through `tools/research_storage.py run --output test-outputs/<new-dir> ...`.
  - Run `status` before and after.
  - Review images are preview JPEGs.
- **Built-in presets** (from the spec):

  | Preset | Format | Size | Sharpening | Colour | Metadata |
  |---|---|---|---|---|---|
  | Instagram | JPEG 90 | width 1080 | Screen, Standard | sRGB | copy, no location |
  | Web 2048 | JPEG 85 | long edge 2048 | Screen, Standard | sRGB | copy, no location |
  | Print full size | TIFF 16-bit, ZIP | original | none | Adobe RGB if offered, else sRGB | copy, no location |

## Review Focus

1. **Cropped or rotated photos.** The size is measured on the photo as cropped
   and rotated. A 90°-rotated 6000×4000 RAW with long edge 2048 exports
   1365×2048, not 2048×1365. Pinned in Task 7.
2. **Huge print enlargements** (for example 40×60 in at 300 DPI with "don't
   enlarge" off). The memory preflight must estimate from the output size and
   refuse cleanly before allocating. Pinned in Task 7.
3. **Non-ASCII artist or copyright** ("© Zoë Müller"). Bytes must round-trip in
   EXIF without corrupting the file. Pinned in Task 4.
4. **Sources without capture EXIF** (a PNG or TIFF source). No invented
   ISO 100, f/4 or 1/125. Pinned in Task 4.
5. **An unreachable JPEG size limit** (10 KB for a 24 MP photo). Export at the
   quality floor and report that the limit wasn't met; never loop or fail.
   Pinned in Task 6.

---

### Task 1: Output-size resolver and test target

**Files:**
- Create: `cpp_engine/include/dfee/export_size.hpp`
- Create: `cpp_engine/src/export_size.cpp`
- Create: `cpp_engine/tests/test_export_settings.cpp`
- Modify: `cpp_engine/CMakeLists.txt` (add the source to `dfee_core`; add the
  `dfee_export_settings_tests` executable and test, with `DFEE_REPO_ROOT`, and
  add it to the `set_tests_properties(... ENVIRONMENT_MODIFICATION` list)

**Interfaces:**
- Produces:

```cpp
namespace dfee {
enum class ExportSizeMode { Original, LongEdge, ShortEdge, Width, Height, Fit, Megapixels, Percent, Print };
enum class PrintUnit { Inches, Centimetres };
struct ExportSizeSettings {
    ExportSizeMode mode = ExportSizeMode::Original;
    int pixels = 2048;                 // LongEdge, ShortEdge, Width, Height
    int fit_width = 2048, fit_height = 2048;
    double megapixels = 12.0, percent = 50.0;
    double print_width = 8.0, print_height = 10.0;  // in print_unit
    PrintUnit print_unit = PrintUnit::Inches;
    bool dont_enlarge = true;
    int dpi = 300;
};
struct ExportSize { int width = 0, height = 0; int effective_dpi = 300; bool limited_by_source = false; };
ExportSize resolve_export_size(int source_width, int source_height, const ExportSizeSettings& s);
}
```

Rules:

- **Rounding and aspect:** the scale is computed as a double, each side is
  rounded to the nearest pixel with a minimum of 1, and the aspect ratio is kept.
- **Print box orientation:** the box is turned to match the photo's orientation
  (its long side goes with the photo's long side), and the photo fits within it.
- **Don't enlarge:** when it is on and the scale would exceed 1, the output is the
  source size and `limited_by_source` is true. For Print mode,
  `effective_dpi = round(dpi * source_long / target_long)`. Every other mode keeps
  `effective_dpi = dpi`.

- [ ] **Step 1: Write the failing tests** in `test_export_settings.cpp`.

  Use a local throwing `check(bool, const char*)`. The function is
  `test_resolve_export_size()`, called from `main`. Assertions, source
  6000×4000 unless noted:

  - Original → 6000×4000.
  - LongEdge 2048 → 2048×1365.
  - ShortEdge 1080 → 1620×1080.
  - Width 1080 → 1080×720; a portrait source 4000×6000 → 1080×1620.
  - Height 1350 → 2025×1350.
  - Fit 2048×2048 → 2048×1365.
  - Megapixels 12 → 4243×2828.
  - Percent 50 → 3000×2000.
  - LongEdge 8000 with dont_enlarge → 6000×4000, limited.
  - LongEdge 8000 without dont_enlarge → 8000×5333.
  - Print 8×10 in at 300 DPI, source 6000×4000 → 3000×2000, effective 300.
  - Print 20×30 in at 300 DPI with dont_enlarge → 6000×4000, limited,
    effective 200.
  - Print 20.32×25.4 cm at 300 DPI → the same as 8×10 in.
  - Percent 0.001 on 10×10 → 1×1.

- [ ] **Step 2: Build and run; expect a compile or link failure** (the function
  doesn't exist yet).

  Run: `cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_export_settings_tests`

- [ ] **Step 3: Implement `resolve_export_size`** to the rules above.
- [ ] **Step 4: Run it and expect a pass.**

  Run: `cd cpp_engine/out/build/windows-msvc-vcpkg && ctest -C Release -R dfee_export_settings_tests --output-on-failure`

- [ ] **Step 5: Commit** `feat(export): output-size resolver for every resize mode`.

### Task 2: Extract quantise and encode; keep default pixels identical

**Files:**
- Create: `cpp_engine/include/dfee/export_encode.hpp`
- Create: `cpp_engine/src/export_encode.cpp`
- Modify: `cpp_engine/src/session.cpp`. Replace the inline quantise loop and
  `cv::imwrite` (around lines 4190–4235) with these functions.
- Test: `cpp_engine/tests/test_export_settings.cpp`

**Interfaces:**
- Produces:

```cpp
namespace dfee {
// Exactly today's expression: linear_to_srgb_channel, then clamp(v*255|65535) and truncate; BGR order.
cv::Mat quantize_srgb_bgr(const Image& linear_rgb, bool eight_bit);
std::vector<std::uint8_t> encode_jpeg(const cv::Mat& bgr8, int quality);   // cv::imencode(".jpg")
std::vector<std::uint8_t> encode_png(const cv::Mat& bgr);                  // cv::imencode(".png")
bool write_bytes_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes);
}
```

- `linear_to_srgb_channel` moves to `export_encode.cpp`, or is declared in a
  header both files include. Its body must not change.
- The JPEG and PNG paths in `session.cpp` write `encode_*` bytes to the
  temporary file. The existing `patch_jpeg_jfif_density` and
  `patch_png_phys_density` calls stay after the write. TIFF keeps `cv::imwrite`
  until Task 3.

- [ ] **Step 1: Write the failing test** `test_quantize_matches_legacy()`.

  Build a 64×16 synthetic image with values from −0.1 to 1.2. Inside the test,
  write a reference quantiser that copies today's loop verbatim. Check that
  `quantize_srgb_bgr` is byte-equal for both 8- and 16-bit. Also check that
  `cv::imdecode(encode_jpeg(m, 92))` has the same size as `m`.

- [ ] **Step 2: Run it; expect a compile failure.**
- [ ] **Step 3: Implement and wire it into `session.cpp`.**
- [ ] **Step 4: Run `dfee_export_settings_tests` and the full engine ctest.** The
  only failures allowed are the four known ones.
- [ ] **Step 5: Commit** `refactor(export): quantise and encode to memory, pixels unchanged`.

### Task 3: ICC profiles, container splicing and the libtiff writer

**Files:**
- Create: `cpp_engine/include/dfee/export_container.hpp`
- Create: `cpp_engine/src/export_container.cpp`
- Modify:
  - `cpp_engine/vcpkg.json` (add `"lcms"`);
  - `cpp_engine/CMakeLists.txt` (link lcms2 per the vcpkg usage file, and
    `TIFF::TIFF`);
  - `cpp_engine/src/session.cpp` (embed the profile in every format, and add the
    `tiff8` format and TIFF compression).
- Modify: `cpp_engine/include/dfee/bridge_types.hpp`. Add to `NativeExportRequest`:
  - `std::string tiff_compression = "none"` (`none|lzw|zip`);
  - `bool embed_color_profile = true`.

  Formats accept `tiff8`. `export_color_space` stays a string: `srgb|display_p3|adobe_rgb`.
- Test: `test_export_settings.cpp`

**Interfaces:**
- Produces:

```cpp
namespace dfee {
enum class ExportColorSpace { SRGB, DisplayP3, AdobeRGB };
ExportColorSpace parse_export_color_space(const std::string&);       // unknown -> SRGB
std::vector<std::uint8_t> icc_profile_bytes(ExportColorSpace cs);    // LittleCMS-generated, cached
bool splice_jpeg(std::vector<std::uint8_t>& jpeg, const std::vector<std::uint8_t>& exif_tiff,
                 const std::vector<std::uint8_t>& icc);               // APP1 "Exif\0\0", APP2 "ICC_PROFILE\0" (chunked <=65519, seq/count)
bool splice_png(std::vector<std::uint8_t>& png, const std::vector<std::uint8_t>& exif_tiff,
                const std::vector<std::uint8_t>& icc);                // iCCP (zlib) + eXIf, before first IDAT, valid CRCs
struct TiffWriteOptions { int dpi = 300; std::string compression = "none";
                          std::vector<std::uint8_t> icc; const struct ExportExifFields* exif = nullptr; };
bool write_tiff(const std::filesystem::path& path, const cv::Mat& bgr8or16, const TiffWriteOptions& o, std::string& error);
}
```

**Profiles:**

| Space | Method |
|---|---|
| sRGB | `cmsCreate_sRGBProfile` |
| Display P3 | Display P3 primaries, D65, sRGB parametric TRC (type 4) |
| Adobe RGB (1998) | Adobe RGB primaries, D65, gamma 563/256 |

Profiles are serialised with `cmsSaveProfileToMem`.

**Splicing:**

- JPEG: insert after SOI and any APP0 (JFIF).
- An empty `exif_tiff` writes no APP1, and an empty `icc` writes no APP2.

**TIFF:**

- Written by libtiff, RGB, 8 or 16 bits per sample.
- `PHOTOMETRIC_RGB`, resolution unit inch, `TIFFTAG_ICCPROFILE`.
- Compression: none, LZW, or ZIP (Adobe deflate) with predictor 2.
- Rows go from BGR to RGB.
- EXIF tags are written by Task 4. In this task `exif` may be null.

- [ ] **Step 1: Write the failing tests.**

  **`test_icc_profiles()`:**
  - Each space's bytes are non-empty.
  - `cmsOpenProfileFromMem` succeeds.
  - The P3 and Adobe profiles differ from sRGB.

  **`test_splice_jpeg()`:** encode a 32×32 image, splice an ICC profile and a
  16-byte dummy EXIF, then check:
  - `cv::imdecode` pixels equal the unspliced decode;
  - an `FF E2` segment containing `ICC_PROFILE\0` is present;
  - an `FF E1` segment containing `Exif\0\0` is present.

  **`test_splice_png()`:**
  - Chunk order: IHDR, then iCCP and eXIf before IDAT.
  - CRCs verify.
  - Decoded pixels are equal.

  **`test_write_tiff()`:** check each case with libtiff `TIFFGetField`:
  - 8-bit and 16-bit;
  - compression none, LZW and ZIP;
  - the ICC length matches;
  - the pixels read back match.

- [ ] **Step 2: Run them; expect failures.**
- [ ] **Step 3: Implement, then wire into `session.cpp`.**
  - Embed the profile for `export_color_space` in JPEG, PNG and TIFF, unless
    `embed_color_profile` is false. The desktop's Lightroom round-trip request
    sets it to false.
  - The TIFF path calls `write_tiff`.
  - `extensionFor` already maps TIFF. Add `tiff8` to the engine's format
    canonicaliser, with extension `.tif`.
- [ ] **Step 4: Run them; expect a pass.** Also run a full engine ctest.
- [ ] **Step 5: Commit** `feat(export): embedded colour profile, TIFF via libtiff (8/16-bit, LZW/ZIP)`.

### Task 4: EXIF writer and source metadata

**Files:**
- Create: `cpp_engine/include/dfee/export_exif.hpp`
- Create: `cpp_engine/src/export_exif.cpp`
- Modify: `cpp_engine/include/dfee/bridge_types.hpp`.
  - `NativeRawMetadata` gains:
    - `bool iso_known = false, shutter_known = false, aperture_known = false, focal_known = false`;
    - `bool has_gps = false; double gps_latitude = 0, gps_longitude = 0, gps_altitude = 0`.
  - `NativeExportRequest` gains `ExportMetadataSettings metadata` (below).
- Modify: `cpp_engine/src/raw_metadata.cpp` (lines ~111–125). Set the `*_known`
  flags only from real LibRaw values. Fill GPS from
  `imgdata.other.parsed_gps` when its latitude/longitude are present, with signed
  decimal degrees (N/E positive).
- Modify: `cpp_engine/src/session.cpp`. Build the EXIF from the decoded source
  metadata and pass it to `splice_jpeg`, `splice_png` and `write_tiff`.
- Test: `test_export_settings.cpp`

**Interfaces:**
- Produces:

```cpp
namespace dfee {
struct ExportMetadataSettings { bool copy_capture = true; bool include_location = false;
                                bool strip_all = false; std::string artist, copyright; };
struct ExportExifFields {
    std::string make, model, lens, software, description, artist, copyright, date_time_original; // "YYYY:MM:DD HH:MM:SS"
    std::optional<double> exposure_time, f_number, focal_length; std::optional<int> iso;
    std::optional<double> gps_lat, gps_lon, gps_alt; int dpi = 300;
};
ExportExifFields exif_fields_for(const NativeRawMetadata& src, const ExportMetadataSettings& s,
                                 const std::string& film_name, const std::string& software, int dpi);
std::vector<std::uint8_t> build_exif_tiff(const ExportExifFields& f);   // little-endian "II*\0", IFD0 + ExifIFD (+ GPS IFD)
}
```

**Field rules:**

- `strip_all` keeps only DPI and the colour profile. All strings are empty and
  all optionals unset.
- `copy_capture = false` drops make, model, lens, exposure and date, but keeps
  Software, Description, Artist and Copyright.
- GPS is written only when `include_location && src.has_gps`.
- `description` is the film name, or empty for no film.
- Strings are written as ASCII-type tags containing UTF-8 bytes, NUL-terminated
  (count includes the NUL).
- Rationals:
  - ExposureTime as 1/N when the time is under 1 s;
  - FNumber ×10/10;
  - FocalLength ×10/10.

**Tags:**

| IFD | Tags |
|---|---|
| IFD0 | Make 0x010F, Model 0x0110, ImageDescription 0x010E, X/YResolution 0x011A/0x011B, ResolutionUnit 0x0128 = 2, Software 0x0131, Artist 0x013B, Copyright 0x8298, ExifIFD 0x8769, GPS 0x8825 |
| ExifIFD | ExposureTime 0x829A, FNumber 0x829D, ISO 0x8827, DateTimeOriginal 0x9003, FocalLength 0x920A, LensModel 0xA434 |
| GPS | VersionID, Lat/LatRef, Lon/LonRef, Alt/AltRef |

For TIFF output, `write_tiff` sets the IFD0 string tags with `TIFFSetField`, and
writes the EXIF and GPS directories with `TIFFCreateEXIFDirectory` /
`TIFFCreateGPSDirectory` and `TIFFWriteCustomDirectory`.

- [ ] **Step 1: Write the failing tests.**
  - Add a minimal IFD reader in the test (tag → raw value bytes).
  - **`test_exif_round_trip()`:** Make, Model, ISO 400, 1/250, f/2.8, 35 mm, the
    date, and Artist `"© Zoë Müller"` all read back byte-exact.
  - **`test_exif_no_invented_values()`:** source with no `*_known` flags → no
    0x8827, 0x829A or 0x829D tags.
  - **`test_exif_location_default_off()`:** source has GPS and settings are
    default → no 0x8825.
  - **`test_exif_strip_all()`:** only resolution tags are present.
  - **`test_tiff_exif()`:** `write_tiff` with fields; libtiff reads back Make and
    Copyright.
- [ ] **Step 2: Run them; expect failures.**
- [ ] **Step 3: Implement and wire it in.** Software =
  `"FilmLab " + kEngineVersion`, or the desktop app version if
  `NativeExportRequest` carries one; add `std::string software` with default
  `"FilmLab"`.
- [ ] **Step 4: Run them; expect a pass.** Also run a full engine ctest.
- [ ] **Step 5: Commit** `feat(export): EXIF metadata (capture details, artist, copyright, optional location, strip all)`.

### Task 5: Wide-gamut measurement (decision gate)

**Files:**
- Modify: `cpp_engine/src/export_encode.cpp`. Add
  `float gamut_excess_fraction(const Image& linear_srgb, float delta_e00 = 2.0F)`:
  the fraction of pixels whose unclamped linear sRGB differs from its
  [0,1]-clamped version by more than ΔE00 2, measured in CIELAB D65.
- Modify: `cpp_engine/src/session.cpp`. When the environment variable
  `DFEE_EXPORT_GAMUT_REPORT=1` is set, append
  `gamut_excess=<fraction>` to the export trace before quantisation.
- Create: `docs/film-look-development/export-wide-gamut-measurement.md`
- Test: `test_export_settings.cpp`

- [ ] **Step 1: Failing test `test_gamut_excess_fraction()`:**
  - an all-in-gamut image → 0;
  - an image with half its pixels at (1.4, −0.2, −0.2) → 0.5;
  - a pixel at (1.001, 1, 1), which is under ΔE 2 → counted 0.
- [ ] **Step 2: Implement; the test passes.**
- [ ] **Step 3: Measure.**
  - **Command:** export full-size PNG16 with `DFEE_EXPORT_GAMUT_REPORT=1`, through
    `research_storage.py run`.
  - **Photos (`E:/new_raws`):** flowers-liatris 3881502663.raf,
    flowers-marigold DSC_4233.NEF, flowers-wild 8943496697.arw,
    skyline-dusk 3176300982.cr3 and car-healey 0905196799.nef.
  - **Stocks:** Ektar 100 and Portra 400.
  - **Reading the result:** the trace file is in `project_root_`; read the
    `gamut_excess` lines.
- [ ] **Step 4: Record and decide.** Write the table and the decision in the doc.
  - **Offer wide gamut** if any frame has ≥ 1%. Task 5b then follows.
  - **Otherwise:** the desktop shows no colour-space control, the Print preset
    stores sRGB, and the doc records the gap.
- [ ] **Step 5: Commit** `feat(export): gamut excess measurement and wide-gamut decision`.

**Task 5b (only if the gate passes):**

- In `session.cpp`, when `export_color_space` is not sRGB, convert the unclamped
  linear sRGB float image to the target before quantisation.
  - Use a LittleCMS float transform, `TYPE_RGB_FLT`, from a linear-sRGB profile
    (sRGB primaries, gamma 1.0) to the target profile, with relative
    colorimetric intent.
  - The quantiser then skips `linear_to_srgb_channel`, because the target TRC is
    already applied.
  - Add `quantize_encoded_bgr(const Image& encoded, bool eight_bit)`.
- **Test:**
  - pure sRGB red (1,0,0) converted to Adobe RGB lands inside (R < 1, G > 0);
  - an out-of-sRGB green survives with higher saturation than its clamped sRGB
    version.
- **Commit:** `feat(export): Display P3 and Adobe RGB export`.

### Task 6: Resample, output sharpening and the JPEG size limit

**Files:**
- Create: `cpp_engine/include/dfee/export_finish.hpp`
- Create: `cpp_engine/src/export_finish.cpp`
- Modify: `cpp_engine/include/dfee/bridge_types.hpp`. `NativeExportRequest`
  gains:
  - `ExportSizeSettings size`;
  - `OutputSharpening sharpening`;
  - `int jpeg_max_kb = 0` (0 = off).
- Modify: `cpp_engine/src/session.cpp`. After the render:
  1. Compute the target size from the rendered (cropped and rotated) dimensions
     with `resolve_export_size`.
  2. Resample if the size differs.
  3. Sharpen if a medium is chosen.
  4. Write the effective DPI to all metadata.
  5. For JPEG with `jpeg_max_kb > 0`, use `encode_jpeg_within`.
  6. Report the outcome in `response.status`.
- Test: `test_export_settings.cpp`

**Interfaces:**
- Produces:

```cpp
namespace dfee {
enum class SharpenMedium { None, Screen, Matte, Glossy };
enum class SharpenAmount { Low, Standard, High };
struct OutputSharpening { SharpenMedium medium = SharpenMedium::None; SharpenAmount amount = SharpenAmount::Standard; };
Image resample_linear(const Image& src, int width, int height);   // INTER_AREA when shrinking, INTER_LANCZOS4 when enlarging, float
void apply_output_sharpening(Image& linear_rgb, const OutputSharpening& s, int output_long_edge, int effective_ppi);
struct JpegFit { std::vector<std::uint8_t> bytes; int quality = 0; bool fit = false; };
JpegFit encode_jpeg_within(const cv::Mat& bgr8, std::size_t max_bytes, int start_quality, int floor_quality, std::size_t overhead_bytes);
}
```

**Sharpening:**

- Apply an unsharp mask to the sRGB-encoded luminance only. Scale each RGB pixel
  by the luminance gain so hue is preserved, then return to linear.
- `None` returns without touching the image.
- Before choosing the radius and amount for each medium and amount, research the
  published output-sharpening practice (PhotoKit Sharpener, Lightroom's output
  sharpening and Bruce Fraser's guidance), as AGENTS.md requires.
  - **Print:** use the radius in pixels at the effective PPI.
  - **Screen:** use the radius at the output size.
  - Record the sources and chosen values in a comment table in `export_finish.cpp`.

**Size-limit search:**

- Binary search over quality between `floor_quality` (40) and `start_quality`
  (the user's quality), with at most 7 encodes.
- Counted size = encoded bytes + `overhead_bytes` (the spliced EXIF and ICC).
- Returns the highest quality that fits. If none fits, it returns the floor
  encode with `fit = false`.
- Desktop status on a miss: "Exported at quality 40; the file is still over the
  size limit."

- [ ] **Step 1: Write the failing tests.**
  - **`test_resample_sizes()`:** 600×400 to 300×200 and to 900×600, with the
    exact output sizes; a flat grey field stays flat (±1e-4).
  - **`test_sharpen_none_is_identity()`.**
  - **`test_sharpen_raises_edge_contrast()`:** a step edge has a larger local
    luminance difference; a flat field is unchanged; a saturated colour edge's
    OKLab hue changes by under 1°.
  - **`test_jpeg_within_fits()`:** noise 512×512 with a 60 KB limit → fit, bytes
    ≤ limit, quality ≤ start.
  - **`test_jpeg_within_unreachable()`:** 2048×2048 noise with a 10 KB limit →
    `fit == false`, quality == 40, non-empty bytes.
- [ ] **Step 2: Run them; expect failures.**
- [ ] **Step 3: Implement, then wire into `session.cpp`.** At defaults (Original,
  None, no limit) none of these functions is called.
- [ ] **Step 4: Run them; expect a pass.** Then run the full engine ctest and
  re-run `test_quantize_matches_legacy`.
- [ ] **Step 5: Commit** `feat(export): resize, output sharpening, JPEG size limit`.

### Task 7: Reduced-size render, parity and memory preflight

**Files:**
- Modify: `cpp_engine/src/session.cpp` (`export_image`: memory preflight and
  render source).
- Modify: `cpp_engine/src/export_memory_budget.cpp` and its header. Extend
  `estimate_export_peak_bytes` with
  `(int render_w, int render_h, int output_w, int output_h, format, bool)`.
  Keep the old signature as a wrapper.
- Create: `tools/export_parity.py` (compares two exports: mean ΔE00, and grain
  RMS on a flat crop).
- Test: `test_export_settings.cpp`, and `cpp_engine/tests/test_export_memory.cpp`

**Interfaces:**
- Consumes: `resolve_export_size` (Task 1); `resample_linear` (Task 6).
- Produces, in `export_size.hpp`:
  - `struct RenderPlan { double scale = 1.0; bool reduced = false; };`
  - `RenderPlan plan_export_render(int cropped_w, int cropped_h, const ExportSize& out, double oversample = 1.5, double threshold = 0.70);`
    - `reduced` is true when `out.long <= threshold * cropped.long`.
    - `scale = min(1, out.long * oversample / cropped.long)`.
  - `std::pair<int,int> oriented_dims(int w, int h, int rotation_degrees);`
    swaps the dimensions for 90 and 270.

**Behaviour:**

- **Size base:** the output size uses the cropped and rotated photo dimensions.
  Compute them from the request geometry before rendering. Rotation 90 or 270
  swaps the dimensions; the crop rectangle is normalised.
- **When reduced:**
  1. Downscale `decoded.rgb_linear` by `scale` with `resize_image_to_max_edge`,
     plus the matching clipping masks.
  2. Set `options.pixel_scale` using the same convention as the preview proxy
     (`session.cpp` near line 3362). Read `render_look_proxy` and match its
     semantics.
  3. Analysis inputs stay as today: the 2048 analysis proxy, which is already
     resolution-independent.
  4. After the render, `resample_linear` produces the exact output size.
- **Environment overrides:** `DFEE_EXPORT_FORCE_FULL_RENDER=1` disables the
  reduced path (for parity runs). `DFEE_EXPORT_REDUCED_DENY=<stock,...>` names
  stocks that always render full size. The parity results seed the built-in deny
  list as a `constexpr` array.
- **Memory preflight:** estimate from the render size and the output size, so a
  40×60 in enlargement is refused before allocation.

- [ ] **Step 1: Write the failing tests.**
  - **`test_plan_export_render()`:**
    - cropped 6000×4000 with output 2048×1365 → reduced, scale 0.512;
    - output 5000×3333 → not reduced, scale 1;
    - `oriented_dims(6000,4000,90)` → (4000,6000).
  - **`test_rotated_long_edge()`:** `resolve_export_size` on the oriented dims
    with LongEdge 2048 → 1365×2048.
  - **Memory test** (`test_export_memory.cpp`): the estimate for output
    18000×12000 is more than for 6000×4000 at the same render size.
- [ ] **Step 2: Run them; expect failures.**
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run them; expect a pass.**
- [ ] **Step 5: Parity and timing.**
  - **Runs:** through `research_storage.py run`, with `--limit-mib 128`.
  - **Photos:** car-healey 0905196799.nef and flowers-dahlia 8194916651.nef.
  - **Stocks:** Portra 400, CineStill 800T and Superia 400 (heavy grain).
  - **Comparison:** export LongEdge 2048, PNG16, sharpening None, twice each:
    once with `DFEE_EXPORT_FORCE_FULL_RENDER=1` and once without.
    `tools/export_parity.py` compares each pair.
  - **Tolerance:** mean ΔE00 ≤ 1.0, and grain RMS ratio between 0.85 and 1.15.
  - **Failures:** add a failing stock to the deny list. If grain fails across
    every stock, raise the oversample to 2.0 and re-run once. If it still fails,
    deny all stocks and record that.
  - **Timing:** record the full-size and 2048 export times from
    `response.engine` stage timers.
  - **Record:** write the parity and timing tables in
    `docs/film-look-development/export-wide-gamut-measurement.md`, under a new
    "Reduced render" section, and rename the file to `export-measurements.md`.
- [ ] **Step 6: Half-size decode.**
  - **When:** the decode stage takes more than 25% of the 2048 export time.
  - **What:** when `scale <= 0.5`, decode the source in half-size mode and reuse
    the decode cache keyed by (filename, half). Use LibRaw `half_size` and the
    existing `draft_mode` / `draft_decode_cache_` if it produces the same
    development path. Otherwise skip, and record why.
  - **Check:** re-run the parity check for one stock and record the time.
- [ ] **Step 7: Commit** `feat(export): reduced-size render with parity guard; output-aware memory preflight`.

### Task 8: Desktop settings, presets and request mapping

**Files:**
- Modify: `desktop/src/ExportPrefs.h` and `desktop/src/ExportPrefs.cpp`
- Modify: `desktop/src/EngineController.cpp` (`buildExportRequest`, around line
  1268), and `desktop/src/EngineController.h`
- Modify: `desktop/src/ExportNaming.cpp` (`extensionFor("tiff8")` → `.tif`)
- Test: `desktop/tests/export_test.cpp`

**Interfaces:**
- Consumes: the engine request fields from Tasks 3, 4 and 6.
- Produces:
  - **QML properties on `ExportPrefs`,** persisted in group `export`:
    - `sizeMode` (string: `original|long|short|width|height|fit|megapixels|percent|print`);
    - `sizePixels`, `fitWidth`, `fitHeight`;
    - `megapixels`, `percent`;
    - `printWidth`, `printHeight`, `printUnit` (`in|cm`);
    - `dontEnlarge`;
    - `sharpenMedium` (`none|screen|matte|glossy`);
    - `sharpenAmount` (`low|standard|high`);
    - `colorSpace`;
    - `copyMetadata`, `includeLocation`, `stripMetadata`;
    - `artist`, `copyright`;
    - `jpegLimitOn`, `jpegLimitKb`;
    - `tiffCompression`;
    - `preset`, `presetEdited`;
    - `wideGamutOffered` (constant, from the Task 5 decision).
  - **Q_INVOKABLEs:**
    - `QVariantList presets() const`, giving `{name, builtIn}`;
    - `void applyPreset(const QString&)`;
    - `bool savePreset(const QString&)`, false when the name is a built-in or
      empty;
    - `bool renamePreset(const QString& from, const QString& to)`;
    - `void deletePreset(const QString&)`, which ignores built-ins.
  - **On `EngineController`:** `Q_INVOKABLE QVariantMap exportSizePreview() const`
    returns `{width, height, effectiveDpi, limited}`, using `dfee::resolve_export_size`
    on the current photo's cropped and rotated dimensions.

**Rules:**

- Any setter that changes a preset-covered value sets `presetEdited = true`.
- `applyPreset` sets every preset-covered value and clears `presetEdited`.
- Presets cover format, quality, size, sharpening, colour space, metadata,
  JPEG limit and TIFF compression. They exclude destination, naming and DPI.
- User presets are stored as a JSON array in key `export/presets`.
- Formats in the sheet: `jpeg`, `png8`, `png16`, `tiff` (16-bit) and `tiff8`.

- [ ] **Step 1: Write the failing tests** in `export_test.cpp`, using the
  test-ini `ExportPrefs(iniPath)`:
  - built-in values match the Global Constraints table;
  - `applyPreset("Web 2048")` then `setSharpenAmount("high")` →
    `presetEdited == true`;
  - save, reload from the ini, rename and delete all round-trip;
  - built-ins can't be deleted or overwritten;
  - every new field persists across instances;
  - a defaults mapping test: a fresh prefs → request size Original, sharpening
    None, `jpeg_max_kb == 0`, colour `srgb`.

  Expose the mapping as a free function
  `dfee::NativeExportRequest applyExportPrefs(dfee::NativeExportRequest, const ExportPrefs&)`
  in `ExportPrefs.cpp`, so it can be tested without the controller.
- [ ] **Step 2: Run them; expect failures.**

  Run: `cmake --build desktop/out/build --config Release --target export_tests && cd desktop/out/build && PATH="/c/Qt/6.8.3/msvc2022_64/bin:$PATH" ctest -C Release -R export --output-on-failure`

- [ ] **Step 3: Implement.** `buildExportRequest` calls `applyExportPrefs`. The
  Lightroom round trip then forces its own values: tiff, Original size, no
  sharpening, `embed_color_profile = false`, and metadata `strip_all`.
- [ ] **Step 4: Run them; expect a pass.**
- [ ] **Step 5: Commit** `feat(desktop): export settings, presets and request mapping`.

### Task 9: Export sheet UI

**Files:**
- Modify: `desktop/qml/v2/dialogs/FlExportSheet.qml`
- Create, if it keeps the sheet readable:
  `desktop/qml/v2/dialogs/FlExportSection.qml`, a collapsible section with a
  title and a one-line summary.
- Modify: the qrc or CMake QML resource list if a new file is added.

**Layout** (the spec's Layout section):

1. Preset row: picker and Save…, with rename and delete in the picker's menu.
2. Save to.
3. File name.
4. Format row: the format picker, then by format:
   - JPEG: Quality, plus "Limit file size" with a KB field;
   - TIFF: compression.
5. Collapsible **Image size**:
   - the mode picker and that mode's fields;
   - "Don't enlarge";
   - the result line "2048 × 1365 px". In Print mode with `limited`:
     "Prints 8 × 10 in at 212 ppi (below 300)".
6. Collapsible **Sharpening**: medium and amount.
7. Collapsible **Colour**, only if `exportPrefs.wideGamutOffered`.
8. Collapsible **Metadata**: copy capture details, include location, strip all,
   Artist and Copyright.
9. DPI moves into Image size. The footer note becomes format-dependent, for
   example "16-bit TIFF, ZIP compressed, sRGB".

**Behaviour:**

- The sheet scrolls when taller than the window.
- Collapsed sections show summaries, for example "Long edge 2048 px",
  "Screen, Standard" or "Copy · no location".

**Tooltips:**

| Control | Tooltip |
|---|---|
| Don't enlarge | "Never makes the photo bigger than the original." |
| Sharpening | "Adds crispness lost when resizing or printing." |
| Include location | "Copies GPS coordinates from the original." |
| Strip all | "Removes all metadata except the colour profile." |

- [ ] **Step 1: Check through the harness.** Follow the `ui-scripts-need-harness`
  memory: run an offscreen `DFEE_UI_SCRIPT` that opens the export sheet, picks
  "Web 2048" and checks `exportPrefs.preset` and the result-line text. Never
  inject global input. Add the script as
  `desktop/tests/ui/v2_export_settings.script`.
- [ ] **Step 2: Implement the QML.**
- [ ] **Step 3: Rebuild the desktop Release build, then run the UI script and
  desktop ctest.** Both must pass.
- [ ] **Step 4: Commit** `feat(desktop): export sheet with presets, size, sharpening and metadata`.

### Task 10: End-to-end verification and docs

- [ ] **Step 1: Rebuild Release** (engine and desktop). Then run the full engine
  ctest (only the four known failures) and the desktop ctest (all pass).
- [ ] **Step 2: One real export per built-in preset** on car-healey, via the
  harness or the app's `DFEE_UI_SCRIPT`.
  - **Checks:**
    - dimensions;
    - the format;
    - the ICC is present;
    - EXIF Make and Model present, with no GPS;
    - the Instagram JPEG is 1080 wide.
  - **Defaults run:** export once at default settings, and check that the
    decoded pixels equal a `quantize_srgb_bgr` encode of the same render.
    `test_quantize_matches_legacy` already pins this; the run confirms the
    wiring.
- [ ] **Step 3: Docs.**
  - Add a short "Export" section to `desktop/packaging/README-install.txt`, or
    the desktop docs if present: the options, the presets, and what "don't
    enlarge" does to print DPI.
  - The spec's status becomes "implemented".
- [ ] **Step 4: Commit** `docs(export): export settings documentation`.
- [ ] **Step 5: Run storage `status`** and remove regenerable test-outputs
  render folders, keeping the measurement docs.
