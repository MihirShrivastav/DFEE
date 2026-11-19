# Film-Record Uncertainty V1

COL-01B B2/B3, 2026-11-19. Offline research, not a runtime film renderer.
Approved scope and gates: [representation review](2026-11-19-film-record-representation-review.md).
Frozen baseline: [COL-01A](film-record-benchmark-v1-contract.md).

## Status And Limits

B2 is valid: 3312 LP solves, all 92 reflectances, six light/tail scenarios, three
records and min/max witnesses. B3 is IMPLEMENTED but its qualification run stopped
at the 10-second per-solve wall limit on the seventh patch, `bump_390_30`, after
six successful solves. This is a numerical execution/cost failure, not a measured
color-accuracy rejection. No complete B3 scores or accuracy verdict are available.
No model, tolerances, resolution, initialization or timeout was changed to rescue
that result. No native candidate or desktop integration is authorized.

`film_record_uncertainty.py` imports the existing benchmark as the frozen source
of corpus, integration conventions and score definitions. Its source, fixture,
corpus, original baseline report and verified CIE inputs are pinned/checked.
Implementation SHA also binds each report. `.gitattributes` keeps the byte-pinned
source/fixture files LF across Windows checkouts. Pin changes require a reviewed
evidence revision, not silently replacing a failed checksum.

NumPy 2.5.1 and SciPy 1.16.1 are enforced. The original report SHA must be
`721aa93c2bb483857b2ed48e2c55e61dc81c604207d9a18df3a2f86e51743033`;
this is the recorded reference-host artifact, not a promise of byte-identical
optimizer output on every CPU/library build. Baseline held-out and family scores
are also independently recomputed and checked to absolute tolerance 1e-10. Report
the cause of a portability/pin mismatch rather than editing expected hashes.

All output remains in an ignored research directory. CIE dataset rights, Kodak
transcription limits and cache provenance remain as documented in COL-01A. No
new measured reflectance dataset or camera spectral sensitivities are imported.

## B2 Numerical Contract

At the same 360..830 nm / 1 nm grid, trapezoidal weights are one except half-weight
endpoints. Energy and fixed nominal-D50 film gains match the frozen benchmark.
For each known illuminant, construct C (3 by 471) mapping reflectance to original
UNADAPTED XYZ, and F (3 by 471) mapping reflectance to film-record exposure.

```text
min / max F[i] @ r
subject to C @ r = source_XYZ and 0 <= r <= 1
```

