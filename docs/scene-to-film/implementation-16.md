# Implementation 16: Controlled Film-Look Curves

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Scope: approved CURVE-01, offline only. Shipping rendering remains unchanged.
Initial implementation commit: `d9114d6`.
Bounded toe revision: `598cd1b`.

Design: [curve/readout audit 01](film-curves-readout-design-01.md).
Comparator: [Portra v3](portra800-profile-v3.md), rejected for washed-out appearance.

## Delivered

- Analytic first derivatives for the existing native monotone PCHIP, including
  ordinary endpoint extrapolation, forced unit tails and exact identity.
  Existing value evaluation/interpolation behavior is unchanged.
- Explicit gentle/standard/firm replacement curves. All reuse the v3 palette;
  tone is replaced, not stacked. A tone-off control isolates the prior curve.
- Native curve values, analytic/numerical slopes, one-sided join derivatives,
  complete profiles and neutral traces over EV -16..+16 in .125-stop steps.
- Independent SciPy PCHIP/Hermite checks, neutral material versus viewed response,
  a curve/slope/composite-view plot, and a 2,910-point color/exposure atlas.
- Optional `--mode curve01` and `--long-edge` on the existing guarded runner.
  Default v2 comparisons and original atlas keys/counts remain unchanged.
- Exact trace/image parity, context-bound viewing and immutable-source checks on
  real RAWs. No new dependency, environment, decoder, fit or custom curve solver.

The standard middle slope is not a measured Portra gamma. These are authored
scene-look responses, not negative optical density or a final stock calibration.
Negative/reversal material evidence and complete display rendering stay separate.

## Curve Contract And Coefficients

Coordinates: `e=log2(Y/.18)` in scene-linear ProPhoto/D50 after explicit input
placement/creative exposure. `F(e)` is output scene EV. Tone multiplies scene RGB
by `2^(F(e)-e)` through the existing homogeneous Oklab implementation.

| Knot input EV | Gentle output | Standard output | Firm output |
| ---: | ---: | ---: | ---: |
| -12 | -12 | -12 | -12 |
| -8 | -7.75 | -7.75 | -7.75 |
| -5 | -4.65 | -4.65 | -4.65 |
| -2 | -2.10 | -2.40 | -2.70 |
| -1 | -1.00 | -1.15 | -1.30 |
| 0 | .10 | .10 | .10 |
| +1 | 1.20 | 1.35 | 1.50 |
| +2 | 2.30 | 2.60 | 2.90 |
| +5 | 4.60 | 4.60 | 4.60 |
| +8 | 7.76 | 7.76 | 7.76 |
| +12 | 12 | 12 | 12 |

This is the final **v2 experiment pack**, IDs `authored:curve01-{strength}.v2`.
Middle slopes are exactly 1.10/1.25/1.40 on [-1,+1]. The common output pivot is
.10 EV, matching v3, so contrast is not a secretly changed gray anchor. Transition
regions are specified by the surrounding knots; their effective slopes are
reported, not inferred solely from a strength label. Their controls are not
claimed independently adjustable beyond the authored knot packs.

Unit endpoint derivatives and linear extrapolation remain outside [-12,+12].
Intermediate curves can have slopes above the middle slope; sampled maximums
are approximately 1.155/1.360/1.575, not simply 1.10/1.25/1.40 everywhere. Sampled
minimums are .695/.565/.446, respectively. Analytic join/monotonicity tests and
sampled extrema serve different purposes. These tails are not physical density
asymptotes; final display limits still belong to ACES.

Black remains exactly black without logging zero. Signed RGB/HDR survives. The
existing nonpositive-Y bypass is explicit and tested, not an invented floor.
Input-derived hue/chroma/exposure weights are unchanged. A further native test
checks that replacement tone only scales the homogeneous pre-view palette result,
including signed and HDR controls. It does not promise identical displayed chroma.

## Research Reuse And Numerical Validation

Use the [established PCHIP formulation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.PchipInterpolator.html),
not a new fitted sigmoid. The independent checker uses installed SciPy 1.17.1:
PCHIP supplies standard interior derivatives; its endpoint derivatives are then
explicitly set to one in `CubicHermiteSpline`, with linear tails. This models the
documented native policy rather than incorrectly comparing it to SciPy's default
extrapolating cubic. No new library installation or native dependency.

The [pinned ACES output](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/)
remains the only complete display renderer. Readout grade/EV and view EV remain
identity/zero in these comparisons; the existing exposure ledger is unchanged.

