# Density Prototype V0

Status: opt-in native research renderer on `scene-analysis-v2`. It is not installed in the desktop editing path, not a calibrated Portra reproduction, and not a complete spectral or film-chemistry simulation.

Current goals, open issues, decisions and pending work are tracked in the
[film rendering worklog](film-rendering-worklog.md). Check its status before
revisiting reference placement, the shadow toe or output calibration.

## This Milestone

The [scene-linear RAW entry point](scene-linear-raw-contract.md) now has an explicit wide-gamut analysis boundary and a first effective-record density prototype. A standalone tool can produce an actual viewable preview from RAW without going through the legacy display-referred film appearance stack. No desktop defaults or existing stock profiles change.

### Wide-Gamut Analysis

`WorkingRgbSpace` distinguishes `LinearSrgb` and `LinearProphotoD50`. `ImageStateAnalyzer::analyze_color` accepts the space as an optional third argument, retaining linear sRGB as the legacy default. The old non-negative input requirement remains for that default; the explicit ProPhoto path permits finite signed working coordinates. A finite magnitude limit of 1e20 protects the analysis arithmetic.

For ProPhoto, color analysis performs ProPhoto/D50 -> XYZ/D50 -> Bradford adaptation to D65 -> linear sRGB coordinates -> signed-cube-root OKLab. The intermediate sRGB coordinates are NOT gamut clipped. This is a colorimetric conversion, not an sRGB display rendering. ProPhoto's PCS coefficients match the technical RAW developer. Luminance and joint exposure bins use the source working space's Y coefficients, rather than treating ProPhoto RGB as sRGB. D50 source Y and adapted D65 colorimetry are distinct, explicitly chosen quantities.

`compute_working_luminance` floors negative Y at zero for non-negative exposure/spatial analysis, without modifying technical RGB. The research tool counts negative-Y proxy pixels. Hue is unreliable for nonpositive/near-zero OKLab lightness, and joint histogram tails are bounded before integer conversion. No histogram statistic retunes the material response. Analysis is at <=512 pixels on the long edge and describes the input before virtual Film Exposure.

For nonpositive OKLab lightness, undefined C/L is represented by zero with an explicit `nonpositive_lightness_ratio`; it is treated as neither extreme colorfulness nor positive neutral evidence. Relative-chroma aggregate values include those placeholders and must be interpreted with that validity ratio. The additional report key is additive; legacy positive/non-negative sRGB measurements keep their previous behavior.

### Evidence And Assumptions

`profiles/experimental/portra_400_density_v0.yaml` stores ten knots for each effective red/green/blue Status M density record. They are sampled from the vector paths on page 4 of [Kodak E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf), checked against the rendered page and rounded to four decimal places. The source uses daylight exposure and describes C-41 processing. Samples reproduce a published plot, not a new laboratory measurement or a full camera-to-film calibration.

`cpp_engine/experiments/extract_portra_density.py` reproduces the samples. It uses the reviewed PDF's SHA-256 and printed graph axes, rejecting a changed PDF rather than guessing at a new layout. It prints JSON and never updates profiles automatically. The original PDF is not bundled into the repository. Numerical plot samples are not isolated CMY dye amounts, spectral absorption functions, or measured interimage coefficients.

Deliberately unfitted assumptions are visible in the profile/report:

- Identity record matrix: ProPhoto channels stand in for effective film-record exposure. This is NOT a measured spectral-sensitivity fit.
- Reference placement: relative technical RGB 0.18 maps to the sheet's log-H reference -1.44. This is a model placement choice, not absolute RAW radiometry or a guarantee of Kodak gray-card density.
- Coupling: experimental 0..0.25 control, default OFF; not extracted from neutral sensitometry.
- Diagnostic scan exponent: authored 1.5, not a measured scanner or print-paper response.
- Unsupported tails: constant first density below published support and linear final-slope continuation above it. No measured shoulder or D-max is fabricated.

Every report says `uncalibrated_prototype`. The prototype loader/model rejects attempts to relabel this profile as measured/calibrated. It records the source URL/hash, the complete record matrix and curve knots, controls, and view parameters so results remain interpretable if files later change.

## Material Core

Native API: `film_density.hpp` provides `DensityPrototypeProfile`, `DensitySample`, `load_density_prototype_profile` and `FilmDensityPrototype`.

