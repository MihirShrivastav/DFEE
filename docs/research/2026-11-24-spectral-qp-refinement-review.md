# Spectral QP Refinement Review

2026-11-24. Branch `scene-analysis-v2`.
Status: N1b approved, implemented and run once; qualification
[stopped after 41 validated cases](2026-11-24-spectral-qp-refinement-result.md).
The correction-count revision is ended; N2 remains blocked.
Scope: one numerical qualification revision, no chemistry or runtime changes.
Previous [N1 failure](2026-11-24-spectral-qp-pilot-result.md) remains the decision
evidence. N2/full B3 and app/native integration remain blocked.

## What This Review Established

Rechecked the current backend, its run contract and the saved report SHA
`fd1046cb93f3e61eece7b958f4c0c3a89629ae4eba7f086d69da4b8a2cb75b5e`.
No solver was run and no package installed. Only saved spectra were integrated
again with the unchanged verified operators.

The failing D50 bright-neutral spectrum differs from the exact constant 0.9
solution by these maximum per-record amounts:

| Film sensitivity tail | Relative film-record deviation | Absolute EV deviation |
| --- | --- | --- |
| Zero outside plot | 1.1857140391757781e-7 | 1.7106238656468558e-7 |
| Endpoint decay 20 nm | 1.2091301027084e-7 | 1.7444061084276706e-7 |

These tiny deviations concern ONE synthetic neutral, not image-wide color
accuracy, visible image quality or camera calibration. They help distinguish a
strict numerical qualification failure from evidence of a visible film defect.
They do not justify moving the predeclared 1e-10 stationarity gate.

Read-only inspection of the installed extension's default-settings object confirms
`polish_refine_iter=3`, `sigma=1e-6`, `delta=1e-6`, `alpha=1.6`, `rho_is_vec=1`,
and infeasibility tolerances 1e-4. No workspace was constructed for this inspection.
The original report recorded requested overrides but not all effective defaults;
the next report should include both, rather than imply these were explicitly set.

## Source Trace And Remaining Uncertainty

