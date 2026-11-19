# COL-01A Offline Spectral Benchmark

Date: 2026-11-19. Branch: `scene-analysis-v2`.
Status: implemented and validated; ONE candidate rejected. Research only.

## Scope And Decision

This tests whether one nonnegative, neutral-preserving matrix improves on treating
technical ProPhoto RGB as film records. It does NOT measure Portra reproduction,
recover camera spectra, fit development chemistry or change renderer defaults.
The [approved review](2026-11-19-film-record-color-review.md) defines the gates.
The [worklog](film-rendering-worklog.md) records results and follow-up boundaries.

The candidate misses the predeclared 20% median improvement under both D50 tail
assumptions. Do not deploy it. No alternate fit, coupling, toe or output-exposure
tuning was attempted to rescue it. A failed candidate does not prove that every
compact RGB model is inadequate, nor that a particular spectral recovery is right.

## Sources And Fixture

`cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json` transcribes page 4 of
[Kodak E-4050, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf).
PDF SHA-256: `70b15171673c5d01505f58ace448995ad72acbe5e401d1966563a61ac0712838`.
Fixture SHA-256: `da6549af3b75a7b519daabede5f12c5d12c29a8491f84dbc64ae2b119cb87b97`.

The extractor verifies source hash, labels, cubic-path counts, continuity and
wavelength ordering. It evaluates each Bezier with 256 subdivisions, interpolates
at 5 nm plus endpoints, and records six decimal places. That precision is numeric,
NOT laboratory accuracy. Checked against a 128-subdivision extraction to 1e-4
absolute tolerance; the generated graph was also visually compared to the page.

| Effective record | Forming dye | PDF path | Traced support (nm, rounded) |
| --- | --- | --- | --- |
| Red | Cyan | 53 | 489.987..679.915 |
| Green | Magenta | 54 | 389.966..599.915 |
| Blue | Yellow | 52 | 379.957..519.920 |

Axes in PDF points: `[76.214,276.727,343.059,494.555]`, mapping 250..750 nm
and log10 sensitivity 4..0. Sensitivity is reciprocal energy exposure (erg/cm2)
at the specified density, NOT a measured linear sensor response at every exposure.
Its use as an effective integration weighting is an explicit model assumption.
Existing 30 characteristic-curve samples are untouched. This is not dye spectral
decomposition or identification of interimage development effects.