[SciPy HiGHS](https://docs.scipy.org/doc/scipy-1.16.1/reference/optimize.linprog-highs.html)
solves the LP, with primal/dual feasibility settings 1e-9. Independent validation
requires finite 471-element witnesses, maximum XYZ residual <=1e-6 and reflectance
bound violation <=1e-8. Source record values must lie within each interval, using
1e-6 numerical interval tolerance. Source spectra are used to generate and score
the reference, never to initialize B3 recovery.

Each extreme is saved with spectrum, solver status/message/iterations/time and
validation diagnostics. Those include first-difference energy, adjacent step and
near-bound sample counts, to expose sharp/binary LP solutions rather than call
them typical natural materials. Each interval records EV width (floor 1e-6),
source inclusion and witness-pair XYZ discrepancy. Min/max for different records
need not be jointly achievable by ONE spectrum. No statistical confidence interval,
camera-response envelope, smooth-natural-spectrum restriction or LED/mixed/emissive
generalization is claimed.

Before B3, `verify_b2` checks completeness/provenance/cases hash, reprojects all
3312 saved witnesses, rejects duplicates and checks source inclusion. A `valid`
string alone is not sufficient to qualify the input report.

## B3 Comparator

The single comparator minimizes `sum(diff(r)**2)` under XYZ equality and explicit
`0 <= r <= 1`. This is the smooth nonnegative recovery objective described by
[Colour's Meng2015 implementation, pinned v0.4.6 source](https://raw.githubusercontent.com/colour-science/colour/v0.4.6/colour/recovery/meng2015.py),
SHA-256 `6e83c65bc4c1a325aa105462f9e6195a3ca553087b89e3664f22a375360638fb`.
The source was reviewed, not imported at runtime; its default upper bound 1000,
5 nm grid, scaling conventions and solver defaults are NOT used blindly.

Our explicit normalized-Y=1 operator avoids implicit XYZ 1/100 unit conversion.
The objective/constraints are represented independently and solved with established
[SciPy trust-constr](https://docs.scipy.org/doc/scipy-1.16.1/reference/optimize.minimize-trustconstr.html),
analytic gradient and sparse Hessian/Jacobian. Fixed starting spectrum is 0.5;
no source-spectrum oracle or training fit. Settings: `gtol=1e-10`, `xtol=1e-12`,
`barrier_tol=1e-12`, max 500 iterations. This is a bounded Meng-style comparator,
NOT a claim of bit-identical behavior to Colour's default SLSQP implementation.

Known-light recovery undoes the declared colorimetric adaptation using that light's
C operator, reconstructs reflectance and integrates F. Assumed-D50 recovery receives
only the colorimetric working RGB and D50 operator; it does not use true-light
XYZ/operator to reconstruct. Assumed-D50 predictions are checked/reported against
true-light intervals but are not required to fall inside them. Known-light
predictions ARE required to lie inside their B2 bounds. Neither variant identifies
illumination from a scene histogram or white-balance setting.

If all cases complete: score training, held-out, neutral validation and every
family/role separately, using unchanged identity and rejected-matrix baselines.
Required gates are 20% lower held-out D50 median with no worse p95 under BOTH tail
assumptions, plus no worse known-light median/p95 under D65/A. Report maxima,
exclusions, nonpositive predictions and per-record regressions. Same-benchmark
model selection is not independent confirmation.

Separate checks are implemented for zero, near-black and gray, deterministic
repeat <=1e-8 and known scalar exposure handled OUTSIDE reflectance recovery.
They are scheduled after the complete patch sweep and were NOT reached by the
stopped B3 run. Unit smoke tests do not establish that all of those full-study
checks passed. Bounded reflectance is not arbitrary signed/HDR RAW radiometry.
No division by the image maximum is used to invent reflectance.

## Execution And Failure API

CLI: `film_record_uncertainty.py b2|b3 FIXTURE CACHE BASELINE NEW_DIRECTORY`
with `--b2 VALID_B2_DIRECTORY` required for B3. No server/endpoints/startup process.
Only offline cache reads; no automatic network download or profile/image writes.

The output directory is exclusively created and cannot be reused, even if empty.
`events.jsonl` logs start/progress/failure/complete to disk and stderr.
`cases.jsonl` is appended/flushed before validation so the failing solver response
is retained. `report.json` summarizes status, completed successful solve count,
provenance, limits, limitations, cases hash and available results. Reports retain
partial evidence on failure; they are not presented as completed studies. Existing
directories/files are never overwritten. Use a unique name for every run.

All solvers run in one persistent spawned worker. Threads are set to one in that
research subprocess environment. HiGHS has a 10-second internal limit; a parent
wall guard applies to BOTH LP and recovery solves. The study cap is one hour,
with a separate 30-second worker-startup allowance. Unresolved failure/timeout
stops the run, terminates/joins the worker and preserves diagnostics. No automatic
retry with changed settings. A timeout does not establish infeasibility or prove
that all alternative numerical solvers would fail.

Exit 0 means the computational study completed, not necessarily that accuracy
passed. Exit 1 means execution/validation failed. `status` must be checked before
interpreting any gate field: the default `accuracy_gate_pass=false` on a FAILED
report means not qualified, NOT that a complete accuracy evaluation was performed.
B2 has no recovery accuracy gate. A passing B3 only earns a separate BOTH-view
native patch assay, never automatic renderer deployment. That assay was not
triggered because B3 did not qualify.

## Run From Repository Root

```powershell
python -m pip install -r cpp_engine/experiments/requirements-film-record-uncertainty.txt
# Only if the verified cache is absent:
python cpp_engine/experiments/film_record_benchmark.py fetch cpp_engine/out/build/cie-spectral-cache
# Only if the original baseline report is absent; inspect any reference-host hash mismatch:
python cpp_engine/experiments/film_record_benchmark.py run cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json
python cpp_engine/experiments/film_record_uncertainty.py b2 cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json cpp_engine/out/build/col01b-envelope-new
python cpp_engine/experiments/film_record_uncertainty.py b3 cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json cpp_engine/out/build/col01b-recovery-new --b2 cpp_engine/out/build/col01b-envelope-new
python -m pytest cpp_engine/tests/test_film_record_uncertainty.py -q
```

The B3 command reproduces an experiment, not an instruction to retry until a pass.
The recorded failure remains the decision evidence. Solver/backend changes need
a separately declared numerical review without retuning the chemistry/model.
Tests explicitly skip cache/report-dependent integration cases when prerequisites
are absent; such a run is not full validation. Native/RAW-context checks and
startup commands are in the [B1 contract](raw-context-v1-contract.md).