| Response | Scene slope at pivot | Composite display log-Y slope near pivot |
| --- | ---: | ---: |
| Identity | 1.0000 | 1.1874 |
| V3 | .9333 | 1.0846 |
| Gentle | 1.1000 | 1.2787 |
| Standard | 1.2500 | 1.4531 |
| Firm | 1.4000 | 1.6276 |

Composite slopes are .125-stop finite differences of log2 display-linear Y,
not ACES's internal appearance derivative, encoded RGB gamma or chemical gamma.
Tone-only viewed gray is .108484 display-relative Y at the common pivot for all
three candidates and v3. No exposure matching or histogram normalization.

Numerical gates reject missing/duplicate diagnostic grids, changed palette,
wrong version/knots/tails, nonfinite/nonmonotone values, unsupported controls and
discontinuous joins. Value/derivative agreement with independent interpolation
is near double precision. Finite-difference error at joins is separately bounded
at 2e-5; it is not claimed to match to double precision. Exact black, neutral,
signed/HDR, source/context and existing locality checks remain active.

## First Evaluation And One Bounded Revision

The first successful five-RAW batch is
`test-outputs/curve01-five-raw-20261127-r2` (163.08 seconds). It uses **v1** curve
IDs and lower anchors (-8,-8.25),(-5,-5.40). Its complete profiles, measurements,
comparisons and native traces remain available. The `-r2` suffix means retry of
the producer, not v2 curve coefficients.

Actual inspection: all five overviews, lighthouse structure/clouds, lamp crop,
car chrome/paint, portrait skin crop and flower petals. The new midtone separation
has visible body without a saturation increase or sharpening filter. Firm is
harder on skin and foreground shadows; the original v3 is noticeably flatter.
The lamp has no new glow or purple core. Its existing uncertain clipped boundary
remains, and colors are not automatically whitened.

However, exact all-channel black in the car PNG increased from .5913% for v3 to
3.3859% for standard v1 (gentle/firm: 3.3328/3.4538%). These are 8-bit viewed-image
diagnostics, not proof that scene-linear samples were clipped or detail recovered.
The large shared increase implicated common deep-shadow placement rather than
the differing middle slopes. Do not silently accept it as stronger film character.

One bounded revision changes only the two shared lower anchors to the table above;
palette, gray pivot, midtone slopes and upper response stay fixed. The deep toe
returns closer to v3's supported lower-value behavior while keeping stronger
middle separation. It applies identically across scenes and is versioned v2.
No per-image rescue, hidden lifted black floor or second exposure adjustment.

The final five-RAW v2 batch is `test-outputs/curve01-shadow-v2-20261127`.
All cases completed in 185.11 seconds; 107 regenerable files were pruned and no
PFMs remain. All five overviews plus skin, petal, chrome and lamp crops were
actually inspected again after the revision.

| Case | V3 PNG exact black % | Standard v1 % | Standard v2 % |
| --- | ---: | ---: | ---: |
| Lighthouse | 0 | .0069 | 0 |
| Night | 0 | .0109 | 0 |
| Car | .5913 | 3.3859 | .5084 |
| Portrait | 0 | .0005 | 0 |
| Flower | 0 | 0 | 0 |

This check isolates a viewed shadow-loss regression; it is not a universal
black-percentage target, proof of scene accuracy or a criterion used for automatic
retuning. The shared revision keeps car shadow structure better than v1 without
giving up the middle slope. Standard v2 maps input EV -4 to -3.8978, versus
-3.6500 for v3 and -4.4407 for standard v1.

Final qualitative findings:

- Lighthouse clouds, tower and foreground have more tonal separation than v3;
  v2's shared toe avoids the heavier v1 foreground. The scene remains overcast.
- Car paint has more body and chrome structure remains; the measured v1 black
  loss is removed. Shadows are not fabricated from missing information.
- Portrait face/hair/lips have stronger modeling without a broad new orange
  cast. Firm is harder on skin and dark areas; standard is the preferred compromise.
- Flower petals/foliage have stronger separation and sky/sea retain the existing
  cyanward palette. This does not establish that complete Portra saturation/depth
  character is finished; bright pale areas remain pale.
- Night remains night, with warm emitters and dark blue. No new spatial halo or
  purple lamp core; the inherited clipped-core/boundary uncertainty remains.

Nominal final overview PNG clamp delta is zero except the existing night viewing
overshoot of 6.67572e-6, unchanged across variants. No display clipping was added
to force the look. Exact source/trace/context checks passed on every case.

