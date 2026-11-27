# Implementation 23: Combined Spatial Readout Review

Date: 2026-11-27. Branch: `scene-analysis-v2`. Offline only; no app/default change.

## Scope And Decision

**Accept scoped composition of the existing stages for continued stock authoring.**
No change to the accepted scene tone/color, exposure placement, ACES view, grain
controls or halation/bloom equations. This does not close strong-stock halation,
grain realism at every scale, spectral selectivity or preview/export parity.

`tools/scene_spatial_reference.py --with-grain` compares four states:

```text
off:      scene -> frozen character -> ACES
grain:    off -> sRGB decode -> existing grain -> sRGB encode
spatial:  scene EV once -> bloom/halation -> fresh analysis -> character -> ACES
combined: spatial -> sRGB decode -> same-identity grain -> sRGB encode
```

The producer renders only off/both spatial variants in this mode. The additive
`grain_enabled` flag/config/worker hash distinguishes it from the existing spatial
review. `entry.outputs` contains those two scene variants for overview/crop;
`entry.combined` contains the four final readouts for both regions, schema
`dfee.combined-spatial-readout.v1`. The enclosing schema remains
`dfee.scene-spatial-photo.v1`; default non-grain behavior is unchanged.

## Contract Checks

`tools/combined_spatial_readout.py` reuses the existing native grain worker and
transfer/validation helpers, not another noise algorithm. Both grained inputs use
the same RAW-content-derived unsigned source ID, seed, full oriented geometry and
unchanged controls. Grain tonal response can differ with input brightness; this
does not mean a different random field was selected. No per-arm reseeding.

Overview uses whole-frame AREA field projection. Crops require native pixels with
the original source origin; resized crops are rejected. Matching shapes, frame
aspect, bounds, source identity, native job/control/seed identity, encoded-domain
tolerance and immutable source buffers are checked. Native zero-strength jobs
must return the input exactly; ungrained encoded buffers bypass transfer entirely.
No second sRGB encoding is applied to ACES output except after an explicit decode
and actual grain operation. The previously qualified tiny OCIO transfer overshoot
is bounded only for grain input, never for signed scene color.

Four new tests cover malformed geometry/identity/display values, invalid CLI
controls before decode, actual native repeatability, control/origin preservation,
zero-strength equality, buffer immutability and intermediate pruning. Two runs of
the synthetic combined test produce byte-identical comparison PNGs.

## Actual Image Review

All six overview/native-crop comparisons were opened. Layout: off/grain above,
spatial/combined below. No retuning or brightness matching during review.

| Case | Overview / native crop | Observation |
| --- | --- | --- |
| Night | 256px / 384px lamp boundary | Grain is evident outside the clipped core at native scale; small warm fringe remains continuous, without an obvious new dark rim, purple cloud or detached ring. Overview grain is much weaker after area integration. |
| Portrait | 320px / 192px earring and skin | Skin/detail remain visible; spatial warmth and readout texture coexist without obvious new color clipping. Native grain is conspicuous and not proof of measured Portra granularity. |
| Flower | 320px / 192px petal detail | Color and tonal body remain. Added texture is pronounced on smooth petals at native scale, quieter at fit; spatial warming of cool colors is still present, not concealed by grain. |

Encoded RMS from off (0..1, not perceptual Delta E; compare within each row):

| Case / region | Grain | Spatial | Combined |
| --- | --- | --- | --- |
| Night overview | .000319 | .006944 | .006952 |
| Night native crop | .020013 | .012950 | .023664 |
| Portrait overview | .000832 | .005950 | .006009 |
| Portrait native crop | .020286 | .012689 | .024015 |
| Flower overview | .001697 | .021820 | .021884 |
| Flower native crop | .018588 | .024800 | .031273 |

Scope: stable composition at current authored settings, not universal stock
matching or a claim that grain is perfected. Do not infer exact nonlinear
full-resolution render/downsample parity from field projection alone.

## Evidence, Verification And Storage

Completed guarded runs (two comparison PNGs each):

- `test-outputs/combined-spatial-night-20261127`: 36.53 s, 12 MiB cap.
- `test-outputs/combined-spatial-portrait-20261127`: 31.86 s, 8 MiB cap.
- `test-outputs/combined-spatial-flower-20261127`: 38.64 s, 8 MiB cap.

Each observed peak was 6.93 MiB, dominated by the native qualification atlas before
immediate compaction. Scene PFMs are validated/viewed and pruned before grain
inputs; grain inputs/results are validated, loaded into RAM and pruned before PNG
publication. No new PFM retention, guard failures, copied RAWs, dependencies,
environments, build trees or C: spill in this milestone.

`test-outputs/combined-spatial-tests-20261127`: four focused tests pass.
All 13 native CTest suites pass (33.98 s). All 388 research Python tests pass,
zero failures/errors/skips (91.42 s), recorded in
`test-outputs/combined-spatial-regressions-20261127/report.json`.
Final occupancy: 1014.57 MiB /1024 MiB, D: free 18.39 GiB; 9.43 MiB aggregate
headroom remains. No new combined PFMs remain. Further large reservations require
reviewed pruning, not a larger aggregate limit or C: spill.

The photo batches preceded extra validation of overview aspect/native ROI
metadata; those checks change no pixels. All record their actual producer hash.
Night used the initial helper and has no helper hash; portrait/flower record the
subsequent helper hash. The later helper changes pruning order and validation,
not pixel algorithms. Preserve this provenance limitation, do not invent a missing
hash or rewrite the historical records. The final helper's native deterministic
composition is exercised by the current full regression suite.

## Startup And API

From the repository root; use a NEW output path and check aggregate headroom:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/combined-NEW --limit-mib 8 -- $py tools/scene_spatial_reference.py --output test-outputs/combined-NEW --cases portrait --overview-edge 320 --crop-edge 192 --with-grain
```

`--wide-crop --crop-edge 384` retains the original 384px review extent at native
scale, as used for the lamp; run cases sequentially in separate output directories
when headroom is tight. Existing-output paths remain rejected. This is a research
CLI, not a new server endpoint or desktop feature.

## Next Gate

Proceed to the [Kodachrome 64 audit and roadmap](kodachrome64-review-01.md).
That stock needs an independently authored reversal response, not a renamed
Portra profile or direct import of legacy Adobe-baseline coefficients. Acutance,
film-balance behavior, camera/input coverage, final parity/performance and versioned
app/persistence/export delivery remain open engine responsibilities.
