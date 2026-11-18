# Scene-Linear RAW Foundation

Status: first implementation slice of the [RAW-first rendering roadmap](2026-11-18-film-rendering-upgrade-roadmap.md). This is an opt-in native research entry point, not a new default desktop developer or a finished film model.

## Native API

Declared in `cpp_engine/include/dfee/dcp_developer.hpp`:

```cpp
SceneLinearRaw develop_scene_linear(const RawInput& raw, const Profile& profile, float exposure_ev = 0);
std::optional<SceneLinearRaw> develop_scene_linear_file(
    const std::filesystem::path& path, bool half_size, float exposure_ev, std::string& error);
```

`SceneLinearRaw.rgb` is float32, RGB channel order, linear ProPhoto primaries with D50 reference white. Signed working coordinates and values above 1 are preserved. These coordinates are not absolute scene irradiance, calibrated film-layer exposures, or display RGB. No transfer function, artistic look table, profile hue/saturation adjustment, shadow offset, profile/Adobe baseline exposure compensation, or display tone curve is applied. Explicit exposure is a multiplication by `2^exposure_ev`, limited to finite [-16,16] stops.

The camera-neutral/profile white-balance and matrix-selection machinery is shared conceptually with the existing DCP developer, but the new per-pixel conversion does not clamp camera samples to the white-balanced camera white or clamp working RGB to [0,1]. Matrix coefficients already include the explicit exposure gain. Metadata records extrema and counts of negative and >1 channels, not sensor clipping fractions.

The in-memory entry point throws `invalid_argument` for malformed images, unavailable/fallback white balance, non-finite/negative camera samples, singular/non-finite profile matrices, invalid exposure or transform overflow. Camera sample validation accepts [0,1e6); this is a numerical safety limit, not a radiometric claim. Output signed coordinates are allowed. File entry catches exceptions and returns an empty optional plus a diagnostic. A bad installed profile is not silently bypassed to disguise its failure.

File profile selection uses installed Adobe Standard v2 camera matrices where available, otherwise embedded DNG/LibRaw fallback matrices. No DCP files are copied into the application. No camera-specific Adobe exposure-fit table is applied. Relative as-shot white balance is required; missing camera multipliers are not labeled as known neutral data.

## Decoder Boundary And Limits

The file entry reuses the existing `dcp::decode_raw` camera-RGB stage: LibRaw demosaic, no auto brightness, unity user multipliers, linear 16-bit output, camera color space. It does not provide an unquantized floating-point sensor pipeline or recover sensor-clipped samples. Highlight reconstruction remains disabled. Thus the report says `sensor_headroom_known: false`, even when transformed scene RGB exceeds 1. Higher output values demonstrate retained post-white-balance/explicit-exposure range, not recovered blown sensor detail.

The current scene analyzer expects linear sRGB. Do not pass these ProPhoto samples into it without explicit color-space handling. The current desktop film renderer also expects its existing input contract. This foundation deliberately does not change either path until the next integration stage can validate those assumptions.

## Build And Run

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_scene_linear_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug -R dfee_scene_linear --output-on-failure
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_linear dfee_scene_linear_tests dfee_analysis_tests dfee_session_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure

$env:PATH = "$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_scene_linear.exe 'E:/new_raws/0905196799.nef' "$env:TEMP/scene-linear-test.pfm" 0 --half
```

CLI: `dfee_scene_linear <input.raw> <new-output.pfm> [exposure_ev] [--half]`. When using `--half`, supply the preceding exposure value. Only PFM output is accepted: it retains signed float channels, unlike an ordinary display PNG/JPEG. The adjacent `<output.pfm>.json` is the authoritative color/domain description; PFM has no embedded color profile. This is technical image data, not a directly viewable finished film photograph. The existing desktop renderer is not changed to open it.

Targets are available only when LibRaw and OpenCV are enabled/discovered. The vcpkg DLL directory may need to be on PATH when running the CLI directly; CTest sets dependency paths itself. Existing output/report paths are rejected. Encoding/report failures clean up files created by the invocation. Do not run concurrent writers against the same destination; this diagnostic CLI is not a multi-user export service.

The CLI logs stage boundaries and elapsed decode/characterization time to stderr, prints structured metadata to stdout, and returns 0 on success, 1 on processing errors, 2 on invalid argument count. It verifies an exact float image read-back before declaring export success. Export verification retains at most two full float RGB images concurrently after the BGR write buffer is released; no spectral planes are allocated.

## Report Schema 1

The JSON report includes input kind/domain, working space, RGB storage order, display-encoding flag, signed-coordinate policy, decoder/quantization description, unknown sensor-headroom flag, highlight-reconstruction flag, draft mode, white-balance source, explicit exposure, camera-profile source, camera-to-working matrix, image dimensions, extrema/channel counts, decode/characterization milliseconds and exact-export verification. `film_rendering_applied` is false. There are no HTTP endpoint changes.

## Validation

Throwing tests run in Debug and Release, covering gain equivalence, retained >1 values, zero-black preservation, look/tone/baseline-exposure independence, signed gamut coordinates, very low explicit exposure, invalid pixels/white balance/matrices, and structured file failures. An optional real-file gain test can be invoked with `dfee_scene_linear_tests.exe --raw <input.raw>`; it performs two independent decodes and compares every channel after +1 EV against a 2x gain. These real images are not required by, or bundled into, default CTest fixtures.

Validation on 2026-11-18:

- New synthetic tests pass in Debug and Release. The real NEF gain test returns maximum absolute channel error **0**, across all pixels, not just the image extrema.
- Two NEF files were characterized through installed Nikon Z 5 2 / Nikon Z 9 camera profiles in half-size mode. The first output is 3024x2016, with maximum 1.415519 at 0 EV and 2.831038 at +1 EV; 4908 and 14850 channels respectively exceed 1. The second is 4128x2752, maximum 1.177541 with 43 channels above 1. These are relative processed camera-RGB transforms, not sensor headroom measurements.
- All three real-file PFM exports pass exact float read-back verification, including channel order. Original RAW files are read only; generated outputs/reports stay under the ignored build directory.
- Re-running against an existing output returns a structured error before decoding; the existing file's size and modification time remain unchanged.
- The Release regression suite passes all five targets, including unchanged 24/24 legacy golden previews. Release's legacy assert-based core tests are not equivalent to a fully green Debug suite; the previously recorded Debug toe-length assertion remains unresolved. The new scene-linear tests use throwing checks in both configurations.
- No interactive speed improvement is claimed. Real RAW decode/characterization took seconds, not milliseconds, and was run alongside other work; cold decode, full-resolution peak memory and sustained interaction still require dedicated benchmarks.

Implementation commit: `f5e9357`. Desktop/installer are not rebuilt or switched to this entry point. This milestone establishes the technical input boundary, not the finished coupled film renderer.

Next slice: audit the new wide-gamut analysis boundary and establish one stock's measured/fitted density/output contract before attaching the coupled film prototype. None of the existing normalized perceptual tone parameters is relabeled as measured optical density.
