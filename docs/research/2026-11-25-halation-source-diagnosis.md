# HAL-02D: Source Diagnosis And Compositing Review

Date: 2026-11-25. Branch: `scene-analysis-v2`. Baseline: `c70df1c`.

## Status And Goal

Diagnosis complete; visual fix NOT complete. The user rejects the broad red wash
on objects and missing red fringe around the brightest lamp. Passing synthetic
tests did not establish sensible behavior on this image. This checkpoint adds
repeatable intermediate inspection, preserves unsuccessful research, and does
not deploy another unaccepted rendering change.

Production render behavior and profiles remain at the baseline. No grain changes,
new goldens, desktop rebuild or installer update. The stock audit disables grain
in every case to isolate light effects. All temporary profile edits were restored.

## Evidence From The Actual RAW

Source: `E:/new_raws/4592278954.raf`. Manual normalized regions are in
`halation-night-regions.json`; these are inspection regions, not semantic masks
or measured scene radiometry. Baseline maps: `test-outputs/hal02d-diagnosis`.
Inspection report/figures: `test-outputs/hal02d-inspection`.

All nine baseline diagnostic RGB8 renders match the previously captured
`hal02c-night-release` PNGs exactly. Instrumentation did not create the defect.

At Strength 200, Threshold 0, Saturation 200, Color -100:

| Inspection region | Source before gate | Source after gate | Retained |
| --- | ---: | ---: | ---: |
| Lamp core | 10388.916 | 191.098 | 1.84% |
| Lamp and surroundings | 14559.412 | 1399.029 | 9.61% |
| No-entry sign | 6409.228 | 6220.908 | 97.06% |
| Upper signal | 7638.654 | 6854.991 | 89.74% |
| Red signal | 2022.455 | 1994.178 | 98.60% |

The default lamp-core retention is 23.01%. Lowering onset to make halation easier
instead reduces retention to 1.84%: the accepted source field gets broader, raises
the local denominator, and destroys the lamp's interior. The map changes from
a filled lamp before the gate to a largely rejected interior after it. A source
classifier that penalizes bright-area size is not a reliable emitter selector.

Separately, the bike-sign region has maximum measured luminance 0.640813 but
red-biased selection energy 0.915307, above default onset 0.68. The detector
promotes red appearance into brightness and confuses warm reflective detail with
an emitter. This does not mean photopic luminance alone can physically classify
all emitters; it demonstrates a concrete failure of the current shortcut.

## Preserved Candidate, Not Accepted

The candidate removes that gate, selects excess luminance above onset, and uses
`max(blur(source) - source, 0)` for outward edge spill. This suppresses a flat-field
veil without deleting a large lamp's source. It is an edge-spill approximation,
not a calibrated, energy-conserving film scattering model.

Candidate-only tests pass for radii 6/24/64 at equal exposure, increasing total
source with area, lower-onset monotonicity, sub-threshold orange rejection and
nonzero outward spill for small/large lights. Direct spatial and session spatial
tests pass. These are logic checks, NOT visual acceptance.

At the original strength/radius, the bike-sign region's mean positive red-channel
change falls from 24.80 to 0.26 RGB8 code values at extreme settings; the
no-entry-sign region falls from 62.28 to 6.83. The actual output loses much of the
painted-object wash. However, the lamp still reads mostly pale.

Evidence:

- `hal02d-outward-candidate` / `hal02d-outward-inspection`: source/spill change,
  original strength 0.40 and outer radius 48.
- `hal02d-response-candidate`: outer radius 80, actual halation strength still
  0.40. A misplaced temporary edit targeted grain strength, not halation strength;
  it was caught and undone. Grain is disabled by the audit, so this is a radius-only
  image experiment, NOT evidence of increased halation gain.
- `hal02d-gain-radius-candidate` / `hal02d-gain-radius-inspection`: corrected
  halation strength 1.00 and outer radius 80. A ring is more apparent, but unwanted
  purple spill around smaller highlights remains. Not accepted or shipped.
- `hal02d-portrait` and `hal02d-reflections`: additional completed nine-case
  candidate renders; not promoted as visual acceptance.

Candidate code and its tests are retained in
`experiments/hal02d-outward-candidate.patch`, a patch against `c70df1c` including
the candidate's diagnostic instrumentation. It is NOT a patch to apply directly
over this diagnostic checkpoint. Images/reports stay local under `test-outputs`.
No historical reference or tolerance was changed to make the candidate pass.

## Remaining Compositing Question

The source is captured before normalization/RAW baseline clipping, but its color
is added after film tone/color processing with `screen = base + add*(1-base)`.
For an already bright red channel, little capacity remains to change it; green
and blue in the existing pale flare remain. The added signal is also compressed
by `add/(1+add)` and the final local highlight knee.

A sampled lamp-edge row in the first candidate changes RGB8 [224,202,178] to
[224,202,178], while a darker adjacent sample changes [157,142,112] to
[174,142,110]. That supports investigating the composite, not asserting that
moving stages automatically fixes it. Source selection and display chroma are
different problems. The photographed pale glow also already exists in the input;
the task is a plausible added red fringe, not recoloring all existing flare.