Official [CIE observer](https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer),
[D50](https://cie.co.at/datatable/cie-standard-illuminant-d50),
[D65](https://cie.co.at/datatable/cie-standard-illuminant-d65) and
[Illuminant A](https://cie.co.at/datatable/relative-spectral-power-distributions-cie-standard-illuminant-a)
tables are fetched only by an explicit command. `CIE_FILES` pins MD5 checksums;
each report also records URL and computed SHA-256. Cache corruption is rejected,
not repaired silently. All integration runs and tests are offline.

Important source discrepancy: A's landing page lists the older MD5
`6c33a1c3caff2d774f0f2025f3001a56`. The current CSV matches
[official revision-2 metadata](https://files.cie.co.at/Publications-datasets/CIE_std_illum_A_1nm.csv_metadata_v2.json):
MD5 `ed0e4effb55d82b950c0912b6278a9d1`, SHA-256
`61ef23fe146b8b665c74706717ab28cec7db6c9022993490bdc71991f43cb59b`.
The initial mismatch stopped execution; only the verified revision is pinned.

CIE metadata specifies CC BY-SA 4.0. Original tables, reports and plots stay in
ignored research output, outside installer inputs. Kodak retains source rights;
attribution and technical transcription do not establish redistribution permission.
Review rights and any derived-data obligations before commercial distribution of
fixtures, candidates or datasets. No measured third-party reflectance set is used.

## Numerical Contract

1. Integrate 360..830 nm at 1 nm using trapezoids. Use `10**log_sensitivity`
   with energy-weighted SPD; no additional photon-wavelength factor.
2. Nominal unsupported support is explicitly `zero_outside_plot`, not measured
   zero. Stress case `endpoint_decay_20nm` continues endpoints exponentially with
   a 20 nm scale. It is an authored sensitivity test, not a physical bound.
3. Normalize illuminant photometric Y to one. Integrate XYZ using the observer;
   Bradford-adapt the actual integrated white to native ProPhoto PCS white
   (`PROPHOTO_TO_XYZ @ [1,1,1]`). Preserve signed RGB; no input clipping.
4. Film targets are `integral(I*R*S_i) / reference_gain_i`. Gains are computed
   ONCE from nominal D50 perfect-white exposure. The same gains apply to D65/A
   and the tail stress. D50 is computational, not a claim about Kodak's daylight.
5. The deterministic corpus contains 92 bounded synthetic reflectances: 5 neutral
   levels (validation only), 51 Gaussian bumps, 24 rising/falling edges, and 12
   double peaks. Bump/edge center-index parity yields 39 training and 48 held-out
   spectra; all double peaks are held out. Split is fixed before fitting.
6. Fit one matrix on nominal D50 training samples by per-record exposure MSE.
   [SciPy SLSQP](https://docs.scipy.org/doc/scipy/reference/optimize.minimize-slsqp.html)
   uses analytic gradient, nonnegative bounds, sum-one row constraint,
   `ftol=1e-12`, max 500 iterations. An unsuccessful solve fails the run.
7. Report absolute log2 exposure error (EV), median/p95/max, each record/family,
   and nonpositive predictions. Targets <=1e-6 are excluded and counted;
   predictions <=0 are counted and penalized with that floor, never discarded.
   Current held-out scenarios have zero excluded or nonpositive constrained records.
8. A neutral-preserving SIGNED least-squares fit is diagnostic only. It is neither
   a native alternative nor a rigorous best bound for this different error metric.
9. Gate: at least 20% lower held-out D50 median EV error with no worse p95, under
   nominal AND stress tails. D65/A results are separate stress evidence. Even a
   passing candidate requires a separate integration review.

Because input RGB is white-balanced while film targets retain illumination
response, one neutral-preserving RGB transform cannot match all illuminants'
neutral targets. That limitation is intentionally exposed, not normalized away.
Spectra with equal XYZ can also differ in film-record response; no unique
RGB-to-spectrum reconstruction is assumed. This corpus does not quantify the full
metameric uncertainty or the distribution of natural photographic subjects.

## Native Assay And Report API

`dfee_record_matrix_assay` is a standalone native research target. It reads
benchmark schema 1 with ID `col01a_synthetic_spectral_reference_v1`, declared
model-derived calibration status, a 3x3 candidate, and up to 10000 patch samples.
Input JSON is capped at 16 MiB. Invalid schemas, native matrix constraints,
nonfinite/negative reference records and missing held-out samples fail the run.
Signed input ProPhoto remains allowed. No source image is decoded or modified.

It loads the unchanged `portra_400_density_v0.yaml`, creates in-memory identity
and candidate models, and compares each against the spectral target evaluated
through the identity model. This reference is synthetic, NOT a measured film scan.
Controls: authored toe, film EV0, coupling0, output EV0, exponent1.5. Stage order:
effective density, diagnostic positive ProPhoto, neutral-reference positive
ProPhoto. Report includes all per-patch stages and per-channel held-out MSE for
each stage, source fixture/corpus hashes, controls and explicit nondeployment flags.
MSE is not perceptual color error or physical chemical accuracy.

Python CLI logs structured JSON start/verification/decision/complete/error events
to stderr, exits 0 on success and 1 on failure. A rejected candidate is a successful
experiment with `integration_decision=reject_candidate_for_integration`, not an
execution error. Native assay logs start to stderr and JSON result/error; exits
0 success, 1 error, 2 invalid usage. No network service/endpoints are added.

Outputs must have new destinations. Python uses exclusive creation and cleans
partial files on write/close failure. Native checks destinations before writing
and removes its partial report on failure; concurrent native writers to the same
destination are not supported. Use unique output names per invocation.

## Run From Repository Root

No app/server startup is needed. Research dependencies are isolated from app
packaging. The requirements file pins the environment used for these results.

```powershell
python -m pip install -r cpp_engine/experiments/requirements-film-record-benchmark.txt
python cpp_engine/experiments/film_record_benchmark.py fetch cpp_engine/out/build/cie-spectral-cache
python cpp_engine/experiments/film_record_benchmark.py run cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-new.json
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_record_matrix_assay -- /m:1
$env:PATH="$PWD/cpp_engine/out/build/windows-msvc-vcpkg/vcpkg_installed/x64-windows/bin;$env:PATH"
& cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_record_matrix_assay.exe cpp_engine/out/build/col01a-new.json cpp_engine/out/build/col01a-native-new.json
python -m pytest cpp_engine/tests/test_film_record_benchmark.py -q
```

The native build command assumes the existing configured MSVC/vcpkg build tree
with `DFEE_BUILD_EXPERIMENTS=ON`. To enable research targets in an existing tree:
`cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_BUILD_EXPERIMENTS=ON`.
The option defaults OFF; research targets are not added to ordinary app builds.
For Debug use `--config Debug` and set `DFEE_RECORD_ASSAY` to its executable to
run Python/native contract tests against that build. Without the binary/cache or
reviewed PDF, corresponding tests explicitly SKIP; that is not full validation.

Optional source verification and metadata/plot commands (new destinations only):

```powershell
Invoke-WebRequest https://www.kodakprofessional.com/sites/default/files/2025-07/e4050.pdf -OutFile cpp_engine/out/build/portra400-e4050-reference.pdf
python cpp_engine/experiments/film_record_benchmark.py extract cpp_engine/out/build/portra400-e4050-reference.pdf cpp_engine/out/build/sensitivity-recheck.json
python cpp_engine/experiments/film_record_benchmark.py plot cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/sensitivity-new.png
python cpp_engine/experiments/film_record_benchmark.py audit E:/new_raws cpp_engine/out/build/metadata-new.json
```

Do not redownload over an existing reference PDF; hash verification intentionally
fails if the publisher changes it. Metadata audit reads TIFF tags/XMP/EXIF only,
preserves namespaces, and marks IFD0 dimension scope as potentially a thumbnail.
Neither matching filenames nor zero Adobe exposure identifies a neutral target,
absolute RAW radiometry or unprocessed TIFF development.
