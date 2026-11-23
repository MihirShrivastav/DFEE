# Spectral Solver Efficiency Review

Date: 2026-11-24. Branch: `scene-analysis-v2`.
Status: NUM-02 N1 approved 2026-11-24; qualification evidence recorded in the worklog.
Scope: numerical backend and exact work reuse, NOT a different film model.

## Recommendation In Plain English

Use a purpose-built calculator for the same calculation, prepare its reusable
parts once, and avoid solving identical inputs twice. Qualify that calculator on
a small fixed test set before spending time on the complete color benchmark.
Expensive spectral work remains offline even if the new solver proves fast.
The app's eventual editing path still needs a separately validated compact native
implementation; this proposal adds no per-pixel spectral solver to the app.

## Current Evidence

The existing `film_record_uncertainty.py` rebuilds the first-difference operator,
Hessian and constrained optimizer for every recovery call. Its objective is an
EXACT convex quadratic with linear constraints, not a general nonlinear problem:

```text
minimize sum(diff(r)**2)
subject to C @ r = xyz and 0 <= r <= 1

P = 2 * D.T @ D
q = 0
A = vertical_stack(C, identity)
l = concatenate(xyz, zeros)
u = concatenate(xyz, ones)
```

There are 471 variables, three XYZ equalities and 471 bound rows. P is tridiagonal
with 1411 full-matrix nonzeros. Its constant-spectrum null direction is not a
feasible equality-null direction because C maps a constant white spectrum to
nonzero XYZ. The constrained minimizer is therefore unique for these operators.
These structural facts do not establish that a particular solver will converge
within the time budget.

