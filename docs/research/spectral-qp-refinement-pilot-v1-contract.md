# Spectral QP Refinement Pilot V1

NUM-02 N1b. Approved by the user's "please run" following the
[refinement review](2026-11-24-spectral-qp-refinement-review.md), 2026-11-24.
Offline research only, no endpoint or runtime dependency. This contract inherits
the fixed cases, gates, reporting and failure semantics of the
[N1 contract](spectral-qp-pilot-v1-contract.md), with ONLY the changes below.

## Configuration And Evidence

`spectral_qp_refinement_pilot.py` selects `n1b_six_corrections` explicitly.
The original `spectral_qp_pilot.py` command still selects `n1`: its mathematical
calculation and default three corrections are unchanged. The shared sources gain
named configuration support, so NEW source hashes are reported. Original N1 source
bytes remain recoverable from commit `5afb221`; its report and cases are not edited.

The candidate's only numerical override versus N1 is `polish_refine_iter=6`.
No new package, tolerance, grid, model, initialization, rho policy, regularization,
cache or timeout change. Worker setup responses include complete effective initial
settings (the public Python settings object supplied at setup), not just requested
overrides. Adaptive rho changes during solves are still logged as solver statistics;
the setup snapshot is not presented as an iteration-by-iteration settings trace.

`--prior-n1` is required, identifying the preserved failed N1 directory. The driver
checks its pinned report SHA, cases SHA, original settings/gates and matching
Python/dependency versions, wheel hashes, backend binary and requirements hash.
Original reference input/B2/B3 checks remain mandatory. A separate entry-point SHA
and the modified shared backend/driver hashes identify this qualification revision.

After analytical checks and assumed-light feasibility classification, one fresh
worker solves the same first five D50 neutrals with `polishing=False`. Numerical
outcomes are logged even if their independent KKT gate fails; unresolved solver
statuses, physical-domain or worker failures stop the run. This control has its
own five-solve counter and cost. It NEVER contributes candidate passes and is not
the old run's actual hidden pre-polish state. The first five validated candidate
stationarity residuals are paired with those control results in the report.

Then the candidate performs the same 48 cases in three fresh workers and all 144
fresh gain solves, without caching. Same setup/evaluation/memory/p95 limits and
10-second task / one-hour absolute guards. Each independent candidate failure
stops immediately. No retry, different correction count or backend fallback.
The control cost is separate from candidate timing samples but included in total
elapsed time. Only a complete qualified result permits the previously scoped N2
study; it does not authorize native or app integration.

## CLI

Use the existing isolated venv and retained wheel artifacts; do not install into
the app environment. Output parent must exist and the final directory must not.
No server or app startup is needed.

```powershell
cpp_engine/out/build/num02-venv/Scripts/python.exe -m pytest cpp_engine/tests/test_spectral_qp.py -q
cpp_engine/out/build/num02-venv/Scripts/python.exe cpp_engine/experiments/spectral_qp_refinement_pilot.py cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json cpp_engine/out/build/num02-n1b-new --b2 cpp_engine/out/build/col01b-b2-20261119-worker --reference-b3 cpp_engine/out/build/col01b-b3-20261119-main --wheels cpp_engine/out/build/num02-wheels --prior-n1 cpp_engine/out/build/num02-n1-20261124-main
```

Exclusive `cases.jsonl`, `events.jsonl`, `report.json`, `completion.json` retain
partial evidence. `experiment=num02_n1b`; `configuration=n1b_six_corrections`;
`accuracy_gate_pass=null` means color accuracy NOT evaluated. Exit 0 means numerical
and efficiency qualification completed; exit 1 means execution/qualification failed.
Commands reproduce evidence, not permission to retry after seeing a failure.

Qualification STOPPED after 41 validated candidate cases; see the
[result](2026-11-24-spectral-qp-refinement-result.md). A logging-only follow-up adds
`polish_attempted`: raw `polish_status` can be stale when a reused workspace does
not reach polishing. The saved run predates this field and is NOT rewritten or
rerun; infer that run's skipped polishing from status 7 and the source control flow.
