# Clarabel Spectral Pilot V1

NUM-02 N1c. Approved in the user turn following the
[final decision review](2026-11-24-spectral-recovery-final-decision.md), 2026-11-24.
Offline experiment only, no endpoint, app dependency or installer change.
Qualification [stopped at the second analytical case](2026-11-24-spectral-recovery-parked.md).
Recovery is parked. Reproduction commands below do not authorize another attempt.

## Fixed Calculation And Gates

`clarabel_spectral_qp.py` implements the reviewed P=2*D.T*D, q=0,
A=[C;-I;I], b=[xyz;0;1] and zero/nonnegative cones. Float64, Clarabel 0.11.1,
QDLDL, max_threads=1, max_iter=200, internal time_limit=10 seconds. Six requested
full-accuracy tolerances are 1e-12. Presolve and chordal decomposition are disabled
to permit fixed-pattern b updates. All remaining defaults stay pinned, with full
effective settings captured using the public get_settings API. Three workspaces,
no result cache, no source-spectrum initialization, no clipping or objective change.
Clarabel's default-start on each solve differs explicitly from OSQP's fixed 0.5.

Separate lower and upper cone multipliers are validated without cancellation:
stationarity, each bound complementarity product and dual negativity <=1e-10.
Finite/well-shaped spectra, duals and slacks are required. The inherited XYZ,
reflectance bounds, film-record positivity, exact-zero, both-tail B2 interval,
objective, repeat/order and gain checks remain unchanged. Only status Solved is
accepted; AlmostSolved and every failure/limit status stop qualification.

The shared fixed pilot performs all analytical checks, six assumed-light bounded
LP classifications, 48 cases forward/reverse/forward, and 144 additional fresh
gain solves. Raw results are flushed before validation. A failed preliminary
analytical/feasibility check also stops the run; it is not permission to skip it
and continue to the full grid. No unpolished control or alternate backend retry.

Same p95 <=250 ms, every evaluation <=1 second, setup <=1 second/workspace,
incremental worker peak <=256 MiB over the fresh imported worker. The parent
10-second task guard and absolute one-hour run cap remain. CPU, native working
set high-water, full settings, per-solve residuals/iterations, setup, imports,
startup, validation and I/O/end-to-end cost are recorded. Clarabel and the retained
OSQP helpers are both imported in this research harness; their cost is not removed
from the baseline or end-to-end timer. Child thread settings precede spawn.
Worker ready.import_seconds describes base pilot imports; entrypoint_import_seconds
captures the N1c entry point's imports and startup_seconds includes full spawn.

## CLI And Artifacts

`clarabel_spectral_pilot.py FIXTURE CACHE BASELINE NEW_OUTPUT --b2 VALID_B2`
`--reference-b3 OLD_B3 --prior-n1b STOPPED_N1B --wheels LOCKED_WHEEL_DIRECTORY`

The output parent must exist; final directory is exclusively created. No automatic
network downloads. The separate lock includes the existing test harness packages
and three new dependencies, with exact versions, Windows/Python wheel hashes,
binary SHA and CPU/Python identity. Existing research environments are untouched.

The pinned N1b report/cases and original wheel identities must match. Existing
baseline/CIE/fixture/corpus/source checks and all 3312 B2 witnesses are revalidated.
Six saved B3 spectra/objectives are rechecked. The 48-case input digest must equal
N1b's. New adapter, entry point, shared pilot and helper hashes identify the run.

`cases.jsonl` retains raw spectra, separate cone duals/slacks, solver status and
timings before each check. Nonfinite raw elements serialize as null and cannot
qualify. `events.jsonl` records start/failure/pass/complete to disk/stderr.
`report.json` retains partial counters, provenance, gates, full settings and
decision; `completion.json` hashes it and records final-report-inclusive time/I/O.
Backend import/setup, process death, timeout, status or validation failures exit
and clean up the worker. Tests cover deterministic failure reporting and no overwrite.

Exit 0 / qualified permits only the existing N2 full-study gate; never automatic
native/app integration. Exit 1 / failed means park recovery and no N2/runtime.
`accuracy_gate_pass=null` means no film-color accuracy verdict. One candidate run;
no settings search, gate relaxation, dependency fallback or source patching.

## Run From Repository Root

Windows x64 / CPython 3.13. No app or service startup is needed.

```powershell
python -m venv cpp_engine/out/build/num02-n1c-venv
cpp_engine/out/build/num02-n1c-venv/Scripts/python.exe -m pip download --only-binary=:all: --require-hashes -r cpp_engine/experiments/requirements-clarabel-qp-win-py313.txt --dest cpp_engine/out/build/num02-n1c-wheels
cpp_engine/out/build/num02-n1c-venv/Scripts/python.exe -m pip install --no-index --find-links cpp_engine/out/build/num02-n1c-wheels --require-hashes -r cpp_engine/experiments/requirements-clarabel-qp-win-py313.txt
cpp_engine/out/build/num02-n1c-venv/Scripts/python.exe -m pytest cpp_engine/tests/test_clarabel_spectral_qp.py cpp_engine/tests/test_spectral_qp.py -q
cpp_engine/out/build/num02-n1c-venv/Scripts/python.exe cpp_engine/experiments/clarabel_spectral_pilot.py cpp_engine/tests/fixtures/portra_400_sensitivity_v0.json cpp_engine/out/build/cie-spectral-cache cpp_engine/out/build/col01a-benchmark.json cpp_engine/out/build/num02-n1c-new --b2 cpp_engine/out/build/col01b-b2-20261119-worker --reference-b3 cpp_engine/out/build/col01b-b3-20261119-main --prior-n1b cpp_engine/out/build/num02-n1b-20261124-main --wheels cpp_engine/out/build/num02-n1c-wheels
```

Existing output/evidence is never replaced. These commands reproduce a declared
experiment, not instructions to keep retrying after failure. Missing original
evidence is a prerequisite error, not permission to replace pins or skip checks.
