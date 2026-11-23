# Spectral Recovery Final Decision

2026-11-24. Branch `scene-analysis-v2`.
Status: final N1c implemented and run once; [recovery route PARKED](2026-11-24-spectral-recovery-parked.md)
after zero-input analytical accuracy failure. TEX-01 review is the next segment.
The original review itself ran no solver and modified no executable/dependency.
User direction: stop and document this segment if it becomes a practical dead end,
then move on. This is not permission to relax accuracy or claim spectral uniqueness.

## Decision

Recommend a single Clarabel qualification attempt for the unchanged bounded
smooth-recovery problem. Do not implement another OSQP scaling or polishing
variant. If this last backend cannot qualify within the same physical/numerical
and host-cost gates, PARK the current recovery route and move to the TEX-01 review.
Failure means no practical qualified implementation in this bounded investigation,
not a proof that every mathematical method or future measurement must fail.

Current evidence remains unchanged: trust-constr timed out; OSQP N1 missed final
stationarity; six-correction N1b cleared that failure but stopped at 20000 ADMM
iterations for an exactly feasible tungsten near-black target. No full recovery
color-accuracy verdict exists. The frozen rejected matrix remains rejected. No
qualified recovery basis, new coupling fit or runtime spectral solver exists.

## Alternatives Reviewed

For positive scale s, the change of variables r=s*z gives exactly:

```text
minimize 0.5*z.T*P*z
C*z = xyz/s,  0 <= z <= 1/s
r = s*z
original objective = s*s * scaled objective
original duals = s * scaled duals
```

This preserves the minimizer for fixed positive s; it does not infer a spectrum
or create new physical information. However, a target near 1e-8 gives upper bounds
near 1e8 under intensity-based scaling. Keeping the same initial reflectance 0.5
also requires starting z near 5e7. Holding z=0.5 instead changes the initial physical
state. Zero needs an explicit positive scale convention, and original-unit
stationarity/complementarity checks and exposure repeatability must be transformed
correctly. OSQP already has internal equilibration enabled. No evidence from the
saved failure demonstrates that this extra transformation would converge reliably.
It is a credible future research option, not the smallest remaining independent
test now. Reject clamping near-black, changing the objective, adding a ridge term,
or replacing the full grid merely to bypass the failure.

