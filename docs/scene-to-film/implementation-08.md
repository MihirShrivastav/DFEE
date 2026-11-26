# Implementation 08: Exposure-Dependent Material Qualification

Date: 2026-11-26. Branch: `scene-analysis-v2`. Offline E100 comparator only.
This implements the next material-response measurement gate from
[07](implementation-07.md), without retuning the film or rebuilding the pipeline.

## Delivery And Decision

Update: [09](implementation-09.md) implements the isolated bounded monotone
candidate and evaluates it photographically, then adds conditional Portra 800
comparisons. The historical baseline and diagnosis below remain unchanged.

Added `tools/material_response_reference.py` and eight tests. It evaluates the
existing processed optical material independently of camera mapping, measures
neutral/color trajectories before and after display mapping, and diagnoses
inherited characteristic-curve reversals.

**Accept the atlas and working offline render path. Revise inherited plateau
response before stock promotion or additional chemical coupling.** Do not discard
the pipeline, force equal neutral records at every exposure, or silently repair
the profile. No custom solver, coupling model, new profile coefficients, white
normalization, app default or existing visual reference changed.

We already have actual experimental E100 photographic emulation output from 06/07.
This is not a no-film RAW/ACES viewing pass: processed sensitivity, development,
spectral density and optical readout all contribute. It is not yet a calibrated
E100 reproduction, the full planned novel material model or a multi-stock product.

## Research And Method

Reused the [evaluation dossier](film-behavior-evaluation-01.md)'s authored
3,977-control grid, not a new fitter. Record exposures are positive, with reference
`H=(1,1,1)`, 41 levels from -10 to +10 EV in half-stop steps, and 24 circular
record-ratio directions at c=0.25/0.5/0.75/0.95. Neutral is deduplicated per EV.
These directions are **not perceptual hue angles, actual spectra or named colors**.

