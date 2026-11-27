# Implementation 25: Kodachrome 64 Local Color

Date: 2026-11-28. Branch: `scene-analysis-v2`. Offline reference only.
Implements the approved [K64 color design](kodachrome64-color-design-v1.md) using
the [character guide](kodachrome64-color-character-guide.md).

## Delivered Behavior

New recipe `kodachrome64-character01`, profile
`authored:kodachrome64-character.v1`, builds on **only** the independently authored
K64 tone factory. No Portra or legacy K64 palette/compensation is copied.
The tone curve, camera route, exposure ownership and sole pinned ACES view remain
unchanged. Shipping stock YAML, desktop dispatch, saved edits and installer are
not modified. This is an authored practical appearance, not measured K-14 chemistry.

The candidate adds:

- Smooth, modest circular hue organization; no wholesale blue-to-cyan conversion.
- Selective color gains with low-chroma warm-color restraint, not a skin mask.
- Monotone chroma curves that strengthen moderate color and slow extreme growth.
- Independently attributable selective-lightness depth, strongest in cool colors.
- Fixed exposure-group blending; weaker authored adjustments toward the extremes.
- Zero additional neutral-axis cast, global gain one and rational compression off.

The [versioned parameter manifest](kodachrome64-parameters-v1.json) records all
authored arrays, curves and expansion rules. Its expanded values were checked
against the native atlas profile; it is documentation, not a shipping preset
or new runtime loader. Node values are not the effective pixel-level response.

```text
qualified technical RAW, WB, highlight policy and camera characterization
  -> explicit input placement + creative film EV
  -> local features bound once from exposed input
  -> unchanged K64 tone
  -> hue / chroma mapping
  -> selective lightness at held opponent chroma
  -> readout EV 0
  -> sole ACES display rendering
```

No grain, halation, bloom, sharpening, semantic masks, histogram-driven stock
retuning, automatic exposure compensation or highlight whitening is added here.

## Reuse And Independent Verification