1. Transform a signed ProPhoto pixel into effective record inputs with the declared matrix. Rows must be non-negative and sum to one, preserving neutral exposure.
2. Nonpositive record inputs are counted; inputs below the numerical 1e-12 floor are counted separately. Flooring occurs at the effective-record boundary, not by clipping technical working RGB. This is a disclosed approximation for impossible negative effective exposure.
3. Convert exposure to log10 relative to 0.18 and add Film Exposure exactly once as `EV * log10(2)`.
4. Optional bounded coupling adds `c * (activity_i - mean_activity)`, with `activity_i = tanh(logH_i - reference_logH)`. This is a local, exposure-dependent cross-record experiment. Identical record exposures receive zero coupling shift, independent of composition. It is not asserted to be a chemical development equation.
5. Evaluate monotone cubic Hermite density curves. Interior slopes use a weighted harmonic mean, with a zero slope joining the constant low tail and a final secant joining the linear high tail.
6. Return effective density D and filter-record transmittance `10^(-D)`. These transmittances do not represent a reconstructed spectrum.
7. Produce a SEPARATE diagnostic positive view using base subtraction, per-record reference balance, an authored density-inversion exponent and a smooth display shoulder. The model evaluates this in the log domain to avoid overflow at extreme exposure. A 0.18 neutral reference is balanced to 0.18 in this view; that is an output aim, not a neutral constraint imposed on all material densities.

The CLI then converts this ProPhoto positive to sRGB colorimetry, compresses out-of-gamut color toward bounded neutral luminance, and applies the sRGB transfer function for 16-bit PNG. Gamut mapping belongs to the output view, not to the film material core, and mapped pixels are counted. The PNG has no embedded ICC profile; the report declares sRGB encoding. No print stock, isolated dye absorption, spectral reconstruction, halation, bloom, grain, denoising or spatial inhibition is added in this milestone.

Profile validation covers metadata, finite values, normalized record matrices, increasing exposure knots, non-decreasing density, bounded numeric support and an invertible diagnostic reference above base. Invalid controls are rejected before RAW decode by the CLI. Processing failures return nonzero exit status plus structured stderr diagnostics.

## Build And Use

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_density_tests dfee_analysis_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug -R 'dfee_density|dfee_analysis_tests' --output-on-failure
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_density_preview dfee_density_tests dfee_scene_linear_tests dfee_analysis_tests dfee_session_tests dfee_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure

