# Gold 200 Cast Foundation: G1

2026-11-29, `scene-analysis-v2`. Companion:
[character and exposure contract](gold200-color-character-guide.md).

**Decision: reuse the existing three-zone cast for first Gold authoring.** The
mechanism passes this scoped qualification; no demonstrated Gold target currently
requires new interpolation or a custom solver. This does not select Gold's cast
coefficients or establish that three zones reproduce every exposure trajectory.

## What Changed

Added one offline native diagnostic executable, its Python evaluation runner and
tests. The diagnostic invokes `trace_character_sample`, the same evaluator used
by native image rendering. No new rendering operator, decoder, library, shipping
dependency, stock coefficients, saved edits or default was introduced.

Existing RAW input/WB, inverse-ColorMatrix characterization, approved clipping
policy, exposure placement and pinned ACES view are reused. The two photo cases
decode once each; the local operator is evaluated on the 384-pixel native AREA
proxy. No full-resolution or nonlinear sampling-parity claim follows.

## Research And Reuse

[Oklab's author](https://bottosson.github.io/posts/oklab/) describes its perceptual
coordinates and transforms. This supports understanding the existing evaluator,
not interpreting its casts as dye chemistry. [ACES documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
separates viewing chroma compression from material response; therefore this
study checks pre-view coordinates and viewed images separately.

Reused `CharacterProfile::zones[].cast_per_lightness`, existing exposure-zone
weights, exact disabled/identity paths and the existing Oklab conversions.
The analyzer's seven fixed exposure weights are collapsed into three groups.
The cast adds `L * (a_offset, b_offset)` after the color/depth stage, with its
selection based on **exposed input** luminance, not post-tone brightness.

No global image histogram, inferred "underexposed frame" label, semantic region
or orange/red object detection participates. Color-space conversion, signed/HDR
transport and uncertainty are not redefined by this study.

## Diagnostic Controls, Not Gold Parameters

| Control | Shadow a,b | Middle a,b | Highlight a,b |
| --- | --- | --- | --- |
| off | 0, 0 | 0, 0 | 0, 0 |
| constant | .002, .006 | .002, .006 | .002, .006 |
| exposure | -.002, -.003 | .002, .006 | -.001, .002 |
| disabled | Same stored values as exposure, evaluator disabled | Same | Same |

These are deliberately small **authored test vectors**, not proposed Gold
calibration. The warm-middle/weak-cool-shadow choice exercises a nonconstant
response; it does not assert those colors as a universal film rule.

All other color controls are identity. An optional synthetic-only monotone tone
control stresses processing order; it is not a Gold curve and is not used in
the photo comparisons. Exact diagnostic profiles are returned by the executable.

## Tests And Measurements

- 8,381 exposure/hue/chroma coordinates per control: -8..+6 EV in half stops,
  five-degree hue sampling, neutral and four nonzero chroma levels.
- 449 additional neutral samples at 1/32 EV spacing for continuity/rate checks.
- Independent NumPy reconstruction of source luminance, EV, seven-to-three
  exposure weights and the cast operation. Native final float rounding is allowed
  within a predeclared normalized-coordinate tolerance of 3e-6.
- Tone-on controls retain exactly the same source-exposure weights; stage replay
  confirms that a changed tone does not move cast selection to output brightness.
- Zero/disabled paths are exact; black stays exact; negative-domain bypass and
  signed/HDR output remain. A valid near-white colored sample is included rather
  than being automatically neutralized.
- Source scaling by four matches +2 EV exactly for the tested inputs. Processing
  a sample alone or with unrelated samples produces the same result.
- Viewing leaves underlying material samples untouched. Malformed controls and
  native requests are rejected. Hue-wrap and neutral-centered neighboring-color
  tests check material separation rather than incorrectly demanding that absolute
  chroma always increase away from the zero-cast neutral.

| Quantity | Result | Meaning |
| --- | --- | --- |
| Maximum matched-coordinate cast replay error | 1.143e-7 | Numerical operator/weight agreement, not photographic accuracy |
| Maximum exposure-control cast rate per EV | 0.003192 | Below authored diagnostic bound 0.012; not a film measurement |
| Constant-control apparent rate | 1.223e-6 | Float conversion/rounding residual, not intended cast variation |
| Off / constant material delta after +2 film, -2 readout EV | Exactly zero on the selected controls | Fixed cast is homogeneous under this power-of-two exposure/compensation pair |
| Exposure-control compensated material delta | 0.0027355 maximum working-RGB component difference | Exposure-dependent drift remains after brightness compensation; not a perceptual percentage |

The diagnostic magnitude bound is 0.01 in incremental a/L,b/L norm. That and
the rate/replay limits are test-control limits, not final Gold acceptance bands.
No thresholds were relaxed following a failing render.

Final regressions: **496 research tests pass**, no failures/errors/skips, report
`test-outputs/gold200-cast-final-regressions-20261129/report.json`.
All **15 native CTest suites pass**, including the new cast executable. Seven
focused Python checks cover invalid requests, exact identity, exposure/tone
selection, hue wrap, neutral-centered separation and immutable image application.

## Actual Visual Review

Evidence: `test-outputs/gold200-cast-foundation-20261129`.

Opened `neutral-cast-locus.png`, `cast-atlas.png`,
`flower-diagnostic-casts.png` and `portrait-diagnostic-casts.png`.
The atlas rows are neutral, skin-coordinate, red, yellow, green, cyan, blue and
magenta; columns run -4..+4 EV. This is diagnostic coordinate coverage, not skin
recognition or real material labeling.

Photo columns: off / constant / exposure. Rows: -2 / 0 / +2 creative film EV,
with explicit +2 / 0 / -2 readout EV. Placement stays +2 for flower and +1 for
portrait throughout; no per-photo fitting or balancing. Tone/palette are identity,
with no grain, bloom, halation or added sharpening.

The fixed-cast column remains stable through the compensated bracket. The
exposure-varying column changes subtly: warm/cool balance moves across sky,
vegetation, near-neutral background and skin rather than applying one uniform
frame-wide tint. No conspicuous green skin, new purple highlight failure, detached
glow or hard tonal band was observed at this overview scale. These small controls
do not demonstrate that a stronger authored cast would be equally safe.

The identity baseline is intentionally softer/flatter than a finished film
appearance. **These images are not Gold renders.** Skin/body, rich color, toe and
roll-off must be authored and reviewed together in G2; cast cannot supply those
missing responsibilities. No native skin-detail, mixed-light, diverse-skin or
full-resolution qualification is claimed here.

## Native And Runner Contracts

Native executable: `dfee_character_cast_reference`.

- `--self-test`: small native safety checks; nonzero exit on failure.
- `--samples`: read one JSON request on stdin, return one JSON response on stdout;
  errors go to stderr with a nonzero exit. Not an HTTP endpoint or shipping API.

```json
{"schema":"dfee.cast-samples.v1","samples":[[0.18,0.18,0.18]],"film_ev":0,"tone":false}
```

1..20,000 numeric finite RGB triplets, bounded native coordinates; finite EV in
-16..+16, strictly boolean tone. Unsupported resulting exposure magnitude is
rejected rather than clamped. Response `dfee.cast-controls.v1` includes four
compact diagnostic profiles and per-sample input, exposed, pre-cast and output
RGB, Oklab, source EV/weights, hue reliability and bypass status. Compact profiles
are not the full stock-serialization contract used by `render_raw.py`.

Runner: `tools/gold200_cast_reference.py --output NEW [--cases flower portrait]`.
An empty `--cases` list runs only synthetic checks. Invalid/existing output
directories are rejected. Report schema: `dfee.gold200-cast-foundation.v1`.
Reports retain producer/stock-contract hashes, view provenance, exact controls,
measurements, explicit exposure ownership and separate visual-review status.

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_character_cast_reference --parallel 2 -- /v:q
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/gold-cast-next --limit-mib 24 -- $py tools/gold200_cast_reference.py --output test-outputs/gold-cast-next
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release -R dfee_character_cast_tests --output-on-failure
$py -m unittest tests.test_gold200_cast_reference -v
```

The completed photo session peaked at about 2.85 MiB on disk. Float proxies were
removed immediately after loading; native reports were losslessly gzip archived.
No new environment, build-tree copy, C: artifact collection or source-photo copy.
Final aggregate research usage is 3.45 / 1024 MiB, destination free 19.21 GiB.

## Decision And Remaining Work

Accept this **mechanism foundation**, not a Gold look. Start G2 with an independent
Gold tone/palette/depth/cast profile under the existing evaluator. Do not extend
the cast representation merely because three zones sound simple.

Known representation limits: fixed transition locations/widths and only three
cast vectors cannot independently place arbitrary localized exposure events.
A common cast is also not hue-specific material interaction; the existing hue/
chroma/depth controls retain that separate responsibility. No measured Gold
target has yet been shown to exceed these capabilities.

Open: Gold's actual chosen neutral trajectory, color-family parameters, composite
tone targets, normal/extreme exposure acceptance and broader skin/lighting
evidence. Later composition tests must check whether tone, color depth, cast and
viewing double-count a desired effect. App migration and native-resolution parity
remain separate. Portra, K64 and shipping Gold are unchanged.
