# Analysis Handoff 01

Audited: 2026-11-27. Branch: `scene-analysis-v2`.
Status: source/report audit and proposed integration contract. No runtime
attachment, rich-feature qualification or new color rendering is claimed here.

Follow-up: [Implementation 10](implementation-10.md) implements the native bundle
and offline attachment. The findings below describe the pre-implementation audit;
portable content-hash/crop-cache binding and a film consumer remain incomplete.

## Finding And Scope

The technical scene boundary is implemented. The rich analyzer exists and has
useful tested components, but it is not a qualified new-path analysis bundle and
is not consumed by the offline film renderer. Earlier descriptions of a verified
analysis foundation must not be read as verification of that complete handoff.

Direct evidence:

- `cpp_engine/include/dfee/scene_input.hpp` and `src/scene_input.cpp` provide
  signed full-frame statistics and a positive-Y exposure summary.
- `cpp_engine/tools/dfee_float_raw_reference.cpp` exports that summary and the
  scene descriptor, not `ColorAnalysis` or `SpatialAnalysis`.
- `tools/float_raw_reference.py` verifies the technical report. The Portra runner
  then loads RGB proxies and calls `SceneFilmPipeline.render` without a sidecar.
- `tools/scene_film_pipeline_reference.py` accepts RGB rows, exposure controls
  and gamut policies, but no analysis or registered image geometry.
- The retained Nikon portrait technical report explicitly says
  `optional_analysis_attached: false`, highlight `map_capability: summary_only`.
  Its oriented full frame is 3280 x 4948; exposure summary is available. Evidence:
  `test-outputs/portra800-raw-20261126/portrait_nikon/technical/report.json`.

The foundation task is to qualify and connect relevant information, not rerun a
large scene-analysis redesign or make every statistic alter pixels. Baseline
rendering remains supported without optional global/spatial analysis.

## Feature Audit And Intended Consumers

Q = scoped technical path qualified; R = reusable but new-path qualification
needed; M = genuinely missing. None of the richer features below is currently
attached to this renderer.

| Signal | State and actual meaning | Proposed consumer / prerequisite |
| --- | --- | --- |
| Signed scene RGB, matrix, relative scale | Q; ProPhoto/D50, not absolute radiance | All local transforms; immutable required input |
| Signed Y extrema and negative/zero/positive counts | Q; full-frame observations | Domain checks and diagnostic denominators; not a tone correction |
| Positive-Y EV min/max/mean | Q; log2(Y/0.18), nonpositive excluded | Exposure diagnostics; not automatic placement or per-record film exposure |
| Local signed Y and positive-Y EV | Derivable from Q pixels; no exported map | Exposure-dependent tone/color, validity mask required; compute at render resolution |
| Local hue, chroma and hue reliability | R; ProPhoto conversion exists, maps not exported | Hue-selective response and near-neutral stability; qualify conversion/thresholds |
| Three smooth exposure-zone weights | R; existing fixed-EV helper tested | Blend shadow/mid/highlight color behavior; not seven median-centered masks |
| Tonal percentiles, key, occupied range | R; legacy analyzer requires nonnegative Y | Diagnostics and explicit placement recommendation; signed validity/tails first |
| Relative-chroma statistics / neutral ratio | R; C/L descriptor, not spectral saturation | Explicit color-assistance limits and diagnostics; not automatic cast removal |
| Reliable hue distribution / entropy / palette ratios | R; reliability-weighted descriptive occupancy | Coverage checks and explicit assistance; red/orange is not skin identity |
| Exposure-hue-chroma occupancy | R; 16 x 13 x 8, terminal bins include tails | Compare scene coverage with stock response; report tails/denominators separately |
| Capture ceilings, plateau, reconstruction summary | Q summaries only; no verified sensor saturation | Record limitations; cannot target uncertain individual pixels |
| Registered per-channel highlight/reconstruction influence | M in this handoff | Required before any per-pixel reliability-gated correction; do not guess from RGB |
| Texture, edge, fine/coarse structure | R; proxy-scale dependent | Later grain/detail diagnostics, not mandatory for local color response |
| Noise estimate and evidence confidence | R; heuristic, not calibrated sensor noise | Later explicit grain assistance; must not erase texture or existing source grain |
| Compact/broad bright regions | R; brightness/geometry estimates | Later optical-effects diagnostics; not emitter classification or glow permission |
| Legacy grain/halation source/receiver masks | Present but incompatible with new guarantees | Do not import as new exposure transport or reliability maps |
| Illuminant spectrum / lost highlight brightness / material identity | M and not generally recoverable | Explicit assumptions or abstention; WB/ISO/palette cannot supply these facts |

