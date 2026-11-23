# Spectral QP Pilot Result

2026-11-24. Branch `scene-analysis-v2`. Implementation commit `5afb221`.
Decision: N1 FAILED numerical qualification; N2 NOT started or authorized by this
result. No renderer, RAW decode, film profile, desktop or installer changes.
The mathematical objective/constraints and predeclared gates remain unchanged.

## What Ran

One fixed-settings attempt, OSQP Python 1.1.3 builtin/direct, isolated Windows
CPython 3.13 environment with hash-locked wheels. The driver verified frozen
baseline/source/fixture/corpus/CIE inputs and all 3312 B2 witnesses. The six saved
B3 successes were revalidated and their objectives recomputed.

Four analytical small-QP cases passed. All six selected assumed-D50 targets were
feasible under the independent bounded HiGHS LP. No selected input was excluded.
Three full-grid workspaces were built in the first fresh qualification worker.
The pilot stopped on primary case five, `known/D50/neutral_0.9`.

| Quantity | Observation |
| --- | --- |
| Validated primary cases | 4 of planned 144 (48 cases x 3 passes) |
| Additional fresh gain solves | 0 of planned 144 |
| First four parent evaluation times | 4.92, 3.81, 4.87, 3.44 ms |
| D50 / D65 / A workspace setup | 3.06 / 1.91 / 1.81 ms |
| Peak increment at failing response | 2392064 bytes, about 2.28 MiB |
| QP worker imported baseline peak | 77066240 bytes, about 73.50 MiB |
| Parent reference loading/revalidation | 0.626 seconds |
| Internal end-to-end timer | 4.991 seconds including numerical imports/final report |
| Report I/O time | 0.0251 seconds |

These are partial observations, NOT a full efficiency pass, representative p95,
measured full-study speedup or interactive app latency. The solver never reached
the previous timeout patch `bump_390_30`. Reverse-order/fresh-worker repeats,
full-grid zero/near-black, explicit gain checks, full color scores and native
assays were NOT completed. `efficiency_gate_pass=false` means unqualified due to
early stop, not evidence that these few measured cases exceeded the cost limits.
`accuracy_gate_pass=null`: color accuracy was not evaluated.

## Failure And Root-Cause Boundary

The fifth solve returned fully `solved`, successful polishing, 100 iterations:

```text
XYZ max absolute residual:       4.440892098500626e-16   (limit 1e-6, passes)
Reflectance bound violation:     0                     (limit 1e-8, passes)
Bound complementarity residual: 0                     (limit 1e-10, passes)
Stationarity max absolute:       1.4299179039254513e-10 (limit 1e-10, FAILS)
Original first-difference cost:  8.578134145543948e-15
Max departure from flat 0.9:     1.1823496574026038e-6
```

The returned OSQP `dual_res` equals the independently recomputed stationarity
residual. This is not a discrepancy in the harness's XYZ units or a timeout.
For this known neutral, a constant 0.9 spectrum is feasible and has zero cost;
the returned spectrum is an approximation, not exact. The tiny error does NOT
establish a visible color defect, but it does fail the agreed numerical gate.

Source review explains why a `solved`/successful-polish label is not sufficient:
[OSQP Python 1.1.3 builds core v1.0.0](https://github.com/osqp/osqp-python/blob/v1.1.3/CMakeLists.txt#L54-L58).
Its [solve path](https://github.com/osqp/osqp/blob/v1.0.0/src/osqp_api.c) checks
termination before the final polishing step. The installed wheel's bundled
`codegen/codegen_src/src/osqp_api.c` has the same ordering. The
[polishing acceptance test](https://github.com/osqp/osqp/blob/v1.0.0/src/polish.c#L429-L458)
can accept an improved primal residual when the PREVIOUS dual residual was already
below 1e-10, without requiring the NEW dual residual to stay below our absolute
threshold. It then replaces the final spectrum/duals/residuals. Independent
validation of the returned result is therefore necessary even with solved status.

This source behavior is consistent with the observation. Pre-polish iterates were
not captured, so this run does not prove that polishing worsened THIS case or
isolate regularization/refinement/conditioning as the sole numerical cause.
No tuning sweep, changed polishing settings, fallback backend, repeat pilot or
new chemistry model was tried after seeing this result.

## Evidence And Tests

Exclusive ignored directory: `cpp_engine/out/build/num02-n1-20261124-main/`.

```text
report.json SHA256:
fd1046cb93f3e61eece7b958f4c0c3a89629ae4eba7f086d69da4b8a2cb75b5e
cases.jsonl SHA256:
4c76d43f784a09a05d247b735c6a25edbfdf254224537af161484d229666ed9f
driver implementation SHA256:
7e0d5316292fe3e6279cc89b272b2995cd37740553b3543f2dd54405fa729362
backend implementation SHA256:
abffff5048100e3eaa0874ee5956eea5d2135217b3611f595ab94c6a6b94a233
```

All 15 new focused tests passed in the isolated venv. The 25 pre-existing
benchmark/uncertainty tests passed in the original environment, with existing
PyMuPDF deprecation and SciPy/NumPy nextafter warnings. An initial combined run
in the isolated venv had 38 pass / 2 fail because PyMuPDF is intentionally absent
from this solver-only lock; those two PDF tests passed in the original environment.
No missing dependency was concealed by skipping or changing old tests.
Native tests were not rerun: native/runtime code is unchanged, not newly qualified.
The known broader legacy Debug toe issue remains open separately.

Startup, report schema and test commands:
[N1 contract](spectral-qp-pilot-v1-contract.md). Reproduction commands are NOT
instructions to retry until the pilot passes; this report retains the decision.

## Next Review And Stop Rules

Keep N2/cache/full B3 blocked. The next bounded task is a NUM-02 follow-up REVIEW,
not another implementation/solver search:

1. Trace final polishing/regularization/refinement and residual acceptance against
   the analytic full-grid neutral result, separating solver-internal settings from
   any change to the mathematical film model. Do not weaken independent gates.
2. Compare a single predeclared polishing/refinement qualification revision against
   the already identified Clarabel alternative. State cost, precision, provenance
   and implementation risk before choosing one. No automatic fallback.
3. Present the chosen configuration, diagnostic capture and same fixed 48-case
   qualification/stop rules for review before running it. Keep this failure and
   the original trust-constr timeout intact. Do not extend solve/run budgets.

Stop this iteration here. Editing responsiveness is still unmeasured; spectral
optimization remains offline regardless of any eventual numerical success.