The 2026-11-19 run completed six cases and exceeded the 10-second guard on
`bump_390_30`, nominal D50 / known light. The same target is feasible in B2. No
evidence identifies a unique internal cause for that timeout; rebuilding repeated
problems is avoidable overhead, NOT a proven explanation of the failed case.
See [the failure record](film-rendering-worklog.md#col-01b-b3-qualification-stop).

Read-only enumeration on 2026-11-24, using the pinned corpus/operators and EXACT
matrix/XYZ bytes, found:

| Quantity | Count |
| --- | --- |
| Logical patch evaluations | 1104 |
| Unique recovery inputs | 459 |
| Repeated inputs | 645 |
| Distinct XYZ operators | 3 |

The two sensitivity-tail policies change F, which integrates the recovered spectrum
into film records, but not C or the recovery objective. Recover r once for identical
inputs, then integrate it separately under each tail. D50 known/assumed contexts
also share identical problems. This removes about 58% of patch-sweep solve requests,
NOT a demonstrated 58% wall-time reduction. The separate 108 special-check calls
must not be counted as eliminated or satisfied by cache hits.

Installed environment is still NumPy 2.5.1 / SciPy 1.16.1. OSQP, Clarabel and
highspy are absent. No package was installed or numerical run retried for this
review. Existing unrelated worktree changes are preserved.

## Alternatives Compared

| Backend | Why it fits | Tradeoff / decision |
| --- | --- | --- |
| Existing SciPy trust-constr | Sparse derivatives, already available | General constrained optimizer; observed timeout retained as baseline, not extended |
| OSQP | Sparse positive-semidefinite QP, vector updates, reusable setup | Strict tolerances and polishing need qualification; preferred FIRST candidate |
| Clarabel | Quadratic objective and equality/bound cones, primal-dual diagnostics | Additional conic formulation/backend; credible separately reviewed fallback, not an automatic retry |
| HiGHS QP | Native convex QP support, existing LP family familiarity | SciPy linprog exposes LP, not this QP; requires separate highspy API/package; defer |

[OSQP's formulation](https://osqp.org/docs/solver/index.html) directly represents
the problem above without a penalty relaxation. Its [Python interface](https://osqp.org/docs/interfaces/python.html)
supports updating bounds without repeating setup. These are suitability reasons,
not measured performance claims. OSQP's latest Python release resolves to
[v1.1.3](https://github.com/osqp/osqp-python/releases/tag/v1.1.3) as checked today;
pin its wheel/backend and dependency hashes during implementation, rather than
using a moving latest dependency. Check Windows/Python 3.13 wheel compatibility
before installing into a separate research environment.

[Clarabel](https://clarabel.org/stable/python/getting_started_py/) accepts a
quadratic objective and zero-cone equalities. [HiGHS](https://highs.dev/) provides
native QP solvers. Neither is installed or benchmarked here. Do not import solver
speed claims from unrelated published workloads into this photographic benchmark.

## Proposed Implementation

### N1 Numerical Qualification

Add a separate offline driver/helper and tests. Preserve the byte-pinned v1 source,
failed report and valid B2 witnesses. Reuse v1 operators/scoring and B2 verification,
but record the NEW implementation/backend hashes separately from the old reference
implementation hash. Do not pretend that a new backend produced the old evidence.

Use OSQP's built-in CPU/direct backend, float64, one research worker, no GPU and
no CVXPY modelling layer. Build P and the three A workspaces once, updating only
the equality bounds per patch. Reuse setup, but reset primal initialization to
0.5 and dual initialization to zero on every numerical qualification solve.
Automatic cross-patch warm starts stay OFF: order-dependent numerical behavior is
not needed to test the main efficiency opportunity.

Initial proposed settings: absolute/relative solver tolerance 1e-11, polishing ON,
fixed adaptive-rho update interval 25 (not the time-based automatic schedule),
max 20000 ADMM iterations and internal time limit 10 seconds. Iteration counts are
not comparable to the old 500 trust-region iterations; this is an explicit new
backend configuration, not a silent relaxation of its time or physical constraints.
Keep the parent 10-second hard guard and one-hour absolute study cap unchanged.
No settings search after observing pilot outcomes.

Accept only OSQP's fully solved status. Its [inaccurate statuses](https://osqp.org/docs/interfaces/status_values.html)
use looser conditions and are NOT a pass. Independently check in ORIGINAL units:

- Finite spectrum/duals, XYZ residual <=1e-6 and bound violation <=1e-8.
- Stationarity `max_abs(P @ r + A.T @ y)` <=1e-10 and bound complementarity
  absolute residual <=1e-10; log raw solver residuals, objective and polishing status.
- Known-light film records inside independently verified B2 intervals, and no
  negative/nonfinite output hidden by clipping or exclusion changes.
- Analytical small-QP solutions and all six saved successful reference cases.
  Recompute the original objective; a new solution may improve its approximation
  but must not be worse by more than 1e-8 absolute. Do not demand bit parity from
  distinct approximate solvers or call them different chemical models.

Fixed pilot: the five existing neutral levels, bumps `390_12`, `390_30`, `390_65`,
`710_12`, `550_30`, edge `620_10_-1` and double peak `630`, each under the three
known illuminants (36 cases); exact zero and flat 1e-8 under each (six more).
Add six assumed-D50 inputs: `390_30`, `710_12`, `630` under D65 and A. Before QP
qualification, use the existing bounded LP to classify their feasibility under
the ASSUMED operator. Infeasible assumed-light input is a domain result, not a QP
failure; record it and stop before the full B3 sweep rather than silently omit it.
Use exact corpus IDs from v1 (`bump_...`, `edge_...`, `double_...`).

Run the 48-case pilot three times with fresh worker state, cache disabled. Proposed
efficiency gates on this reference host: p95 evaluation <=250 ms, each feasible
case <=1 second, and incremental worker peak memory <=256 MiB over an explicitly
measured empty worker with the same libraries imported. Operator setup must be
<=1 second per workspace. Setup time, imports, reference loading/validation and report
I/O are measured separately, not erased from end-to-end time. Record CPU, Python,
binary/dependency versions, thread settings and full time distributions. These
are proposed qualification budgets, not achieved measurements or app-latency claims.

Keep the existing repeat and explicit-gain checks <=1e-8. Test forward/reverse
ordering with fresh/reset state. If feasibility, accuracy, determinism or cost
fails, retain the failure and stop. Do not increase caps, change wavelength sampling,
add a ridge term to the objective, fit different spectra or silently try Clarabel.

### N2 Exact Reuse And Full Study

Only after N1 passes, cache validated spectra by exact objective/grid, C and target
XYZ identity. No rounded-color keys, tolerance buckets, scene-wide sharing across
different illuminants, or reuse of F-integrated film values across tail policies.
Bound the cache to 512 entries and report cache memory, hits, misses and logical
versus physical solve counts. The 459 raw float64 spectra alone are about 1.65 MiB;
Python objects, diagnostics, sparse factors and input reports are additional costs.

Log every logical result with its source solve ID so all 1104 patch evaluations
remain auditable. Repeatability and gain tests explicitly bypass result caching;
reusing an answer is not proof of numerical repeatability. Matrix setup reuse is
still allowed, with fixed initial state and clear timing records.

Then run the frozen full B3 scenarios and the separate 108 special-check calls,
preserving all old accuracy gates, original floor/exclusion policy and role/family
reports. Proposed end-to-end efficiency target is <=180 seconds for the full
study including reference verification and report I/O on the declared host.
The 10-second solve and one-hour absolute safety guards remain unchanged even
when a stricter efficiency target is missed; a missed target is a failed performance
qualification, not permission to rerun with a larger budget.

Only a complete, numerically valid, sufficiently efficient AND accuracy-passing
result earns the separately gated two-view native patch assay. No app integration,
installer rebuild, runtime solver, new film profile, coupling fit, RAW exposure
offset or decoder replacement is part of N1/N2.

## Deliverables And Stop Point

Two scoped commits: N1 backend/pilot/tests/report contract, then N2 exact reuse and
full-study decision only if N1 passes. Add startup commands when the driver exists;
none is advertised as runnable yet. Isolate research dependencies from the app and
existing environment. Log failures and preserve new exclusive output directories.
Keep the worklog updated with actual timings, peak memory and next open issue.

The original review changed documentation only and requested N1 approval, with N2
conditional on all N1 gates. Approval was then granted. The implemented N1 pilot
[stopped at its numerical gate](2026-11-24-spectral-qp-pilot-result.md); N2 remains
blocked. No renderer modification or accuracy improvement is claimed.