The existing periodic kernel, fixed exposure weights and native monotone response
are sufficient for this batch. [SciPy PCHIP](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html)
provides an independent curve reference; chroma tails use endpoint slopes while
the frozen scene-tone curve keeps its unit-slope policy. This distinction matters:
reusing the tone curve's endpoint policy for chroma would test the wrong response.
[darktable's color equalizer](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/color-equalizer/)
is an established precedent for separate hue/chroma/brightness responsibilities,
not a claim that our kernel is its algorithm. No external implementation was
copied, new solver introduced, dependency installed or environment duplicated.

The compact native control tool now accepts `--color-samples` with schema
`dfee.k64-color-samples.v1` and a finite RGB triplet array, capped at 20,000 samples.
It returns versioned profiles and stage traces for tone, palette, depth and full
ablations. No arguments retains its existing tone-control CLI/schema. Invalid
requests fail; this is a local research protocol, not a network endpoint.

Independent Python replay verifies matrices, scene-EV tone, periodic interpolation,
chroma curves, selective depth and final float rounding. Analyzer hue/reliability
and exposure weights are separately checked against independently reconstructed
coordinates, then recorded native weights isolate evaluator correctness. Independent
D65 Oklab metrology, not the evaluator's rounded matrix pair, measures acceptance.

Native scene tests embed the same sample in radically different surrounding
content. All four ablations give identical local output and preserve input buffers.
Additional tests cover exact black, disabled and nonpositive-Y bypass, signed/HDR
coordinates, invalid controls, neutral references and early versus late exposure.

## Numerical Findings

One combined atlas: **8,213 swatches per ablation**, four ablations, 32,852 native
stage traces. Requested luminance EV is held fixed when constructing colored
swatches; working coordinates may remain signed/above one. All **506 authored
response checks pass** without a coefficient iteration or target relaxation.

Checks include nominal gain/hue/depth windows, fixed-hue chroma monotonicity,
extreme growth, continuous circular hue progression including wrap, exposure
continuity and neutral drift. Full-native and independent final float output
match exactly in this run; largest normalized intermediate-stage discrepancy
is below 1.86e-14. These are implementation measurements, not historical film data.

Selected full-operator results at EV0, r=.30:

| Input hue coordinate | C/L gain | Hue shift | Selective depth EV |
| --- | ---: | ---: | ---: |
| 30 | 1.1889 | -.0078 deg | -.0457 |
| 60 | 1.1739 | -.1720 deg | -.0298 |
| 105 | 1.2013 | -1.3749 deg | -.0747 |
| 135 | 1.2091 | -2.1613 deg | -.1138 |
| 195 | 1.2350 | -1.9181 deg | -.1520 |
| 255 | 1.2374 | -2.0177 deg | -.1567 |
| 300 | 1.1889 | +.0965 deg | -.0876 |
| 330 | 1.2059 | +.3162 deg | -.0775 |

At warm low-chroma h30/r.08, gain is 1.0037; h60/r.08 is .9882. At r=.60,
the listed pointers retain gain around 1.00-1.055, rather than continuing the
moderate-color expansion. Those numbers describe C/L, not chroma alone; retained
atlas metrics include L and C and the replay traces isolate selective depth.
Incremental neutral opponent drift versus tone-only control is zero on the atlas
neutral set. Additional unit controls test RGB neutrals at Y=.001/.18/4.

All **409 research Python tests pass**, zero failures/errors/skips, 99.65 seconds
on the final rerun (initial full run: 131.63 seconds).
All **14 native CTest suites pass**, 50.55 seconds, including the new K64 locality
checks within the existing scene suite. The zero-budget guard rejection printed
inside the research suite is an intentional storage test, not an over-budget
K64 run. No claim is made that this reruns/qualifies the legacy app/export suite.
Final protocol review also rejects extra RGB channels and boolean channel values
explicitly, instead of relying on JSON-to-array conversion behavior. The native
K64 CTest target passed again after that diagnostic-only change. Coefficients,
RAW photographic producer and all atlas measurements remain unchanged.

## Photographic Review

Each source is decoded once, with four fixed variants: tone-only nominal, full
-1 EV, full nominal and full +1 EV. Overview/crop layouts use that order, top-left
through bottom-right. Labels show **creative EV**, not the separately declared
input placement. Readout EV remains zero in every arm; these are real early
exposure changes, not compensated push-development simulations.

Overview long edge is 256, with a native 128-pixel crop. These compact trials
do not qualify full-resolution export, arbitrary zoom or complete spatial boundaries.
The camera baseline's source identity, full technical statistics and geometry
are checked unchanged on the five existing anchors. Boat is a K64 holdout with
fresh contract verification, not a comparison to a retained camera-baseline report.

| Subject / fixed placement | Visual observation |
| --- | --- |
| Flower / +2 EV | Full nominal has clearer blue and foliage color and warmer petal body than tone-only. Bright yellow becomes pale at +1; dense lower exposures are a creative choice, not automatic new placement. |
| Portrait / +1 EV | Nominal skin and lips gain restrained warmth/color; hair and neutral background remain distinct. Under is substantially darker, over makes forehead/skin pale. One fair-skinned example does not qualify all skin. |
| Lighthouse / +2 EV | Modest cool-color organization, credible white tower, preserved cloud/land separation. Neutral stone and dry grass do not become artificially saturated. |
| Reflective red car / +2 EV | Red paint has stronger body with chrome/white highlights still distinct. Under retains a deeper red; over moves bright paint toward pale coral. Local color is not a reflection or glow detector. |
| Night lamp / +1 EV | Lamp core remains neutral and colored traffic lights remain separate. No new red-object glow or purple wash is apparent in these previews; the tight crop is mainly clipped core, not a full halo-boundary qualification. |
| Boat / +2 EV | Clear blue sky remains separate from cyan water and the white hull. Nominal color is modestly deeper; the exposure bracket changes brightness continuously. Its native crop checks sky/noise, not subject detail; source texture is not new grain. |

The bright-petal/skin loss of color at +1 is an observed **composite high-exposure
limitation**; exact attribution across local color, tone and viewing remains open.
It is not evidence that our extra color controls recovered highlight data.
It is not hidden with extra saturation, whitening, glow or exposure fitting.
Tone-only versus full holds the accepted tonal foundation fixed, so those
remaining high-exposure questions are explicit rather than silently reauthored.

Decision: **retain the local K64 candidate for appearance review; hold final
stock acceptance and app promotion**. Numerical goals pass, but plausible color
alone does not establish historical stock fidelity or a complete film look.
Grain/spatial/acutance and broader lighting/skin coverage remain distinct gates.

## Storage And Startup

Artifacts are local, guarded and compact:

- `test-outputs/k64-color-atlas-checked-20261128`: final-binary metrics, expanded
  profiles and atlas PNG. Earlier `k64-color-atlas-20261128` and
  `k64-color-atlas-final-20261128` reports retain the preflight/rebuild checks;
  coefficients, targets and complete numerical results are identical.
- `test-outputs/k64-color-CASE-20261128`: per-case reports and two comparison PNGs.
- `test-outputs/k64-color-regressions-final-20261128`: final compact research test
  report. The initial full run remains under `k64-color-regressions-20261128`.

All generated photo PFMs are validated, hashed and pruned **before** PNG publication.
Each report records pruned names/bytes/hashes; no regenerable float proxy is retained
as though it were a permanent reference. Native atlas stdout is measured in memory;
full repeated trace dumps are not retained. Source RAWs and visual references are
unmodified. No C: spill, build/environment clone or aggregate-budget increase.

Run in PowerShell from `D:\Codebases\DFEE`, with the existing active build and
shared research environment. Retained camera-baseline JSON and read-only originals
in `E:/new_raws` are required for the scoped anchor comparisons.

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_kodachrome64_tone_reference dfee_float_raw_reference dfee_scene_input_tests --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-atlas-next --limit-mib 2 -- $py tools/kodachrome64_color_reference.py --output test-outputs/k64-atlas-next
python tools/research_storage.py run --output test-outputs/k64-flower-next --limit-mib 4 -- $py tools/kodachrome64_color_reference.py --output test-outputs/k64-flower-next --case flower
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py run --output test-outputs/k64-regressions-next --limit-mib 4 -- $py tools/run_engine_regressions.py --output test-outputs/k64-regressions-next --group research
python tools/research_storage.py status
```

Other case values: `portrait`, `daylight`, `reflective`, `night`, `boat`. Select a
new output directory for every run and execute photo producers sequentially.
Check headroom first; the guard must reject runs that cannot fit. These are
storage budgets, not timeouts. Do not silently prune prior reviewed evidence or
raise the aggregate cap just to repeat the entire batch.

All six photo sessions completed below their individual 4 MiB caps. Largest
observed session peak: 3,760,505 bytes. Retained photos/reports total 3,521,934
bytes (about 3.36 MiB), with no photo PFMs left. Final aggregate storage is
1019.80 MiB / 1024 MiB, with 18.37 GiB free on D:; the cap and 5 GiB reserve remain
unchanged. The final atlas was replayed after rebuilding so it binds the final
diagnostic executable and the unchanged RAW photographic producer, not merely a
behaviorally identical preflight. Native control and RAW executable hashes are
separate fields; the strict protocol change affects only the former.

## Next Gate

Review the actual nominal/exposure comparisons, then decide whether a narrowly
scoped composite highlight refinement is wanted before finalizing local color.
Keep tone-only/ablations and the exact accepted Portra candidate for attribution.
Only after local appearance acceptance choose K64 texture/spatial settings.
Dedicated acutance, explicit film illumination, diverse skin, unsupported sRAW/
camera inputs, zoom/export parity and versioned desktop integration remain open.
No custom solver or parked spectral work is required for this delivered candidate.