$env:PATH = "$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_density_preview.exe 'E:/new_raws/0905196799.nef' "$env:TEMP/density-preview.png" 0 0
```

CLI: `dfee_density_preview <input.raw> <new-output.png> [exposure_ev] [coupling_0_to_0.25]`. It reads RAW at half-size, builds a <=1024px area-sampled preview, and runs the pointwise material model on that preview. This is not a full-resolution export path. Downsampling before a nonlinear material transform can differ from full-resolution rendering followed by downsampling; no full-resolution preview/export parity claim is made.

The output and adjacent `<output.png>.json` must not already exist. The CLI never writes back to RAW and cleans up files it creates on encode/report failure. Concurrent writers must use separate destinations. Stage boundaries/timings go to stderr; stdout contains a compact success/error record. The CLI verifies exact PNG pixel read-back. Profile data is loaded from the repository's experimental profile path, so this research executable is not an independently packaged installer.

To reproduce the source samples after separately obtaining the reviewed Kodak PDF:

```powershell
python cpp_engine/experiments/extract_portra_density.py path/to/e4050.pdf
```

That read-only research script requires PyMuPDF. It is not a runtime dependency of the C++ renderer. No external emulation code, profiles or LUTs are imported.

## Report Schema 1

The report identifies `density_prototype_v0`, source/profile/calibration status, technical input domain, unknown sensor headroom, RAW/preview/analysis dimensions, sampling policy, source extrema and signed-channel counts, explicit Film Exposure and coupling, record-input projections/floors, low/high extrapolation counts, density extrema, the authored view, output gamut mapping, exact PNG verification and timings. The analysis section carries tonal measurements, relative chroma, reliable palette, normalized joint exposure/hue/chroma occupancy, bright-region count and noise-evidence confidence. No HTTP endpoint schemas change.

Joint occupancy uses the [analysis v2 layout and units](scene-analysis-v2-contract.md): 16 exposure x 13 hue x 8 relative-chroma bins. ProPhoto analysis uses its declared D50 Y for exposure, not the sRGB luminance weights used by the legacy input path.

Neither the stock parameters nor the coupled response depend on global palette, median or occupied range. New analysis data is used here for correctly conditioned observations and QA, not unsupported automatic stock adaptation. Local material exposure comes directly from each technical pixel and the explicit placed exposure.

## Gates Before Desktop Integration

- Verify the reference math in Debug and Release, including exposure equivalence, neutral coupling invariance, monotonicity, finite extreme tails, malformed inputs, signed wide-gamut colors and histogram normalization.
- Preserve legacy default rendering/golden previews. Keep the known legacy Debug toe-curve assertion visible; do not alter it as part of this work.
- Validate real NEFs, output encoding, source provenance and projection/extrapolation rates. Inspect preview images, not just success flags.
- Fit a meaningful effective-record basis, colored exposure response and an identified output aim against controlled references. Neutral datasheet traces alone do not establish stock accuracy.
- Add a measured spectral/dye or defensible effective absorption model before claiming a complete subtractive film process. Establish reversal separately.
- Benchmark reference versus LUT/optimized execution on fixed inputs after the model is validated. This first pointwise reference favors traceability; the CLI runs serial material evaluation and does not claim production interaction speed.
- Only then add an opt-in desktop version with reproducible old looks and cross-resolution tests. Installer and desktop defaults remain unchanged for now.

## Validation Record: 2026-11-18

Implementation commit: `dbb6416`.

- Source extraction reproduces all 30 profile samples and the reviewed PDF checksum exactly. The plot was visually inspected before choosing paths and axis coordinates. This validates transcription, not a calibrated stock match or inference of missing dye/spectral data.
- Density and legacy analysis tests pass in Debug and Release. Checks cover reference density/transmittance, neutral-view balance, one-stop exposure/gain equivalence, local coupling response, neutral coupling invariance, monotonic interpolation, knots and tails, finite extreme values, malformed metadata/input, wide-gamut colorimetric equivalence, signed gamut coordinates, exposure-invariant C/L, histogram mass and invalid-lightness abstention.
- The full Release suite passes all six targets. All 24 legacy golden previews remain bit-exact; none were re-recorded. New checks throw in both Debug and Release. This is not a claim that the broader legacy Debug core suite is green: its previously recorded toe assertion is unresolved.
- Four real-file preview runs pass exact 16-bit PNG read-back: one NEF at EV0/coupling0, EV1/coupling0 and EV0/coupling0.15; a second NEF at EV0/coupling0. All report `uncalibrated_prototype` and `desktop_enabled: false`. Joint occupancy sums are within 2e-7 of one.
- Invalid exposure controls and existing output paths return structured errors before RAW decoding. The invalid request creates no image; an existing preview retains its size and modification timestamp.
- At 1024x682, the first NEF records 107112 low-tail record evaluations at EV0, 12100 at EV1, and 107173 with coupling0.15. The second records 525. None of these examples requires high-tail extrapolation. Counts refer to record evaluations, not unique pixels or sensor-clipped photosites.
- Changing coupling on the first NEF changes 1866347 encoded channel values, mean absolute difference 142.03 on a 0..65535 scale. Adding one stop increases mean encoded output from 12259.26 to 17614.82. These are functional-response checks, not color-accuracy scores.
- Visual inspection confirms nonblank, correctly oriented car and lighthouse images. Both zero-EV diagnostic views remain dark. The first also shows blocked deep shadows where the constant low-tail policy runs outside the plotted support. Reference exposure placement, low-exposure extrapolation and the diagnostic view therefore remain explicit calibration issues, not accepted finished Portra behavior.
- Observed serial material/view times are approximately 314..364 ms per <=1024px preview, excluding RAW decode. They were measured during other work and are not isolated hardware benchmarks. This is not ready for a slider-interaction speed claim; an optimized/LUT path must be validated against this reference after calibration.

Generated previews and reports are under the ignored `cpp_engine/out/build/` directory (`density-v0-nef-ev0.png`, `density-v0-nef-ev1.png`, `density-v0-nef-coupled.png`, `density-v0-nef2.png`). Original RAW files are read-only inputs. No desktop or installer rebuild is claimed for this research tool.

## Explicit Reference And Output View

The native API now separates `evaluate_material(rgb, exposure_ev, coupling)` from
`diagnostic_positive(sample, DensityDiagnosticView)`. Material-only samples leave
`preview_prophoto` zero-initialized; consumers must request the view explicitly.
The existing `evaluate` convenience API still produces the original combined result
with the profile's authored view exponent and zero view exposure.

`log_h_at_density(record, density)` inverts the monotone interpolant by bisection.
Only densities strictly inside the plotted range are accepted; a density on a flat
segment is ambiguous and rejected. It never inverts the extrapolated tails.

Kodak E-4050 page 3 gives an approximate red Status M density of 0.77..0.87 for a
normally exposed gray card receiving the subject's illumination. This is a useful
reference aim, not proof that any arbitrary RAW value is correctly exposed.
The CLI accepts an OPTIONAL aim in that range and solves the red curve for its
log-H placement. Green and blue retain their own densities at that SAME exposure;
they are not individually forced to the red target. Default placement is unchanged.
Relative technical RGB 0.18 is still assumed to be the input gray reference.
No actual gray-card RAW/film pair has been measured, so reports continue to say
`uncalibrated_prototype` and `camera_exposure_calibrated: false`.

Extended CLI (all named controls are optional, after the positional controls):

```powershell
$env:PATH = "$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_density_preview.exe 'E:/new_raws/0905196799.nef' "$env:TEMP/density-reference.png" 0 0 --reference-red-density 0.82 --view-ev 1 --view-exponent 1.5
```

- `--reference-red-density`: 0.77..0.87, explicit density aim, not auto-metering.
- `--view-ev`: -16..16, gain on the diagnostic positive signal BEFORE its shoulder.
  It adds `EV * ln(2)` to the positive view's log-odds. This is not film exposure,
  and not multiplication of already shoulder-compressed output pixels.
- `--view-exponent`: >0..4, authored diagnostic inversion contrast; default is the
  profile's `scan_exponent` (1.5). Not a characterized scanner response.

Unknown, duplicate, missing and invalid controls fail before RAW decoding.
Report schema 1 adds source/effective references, optional red aim, assumed RAW
gray, view controls/domain and explicit calibration/detail-recovery flags. Existing
keys remain; `scan_exponent` reports the actually used view exponent.
Material density, transmittance and extrapolation counts do not depend on view
controls. Neither reference placement nor view settings consume scene statistics.

### Shadow Finding

The original view subtracts the first plotted density as its base. That sample is
not a measured unexposed film-base density. Furthermore, the material model's
constant low tail maps every lower exposure to the same density. Increasing view
exposure cannot recover information already lost there. The CLI now logs a warning
when this occurs; `shadow_detail_recovered` remains false.

Changing that tail to a linear continuation risks negative densities. An
asymptotic toe requires a defensible base and shape; neither is established by the
current neutral samples. We retain the visible limitation instead of silently
inventing a measured toe or applying scene-median normalization. The next material
gate is additional low-exposure/base evidence, or a separately versioned, explicitly
authored toe experiment, followed by colored-record and output characterization.

### Reference/View Validation: 2026-11-18

- New throwing checks pass in Debug and Release: supported density inversion,
  gray-card range endpoints/midpoint, fixed curve knots after reference changes,
  default-view parity, material/view independence, expected pre-shoulder gain,
  zero-detail tails, invalid views and ambiguous plateau rejection.
- All six Release CTest targets pass (20.91 seconds). This does not resolve or
  claim a pass for the broader legacy Debug toe assertion recorded above.
- Re-rendering the first NEF with default settings produces the identical PNG
  SHA-256 `A631A871C31BB197BDC1D3C7803C7D06FAAE8695ED4F231C81E998DB5363AEB3`.
- Red density aim 0.82 solves to log-H approximately -1.56882, about 0.43 stops
  BELOW the old reference. Low-tail record evaluations increase from 107112 to
  183726. This is not an automatic improvement and remains opt-in.
- A second render at that same reference with view EV +1 preserves density
  extrema, projection/floor counts and tail counts exactly. The authored output
  changes while the negative remains unchanged. Both PNGs pass exact read-back.
- Both anchored views were visually inspected. They remain dark with blocked
  deep shadows; view exposure brightens existing detail but does not restore
  information lost to the constant material tail. They are not finished Portra.
- Six CLI failure cases (out-of-range view EV/exponent/reference, duplicate,
  unknown and missing options) fail before decode and create no output.

New comparison files are `cpp_engine/out/build/density-reference-legacy.png`,
`density-reference-aim.png` and `density-reference-view.png`, each with its adjacent
JSON report. No source RAW, desktop default, stock profile or installer changed.

## Opt-In Authored Shadow Toe V1

`FilmDensityPrototype(profile, DensityTailPolicy::AuthoredAsymptoticToeV1)`
enables the SH-01A experiment described in the [worklog](film-rendering-worklog.md).
The omitted/default policy is `ConstantLow`; its output is not intentionally changed.
No YAML profile samples are edited. No HTTP API or desktop settings change.

For first-knot exposure/density `(x0,D0)`, first secant `m0`, and `k=ln(10)`,
the estimated base is `B=D0-m0/k`. Below the first knot, excess/image density is
`(m0/k)*exp(k*(logH-x0))`. The total is `B+image_density`. This authored rate makes
the extrapolated excess proportional to exposure, not a measured Portra toe.
Zero first slope, negative estimated base, unknown policy and nonmonotone join
are rejected. The first Hermite slope becomes `m0`; every published knot and the
material interpolant from the second knot onward are retained. The high tail
still continues the last secant; no measured shoulder is introduced.

`DensitySample` now carries `image_density` as three doubles and a `tail_policy`
tag. Material evaluation fills image density for the authored mode; the baseline
leaves it zero-initialized and continues its existing total-density inversion.
The authored view consumes image density directly, avoiding subtraction of rounded
float totals near base. It uses the new estimated base for reference normalization.
Changing that base also changes positive output ABOVE the toe, even though those
material densities remain unchanged. This is not a shadow-only display adjustment.

Nonpositive effective record exposure yields zero excess and base-only density,
even with extreme Film Exposure/coupling. It remains exact output black in that
record. Positive inputs below 1e-12 still use the disclosed numerical exposure
floor; this experiment does not solve sub-floor separation or missing sensor data.
Total density and transmittance remain floats and can round away differences near
base. Future material consumers requiring that precision must use the separate
image density rather than subtracting total and base themselves.

`diagnostic_positive` rejects cross-policy samples, nonfinite/negative image
density and image/total disagreement beyond the declared floating tolerance
(`1e-6*max(1,total_density)`). Samples must come from a compatible profile/model;
the policy tag is not a profile identity or a calibrated interchange format.
`density_slope_at(record,logH)` exposes the analytic interpolant derivative with
the same record/log-exposure domain checks as `density_at`. Inverse density still
only accepts targets strictly inside published support, not the authored tail.

### Run

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Debug --target dfee_density_tests -- /m:1
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Debug -R dfee_density_tests --output-on-failure
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_density_preview dfee_density_tests -- /m:1
$env:PATH = "$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_density_preview.exe 'E:/new_raws/0905196799.nef' "$env:TEMP/density-toe-v1.png" 0 0 --tail-policy authored_asymptotic_toe_v1
```