**Decision: accept CURVE-01 numerical implementation; retain standard v2 as the
preferred offline tonal foundation for appearance review.** Preserve gentle/firm
as controls and both v3/v1 evidence. Do not promote to an app default or call this
the completed Portra look. Next is CURVE-02: evaluate the held-C depth and final
color/readout interaction around this stronger neutral response. Spatial response
remains a later, separately validated step, not a remedy for unfinished tone.

Final validation: **235 Python reference tests and 11/11 native CTest targets
pass**, including 16 scene-input groups. Independent value and derivative errors
are at most 1.78e-15 and 6.67e-16; maximum central finite-difference error is
4.04e-6. Mutation tests reject wrong revision, altered palette, missing grid,
incorrect slopes and broken joins. Optional Matplotlib/SWIG warnings do not skip
the used numerical APIs or tests.

## Preview Sampling Evidence

`test-outputs/curve01-flower-1024-20261127` uses the initial v1 pack at 1024,
against the same full-frame 768 comparison and unchanged native-proxy crops.
It additionally isolates AREA-before-view versus view-before-AREA on the same
1024 material buffer. Encoded RGB MAE .0006518; p99 .014489; maximum .183182.
Mean linear material RGB changes by at most 1.21e-10 in that AREA test.

These are stage-specific differences, not proof that nonlinear rendering commutes
with downsampling or an export-quality qualification. The whole-pipeline 768/1024
PNGs include quantization, and reduction before character can also change results.
This v1 sampling evidence must not be relabeled as v2 response validation.

The final v2 check is independently retained at
`test-outputs/curve01-shadow-v2-flower-1024-20261127` (42.87 seconds). The same
view-order comparison gives MAE .0006520, p99 .014496 and maximum .184343; mean
linear material RGB changes by at most 1.22e-10. Whole-pipeline PNG8 comparison
of native 768 versus reduced 1024 gives MAE .0023414, p99 .025735 and maximum
.173529. Source/exposure/profile contexts match; both native-proxy crop grids are
bit-identical across runs. The selected difference image was actually inspected:
differences concentrate around detailed boundaries rather than a global grade.
This is a measured preview caveat, not full-resolution export equivalence.

## Execution Incident And Limitations

The initial `curve01-five-raw-20261127` run failed at the existing full-size RGB
IPC handoff before rendering. The original message did not distinguish truncation
from excess data. A successful sequential rerun is not proof of its cause or fix.
Native diagnostics now report received/expected floats and stream/errno flags,
and Python verifies RGB shape/payload size before writing. The contract is still
strict: no truncated image, padding, retry-to-accept or ignored errors.
The runner now preserves a compact exception summary on failure.

The event occurred while regression/build workloads were also active, but resource
contention is unconfirmed. No curve math ran before that failure. Keep the event
open if it recurs; do not attribute it to curves or claim a transport fix.

Microcontrast, grain/bloom/halation, sRAW support, capture calibration, new readout
grading and shipping profiles are unchanged. A local curve cannot recover optical
defocus or missing highlight information. Stock-specific final tone/depth character
and broader skin/mixed-light coverage remain subsequent work.

## Startup And Retention

From the repository root, use a new output child each time:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_input_tests dfee_float_raw_reference
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/curve01-review-NEW --limit-mib 128 -- $py tools/portra_color_reference.py --output test-outputs/curve01-review-NEW --mode curve01
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

`--controls-only` skips RAW rendering; `--cases flower --long-edge 1024` performs
the larger-proxy check and viewing-order diagnostic. Scene placements stay the
same +2/+1/+2/+1/+2 EV for lighthouse/night/car/portrait/flower. No stock-dependent
automatic placement or brightness fitting. No server/API/installer/startup change.

Runs use the active build, shared research dependencies, sequential RAWs and a
128 MiB session cap under the existing aggregate/reserve policy. All regenerable
PFMs are pruned after validation with hashes/sizes retained. The v1 five-RAW batch
pruned 107 files. Exact-hash duplicate diagnostics in the controls-only, failed
and 1024 runs were pruned (13 files, 48.37 MiB); retained copies are in the v1
five-RAW batch. Each pruned directory contains a separate retention record.
Original photos, committed references and user changes remain untouched.

Final v2 comparison retains 55.31 MiB; final 1024 evidence retains 13.38 MiB after
pruning three additional exact duplicate synthetic JSON reports (16.01 MiB).
Its unique sampling/photographic reports and images remain; 21 regenerable files
were pruned and zero PFMs remain. Total duplicate cleanup: 64.38 MiB.
Post-session aggregate research: 816.85 MiB, D: free 18.88 GiB. Separate
`review.json` records provide visual decisions without rewriting generator
`visual_review: pending` execution metadata. No visual references were rebaselined.
