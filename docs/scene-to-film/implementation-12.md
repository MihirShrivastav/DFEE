# Implementation 12: Exposure Placement And Tone Readout

Date: 2026-11-27. Branch: `scene-analysis-v2`.

## Purpose And Reuse Decision

Implement the reviewed offline exposure/readout experiment before stock authoring.
The new color branch had identity tone shaping and fixed zero exposure. Its dark
output is not evidence that a stronger saturation or arbitrary stock curve is needed.

Research checked against the installed OCIO 2.6.0 API:

- [OCIO grading transforms](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html):
  reuse linear GradingPrimary contrast and GradingTone shadow/highlight controls.
  Record their complete values, including default tone region supports.
- [darktable sigmoid](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/sigmoid/):
  distinguish exposure placement from display rendering. This is an architectural
  reference, not a copied implementation or proposal to stack sigmoid over ACES.
- [ACES output structure](https://docs.acescentral.com/system-components/output-transforms/technical-details/rendering-overview/):
  the existing view already renders tone/color and encodes display output.

No new solver, dependency environment, app working space or shipping native OCIO
dependency. Grading uses the shared research Python installation only.

## Root-Cause Scope

The technical CFA adapter divides black-corrected RAW codes by LibRaw's declared
processing maximum (`dcp_developer.cpp`). White balance and camera characterization
then produce linear ProPhoto/D50. The technical context explicitly records
`baseline_exposure_applied:false` and `sensor_headroom_known:false`.

This is a processing-ceiling-relative scale, not a calibrated scene reflectance
or standardized middle-gray placement across cameras. A camera-neutral transform
does not establish the photograph's correct exposure. The previous identity branch
was also dark, so the authored color consumer is not the sole cause.

Confirmed: exposure placement is uncalibrated; explicit placement changes the
photograph without requiring stronger film color. Not established: an absolute
correct camera gain, or a universally correct +1/+2 EV adjustment. Camera settings,
scene reflectance, capture intent and view contrast all matter. No median-to-0.18
fitting, scene classification or hidden normalization is introduced.

## Stage Ownership And Contract

```text
immutable technical scene (scene EV already applied)
  -> native film EV -> local exposure-dependent authored color
  -> readout EV -> optional restrained OCIO linear grading
  -> pinned ACES display view, view EV=0 -> display-encoded comparison
```

Film EV changes which exposure zones drive the color response. Readout EV scales
the resulting material image, without reevaluating hue/cast/compression decisions.
It is an authored presentation adjustment, not measured printer exposure. View EV
remains separately owned and zero for this experiment. With no grading, readout EV
and the existing pre-view EV are numerically equivalent, but have distinct roles.

`tools/tone_readout_reference.py::Readout` accepts finite contrast/shadow/highlight
controls within [0.5,1.5], plus explicit finite readout EV within [-16,16]. It owns
a fresh buffer. Identity treatment bypasses all color-space round trips exactly
for float32 inputs. Otherwise it converts ProPhoto/D50 -> AP0 -> ACEScg, applies
OCIO linear primary/tone transforms, returns through AP0 -> ProPhoto, then reuses
the unchanged pinned ACES view. This is not a new display mapper. No second gamma.
OCIO black/white clips are disabled. Signed/HDR coordinates are not preclipped;
nonfinite/overflow input or output fails visibly. Per-channel grading can alter
color ratios: it is not claimed to preserve hue or imitate film chemistry.

The adapter's optional `character.exposure_brackets:true` adds film EV offsets
0/1/2 to the existing explicit film EV, using `-ev0/-ev1/-ev2` artifact suffixes.
Actual film EV is recorded in every native report. Default false preserves the
existing CLI, request behavior and filenames. Existing render validation remains
in force, including the final +/-16 film EV limit. One decode, one native analysis
bundle, six recipe/exposure combinations; no Python character reimplementation.

## Fixed Evaluation

Four existing RAWs: lighthouse, night lamp, reflective car and genuine full-CFA
Nikon studio portrait. Two native recipes: identity and authored combined; neither
is Portra 800. Each produces a 768-edge overview and two 256-edge review crops.

Eight comparisons, identical across photographs:

1. Combined color, all exposures zero.
2. Combined color, readout +1 EV.
3. Combined color, readout +2 EV.
4. Combined color, film +1 EV, readout zero.
5. Combined color, film +2 EV, readout zero.
6. Combined color, readout +1 EV, primary contrast 0.9 around default 0.18 pivot.
7. Combined color, readout +1 EV, shadow master 1.15 / highlight master 0.9.
8. Identity color, readout +1 EV.

Rows are paired left/right in that order. Settings are deliberately authored test
values, not recommended defaults. The runner records complete native consumption,
before/after Y statistics, source hashes, display percentiles, actual film-versus-
readout differences and identity exposure scaling error. Viewing cannot mutate
retained scene samples. Existing output paths and invalid cases are rejected.

## Verification And Decision

Authoritative run: `test-outputs/tone-readout-20261127`, complete in 159.94 seconds.
Producer report SHA256:
`f6a36e9a0db28eea872bed67be8dc49c0e1618aa33969a2b83d19bccbd1b3035`.
Evaluated native executable SHA256:
`85e9b550af8c24f263f429588c900d83a68f2aa663f094249c67f507f19ff483`.
Later source-only cleanup removes an unused Python import and indents the native
bracket loop; neither changes evaluated math. Producer hashes remain historical.
The separate `review.json` records manual review without rewriting the producer.

All four identity brackets scale by powers of two with maximum float error exactly
zero. Film-versus-readout exposure is observably different with active color:

| Scene | +1 EV display mean absolute difference | +2 EV difference |
| --- | ---: | ---: |
| Lighthouse | 0.001963 | 0.004421 |
| Night | 0.000741 | 0.002396 |
| Reflective car | 0.001849 | 0.003794 |
| Portrait | 0.002998 | 0.005702 |

Values are display-encoded float differences, not perceptual Delta E or stock
accuracy. They verify ordering matters; no exposure-normalized color match claimed.

Actual overviews inspected for all four scenes, plus lighthouse roof, night lamp,
car headlamp/chrome and portrait skin crops:

- Lighthouse: +2 EV opens the tower/foreground much more than mild contrast or
  regional grading at +1. Sky/cloud structure remains visible. Deep foreground
  remains dark; this test is not a local shadow-recovery solution.
- Reflective car: +2 improves body/road visibility and exposes paint/chrome detail.
  Deep shade remains strongly separated. Higher exposure also makes red paint
  appear lighter/paler under the view, so placement and palette must be reviewed
  together rather than solved with a saturation boost in isolation.
- Portrait: +1 is a useful less-dark comparison; +2 is visibly brighter and softer
  in presentation. Film +2 versus readout +2 produces a different warm skin/hair
  rendering. No measured film match or uniquely correct skin brightness established.
- Night: +2 reveals sky/sign detail but also makes sky noise prominent. Lamp core
  stays flat/clipped, with its pre-existing bright boundary and greenish surround.
  No obvious new broad purple wash or spatial halo in the inspected comparisons;
  no recovery of core detail and no acceptance of the existing boundary artifact.
- Soft contrast and shadow/highlight settings are secondary, modest adjustments,
  not replacements for exposure placement. They can change color ratios. Neither
  setting is accepted as a universal stock/readout default.

Five new readout tests pass: identity/scaling/source immutability, equivalence of
ungraded readout EV and view EV, monotonic neutral ramps/exact black, finite signed/
HDR colored samples, invalid controls and fixed nonautomatic evaluation settings.
The full **193 Python reference tests, 11 native CTest targets and seven storage
tests pass**. The first unit run caught a missing OCIO validation-style argument;
corrected before any corpus rendering. No dependency-related skip or golden update.

Decision: **accept explicit film/readout separation and the offline grading
comparison; hold automatic exposure and fixed default tone settings**. The
observations support brightness placement as the first practical lever. They do
not calibrate camera exposure or establish a universal +2 EV default. Keep manual
readout compensation available independently of film exposure; next evaluate a
declared, optional placement recommendation versus manual placement, then author
Portra 800 color/tone under fixed documented readout conditions. Research established
metering approaches before choosing a recommendation rule. Do not restart the
analysis infrastructure, invent scene-specific curves or stack a second filmic view.

Retention: twelve PNG comparisons and compact reports, about 25.16 MiB generated.
Pruned 86 own PFM intermediates totaling 202,046,648 bytes, names/hashes retained.
Aggregate after run: 488.49 MiB / 1 GiB; free D: 19.49 GiB. No C: research output.
Numerical success alone does not qualify a default or a film look.

## Commands And Storage

```powershell
$b = 'cpp_engine/out/build/windows-msvc-vcpkg'
$py = "$b/research-python/film-reference-venv/Scripts/python.exe"
cmake --build $b --config Release --target dfee_float_raw_reference -j 2
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir $b -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/tone-readout-review --limit-mib 96 -- $py tools/tone_readout_reference.py --output test-outputs/tone-readout-review
python tools/research_storage.py status
```

Optional `--cases daylight night reflective portrait` selects cases. Output must
be new. A 96 MiB session budget covers transient native PFM comparisons plus
retained earlier cases. The 1 GiB aggregate and 5 GiB free-space guards still apply.
Prune only the runner's own validated, non-link PFM children after successful
validation, retaining filenames, sizes and SHA256 hashes. Keep compact reports
and twelve comparison PNGs. No RAW copies, full-size exports or C: artifacts.

No endpoint, app defaults, saved edits, stock profiles, grain, bloom, halation or
installer changes. The next gate is a reviewed placement/readout policy followed
by Portra 800 authoring, not automatic promotion of one fixed exposure offset.