Use a new output filename for every run. `--tail-policy constant_low` explicitly
selects the baseline; omitting it does the same. Other controls remain unchanged.
Invalid/duplicate tail policy options fail before RAW decoding.

### Additive Report Fields

Schema 1 reports `tail_policy`, `high_tail_policy`, `view_base_density`,
`base_density_status`, `toe_rate_per_log10_h`, `toe_join_slopes`,
`authored_shadow_response_enabled`, and `low_tail_pixels`. Low-tail record/pixel
counts still mean exposures outside published support, including authored ones;
they are NOT restored-detail measurements and are expected to remain unchanged
between policies with matching inputs/controls.

`material_zero_image_density_records`, `view_zero_records` and
`encoded_black_pixels` distinguish material loss, float positive zeros and fully
black PNG pixels. In baseline mode, material-zero means density at/below the first
sample (the old view's zero); in authored mode it means actual zero excess.
`shadow_detail_recovered` remains false: this is an extrapolated model response,
not evidence of recovered scene/sensor information.

`shadow_metrics` selects pixels with positive source D50 Y times explicit Film
Exposure gain at most `0.18/64`. This is a fixed QA mask, not auto-metering or a
film toe classification; reference placement and coupling are not part of its mask.
It reports pixel/black-pixel counts, occupied mean-RGB 16-bit codes, mean output
linear-sRGB Y (bounded before gamut mapping) and mean max-minus-min linear-sRGB
channel spread after mapping. Code occupancy is a quantized separation proxy;
channel spread is not perceptual chroma, neutral error or a stock-accuracy score.
`diagnostic_neutral_wedge` reports six equal-record input levels (-14, -10, -6,
-2, 0 and +2 stops relative to 0.18), their positive ProPhoto values and relative
max-minus-min channel spread. Explicit film/view/coupling controls apply. This
exposes shadow-neutral drift; only the reference gray is balanced by construction.
Timings include these diagnostics and should not be compared as isolated core
benchmarks against historical runs without them.
