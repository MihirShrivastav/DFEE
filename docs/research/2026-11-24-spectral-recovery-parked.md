# Spectral Recovery Parked

2026-11-24. Branch `scene-analysis-v2`. N1c implementation: `90e9f33`.
Decision: PARK NUM-02 / COL-01B smooth-recovery route as UNQUALIFIED. No more
backend, scaling, tolerance, correction-count or gate revisions in this investigation.
Current next segment: TEX-01 source/evidence review, not spatial implementation.

## What Was Done

Implemented one independent Clarabel adapter, shared the fixed pilot and original
physical objective/constraints, installed exact hashed wheels in a separate venv,
and ran ONE qualification attempt. Prior N1b report/cases, unchanged original
wheels, frozen baseline/CIE/fixture/corpus/source and all 3312 B2 witnesses were
verified. Six saved B3 spectra/objectives were rechecked. The 48-case input digest
matched N1b exactly. No evidence or previous environment was overwritten.

Clarabel 0.11.1 imported successfully on Windows/Python 3.13. Settings were the
reviewed float64 QDLDL, one thread, max 200 iterations, 10-second internal limit,
six full-accuracy tolerances 1e-12, presolve/chordal decomposition off, remaining
defaults pinned and fully logged. No source patch, normalization, clipping or
alternate configuration was attempted.

## Why It Stopped

The first five-variable analytical case, XYZ=[0.2,0.4,0.6], passed: recovered
[0.2,0.3,0.4,0.5,0.6] to about 8e-15 absolute. The SECOND analytical case, XYZ=0,
returned fully Solved but failed the same predeclared solution-error gate 1e-8.

```text
C selects spectral variables 0, 2 and 4.
Expected unique smooth minimum: [0, 0, 0, 0, 0]
Returned spectrum:
[-1.4236132439476833e-15, 1.7060250784317852e-7,
 -1.4255420415490368e-15, 1.7060250784317839e-7,
 -1.4236132439476837e-15]

Maximum absolute solution error: 1.7060250784317852e-7 >1e-8, FAIL
XYZ absolute residual:          1.4255420415490368e-15
Bound violation:               1.4255420415490368e-15
Stationarity residual:         1.547956623481818e-14
Bound complementarity:         1.1642086298531305e-13
Bound-dual negativity:         0
First-difference objective:    1.164208646738192e-13 (exact minimum 0)
Solver iterations:             19
```

XYZ/bounds/KKT and the objective tolerance pass, but those do not guarantee the
stricter analytical coordinate-error requirement. The exact optimum is feasible;
this is a returned-solution accuracy failure under our fixed qualification, not
an infeasible problem, a wall timeout, missing dependency or adapter shape error.
The output has residual positive values in unconstrained positions while the
first-difference objective is already very small. An objective/complementarity
tolerance is not itself an absolute coordinate-accuracy guarantee. This observation
does NOT isolate a unique internal numerical cause or establish a visible defect
in a real photograph. We do not redefine acceptance after seeing the result.

The preflight stopped immediately. The remaining analytical cases, assumed-light
LP classification, all 48 full-grid cases, later fresh-worker/order passes and all
gain checks were NOT run. No full color scoring or candidate native assay exists.
Primary/gain completed counts are both 0, not a claim that no preliminary solve ran.

## Cost And Verification

The complete stopped attempt took 2.395 seconds from parent module entry through
final report writing. Reference loading/validation took 0.472 seconds; report I/O
11.24 ms. Analytical workspace setup took 2.47 ms. The second analytical solve
took 0.1265 ms and observed worker peak increment was 917504 bytes (~0.875 MiB)
over the imported-worker baseline 77422592 bytes (~73.84 MiB).
These tiny-problem PARTIAL observations are not a full-grid efficiency pass,
representative p95, speedup or Lightroom latency measurement.

Before qualification: 41 focused adapter/shared-pilot tests passed in the new
isolated environment; 25 existing benchmark/uncertainty tests passed in the original
environment, with existing PyMuPDF deprecation and SciPy/NumPy nextafter warnings.
Focused tests exercise formulation, separate dual checks, status rejection,
settings, lifecycle and logging; they are not substitutes for qualification.
Native tests were not rerun: no native/runtime code changed. The known legacy
Debug toe issue remains separate. A premature import check made while pip was
still installing initially found no module; import and all tests succeeded after
installation completed. This was not a dependency compatibility failure.

Exclusive ignored output: `cpp_engine/out/build/num02-n1c-20261124-main/`.
Reproduction/setup/report commands: [N1c contract](clarabel-spectral-pilot-v1-contract.md).

```text
report.json SHA256:
b7b1277dbd0805142b9187bbdfa5b32466707122120606a58e6209c9963eafeb
cases.jsonl SHA256:
640c5b3c64c3c485f381e2c894f1eeb10cdeadfc90071c6ff43a4edb7f961d30
entry point SHA256:
9293d8f274720c78988344260db8486dd5310dce93e39c1ef8ce1c8b652f357f
adapter SHA256:
8b182271adc49382089a98267dc2a699aba6b8a24500ad65c852a906cbd476e1
shared pilot SHA256:
74e9bc8af0b69017b523dbea8df8f0e3ba5b80f80dbd303805e86296cefd0a51
```

## What Remains Valid

B1 RAW/decode-context tracing, B2 metameric envelopes and the prior scene-analysis
implementation remain useful. Spectral ambiguity is a demonstrated limitation,
not something a scene histogram can eliminate. Original shipping/default rendering
is unchanged. The authored opt-in density/output prototype remains experimental;
identity basis is not measured film chemistry and rejected COL-01A fitting remains
rejected. No claim of calibrated film color, development coupling, RAW sensor
spectral inversion or complete recovery accuracy is made.

The original trust-constr timeout, OSQP N1 precision failure, N1b near-black limit
and this N1c analytical failure are retained. N2/cache/full B3 is NOT authorized by
this result. Parking is an engineering-budget decision after bounded attempts,
not proof that no future method could solve the same equations. Reopening requires
new independent evidence or explicit user direction, not another tuning loop.

## Handoff To TEX-01

Read-only source inspection confirms the application already has grain and
halation. `FilmRenderer::apply_filmic_grain` in `renderer.cpp:2291` uses bounded
periodic noise fields, seed/cache controls and an RGB-to-log-density LUT transform;
its modulation depends on the passed RGB's tone. Do not describe it as merely
additive RGB noise or replace its noise generator without evidence.

`session.cpp:3643` applies grain to the rendered image after acutance/halation and
before print finish. The research `FilmDensityPrototype::evaluate_material`
returns pointwise material/image density; it is not passed into that grain API.
That log-RGB approximation versus actual research material-state boundary is the
specific question for the next review, not whether grain exists at all.

Next review goal: compare material-referred versus view-referred grain, audit
seed/coordinate/scale and preview/export behavior, reuse applicable native work,
and propose ONE bounded milestone with synthetic flat patches, shadow ramps,
zero-input and view-exposure separation tests plus CPU/memory limits. Determine
existing test coverage first. Stock granularity calibration, spatial coupling
and any new empirical response remain explicitly unmeasured. No TEX-01 code,
UI or shipping behavior change is authorized by this handoff alone.