Current film characteristic tone handling scales RGB by luminance response.
It is not a full independent spectral-layer exposure/development simulation.
Any exposure-stage prototype must acknowledge that limitation.

Dehancer's public description distinguishes source limiting, receiving-background
range and diffusion. This supports separating those responsibilities, not a claim
that our formulas reproduce its implementation:
[Halation controls](https://www.dehancer.com/learn/article/halation).

## Proposed Next Work For Review

Follow-up review found a prerequisite: RAW decode itself clips its 16-bit working
RGB output. The [transport review and exposure-first roadmap](2026-11-25-halation-transport-review.md)
supersede this immediate sequence; preserve this comparison as later research,
not an approved physical solution.

1. Freeze source, scattering radii and bloom; compare the current late screen blend
   against red-scattered exposure added after RAW baseline but before film tone
   and color. Do NOT put it before normalization, which neutralizes/clamps bright
   chroma. Also check a linear-additive late-stage control to isolate stage order
   from blend choice. RAW and developed TIFF need separate handling/verification.
2. Inspect fixed lamp-edge cross-sections and equal-scale crops, not just red-delta
   sums. Require a visibly localized red fringe, preserved bright core, no purple
   sky wash or sign-wide glow, exact all-off bypass and continuous controls.
   Compare several source sizes, threshold/exposure sweeps, portraits and reflective
   highlights. Bright reflection is not automatically invalid film exposure.
3. Only integrate a successful candidate. Reuse bounded proxy fields; do not retain
   another full-resolution RGB image just for diagnostics or scattering. Measure
   full export memory and verify preview/export behavior. Timing is recorded, not
   an arbitrary veto. Keep material bloom and post-film Bloom independent.
4. Run full native regression tests and actual RAW/TIFF app/export checks before
   any reference update. User review remains distinct from automated validation.

Stop condition: after the controlled stage/blend comparison, document failure
instead of chasing more gains if neither candidate satisfies the visual criteria.
No new spectral solver, scene classifier or grain work in this task. Small-emitter
loss upstream of preview thresholding and the separate post-film Bloom knee are
still open, not silently bundled into this change.

## Diagnostic Commands And Data Contract

Final verification: all nine Release CTests pass (32.11s), all eight offline
inspector tests pass, and all nine freshly linked diagnostic PNGs exactly match
`hal02c-night-release`. Final evidence is `hal02d-checkpoint-relinked` and
`hal02d-checkpoint-relinked-inspection`.

The first `hal02d-checkpoint` attempt used the still-linked candidate audit binary:
the audit target is excluded from the default all-target build. The inspector
correctly rejected its pixel parity. Explicitly building `--target dfee_halation_audit`
resolved this; that failed attempt is retained and must not be treated as baseline
evidence. Native tests had already linked the current core. Always explicitly
build the offline audit target after renderer changes.

No full-resolution candidate exports or desktop validation were performed in
this diagnostic checkpoint; neither is claimed. Existing compiler warnings about
`getenv` and test integer-to-float conversions remain nonfatal.

From the repository root in PowerShell (choose fresh output directories):

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_audit
& cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe --stock-maps D:/Codebases/DFEE E:/new_raws/4592278954.raf test-outputs/halation-maps-new
python cpp_engine/tools/inspect_halation_maps.py test-outputs/halation-maps-new test-outputs/halation-inspection-new --regions docs/research/halation-night-regions.json --reference test-outputs/hal02c-night-release
python -m unittest discover -s tests -p test_halation_maps.py -v
```

Python requires OpenCV (`cv2`) and NumPy; this run used cv2 5.0.0. Native build
uses the existing CMake/vcpkg environment. No endpoint/API or app startup changes.

`--stock-maps ROOT RAW NEW_OUTPUT` extends the existing stock audit with scalar
float32 TIFFs for default and extreme-red cases: selection energy, luminance,
channel balance (min/max), pre-gate source, local background, gate and post-gate
source. `source.txt` records dimensions, exposure stops and effective onset.
Energy/luminance/balance describe the pixel winning positive-deposit peak pooling
in each proxy cell, not an independent full-frame radiance measurement. Cells
with no positive deposit remain zero. Proxy long edge is bounded at 1024.

The audit configures `DFEE_HALATION_AUDIT_DIR` only for captured cases; ordinary
stock-look/export cases clear it. Outside the audit, diagnostics are opt-in via
that process environment variable and require an existing writable directory.
Leave it unset for normal app use. Map allocations and writes do not occur when
unset; no diagnostic full-resolution plane is introduced. Do not use this
process-global hook for concurrent renders into one directory.

Inspector schema: `dfee.halation-map-inspection.v1`, with running/complete/failed
status, case/region source retention, positive RGB8 red differences and optional
exact reference parity. False-color scales are fixed, not autoscaled per image.
Existing evidence directories are refused. Mismatched photo, nonfinite maps,
shape/type mismatch and reference differences fail visibly and preserve an error
report rather than quietly publishing success.
