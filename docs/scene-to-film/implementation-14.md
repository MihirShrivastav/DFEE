# Implementation 14: Shared Color Depth And Response Controls

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Decision: **accept the scoped offline controls; hold stock appearance and app promotion**.

## Goal And Scope

Implement missing shared capabilities before tuning Portra or the flower photograph.
The earlier consumer could rotate/scale chroma, compress it, and apply casts, but
held Oklab lightness fixed. That cannot independently author deep color and overall
tone. The new controls are conventional, explicitly authored image transforms,
not measured chemistry, recovered spectra, a new spectral solver or stock defaults.

No Portra coefficients, shipping profiles, saved edits, app wiring, grain,
halation, decoder policy or installer behavior changed. The generic research
recipes below intentionally exercise controls; they are not attractive-look presets.

## Implemented Native Contract

`CharacterProfile` and `CharacterZone` now support:

| Control | Meaning | Default / bounds |
| --- | --- | --- |
| `tone_ev_curve` | Scene luminance EV input/output curve relative to Y=0.18 | Empty identity; 2-16 strictly increasing knots; input [-16,16], output [-20,20], knot displacement within 4 EV |
| `hue_lightness_ev` | Twelve circular hue nodes per exposure group; L changes at held a,b | Zero; each node [-1,+1] neutral-equivalent EV |
| `relative_chroma_curve` | Monotone C/L input/output mapping per exposure group | Empty identity; 2-16 knots in [0,4], starting exactly at (0,0) |

Curves use standard shape-preserving cubic Hermite interpolation (PCHIP), using
the established Fritsch-Butland slopes already employed in our independent
material evaluator. No fitting or optimization is performed. Tangent extrapolation
avoids hard clamping. Tone endpoints have unit derivatives to retain EV behavior
outside the knot domain. Analytic derivative checks reject nonmonotonic intervals;
invalid/nonfinite controls fail visibly. Explicit x=y curves are exact bypasses.

The bounds above describe authored knots, not a promise that final RGB is in a
display gamut. Scene RGB remains signed and may exceed one.

```text
technical scene RGB -> explicit film EV -> select local features once
  -> scene tone -> chroma gain/curve/shoulder + hue rotation
  -> hue-selective lightness -> cast -> scene RGB
  -> separate readout EV/grade -> unchanged pinned ACES -> encoded display
```

Features and exposure-group weights come from the exposed input, not the output
of each preceding creative control. This prevents implicit selection feedback.
Existing three exposure groups and broad periodic hue kernels are retained; there
is no image-histogram retuning, semantic selection or new spatial operation.

For tone, with e=log2(Y/0.18), the native evaluator multiplies all Oklab coordinates
by `2^((curve(e)-e)/3)`. Homogeneity gives the requested luminance scaling while
preserving hue and C/L. Exact black and unsupported nonpositive-luminance/lightness
samples bypass safely. This does not calibrate camera exposure to reflectance.

For chroma, each exposure group's curve maps `r=C*gain/L`; normalized input-derived
weights mix those mapped values. The existing optional rational shoulder follows.
This permits moderate-color expansion and extreme-color compression in one
response, rather than equating compression with universal desaturation.

For selective lightness, `L_out=L_in*2^(selected_EV/3)` while a,b are held.
Selection is suppressed on unreliable near-neutrals using existing hue reliability.
This deepens a chosen hue without fading its opponent chroma. It is **not optical
density**, and it need not hold luminance Y constant. Cast remains a separate stage.

The normal image path compiles curves once and performs one final inverse color
transform per modified pixel. Extra inverse transforms occur only when tracing.
Curve sizes and node counts are bounded. No additional shipping dependency.

## Tracing And Offline API

`trace_character_sample` shares the actual image evaluator, exposing input,
exposed, toned, chroma-mapped, lightness-mapped and final scene RGB. Final samples
use the image's float32 rounding. Intermediate values are diagnostic doubles.

The RAW research adapter accepts additive explicit `variants` (1-6 unique safe
IDs, recipe, film EV) and `trace_samples`. Legacy recipes/brackets and their
filenames remain supported. Explicit variants cannot mix with the legacy selection
fields. Nine deterministic overview sample positions are recorded per variant;
native and Python checks require exact final-trace/image agreement.

`tools/character_foundation_reference.py` adds schema
`dfee.character-foundation-reference.v1`. It compares identity, isolated tone,
lightness, chroma, combined controls and a film/readout exposure-order control.
All six have total nominal EV +1, but that does not imply equal output after
nonlinear processing. Scene/view EV remain zero; no automatic brightness fitting.

Independent diagnostic metrology uses pinned Colour 0.4.6 XYZ-to-Oklab at D65.
Scene samples use ProPhoto PCS and Bradford adaptation; display samples use the
sRGB EOTF for measurement only. Both then share the same Oklab convention.
Matrices are reported. The native rounded matrix pair is not reused as its own
metrology ground truth, so tiny coordinate differences are expected. C/L is a
diagnostic ratio, not a universal perceptual saturation metric.

Readout and final ACES are measured separately. The view stays
`cg-config-v4.0.0_aces-v2.0_ocio-v2.5`, `sRGB - Display`,
`ACES 2.0 - SDR 100 nits (Rec.709)`. No second sRGB encoding or hidden ACES cancellation.

## Evaluation And Findings

Retained: `test-outputs/character-foundation-20261127`.
The five-case sequential run completed in **169.318 seconds**, including the
555-sample synthetic hue/chroma/exposure atlas, 768-long-edge overviews and two
256-edge crops per case. All generated PFM proxies were pruned with hashes and
sizes recorded. Only reports and compact comparisons remain; original RAWs untouched.