Used the already pinned Colour 0.4.6 [XYZ-to-Lab](https://colour.readthedocs.io/en/v0.4.6/generated/colour.XYZ_to_Lab.html)
and [CIE 1976 delta-E](https://colour.readthedocs.io/en/v0.4.6/generated/colour.delta_E.html)
implementations. Tests independently construct the piecewise CIELAB expectation.
Lab white is the full-grid D50/observer integral normalized to Y=1, while material
XYZ retains its explicitly incomplete spectral support. No automatic neutral
balance is introduced. CIE76 distances describe these controls; they are not
uniform visibility thresholds, color accuracy against physical film, or a modern
perceptual metric recommendation for all purposes.

[Kodak identifies E100](https://www.kodak.com/en/still-film/product/professional/ektachrome-e100-film/)
as daylight-balanced E-6 reversal film. That establishes product/process context,
not an off-neutral calibration target for the supplied processed profile. The
existing exact-source/vector and sensitivity-provenance caveats remain.

Material and final-display distances are kept separate. The latter are measured
after the existing OkLch mapper and explicit display clamp, reconstructed under
the declared white. Hue differences use circular arithmetic, excluding C*ab<=1
or L*<=1 controls. At color-collapse extremes, even finite hue angles can be
dominated by neutral-axis drift: large angle changes there are not persuasive
evidence of useful film hue behavior. No balancing is fitted at individual EVs.

## Results

3,676 controls are supported; 301 are below processed characteristic support.
They remain unavailable, serialized as null plus domain status. No endpoint hold,
tiny-exposure invention or claimed recovered material limit. Hue exclusions and
neighbor-pair eligibility are retained explicitly.

For the fixed c=0.75 ring, median neighboring-color separation relative to 0 EV:

| Film EV | Material Y for equal records | Material neighbor separation | Final display neighbor separation |
| --- | ---: | ---: | ---: |
| -6 | 0.000389 | 0.00244 | 0.00256 |
| -3 | 0.004399 | 0.25083 | 0.26292 |
| 0 | 0.183648 | 1.00000 | 1.00000 |
| +3 | 0.731187 | 0.52221 | 0.55400 |
| +6 | 0.784811 | 0.01592 | 0.01612 |

This is separation between adjacent fixed record-ratio controls, **not a saturation
percentage**. Different references/rings can change the ratio; no universal target
or desired color-compression curve is inferred. Most of the convergence already
exists before display mapping. Independent record development plus nonlinear
optical transmission/readout can produce hue/chroma interaction without any new
chemical cross-record development model.

The neutral 0-EV readout is Y=0.183648, L*=49.936, a*=-0.351, b*=0.050. Its declared
relative placement is already close to 18.4%; it is not evidence for a missing
universal +2-EV display gain. Nor does it prove RAW camera exposure calibration.
At +6 EV, the same equal-record neutral reaches a*=1.554, b*=-0.497. This small
drift is measured, not corrected row by row. Median eligible hue-angle change
from the zero-EV baseline is about 8.20 degrees at -3 EV and 9.08 at +3 EV; it is
not measured stock hue accuracy. Near +6 EV, color separations are so collapsed
that large hue-angle statistics need particular caution.

The displayed atlas uses one fixed readout, one neutral followed by the c=0.75
record-direction ring, at -6/-3/0/+3/+6 EV. Inspected the actual chart: dark lower
rows, strongest separation near midscale, pastel upper row and convergence toward
near-white at high exposure. No per-row normalization disguises the behavior.
The existing gamut mapper handles all supported atlas outputs with zero final
clamp delta. This is a control result, not a universal output-gamut guarantee.

## Plateau Diagnosis

The processed profile is not completely monotonic:

| Record | Positive processed-curve steps | Steps >1e-5 | Largest positive step |
| --- | ---: | ---: | ---: |
| Red | 59 | 58 | 0.001037 |
| Green | 63 | 62 | 0.000502 |
| Blue | 58 | 55 | 0.000474 |

Units are the **processed curve's own coordinates**, not a newly measured isolated
dye density. The independently retained manufacturer Status A vector paths have
zero increasing steps. This comparison is direction-only; the Status paths are
not substituted into the processed optical basis or assigned its normalization.

A separate neutral sweep at 1/32 EV from -8 to +10 has 86 steps where Y decreases
by more than 1e-5 as exposure increases. Maximum brightness drop below an earlier
peak is 0.003633 on this normalized-Y scale. The issue is small but real, not
display-only hue statistics.

Confirmed:

- Reversals exist in the pinned processed input arrays before evaluation.
- Original JIT interpolation agrees with independent linear interpolation to
  4.44e-16 and reproduces the supplied curves.
- Two-sided knot differences are <=3.89e-9 processed units; no discontinuity or
  detached interpolation step is needed to explain the wiggles.
- Neutral Y declines are measurable before display conversion/gamut handling.
- Independent records have zero cross-record amount changes under the isolated
  perturbation test. This finding does not demonstrate chemical coupling.

Unresolved: the exact upstream profile-generation/fitting operation that produced
the small reversals, and how a corrected processed representation should retain
its optical basis/reference conditions. Do not call them confirmed physical film
behavior or assert an unverified spline/fitting root cause. A targeted maintained
monotone/profile-construction approach should be reviewed before changing them.

## Validation And Retention

Eight new tests cover grid identity/scaling, strict support/black handling,
independent Lab expectations, circular hue, finite JSON, numerical continuity,
neighbor distances/missing pairs, inherited reversal detection, input immutability
and output-path protection. The numerical tests deliberately **detect** the
material-quality finding; passing them is not a material-quality pass.
All 171 Python reference, seven storage and 11 active native Release CTest targets
pass. Existing native binaries were tested, not changed or rebuilt.

Authoritative evidence: `test-outputs/material-response-reviewed-20261126`, with
the versioned `dfee.material-response-reference.v1` report and reviewed chart.
`material-response-atlas-20261126` is the earlier successful atlas without the
added direction diagnosis, not the final cause report. Both are small, guarded
8 MiB sessions. Final producer execution was approximately 5.37 seconds including
dependency setup; no runtime acceptance limit. No full RAW exports or duplicate
fixture/dependency collections were needed because the rendering path is unchanged.
Research artifact total is 413.38 MiB / 1 GiB, with 19.62 GiB free on D:. No new
dependency, shipping binary or persistent C: environment was introduced.

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/material-response-review --limit-mib 8 -- $py tools/material_response_reference.py --output test-outputs/material-response-review
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use a new output child and the shared pinned research venv. No service/endpoint.

## Distance To A Usable Render

- **Offline photographic E100 rendering:** available now. Inspect
  `pipeline-assembly-raw-20261126/night/overview-film-brackets.png` and the Sony,
  lighthouse and car policy comparisons from 07. This atlas is additional
  qualification, not a replacement for those photographs.
- **A first in-app experimental E100 mode:** still needs scoped material acceptance,
  a runtime/native integration and preview/export parity pass, and a shipping
  dependency/license decision. Research-only GPL reuse is not shipping approval.
  No elapsed-time promise is justified before that integration scope is chosen.
- **The full new multi-stock emulation:** further work. Negative/paper spectral
  support, supported skin data, stock-specific evidence, spatial transport and
  compatibility remain separate. Do not claim CineStill/VISION/Portra readiness
  from this E100 comparator.

Next: qualify a small correction to inherited E100 curve construction under its
declared optical basis, preserving the independent baseline as a comparator.
Retain the current useful renders. New chemical coupling or an authored residual
must address an evidenced gap and receive its own model review, not be added just
to make the atlas more distinctive.
