# Implementation 24: Independent Kodachrome 64 Tone

Started: 2026-11-27; completed: 2026-11-28. Branch: `scene-analysis-v2`. Offline only.
Approved scope: K64-A/B in the [reviewed roadmap](kodachrome64-review-01.md).

## What Changed

Added `authored:kodachrome64-tone.v1`, recipe `kodachrome64-tone01`, constructed
from a fresh identity `CharacterProfile`. Only `tone_ev_curve` changes. It does
not inherit Portra, legacy Kodachrome compensation, palette, grain or glow.
The existing monotone scene-EV response and pinned ACES view are reused; there
is no new solver, decoder, shipping dependency, endpoint or desktop integration.

The [versioned target sheet](kodachrome64-tone-target-v1.proposed.json) gives
absolute neutral targets, not differences from another film. Its `.proposed`
filename and status distinguish an authored stock candidate from measured
sensitometry or an accepted rendering default. Units and processing ownership:

```text
technical signed/HDR ProPhoto/D50
  -> explicit input placement (fixed per photograph)
  -> local scene-EV tone curve (identity palette)
  -> readout EV 0
  -> sole pinned ACES 2.0 SDR view
  -> encoded preview; no additional sRGB encoding
```

Neutral input is `.18 * 2**EV`. The curve changes scene exposure as a function
of local luminance; positive-Y colored samples retain their RGB ratios before
viewing. Nonpositive-Y samples bypass tone. Exact black is preserved. Unit-slope
linear tails are defensive handling, **not** physical reversal density limits.
The combined curve/view shoulder is the authored photographic response; do not
attribute ACES highlight behavior to film chemistry.

## Evidence And Reuse

Reviewed page 4 of the Kodak-authored [June 2009 E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf),
chart F002_0490AC, daylight / 1/50 second / K-14 / Status A. One shared PDF is
retained under the active build, 74,336 bytes, SHA-256:
`484aa096910b000231c40ee57e75a0a20d7b525be6903aa3a4523ddcdca53ef0`.
This is a primary publication hosted by an archive, not a maintained Kodak page.
`test-outputs/k64-source-review-20261127/page4.png` was opened and inspected.

The published positive-density curves decrease with exposure and have rounded
extremes and a steep middle region. They are not the increasing scene-EV
appearance transform implemented here. No numeric density digitization, Status A
to working-RGB conversion, MTF fit or color calibration was performed. All eleven
target windows and thirteen curve knots are **authored**, not measured Kodak data.
The independent reference reuses [SciPy PCHIP](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html),
with the engine's existing endpoint/tail policy, rather than a custom fitter.
Reusing neutral replay/metrology helpers does not import another stock's look.

An initial numerical preflight put the -5/-3/-2/-1 EV shadows below the fixed
targets (Y approximately .000059/.001631/.009321/.044378). Those four knots were
revised **before photographic review**, without relaxing the target windows.
Its guarded command remains in `k64-tone-preflight-20261127`; no bulk images.

## Numerical Results

Final composite display-linear Y_D65 at the fixed neutral exposure coordinates:

| EV | Y | Target |
| --- | --- | --- |
| -8 | .000000711 | Pass |
| -5 | .000110253 | Pass |
| -3 | .002859025 | Pass |
| -2 | .013423224 | Pass |
| -1 | .056434303 | Pass |
| 0 | .147706794 | Pass |
| +1 | .352047940 | Pass |
| +2 | .592109148 | Pass |
| +3 | .765033197 | Pass |
| +5 | .925649314 | Pass |
| +8 | .988055816 | Pass |

All eleven authored windows pass. Composite middle log2(Y)/EV slope is 1.3432,
within the authored 1.20-1.60 window. The independent replay covers 257 native
samples, thirteen joins and eighteen black/signed/HDR/colored-exposure controls.
Maximum curve value error is 2.67e-15, derivative error 4.45e-16 and finite-
difference discrepancy 1.27e-6. Float neutral RGB replay error is zero in this run.
These results qualify implementation against authored goals, not Kodak accuracy.

Ten new Python tests cover target/view/control rejection, pinned source identity,
independent native replay, neutral targets, explicit target misses, dense
monotonicity, tails, existing-output rejection and hidden photo-palette changes.
All fourteen native CTest suites pass (39.84 seconds). All 398 research Python
tests pass (101.19 seconds), with zero failures, errors or skips. Results are
recorded in `test-outputs/k64-tone-regressions-20261127/report.json`. The nested
zero-budget guard rejection printed by that suite is an intentional storage test,
not an over-budget Kodachrome run. The legacy app/export suite is not newly
qualified by these research/native results.

## Photographic Findings And Decision

Opened equally scaled overview pairs and native 160-pixel crops from:

| Case | Fixed input EV | Observation |
| --- | --- | --- |
| Flower / Panasonic RW2 | +2 | Upper mids, sky and petals brighten. Warm petals remain differentiated, but bright yellows approach cream; final palette/highlight interaction is unresolved. No color profile was applied. |
| Portrait / Nikon NEF | +1 | Face and background brighten; dark hair, eyes and shadow contours remain. No obvious new neutral-axis cast. Strong highlights and skin need another review with the actual palette. |
| Night lamp / Fuji RAF | +1 | Core stays neutral, upper-lit surfaces brighten, deep sky remains dark. No new purple wash or spatial glow in the reviewed outputs. The tight native crop primarily checks the clipped core, not a qualified full halo boundary. |

Each identity/tone pair shares explicit placement, source, viewing and geometry.
These are the retained review placements, not ISO64-derived gain or per-stock
brightness fitting. Source identity, full technical statistics and frame geometry
match each preceding accepted camera baseline exactly. Full profile comparison
confirms identity palette with only the declared ID and tone knots replaced.
Viewing-buffer hashes remain unchanged. PNG encoding alone clamps display bounds;
scene floats remain signed/HDR, with no whitening or invented highlight brightness.

**Decision: accept the scoped tone-only candidate as a foundation for K64-C;
hold final stock appearance and app promotion.** The visible increase in upper
tones is not by itself proof of convincing Kodachrome. Do not call these color-
neutral photographs finished emulation or hide palette/view failures with exposure.

## Retention And Reproduction

Reports and comparison PNGs are retained locally under:

- `test-outputs/k64-tone-controls-20261127`: compact neutral/native verification.
- `test-outputs/k64-tone-flower-20261127`: overview, petal crop and reports.
- `test-outputs/k64-tone-portrait-20261127`: overview, skin/earring crop and reports.
- `test-outputs/k64-tone-night-20261127`: overview, core crop and reports.
- `test-outputs/k64-source-review-20261127`: PDF review and provenance.
- `test-outputs/k64-tone-regressions-20261127`: compact regression report.

All generated photographic PFMs were validated, hashed and pruned before PNG
publication. Per-case reports list removed names/bytes/hashes; historical PFM names
are not evidence of currently available float maps. Largest observed photo session
peak was 3,806,196 bytes, below its deliberately declared 6 MiB cap. No RAW copies,
new environment, build clone or C: spill. The PDF remains one shared cached copy;
PyMuPDF was used only for research-page inspection, not linked/shipped with the app.
Photo labels were shortened in the runner after the first two runs; their retained
long labels truncate in the small crop headers, not the image pixels. No image
was rebaselined or rerendered merely to change a label.
Final aggregate storage is 1015.90 MiB / 1024 MiB, with 18.38 GiB free on D:.
The three retained photo sessions total about 1.19 MiB including reports; numeric
controls and the source-review page add only compact evidence. Machine reports
retain their original pending-review fields; the human review/decision is above.

From the repository in PowerShell, with the existing research environment and
the hash-verified shared PDF above available (the runner fails if it is absent
or different):

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_kodachrome64_tone_reference dfee_float_raw_reference --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-tone-controls-next --limit-mib 1 -- $py tools/kodachrome64_tone_reference.py --output test-outputs/k64-tone-controls-next
python tools/research_storage.py run --output test-outputs/k64-tone-flower-next --limit-mib 6 -- $py tools/kodachrome64_tone_reference.py --output test-outputs/k64-tone-flower-next --case flower
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py run --output test-outputs/k64-tests-next --limit-mib 4 -- $py tools/run_engine_regressions.py --output test-outputs/k64-tests-next --group research
python tools/research_storage.py status
```

Use a new output path each time; `--case portrait` and `--case night` select the
other two trials. Cases run sequentially. The producer uses read-only originals
in `E:/new_raws` and retained camera-baseline JSON for exact ROI/source comparisons;
it fails rather than silently inventing replacement geometry. Check aggregate
headroom before running; do not raise the 1 GiB limit to repeat this batch.

## Open Work / Next Gate

1. K64-C: author independent hue/chroma/depth/compression coordinates and validate
   colored exposure sweeps, neutral preservation and neighboring-color separation.
2. Review the combined tone/palette on these anchors, daylight foliage/chrome and
   an unseen supported photo, then fixed -1/0/+1 EV brackets. Revisit highlight
   brightness if palette interaction washes out yellows/skin; no silent fitting.
3. Choose K64 grain/spatial controls independently after local response acceptance.
4. Keep acutance, explicit film-balance behavior, sRAW support, source reliability,
   zoom/export parity and versioned app migration as genuinely open engine gates.

The accepted Portra candidate, stock YAML, saved edits, source photos and desktop
defaults are unchanged. Rejected shortcuts remain copying Portra/legacy curves,
claiming measured reversal chemistry, negative inversion and automatic exposure
or glow compensation.
