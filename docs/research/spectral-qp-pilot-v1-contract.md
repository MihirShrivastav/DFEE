# Spectral QP Pilot V1

NUM-02 N1, approved 2026-11-24. Offline CLI, no endpoint or app dependency.
Model/settings/gates: [approved review](2026-11-24-spectral-solver-efficiency-review.md).
The frozen v1 source, failed B3 evidence, B2 envelopes and renderer stay unchanged.
Qualification [stopped on the fifth primary case](2026-11-24-spectral-qp-pilot-result.md).
Do not rerun with altered settings or start N2 under this contract.

## Calculation And Qualification

`spectral_qp.py` implements `P=2*D.T*D`, `q=0`, `A=[C;I]` with equal XYZ
bounds and reflectance bounds 0..1. It uses OSQP 1.1.3 builtin/direct, float64.
Three workspaces reuse matrix setup. Each call resets primal=.5, dual=0 AND
rho=.1; no result cache or prior-patch warm start. Adaptive rho interval is fixed
at 25 iterations. Tolerances 1e-11, polishing on, max 20000 iterations, internal
10-second limit. No model regularization or clipping. Full solved status only.

The driver verifies all frozen input hashes/scores, every saved B2 witness and
all six saved B3 successes before qualification. The new backend/driver hashes
are separate from the reference implementation hash. Four small QPs must match
analytic spectra/objectives. Six assumed-D50 targets are classified by bounded
HiGHS LP first. Status 2 is domain infeasibility, not a failed QP. Any infeasible
or unresolved input stops N1 and blocks the full sweep.

The fixed 48 cases are declared in the review. Three fresh workers perform the
pilot forward/reverse/forward, 144 primary solves total. Each worker also performs
48 fresh explicit-gain solves (144 additional solves) using RGB multiplied by 4
and the declared external exposure 4, never cached results. These additional N1
checks do NOT replace the full study's separate 108 checks. Timing gates apply to
both primary and gain evaluations. The full corpus is never used as initialization.

Independent checks: XYZ <=1e-6, bound violation <=1e-8, stationarity and bound
complementarity <=1e-10, repeat/order and gain <=1e-8. All records must be finite
and nonnegative WITHOUT clipping, including zero/near-black. Known-light records
must lie inside both sensitivity-tail B2 envelopes. All six saved D50 objectives
must be no worse by >1e-8 absolute. This pilot does not evaluate film color accuracy.

Efficiency gates: each workspace setup <=1 second; p95 evaluation <=250 ms;
each evaluation <=1 second; incremental peak working set <=256 MiB over that
fresh worker after importing the same libraries, before receiving operators.
Peak working set includes native allocations. Parent wall evaluation includes IPC,
raw-row flush and independent validation; the subsequent validation-row flush is
also included in separately recorded report I/O/end-to-end time. Solver CPU/time,
raw residuals, polishing, iterations, worker imports/startup and setup are separate
fields. Child BLAS/OpenMP threads are set to one before spawn. Parent imports are
timed but already loaded before CLI thread assignment; do not present them as a
thread-controlled numerical benchmark. Feasibility uses a separate worker and is
not charged to QP evaluation samples. Its cost remains in end-to-end time.

## CLI And Reports

```text
spectral_qp_pilot.py FIXTURE CACHE BASELINE NEW_OUTPUT
  --b2 VALID_B2_DIRECTORY --reference-b3 STOPPED_B3_DIRECTORY --wheels WHEEL_DIRECTORY
```

`NEW_OUTPUT` is exclusively created; its parent must exist. No overwrite, download,
profile write, endpoint, runtime installation or automatic solver fallback.
`events.jsonl` logs start/failure/pass/complete to disk and stderr. `cases.jsonl`
flushes raw responses before validation, including spectrum, dual and solver status.
Nonfinite raw scalars/vector elements become JSON null and cannot pass validation.
Failure and timeout rows are retained. `report.json` carries settings, immutable
gates, provenance, environment/wheel/backend hashes, partial counts and decision.
`completion.json` records elapsed time from the start of parent numerical imports
through final report serialization, plus report SHA. Interpreter bootstrap and
the preceding standard-library imports are outside that internal timer.
Report I/O is measured separately, not removed from end-to-end cost.

One spawned worker at a time, parent 10-second task wall guard and absolute one-hour
run cap. Worker startup has a <=30-second allowance within the absolute cap.
Failure exits/terminates/joins the worker, preserves the partial report and stops.
No tuning/reruns after outcomes. Exit 0 / status `qualified` permits N2 only;
exit 1 / `failed` blocks N2. `accuracy_gate_pass=null` means NOT EVALUATED, never
an accuracy rejection. Neither outcome authorizes app/native/installer integration.

## Run From Repository Root

Windows x64 / CPython 3.13. Use a dedicated venv; the hash lock includes test tools
and all transitive dependencies, not production dependencies. Wheel artifacts are
retained for provenance; do not replace the lock after observing pilot outcomes.

```powershell
python -m venv cpp_engine/out/build/num02-venv
cpp_engine/out/build/num02-venv/Scripts/python.exe -m pip download --only-binary=:all: --require-hashes -r cpp_engine/experiments/requirements-spectral-qp-win-py313.txt --dest cpp_engine/out/build/num02-wheels
cpp_engine/out/build/num02-venv/Scripts/python.exe -m pip install --no-index --find-links cpp_engine/out/build/num02-wheels --require-hashes -r cpp_engine/experiments/requirements-spectral-qp-win-py313.txt
cpp_engine/out/build/num02-venv/Scripts/python.exe -m pytest cpp_engine/tests/test_spectral_qp.py -q
cpp_engine/out/build/num02-venv/Scripts/python.exe cpp_engine/experiments/spectral_qp_pilot.py cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json cpp_engine/out/build/num02-n1-new --b2 cpp_engine/out/build/col01b-b2-20261119-worker --reference-b3 cpp_engine/out/build/col01b-b3-20261119-main --wheels cpp_engine/out/build/num02-wheels
```

Missing verified CIE/baseline/B2/B3 evidence is a prerequisite error, not permission
to regenerate, replace hashes or omit checks. See the [v1 contract](film-record-uncertainty-v1-contract.md).
Test skips for missing research data are not full qualification.