[Clarabel](https://clarabel.org/stable/python/getting_started_py/) accepts the same
quadratic objective with linear equalities and nonnegative cone constraints.
Compared with another ADMM adjustment, this tests an independent numerical method.
It requires 3+2N constraint rows versus OSQP's 3+N, new dual validation and a new
isolated dependency lock; neither faster speed nor better accuracy is established.
[PyPI 0.11.1](https://pypi.org/project/clarabel/0.11.1/) lists a Windows x64 CPython
3.9+ stable-ABI wheel, so a source build should not be necessary. Actual Python 3.13
installation/import compatibility must still be checked, not assumed. No GPU,
source patches, unreleased performance branches or CVXPY layer are proposed.

## Fixed N1c Proposal

- Use pinned Clarabel 0.11.1, float64, QDLDL direct, max_threads=1, in a SEPARATE
  research venv with hashed wheels and binary provenance. Preserve existing venvs,
  reports, source identities and original default commands. Dependency/import failure
  stops this revision rather than triggering source-build or backend experiments.
- Keep P=2*D.T*D, q=0. Set A=[C;-I;I], b=[xyz;0;1], cones ZeroCone(3) and
  NonnegativeCone(2N). No fitted parameter or chemistry/model change.
- Fix max_iter=200 and time_limit=10 seconds; tol_gap_abs, tol_gap_rel, tol_feas,
  tol_infeas_abs, tol_infeas_rel and tol_ktratio all 1e-12. Other numerical defaults
  stay pinned and are reported fully. These are explicit new-backend settings,
  not iteration equivalence with OSQP or a promise of convergence.
- Set presolve_enable=False and chordal_decomposition_enable=False to allow
  fixed-pattern [data updates](https://clarabel.org/stable/user_guide_data_updating/).
  Three light workspaces update b only. The pinned [solve path](https://github.com/oxfordcontrol/Clarabel.rs/blob/v0.11.1/src/solver/core/solver.rs)
  invokes its own default-start procedure each call. Declare this initialization
  difference explicitly: no inherited patch solution, source-spectrum oracle or
  claim that it starts at OSQP's fixed 0.5. Fresh-worker/order checks remain mandatory.
- Accept only Solved, NOT AlmostSolved, iteration/time limit, numerical-error or
  lack-of-progress statuses. The [settings reference](https://clarabel.org/stable/api_settings/)
  distinguishes full/reduced accuracy; a solver status does not replace our checks.
- Recompute original-unit KKT: P*r+C.T*lambda_eq-lambda_lower+lambda_upper.
  Check both nonnegative bound-multiplier vectors and their complementarity
  products separately. Do not just subtract them and lose possible cancellation.
  Dual negativity, stationarity and complementarity each <=1e-10; existing XYZ,
  reflectance-bound, finite/nonnegative film-record, B2 interval, original-objective,
  exact-zero, repeat and explicit-gain gates remain unchanged. Never clip a failure.
- Run existing analytical checks, all six assumed-light LP classifications, the
  SAME fixed 48 cases forward/reverse/forward and all 144 fresh gain solves.
  Cache OFF. Do not replace this with a hand-picked near-black-only success test.
- Keep p95 evaluation <=250 ms, every evaluation <=1 second, setup <=1 second per
  workspace, incremental worker peak <=256 MiB, parent 10-second task guard and
  absolute one-hour run cap. Measure imports, validation, native memory, CPU,
  I/O and end-to-end cost; include new backend/dependency costs in reports.
- Add only an offline backend adapter/entry point, focused tests and run/report
  contract. Reuse frozen operators/corpus/checks without unrelated app or backend
  refactors. Commit configuration before qualification. One run, exclusive output,
  raw-response-first logs, retain partial failure. No automatic fallback.

This sets up a falsifiable final test, not a prediction that a different solver
will succeed. Defaults are not searched after observing outcomes.

## Exit And Handoff

If N1c fully qualifies, reopen only the already-scoped N2 exact-reuse/full color
study, with its original acceptance gates and 180-second end-to-end target. A
complete, efficient but accuracy-rejected comparator is rejected, not refitted.
Only a complete accuracy-passing result earns the separate native assay.

If N1c fails, or the subsequent bounded full study cannot qualify, document the
last case, statuses, residuals, time/memory and provenance; mark NUM-02 and the
COL-01B recovery branch PARKED / UNQUALIFIED. No further solver/configuration
revision or tuning review in this investigation. B1 RAW-context tracing and B2
metameric envelopes remain valid, useful deliverables. Do not delete them or
mark unmeasured film color/coupling/calibration complete.

The next independent segment is TEX-01: audit existing native grain/halation
against the density material/output boundary, then propose one bounded spatial
milestone. Existing `renderer.cpp` and `session.cpp` already implement filmic
grain/halation; do not claim the app lacks them or build duplicate effects. The
standalone `FilmDensityPrototype` is pointwise and lacks that integration. Keep
uncalibrated record basis explicit, reuse applicable existing code, and prioritize
deterministic crop/zoom/tiling, preview/export consistency and bounded CPU/memory.
This handoff authorizes review, not immediate spatial implementation or UI changes.
It does not reopen completed SH-01/OUT-01 appearance tuning.

## User Impact

This review changes documentation only, so Lightroom images and responsiveness
are unchanged. The proposed final test checks whether a different calculator can
produce the same intended film-record result accurately and efficiently. If not,
we retain the evidence and move to spatial film character instead of spending
more iterations on this numerical problem. No new CLI exists yet; no tests were
rerun for this documentation-only review.