Color statistics named `sat_*` currently measure Oklab chroma, not a universal
saturation unit. `cyan_blue_ratio` is a selected hue mass, whereas
`warm_cool_ratio` divides two selected masses; document denominators, not names
alone. Hue reliability describes color-coordinate stability, not capture fidelity.

## Concrete Compatibility Findings

1. `compute_working_luminance` clamps negative Y. `analyze_tonal` and
   `analyze_spatial` reject negative luminance. Preserve signed statistics before
   any explicitly declared nonnegative descriptive branch; do not change legacy
   callers underneath the app.
2. `generate_zone_masks` floors Y at 1e-10. Its EV image uses 0.18, but its seven
   masks use the supplied anchor. Do not pass median-relative zones off as fixed
   exposure. The separate `exposure_zone_weights` helper has fixed coordinates.
3. `analyze_color` supports signed ProPhoto coordinates, but floors Y for the
   occupancy EV and folds exposure/chroma tails into edge bins. Nonpositive and
   tail mass need explicit separate accounting in the new sidecar.
4. The three `sat_shadow/mid/highlight_mean` summaries use individual seven-zone
   masks 1/3/5, not the grouped three-zone helper. These summaries and renderer
   blend weights are not interchangeable.
5. Default `AnalysisProvenance` says linear sRGB and working-RGB threshold 0.99.
   Explicit new-path provenance must replace these defaults, not inherit them.
6. The spatial analyzer reduces using bilinear interpolation to a 1000-pixel
   edge and uses fixed pixel kernels. Bright-source energy and texture/noise
   resolution invariance are unqualified. Its legacy receiver mask includes
   `1-Y`, which can be negative for scene HDR samples; do not reuse it here.
7. Global scene reports cannot establish a per-pixel highlight uncertainty map.
   A high working RGB value or unreliable hue is not a substitute for CFA evidence.

## Proposed Integration Contract

Use an additive companion contract, proposed ID `dfee.film-analysis-input.v1`.
Do not silently broaden the existing basic `dfee.scene-analysis.v1` report into
a fully qualified rich schema. No executable schema or serialized types are
implemented by this document.

### Required Binding

- Source identity, technical pixel revision, input-buffer content digest,
  dimensions, RGB matrix/white IDs, already-applied scene EV and producer version.
- Oriented full-frame dimensions, crop rectangle in that frame, actual grid
  dimensions and pixel-to-frame mapping. Do not infer a square footprint from
  the requested long-edge alone; use actual output dimensions.
- Distinguish full-frame summary, analysis proxy and render crop. A crop must not
  be presented as a full-frame summary or trigger silent scene reanalysis.
- Every feature has `available`, `unavailable` or `unqualified` state, algorithm
  ID, units/reference, sampling/grid, validity denominator and reason when absent.
  Absent values are null/unavailable, not fake zeros or confidence one.

### Three Capability Groups

**Local render signals:** derive on the actual scene render grid from immutable
pixels: signed Y, positive-Y validity, fixed-reference EV, color coordinates and
hue reliability. Stream/tile these signals instead of persisting a feature cloud.
Coordinates used for color adjustment may differ from analysis descriptors, but
must be explicitly named; summary Oklab C/L is not automatically a control unit.

**Global descriptive summary:** bind the full-frame or declared proxy revision;
include positive-EV distribution, exclusions, tails and qualified color occupancy.
Consumers declare a named assistance mode. Fixed stock mode ignores global
composition. Adaptive mode records its bounded parameter changes; it is not
forbidden, but must be explicit and tested for consistency across related images.

