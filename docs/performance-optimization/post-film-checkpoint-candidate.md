# Post-film checkpoint candidate

Status: experimental, disabled by default. `DFEE_RESEARCH_POST_FILM_CHECKPOINT=1`
enables a single in-memory checkpoint for eligible native previews. It is not a
production recommendation yet.

## Approach

Reuse the developed film image and its render plan when only downstream image
brightness, tone, saturation or vibrance changes. Film exposure and stock changes
remain upstream and invalidate the checkpoint. A conservative full request key
retains all other controls. Unsupported modes, missing file identities, explicit
memory budgets and diagnostic or competing experimental modes bypass it. The
image retained by the checkpoint is limited to 16 MiB.

Intermediate pipeline caching is an established approach; see the
[darktable performance and memory documentation](https://docs.darktable.org/usermanual/4.2/en/special-topics/mem-performance/).
The existing DFEE renderer and its cache mechanisms are reused; no new image
solver or image approximation is introduced.

## Initial evidence

Release native session tests compared normal and experimental previews, including
scan balance metadata and exact encoded JPEG bytes. For the Sony ARW, the
combined sequence in `test-outputs/post-film-tone-20261211/timings.csv` produced
warm baseline times of 529-577 ms and checkpoint-hit times of 270-331 ms for
the individual color and tone changes. Film exposure and stock changes missed as
expected. A prior color-only sequence on a Nikon NEF measured 532-573 ms versus
320-330 ms; a synthetic TIFF measured 496-564 ms versus 119-131 ms. Each number
is a single observation per setting, with baseline rendered first, not a
randomized benchmark or end-to-end user-interface latency. Results depend on
hardware, image and settings. These are research outputs, not committed fixtures.

Example invocation, after checking storage status and building
`dfee_session_tests` in the active native build:

```powershell
python tools/research_storage.py run --output test-outputs/post-film-tone-20261211 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_session_tests.exe --post-film-checkpoint test-outputs/post-film-tone-20261211 E:/new_raws/3071874357.arw
```

Use a fresh output directory on each run. The source RAW is read-only.

## Before production

Hardening update: the experimental checkpoint now checks its source and RAW
developer identities before using the decoded preview. A mismatch clears the
decoded caches as well as the checkpoint. A synthetic TIFF replacement test
restored the original modification time and matched a fresh session. Grain,
scan, stock, pipeline-version and explicit-budget transitions were tested on
that TIFF and a Sony ARW; JPEG and scan metadata matched. This safeguard only
operates while a checkpoint exists and does not establish general file-change
handling elsewhere in the application.

Initially, the additional validation repeated developer-profile enumeration. In
the Sony ARW hardening run, warm color and tone baseline observations were
459-505 ms versus 399-480 ms with a checkpoint; some hits were slower. Earlier
performance figures above predate this safety check and must not be treated as
current performance. Both runs are small, sequential samples, not conclusive
benchmarks.

The identity is now reused within a single render, not across user actions.
The same Sony ARW sequence after this change measured 505-556 ms baseline versus
268-352 ms on color and tone checkpoint hits. The expanded TIFF and RAW tests
passed, including TIFF replacement and budget and legacy-pipeline cases. Results
remain sequential single observations, not desktop latency or a general speed
guarantee. Concurrent file writes and end-to-end stale-preview tests remain
outstanding.

The expanded synthetic TIFF test now passes image switches and switch-back,
successive completed slider renders, and an isolated stock-profile edit with a
changed modification time, each compared with uncached or fresh-session output.
It does not simulate overlapping desktop requests, concurrent file writers, or a
profile edit preserving its modification time. The full Release CTest run after
rebuilding all native targets passed 14 of 18 tests; scene-input and scene-linear
qualification tests failed, and both session and spatial-session tests stopped at
the film-exposure halation assertion. The checkpoint was disabled in that suite.
Those failures prevent claiming a clean full regression run.

Windows identities use file ID, size, write time and change time. Microsoft
documents that [file timestamps have filesystem-dependent behavior](https://learn.microsoft.com/en-us/windows/win32/sysinfo/file-times)
and [change time differs from last-write time](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_basic_info).
These metadata checks are not a content hash or an atomic snapshot, particularly
when another process is actively writing. They are a conservative experimental
guard, not proof of correctness for every filesystem or concurrent writer.

- Prove invalidation for source and profile replacement, stock and all upstream
  settings, including same-name file changes and rapid image switching. Current
  filesystem identities are not an atomic content snapshot.
- Compare floating-point output as well as JPEG, check preview/export and legacy
  pipelines, and test a broader set of stocks, images and interactions.
- Measure randomized repeated trials and end-to-end slider latency in the desktop
  app, including cancellation, stale-result handling and memory pressure.
- Account for all retained allocations, not just image pixels, under the existing
  memory budget. Verify behavior when that budget changes.
- Validate cache ownership and threading before enabling the feature by default.

## Handover check (2026-12-11)

Reviewed after the original session ended. The checkpoint stores the image at the end
of the film stages (`34_material_end`); the nine controls its key ignores (exposure,
contrast, highlights, shadows, whites, blacks, midtones, saturation, vibrance) are read
only by `apply_post_film_light_panel` and `apply_post_film_color`, which run after that
point, and only on the filmic_v3/v4 pipelines the checkpoint is limited to. The legacy
pipelines apply the Light panel before the film and are excluded.

The stock, print and paper profile caches now also compare file identity, for every
render and not only with the experiment on; this costs one metadata query per profile
and catches an edit that keeps its modification time.

Release rebuild: `--post-film-checkpoint` on the synthetic TIFF passed; CTest 14 of 18
with the same four failures as before this change (scene-input, scene-linear, session
and spatial-session; the session binary stops at the film-exposure halation assertion,
so the checkpoint test is reachable only through its flag); desktop CTest 8 of 8; the
`performance_post_film_guard` UI script passed with the checkpoint off and on. It stays
disabled by default until the gates above are met.
