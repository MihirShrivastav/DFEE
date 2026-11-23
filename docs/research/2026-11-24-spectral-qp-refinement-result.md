# Spectral QP Refinement Result

2026-11-24. Branch `scene-analysis-v2`. Qualification implementation: `765db16`.
Decision: N1b FAILED; N2/cache/full B3 not started. No app, film-profile, RAW decode,
native rendering or installer changes. One fixed-settings attempt, no retries.

## What Changed And Why

The candidate makes six final polishing corrections rather than three, using the
same prepared factors and unchanged objective/constraints. Its intended benefit
was better numerical precision with bounded additional work. Old N1 remains the
default configuration; the new [entry point and contract](spectral-qp-refinement-pilot-v1-contract.md)
select N1b explicitly and verify the preserved N1 report/environment.

Four analytical cases and six assumed-light LP classifications passed. Five
unpolished D50 neutral controls completed, independently logged and never counted
as candidate passes. Their full effective settings were captured. The fixed
candidate pilot then validated 41 cases and stopped on its 42nd primary evaluation.

## Observations

| Quantity | Result |
| --- | --- |
| Validated candidate cases | 41 of planned 144 primary evaluations |
| Fresh gain solves | 0 of planned 144 |
| Failing case | `flat/A/1e-08` (near-black under tungsten) |
| Failure | OSQP status 7: maximum iterations reached, 20000 iterations |
| Failing solver / IPC roundtrip time | 186.06 / 187.71 ms |
| Internal end-to-end including numerical imports, control and final report | 7.261 seconds |
| Unpolished control cost including worker startup | 2.067 seconds |
| Largest observed candidate incremental worker peak | 3158016 bytes, about 3.01 MiB |
| Candidate imported baseline peak | 76726272 bytes, about 73.17 MiB |
| D50 / D65 / A workspace setup | 3.34 / 1.93 / 2.00 ms |
| First 41 valid evaluation p95 / max | 126.81 / 179.50 ms |
| Report I/O time including final report | 46.57 ms |

These are PARTIAL observations, not a complete efficiency pass or full-study/app
speed claim. All first-pass known-light corpus selections and exact zero cases
passed; the D50 and D65 near-black cases passed too. The six assumed-D50 QP cases,
reverse-order and later fresh-worker passes, all gain checks, full color scores
and native assay were NOT reached. LP feasibility for the six assumed-light inputs
does not establish that their QP solves would pass.

The previous bright D50 neutral now has stationarity `8.301384773460041e-14`, below
the same `1e-10` gate; old N1 returned `1.4299179039254513e-10`. All six saved
successful old B3 D50 objectives passed their comparison. The previous trust-constr
timeout patch `bump_390_30` passed for all three known lights. These are useful
numerical improvements, not a completed film-color accuracy evaluation.

The matched unpolished bright-neutral control has stationarity
`1.776367448083233e-15`; its other four neutral controls also pass independent KKT
checks. This supports investigating the polishing step for the old failure, but
is a separate reset-state control, NOT the old run's actual internal pre-polish
snapshot or permission to use unpolished answers as a fallback.

## New Failure And Stop Decision

For the failed `flat/A/1e-08`, the exact constant reflectance `1e-8` satisfies the
target XYZ (rechecked residual 0) and has zero smoothness cost. This is a feasible
problem. Read-only independent analysis of the returned, UNQUALIFIED iterate:

```text
XYZ absolute residual:    1.8018701019673715e-13 (within physical witness limit)
Bound violation:         0                     (within physical witness limit)
Stationarity residual:   8.028339803166126e-10  (FAILS 1e-10)
Complementarity residual:1.2855003251640116e-10 (FAILS 1e-10)
First-difference cost:   3.5081670950470477e-13
```

Both fully solved status and independent precision are missing. Approximate XYZ
matching alone is not enough. This is an ADMM convergence/iteration-limit failure
under the declared configuration, not an infeasible spectrum or wall timeout.
The precise contribution of scale, conditioning, active constraints and adaptive
rho has not been isolated; the run recorded 37 rho updates on this case.

The raw response has `polish_status=1` even though solve status is 7. Local bundled
`osqp_api.c` initializes that field during setup and enters polishing only when
the current solve is fully solved. The field therefore retains the previous
successful case's status here; it does NOT prove this near-black case was polished.
The final `prim_res` is an ADMM split-variable residual, not simply `C @ r - xyz`;
it is not interchangeable with the independently reprojected XYZ residual.

A subsequent logging-only change marks whether polishing was attempted for the
current solve while preserving the raw field. A mocked regression test covers
stale success after iteration-limit failure. No settings, gates, source spectra,
inputs or old artifacts were changed and no qualification rerun was performed.
The ran-source hashes below identify the implementation BEFORE that logging fix.

Adding more polishing passes cannot fix a case that never reaches polishing.
As predeclared, stop this refinement revision. Do not increase ADMM iterations,
time caps or tolerances, try more corrections, special-case black, clip output or
silently switch to Clarabel. N2 remains blocked. This result does not establish
that the underlying film model is wrong or that all numerical methods must fail.

## Evidence And Verification

Exclusive ignored directory: `cpp_engine/out/build/num02-n1b-20261124-main/`.

```text
report.json SHA256:
10bb3d373a5cad5c46158d6c85fcc9c416340995d176d1d9a8b0be1b7ece0b30
cases.jsonl SHA256:
f6457750d86cc97419b0449d455d55743775e5ec9b3d5931a5fe7b91a971b857
shared driver SHA256 at run:
9e330c2f51af14e6fd8698c265f0f1c2e5814aca047f099d40fc37303236253b
backend SHA256 at run:
853103f69d8ea1917201ad5eb4590d6f1b9c135cf860693700a08eeb1dc35ae3
entry point SHA256:
21c8c6938bd2b8707011c933e9c8f49cfaee4941cb6d1aae48d004dd07c425e6
```

The pilot-input digest matches N1 exactly. The original N1 report and frozen v1
source hashes remain unchanged. All 23 focused tests passed before qualification;
all 24 passed after adding the mocked stale-polish regression test. No pilot retry.
The 25 existing benchmark/uncertainty tests also passed in the original environment
with existing PyMuPDF deprecation and SciPy/NumPy nextafter warnings. Native tests
were not rerun because no native/runtime code changed. The legacy Debug toe issue
remains separate. Full-grid repeat/gain/accuracy claims are not inferred from tests.

## Next Task

Return to ONE explicit backend/formulation decision, not another polishing tweak:
compare a numerically equivalent scale-aware formulation with an independent
Clarabel backend, considering near-boundary precision, the same fixed physical
model, added complexity and cost. Present the choice before implementation. No
additional qualification/configuration sweep is authorized by this failed result.
Only a fully numerically and efficiently qualified candidate can reopen the full
film-record color benchmark. Lightroom rendering stays unchanged meanwhile.