Actual image review covered all five overviews, the atlas, and portrait skin/
jewelry, night-lamp boundary and reflective-car chrome crops:

- Flower: chroma expansion strengthens red petals, yellows, greens and sky;
  selective lightness separately deepens blue. No blue-to-cyan stock target was
  authored, so this is not a corrected Portra palette.
- Portrait: blanket expansion makes skin/hair excessively orange. Record this
  failure explicitly; do not promote the generic curve as a stock setting.
- Lighthouse: fixed +1 EV remains too dark; additional tone depth can worsen it.
  Exposure placement remains an open shared policy, not a per-stock corrective hack.
- Car: paint gains depth while chrome still reads as reflective metal. No obvious
  newly introduced edge halos in the inspected crop; this is not spatial qualification.
- Night: lamp remains neutral-ish with the inherited clipped-core boundary and
  uncertain brightness. Generic controls do not reconstruct it. Sky/signs deepen;
  no new glow is applied and no purple-lamp fix is claimed here.

One actual flower sky proxy sample at (384,115), same metrology throughout:

| Control | Input C/L | Final scene C/L | After +1 readout C/L | Display C/L |
| --- | --- | --- | --- | --- |
| Identity | 0.059738 | 0.059738 | 0.059738 | 0.041473 |
| Chroma only | 0.059738 | 0.084339 | 0.084339 | 0.060368 |
| Combined | 0.059738 | 0.089807 | 0.089807 | 0.071757 |

Identity hue moves from 253.230 degrees in scene to 253.729 in display. The
combined scene hue remains 253.215: these controls do not secretly implement a
cyan palette shift. This sample demonstrates a viewing-stage C/L change, not a
claim that ACES alone explains the rejected photograph or all muted colors.

The synthetic nominal 240-degree, C/L=0.2 sample similarly expands from measured
0.200220 to 0.274455 at essentially held L; after viewing it measures 0.219773.
The atlas includes dark, nominal and HDR colors. Numerical passes do not make the
generic recipes film calibration or establish globally monotone combined color maps.

Validation:

- **211 Python reference tests passed**, including six new independent-metrology
  tests. Optional Matplotlib warning did not skip any required test.
- **11/11 native CTest targets passed**, including 13 scene-input test groups:
  exact disabled/explicit identity, monotone neutral tone across EV -20..20,
  curve continuity/tails, expansion/compression, held-L chroma, held-C lightness,
  near-neutral bounds, hue seam, signed/HDR handling, trace parity and locality.
- Unchanged Portra v1 compatibility run on the supported portrait produced all
  three PNGs byte-identical to `portra-placement-20261127/portrait`. This is a
  compatibility check, not acceptance of that rejected stock appearance.
- Final additional finite-slope validation and boundary tests do not alter the
  control recipes. The original report retains its producer hash; do not rewrite
  that provenance to pretend it used a later executable. A final guarded self-test
  at `character-foundation-final-controls-20261127` reproduced the entire 555-sample
  response atlas unchanged. Actual visual review is recorded separately in
  `character-foundation-20261127/review.json`, not by rewriting producer status.

After validation, aggregate retained research is **550.7 MiB**, with **19.39 GiB**
free on the workspace volume. This batch retained about 33.2 MiB including the
separate compatibility and final-control checks; zero PFM proxies remain in its
five-case output. No duplicate dependency environment or build tree was created.

## Decision And Next Gate

**Accept** these shared local-response controls and diagnostic tracing for offline
experimentation. **Hold** profile appearance, final readout policy and app wiring.
Do not claim all proposed film behavior has now been implemented.

Next shared gate: establish explicit nominal placement and view/readout ownership
on the supported corpus, using these stage traces. Then author a profile in its
own hue/exposure/chroma/lightness coordinates and test skin safety and color depth,
not relative rankings against other films. Portra is not tuned in this milestone.

Still separate: qualified per-pixel capture reliability, Canon sRAW input support,
optical/spatial integration, stock-specific development/readout and preview/export
qualification. Rich global summaries remain diagnostic; their existence does not
authorize automatic stock retuning. Spectral and coupling solvers remain parked.

## Reproduce

Run in `D:\Codebases\DFEE`; use a **new** child output name each time:

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_input_tests dfee_float_raw_reference
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py -m unittest discover -s tests -p 'test_*reference.py'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/foundation-review-new --limit-mib 96 -- $py tools/character_foundation_reference.py --output test-outputs/foundation-review-new
python tools/research_storage.py status
```

Optional `--cases daylight night reflective portrait flower` selects the named
read-only corpus. The guarded run enforces its artifact budget, aggregate 1 GiB
limit and 5 GiB free reserve. No server or endpoint was added.

## Research And Reuse

- [darktable color equalizer](https://docs.darktable.org/usermanual/5.8/en/module-reference/processing-modules/color-equalizer/):
  established hue-dependent color/brightness controls and artifact cautions;
  conceptual reference only, no GPL implementation copied.
- [OCIO grading transforms](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html):
  monotonic curve and exposure-domain conventions; existing OCIO remains the view.
- [ACES chroma compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/):
  viewing has its own intensity-dependent chroma behavior, requiring separate measurement.
- [Colour Oklab](https://colour.readthedocs.io/en/v0.4.6/generated/colour.XYZ_to_Oklab.html)
  and [sRGB EOTF](https://colour.readthedocs.io/en/v0.4.6/generated/colour.models.eotf_sRGB.html):
  reused installed library for independent metrology, not a new conversion solver.
- `cpp_engine/src/independent_material.cpp`: existing standard PCHIP slope method
  reused in a small bounded response helper; no broad material refactor.
