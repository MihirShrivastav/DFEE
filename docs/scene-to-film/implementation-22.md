# Implementation 22: Scene-Linear Halation And Bloom

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: implemented and checked offline. [Findings and decision](spatial-findings-22.md).
Approved design: [halation/bloom review 01](halation-bloom-review-01.md).
No shipping/default, saved-edit, stock-profile or installer changes.

## Delivered Boundary

`scene_spatial.hpp/.cpp` implements signed ProPhoto/D50 optical redistribution
and a separate nonnegative-Y-driven authored return. Normalized cell-integrated
Gaussian kernels reuse the existing reference mathematics and installed OpenCV
separable filtering. Zero exterior exposure defines finite-aperture escape.
Signed coordinate integrals are explicitly not a photon-energy ledger.

Bloom: `(1-b) E + b Kb(E)`. Halation: `g Kh(max(Y,0)) c`, added before character,
with authored return color normalized to Y=1. No red-object selection, hard
highlight threshold, arbitrary core subtraction, screen blend, RGB floor, upper
clamp or new chemistry/spectral solver. Clipped brightness stays unknown.

`apply_scene_spatial` takes immutable full-frame SceneInput, controls and explicit
exposure EV. Nonzero effects apply EV once, assign a new pixel revision/instance,
preserve the original camera/capture evidence and require fresh analysis. The
character renderer then receives 0 EV. Zero controls return nullopt, retaining
the original scene, analysis and existing character-EV path exactly.

The additive `scene-input.v1.spatial_processing` field is null for technical-only
input and records the separate processing ledger for derived pixels. Technical
context remains the original camera-stage record, not a rewritten exposure claim.
Already-processed spatial input is rejected rather than accidentally compounded.

## Offline API

`dfee_float_raw_reference` accepts optional `spatial` in each explicit character
variant. All six controls are required:

| Control | Meaning / limit |
| --- | --- |
| `bloom_fraction` | Redistribution fraction, 0..1 |
| `bloom_sigma_mm` | Authored virtual-gate PSF sigma, 0.000001..10 mm |
| `halation_gain` | Authored effective returned-Y gain, 0..1 |
| `halation_sigma_mm` | Authored virtual-gate return sigma, 0.000001..10 mm |
| `return_color` | Three nonnegative ProPhoto coordinates, positive Y, each <=100 |
| `frame_mm` | Explicit oriented virtual gate, two positive dimensions <=1000 mm |

The virtual gate is not the physical camera sensor. Active kernels require
sigma >=1.25 pixels on each axis and <=4096 pixels; underresolved input fails
instead of changing radius/gain. Controls and exposure must be finite; input and
output must be finite float RGB. Values above one and signed channels survive.

Optional `technical_long_edge` in Python `raw.run_case` and the native request
controls only the retained technical overview, not processing/transport resolution.
Default 1024 is unchanged; explicit integers 16..2048 are accepted. The spatial
runner supplies its smaller overview size. `--overview-edge`, `--crop-edge` and
`--wide-crop` bound retained comparisons; use a single case for wide native crops.

Reports: native `dfee.scene-spatial.v1`, photo review
`dfee.scene-spatial-photo.v1`, compact qualification
`dfee.scene-spatial-controls.v1`. Native reports expose controls, original parent
revision/instance, exposure ownership, geometry, source/return integrals and
nonpositive-Y exclusions. Peak-source coordinates/Y and returned Y at the peak
are explicit diagnostics, not a lamp detector or brightness recovery.
Return color/source-selectivity is explicitly authored,
not measured. Equal-Y sources share returned magnitude regardless of hue; this is
a known limitation, not recovered film spectral sensitivity.

The photo runner freezes the accepted character profile and sole ACES view.
Off/bloom/halation/both use input placements from the preceding review, with no
automatic brightness fitting and no grain. A fresh native synthetic atlas is
verified against the independent frozen-tone target before photo processing;
only scoped verified controls are retained, not another bulk synthetic atlas.

## Checks So Far

- All 13 native CTest suites pass (39.64 s in the final run).
- All 384 research Python tests pass, zero failures/errors/skips (98.63 s).
- Nine new Python reference tests pass, including independently computed native
  impulse agreement, equal-Y sources, source immutability, signed/HDR/off/black,
  uniform interior, area growth, localization and invalid controls.
- Native scene-input tests reject stale analysis and repeated spatial application;
  original technical/highlight evidence is unchanged.
- An impulse experiment measures approximately 15.66% relative L1 difference
  between reducing transported exposure and independently transporting its
  reduced source. AREA preserves the integrated returned contribution. This is
  evidence AGAINST reduced-preview equivalence; production uses full-frame
  transport before AREA/ROI. Nonlinear character and reduction still do not commute.

Photographic findings are recorded separately. Native
kernel tests do not establish stock calibration, full app/export parity or final
default settings. Independent native impulse maximum error: 1.5523e-7.
The final runner also verifies the prior accepted controls hash and full profile,
not merely agreement with a newly generated standard. All retained batches match
that accepted tone/color profile exactly; no silent palette change.

## Startup And Storage

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_spatial_tests dfee_scene_input_tests dfee_float_raw_reference --parallel 2 -- /v:q
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
& $py -m unittest tests.test_scene_spatial_reference -q
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/spatial-NEW --limit-mib 20 -- $py tools/scene_spatial_reference.py --output test-outputs/spatial-NEW --cases night portrait reflective flower
python tools/research_storage.py run --output test-outputs/spatial-tests-NEW --limit-mib 8 -- $py tools/run_engine_regressions.py --output test-outputs/spatial-tests-NEW --group research
```

Use a new output directory and inspect aggregate headroom first. The initial
`scene-spatial-20261127` attempt was stopped by the 20 MiB guard, not accepted.
Its full synthetic atlas plus image intermediates exceeded the cap. Exact owned
regenerable files were pruned, with hashes/bytes in `pruned-intermediates.json`;
the failed master is explicitly marked interrupted. Source photos, user files,
reviewed reference images and active builds were not removed. The corrected
runner compacts the verified atlas immediately. A subsequent batch completed
night/portrait/car but stopped at flower when accumulated retention plus the
separate 1024 technical overview exceeded 20 MiB. The completed cases remain valid;
the master is explicitly interrupted, not complete. Technical overview size is
now explicit. Flower and the wider night boundary completed in separate 12/14 MiB
guarded runs. See findings for exact retained paths and manifests. All new spatial
PFMs are pruned. No global environment or duplicated dependency build. Current
occupancy requires reviewed pruning before another 20 MiB reservation; do not
raise the aggregate cap. Smaller outputs do not reduce transport resolution.

## Remaining Gate

Lamp boundaries, signs/red surfaces, chrome, skin and foliage have been inspected
at conservative settings. Next review the combined grain/effects appearance.
Strong-stock settings, spectral selectivity, nonlinear preview parity and app
integration remain held, not approved by the initial photographic pass.
Kodachrome 64 remains the user's next stock after this spatial milestone.