**Spatial/reliability evidence:** a capability envelope initially reports
`summary_only` for highlights and unavailable/unqualified registered maps.
Never synthesize pixel reliability by broadcasting a global count. Spatial
consumers requiring maps fail capability checks without failing unrelated color
rendering. Grain/halation remain separate future owners.

### Exposure, Validation And Cache Rules

Analysis measures pre-film technical scene pixels. Fixed scene EV is log2(Y/0.18)
for Y>0, with 0.18 a declared coordinate convention, not film calibration.
Film EV must be owned downstream; a color-control exposure coordinate may add
that explicit control once, but cannot relabel it as measured record exposure.
Changing film or view controls does not recompute source analysis. Changing scene
pixels, scene EV/WB, matrix, orientation, crop/grid or analysis algorithm invalidates
affected cached values. Global frame summaries and local crop bindings have
separate keys. Never hash the full RAW repeatedly for each feature/render.

Reject nonfinite/malformed payloads, wrong source/revision/space/grid and stale
bindings. Missing optional groups disable their dependent assistance with a reason;
requesting assistance without its required group is an explicit capability error.
Do not silently switch to legacy Adobe-developed analysis. Valid analysis has no
pixel effect until a named consumer uses it. Reports list attached and consumed
capabilities separately, so attachment alone cannot masquerade as integration.

## Implementation Sequence And Acceptance

1. **ANALYSIS-01 (this audit complete):** source-to-consumer inventory, semantic
   gaps, binding/capability contract and roadmap ordering.
2. **ANALYSIS-02 (next):** implement typed binding/validation and bounded local
   signal generation; qualify existing color primitives against independent
   matrix/color controls. Add explicit signed/zero/tail accounting and additive
   optional runner attachment. Default pixel output remains unchanged.
3. **ANALYSIS-03:** connect the first reviewed exposure-dependent color consumer;
   prove that it actually consumes the local signals. Qualify optional global
   summaries in the same batch where practical, but defer spatial maps unless a
   chosen effect needs them. Then run the Portra stage diagnosis and authoring.

Tests: immutable source and disabled-output equality; stale/wrong-source/space/
geometry rejection; no-positive-Y availability; signed/HDR and near-neutral color;
known exposure scaling; independent D50-to-D65 expectations; hue-wrap continuity;
histogram mass plus explicit tail/exclusion accounting; fixed-mode equal-patch
response across compositions; explicit adaptive-mode reporting; crop/proxy/native
registration; view/stock changes do not rebuild scene analysis; bounded memory.

Inspect actual daylight, night, portrait and chrome cases after runtime attachment.
Summary-statistic agreement alone cannot validate local response or spatial maps.
No claimed rendered improvement until a consumer is enabled and photos inspected.

## Reuse, Validation And Commands

Checked official sources on 2026-11-27:

- [Colour 0.4.6 Oklab](https://colour.readthedocs.io/en/v0.4.6/generated/colour.XYZ_to_Oklab.html):
  reference conversion expects D65 XYZ. Reuse existing Bradford/ProPhoto code,
  cross-check against the pinned research dependency, not a new color-space solver.
- [OpenCV resizing](https://opencv.org/resizing-and-rescaling-images-with-opencv/):
  AREA is the established image-reduction option already used by the technical
  proxy producer. Keep that producer; do not assume nonlinear statistics commute
  with reduction or label proxy peaks as full-frame measurements.

On this audit, four active Release CTest targets passed: analysis, density,
scene input and scene linear. These are existing scoped regression checks, not
new rich-handoff qualification. No native rebuild or new test coverage claimed.
No new renders, dependencies, research outputs, endpoints or services.

From repository root in PowerShell:

```powershell
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R 'dfee_(analysis|density|scene_input|scene_linear)_tests$' --output-on-failure
```

Future evidence production uses the active build/shared venv and guarded runner,
with a 64 MiB session cap and existing aggregate/free-space limits. Preserve the
original photos and unrelated worktree changes. No duplicate decoder or build.
