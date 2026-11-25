# RAW Exposure Placement And Reliability Audit

Date: 2026-11-25. Branch: `scene-analysis-v2`. Status: audit complete;
**accept observation tooling, hold calibrated exposure and film promotion**.

## Goal And Boundaries

Explain what the BASE-01A camera units mean before choosing camera-to-film
placement. Reuse the existing decoder and technical characterization, not another
RAW pipeline. Do not tune against scene averages, Lightroom brightness, stock
curves or a presumed neutral lamp. Capture settings are not measured scene light.

This step changes neither decoded pixels nor app/default processing. Grain,
bloom, halation, stock calibration, saved edits and installers stay unchanged.
No absolute camera exposure calibration is possible from these four uncontrolled
photographs alone. That missing calibration is a declared limit, not an invitation
to repeatedly fit an attractive view.

## Research And Alternatives

The pinned [LibRaw 0.22.1 processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp)
puts black correction and maximum adjustment before color scaling and demosaicing.
`no_auto_bright=1` disables histogram brightening, not those operations.
[Maximum adjustment](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/utils/utils_libraw.cpp#L428)
can replace a format maximum with a lower observed frame maximum when its threshold
condition is met. Being enabled is not evidence that it changed every file.

The pinned [scaling implementation](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/postprocessing_utils_dcrdefs.cpp#L103)
normalizes multipliers, scales into integer storage and subsequently uses a
clipping loop. With our observed unity effective multipliers, the scale denominator
is the recorded maximum after black correction. This is not an absolute radiometric
unit. Changing only `no_auto_scale` would also change the demosaicer's numerical
range, so it is not a justified drop-in fix.

[DNG 1.7.1, pages 36-37 and 63](https://helpx.adobe.com/content/dam/help/en/camera-raw/digital-negative/jcr_content/root/content/flex/items/position/position-par/download_section_733958301/download-1/DNG_Spec_1_7_1_0.pdf)
defines BaselineExposure as a camera-dependent default exposure-control offset;
BaselineExposureOffset adds a profile-specific offset. Neither supplies missing
scene brightness or clipped spectra. The project's proprietary-camera Lightroom
matching table is a separate appearance fit, not a DNG tag or physical calibration.
The technical baseline applies neither.

Options compared:

- Retain integer technical input with explicit uncertainty: reproducible and
  compatible, but cannot promise preserved pre-scaling highlight headroom.
- Make metadata normalization fixed and preserve pre-output headroom in a
  separately versioned offline candidate: addresses an identified processing
  boundary, but needs demosaic/precision/geometry and real-image checks.
- Fit brightness from histograms, EXIF alone or Lightroom: rejected as a substitute
  for calibration. It confounds scene content, camera response and viewing.

Choose observation first. A fixed-normalization/headroom candidate is the next
bounded experiment, not an authorized app-default change.

## Implementation And Report Contract

`decode_raw(path, half_size, error)` retains its original signature and delegates
with observation disabled. An explicit four-argument overload enables a read-only
LibRaw progress handler. It records levels after unpack, at both SCALE_COLORS
callbacks, and after processing. It does not install a pre-black hook, which could
alter LibRaw's inline black-subtraction branch.

Snapshots retain global black, the six-value black metadata prefix, maximum,
data maximum, linear maxima and multipliers. A repeating black pattern is **not**
fully exported; do not attribute every unpack-to-scale maximum difference solely
to automatic maximum adjustment. Capture ISO, shutter, aperture, focal length,
DNG exposure-tag presence/value, sRAW status and filter type are also retained.

The offline native adapter adds `--reports-only` and `--audit-levels`; its original
three-position-argument behavior and input JSON schema remain intact. Reports-only
mode writes no proxies, maps or PNGs. It fingerprints every camera float byte with
FNV-1a64 and records full-resolution means, geometry, matrix and technical extrema.
Fingerprints are comparison evidence, not cryptographic proof or sensor identity.

`tools/raw_exposure_reference.py` runs the same full-size decode twice per RAW:
without and with observation. It rejects differences in fingerprints, full camera
means, geometry, matrix, technical statistics or pre-existing context. Original
source size/mtime must remain unchanged. Derived code gains are qualified against
LibRaw 0.22.1 and the recorded unity/gamma/zero-EV settings; other conventions fail
visibly rather than reusing this derivation silently.

Schemas:

- Native reports-only input: `dfee.raw-exposure-input.v1`.
- Optional decode context observation: `dfee.raw-normalization-observation.v1`.
- Aggregate audit: `dfee.raw-exposure-reference.v1`.
- Audit unit results: `dfee.raw-exposure-tests.v1`.

Measured here means observed software/metadata values, **not** measured film or
camera radiometry. Code-to-unit gains, EV100 and mapped equal-camera-one are
derived. The explicit zero-EV operational reference is authored. Missing DNG tags
remain absent/null, not fabricated zero-valued measurements. The report's
`production_changed=false` refers to processing behavior; optional research API
and metadata code are additive.

## Four-RAW Findings

Evidence: `test-outputs/base01-exposure-final/report.json`, eight paired native
`input.json` reports and compact execution logs. All cases complete.

| Case | Unpacked maximum | Scale denominator | Recorded data maximum before scaling | Output ceiling counts R/G/B |
| --- | ---: | ---: | ---: | --- |
| Night, X-Pro1 | 4095 | 3839 | 3839 | 105614 / 99455 / 49466 |
| Portrait, 5DS R sRAW | 16383 | 16383 | 17002 | 0 / 62 / 0 |
| Reflective car | 16383 | 15375 | 15375 | 2443 / 6845 / 3637 |
| Lighthouse | 16383 | 15375 | 15375 | 0 / 54 / 0 |

All effective scale multipliers are one; all pre-scale global black values are
zero. Nikon input metadata reports black 1008 before processing. The night input
has a 6x6 repeating black pattern, whose values are not retained by this observer.
These different stages must not be compared as though all values share an
unchanged black origin. No automatic-maximum effect size is claimed from this table.

The portrait's recorded data maximum exceeds its scale maximum by about 3.78%.
This identifies potential processing headroom loss, with actual green output
ceiling samples. It does **not** locate those samples on the forehead, establish
their lost amplitudes, or prove they explain overall portrait darkness. sRAW also
means this is already decoded RGB rather than an untouched CFA observation.

All four inputs are proprietary RAWs with no DNG BaselineExposure tag. Their
technical zero EV therefore cannot be interpreted as a standardized middle gray.
EXIF settings are retained; calculated EV100 remains a settings descriptor, not
incident luminance, film exposure or a recommended compensation.

Paired camera fingerprints match in all cases. Full camera means and technical
statistics also exactly match the earlier BASE-01A reports, independently of the
new observer. No attractive-output rebaseline was performed.

The night matrix maps decoded camera `[1,1,1]` to ProPhoto approximately
`[1.60560,0.72890,1.87972]`. Equal output-ceiling codes are not a measured neutral.
Together with the earlier RAW near-ceiling plateau, this explains why an unchanged
technical input can present a magenta clipped core without proving its original
color. Lowering viewing exposure cannot restore missing channel relationships.

Reopened the retained night lamp and portrait forehead comparisons. The lamp is
flat and purple in both technical and ACES views; the forehead retains more
texture in the ACES +2 view. These are prior, unchanged BASE images, not new
renders or evidence that this audit visually fixed either issue.

## Decision And Next Gate

Accept the observational contract. Retain BASE-01A as an offline diagnostic/viewing
reference; **hold camera calibration, photographic default and film integration**.

Operational reference for subsequent controlled experiments:

1. Preserve existing decoded camera units and record their exact normalization.
2. Apply the technical matrix with signed/above-one working coordinates retained.
3. Keep explicit scene placement at 0 EV unless a caller deliberately chooses
   another value; it is not a measured camera middle-gray point.
4. Keep view-only exposure separate, with no histogram/Lightroom fitting.
5. Propagate processing-ceiling and prior RAW reliability warnings. Do not infer
   highlight color, apply automatic whitening, or call integer-code recovery a
   reconstruction of capture radiance.

Next: design and qualify **one separately versioned fixed-normalization/headroom
candidate** through the existing decoder. Compare precision, linear scaling,
channel clipping, demosaicing, unchanged geometry and actual fixed-EV crops.
First isolate the portrait's processing overrun from the night RAW plateau.
If the candidate cannot preserve useful headroom without damaging ordinary pixels,
record that failure and retain the explicit reliability limit. No stronger glow,
film-curve compensation or spectral-solver restart.

## Verification And Retention

11 exposure-audit tests and 21 baseline tests pass. Existing exposure verifier (7),
HAL transport reference (22), HAL inspector (8) and storage (7) tests pass.
All nine rebuilt Release native CTests pass (44.75 seconds in the final run).

Final corpus retained 74,755 bytes at the supervisor's peak under a deliberate
16 MiB session budget, well below the 192 MiB ceiling. No image artifacts or RAW
copies were produced. The initial failed report remains at
`test-outputs/base01-exposure-audit`: a validator incorrectly rejected an unused
zero fourth multiplier before scaling. This was fixed, regression-tested, and the
whole corpus rerun to a fresh directory. The failed run is not acceptance evidence.
These compact reports need no bulk cleanup. Generated aggregate after the audit:
123.75 MiB; D: free 20.69 GiB. No C: test storage or duplicated dependencies/builds.

## Startup Commands

From the repository root, using the existing active build:

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_reference_input
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/exposure-review-new --limit-mib 16 -- python tools/raw_exposure_reference.py --corpus baseline_smoke_v1 --output test-outputs/exposure-review-new
python tools/research_storage.py status
```

Use a new output child each time. Single-input mode replaces `--corpus ...` with
`--raw 'E:/new_raws/4592278954.raf'`. `--raw-root` can point the named corpus at an
existing read-only collection; `--adapter` selects the already-built executable.
There are no automatic exposure controls or shipping startup changes.

```powershell
python tools/research_storage.py run --output test-outputs/exposure-tests-new --limit-mib 4 -- python tests/test_raw_exposure_reference.py --output test-outputs/exposure-tests-new
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
```