[The Python 1.1.3 build declaration](https://github.com/osqp/osqp-python/blob/v1.1.3/CMakeLists.txt#L54-L58)
selects OSQP core v1.0.0. The installed wheel/backend hashes remain authoritative
artifact identities; a source tag alone is not proof of a bit-reproducible wheel.

[Polishing source](https://github.com/osqp/osqp/blob/v1.0.0/src/polish.c)
identifies active constraints, factors a reduced system, then corrects its residual
using repeated solves with that same factorization. The correction residual is
formed against the original equations, not a newly regularized model objective.
The loop count comes directly from `polish_refine_iter`. Its final acceptance can
retain solved status without meeting our independent absolute stationarity gate,
as explained in the N1 result. This explains why status alone is insufficient;
it does not prove which internal step caused this particular error.

An important version-specific detail: although the
[settings documentation](https://osqp.org/docs/interfaces/solver_settings.html)
labels `delta` as polishing regularization, the inspected v1.0.0 builtin path
[passes settings unchanged](https://github.com/osqp/osqp/blob/v1.0.0/algebra/builtin/algebra_libs.c#L49-L68)
and its [QDLDL initializer](https://github.com/osqp/osqp/blob/v1.0.0/algebra/_common/lin_sys/qdldl/qdldl_interface.c#L197-L291)
uses `settings->sigma` in the polishing KKT matrix. The installed wheel's bundled
QDLDL source shows the same behavior. Do not assume that changing `delta` would
affect this path or change sigma merely to test that guess.

Local bundled-source SHA256s inspected:

```text
codegen/codegen_src/src/qdldl_interface.c
468c8c5e802e0575f481ab7034b1c71430a5bff94d2beedd89067c5dd4b45d71
codegen/codegen_src/src/osqp_api.c
0f5a36cb59614c0962aa5f0793b36a40f5b100b259e615cafa9a8e4e618a0df4
```

Inference: finite polishing refinement is a plausible precision bottleneck worth
ONE bounded qualification revision. We did not save pre-polish iterates, inspect
private binary workspace memory or establish a unique conditioning/root-cause
diagnosis. More correction passes are not guaranteed to improve all cases.

## Options And Decision

| Option | Benefit | Cost / risk | Decision |
| --- | --- | --- | --- |
| Six OSQP refinement passes instead of three | Targets final equation residual; same factors and physical model | Three extra correction solves per polishing attempt; accuracy/time unproven | Recommend one fixed revision |
| Disable polishing | Avoids that final replacement | May leave poorer spectra; different accuracy behavior | Diagnostic control only, not a candidate fallback |
| Change sigma/delta/scaling | Could change numerical conditioning | Broader effects; documented delta behavior differs from inspected path | Do not change |
| Clarabel backend | Independent quadratic/conic numerical method | New wheel lock, formulation/dual adapter and qualification; no local timing evidence | Defer, no automatic fallback |
| Relax stationarity or special-case neutrals | Could bypass this failure | Moves acceptance after seeing outcome or hides general behavior | Reject |

[Clarabel's Python interface](https://clarabel.org/stable/python/getting_started_py/)
can represent the same objective with XYZ equalities in a zero cone and bounds as
nonnegative slacks. This would use `A=[C;-I;I]`, `b=[xyz;0;1]` and 3+2N rows,
versus OSQP's 3+N bounded rows. Its [settings](https://clarabel.org/stable/api_settings/)
include regularization, refinement, full and reduced accuracy statuses/tolerances;
it is not inherently exempt from independent KKT checks. More rows do not prove
slower execution, nor does a different method prove better precision here.
Installation/Windows wheel compatibility and strict zero/near-black behavior
would need separate qualification. That larger change is not justified before
the narrow refinement candidate is evaluated.

## Proposed N1b Roadmap

1. Preserve N1 source/artifact identities. Add an explicit versioned candidate
   configuration/entry point, not a silent change to the old default. The ONLY
   changed numerical setting is `polish_refine_iter: 3 -> 6`. Keep sigma, delta,
   tolerances, grid, initial primal/dual/rho resets, ADMM iteration and time caps,
   backend wheels, model objective, inequalities and all independent gates fixed.
   Record requested AND complete effective settings plus new implementation hashes.
2. Add tests for configuration isolation, settings capture, the observed rejection
   boundary, and partial reports. Keep existing input/provenance/failure tests.
   No result cache or custom linear-system solver. No exposing runtime options.
3. Once approved, run one matched UNPOLISHED diagnostic control for the first five
   D50 neutral inputs in a fresh worker, with the same reset policy. Log returned
   spectra/duals, objective, independent residuals and effective settings. This is
   a separate cold/reset control, NOT an actual snapshot of the failed run's
   hidden pre-polish state and NOT an alternative answer allowed to satisfy gates.
   Collect its numerical outcomes without choosing settings from them; unresolved
   worker/status/domain errors stop execution. Charge its cost to end-to-end time,
   separately from candidate timing distributions. No private API or source build.
4. Run the unchanged fixed 48-case N1 pilot forward/reverse/forward in fresh workers
   and all 144 additional fresh gain solves, with six corrections for EVERY case,
   not just the bright neutral. Compare first-five candidate/control residuals
   diagnostically; only candidate results can qualify. A failed independent gate
   immediately stops the run. Do not try 9/12 passes or change another setting.
5. Retain the same p95 <=250 ms, each evaluation <=1 second, setup <=1 second,
   incremental worker peak <=256 MiB, 10-second hard task guard and one-hour cap.
   A complete pass permits the separately specified N2 exact-reuse/full color
   study, not app integration. A failure ends this OSQP-refinement revision and
   returns to an explicit model/backend decision, not another tuning loop.

The proposed additional work reuses the existing polishing factors, but any
performance benefit or precision improvement remains UNMEASURED. No candidate CLI
is advertised before implementation. Existing [N1 commands](spectral-qp-pilot-v1-contract.md)
remain evidence-reproduction commands, not authorization for a retry.

## Plain-English Impact

The calculator already runs quickly on the few completed cases, but its final
answer misses our strict precision requirement. The proposal lets it correct its
answer three more times using work it has already prepared. This changes neither
the intended film response nor the app, and it avoids introducing a second solver
before testing a smaller, source-supported change. This original review requested
ONE N1b implementation/qualification revision, subsequently approved and run as
linked above. The review itself changed documentation only; the separate result
records implementation, tests and outcome. No installer or Lightroom output change.
