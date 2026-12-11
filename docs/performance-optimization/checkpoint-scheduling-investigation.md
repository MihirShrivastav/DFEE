# Checkpoint and Scheduling Investigation

## Baseline

On 2026-12-10, the existing offscreen desktop workload was repeated on the
Ryzen 5 7535HS with `E:/new_raws/3071874357.arw` and a 683 x 1024 preview.
The two Portra 160 scan-punch changes took 596 and 556 ms in the worker;
their native totals were 580.3 and 539.9 ms. Scene-balance estimation took
85.8 and 82.0 ms, authored stock character 100.7 and 82.5 ms, and JPEG
encoding 58.3 and 60.3 ms respectively. These are stage measurements, not
independent end-to-end savings. Two samples do not establish a distribution,
and worker completion is not screen presentation.

Reproduce with a fresh output directory:

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/NEW-BASELINE --limit-mib 30 -- powershell -NoProfile -File tools/desktop-preview-baseline.ps1 -Output test-outputs/NEW-BASELINE -InputPhoto E:/new_raws/3071874357.arw
python tools/research_storage.py status
```

The run and its log are in `test-outputs/expressive-checkpoint-baseline-20261210/`.
It used the active desktop build, not a candidate checkpoint or scheduler.

## Dependency Findings

- `run_film_pipeline` solves a plan using film, scan, print and image-analysis
  inputs before the film stages. Scan auto changes film-response recentering,
  which also affects halation sources, so it cannot be treated as an entirely
  downstream operation.
- Scan scene balance is measured before stock response. The scan baseline is
  measured after film color, acutance and halation, before display grain; grain
  may instead be generated on the negative inside the tone stage. A checkpoint
  must preserve the correct image and associated measured state for each mode.
- Changes to source identity and development, profile content, analysis,
  upstream controls, resolution, grain identity and render options can change
  the checkpoint. A key that merely omits all scan controls is not established
  as correct. Explicit invalidation and memory accounting are required.
- The worker publishes an image, auto-balance and scopes via separate paths.
  The controller coalesces pending work but can receive a completed obsolete
  result. Any supersession design must associate all of those outputs, errors,
  opens and busy transitions with the right request without starving the final
  render or interfering with export.

## References and Decision

[darktable's pixelpipe architecture](https://github.com/darktable-org/darktable/blob/master/dev-doc/pixelpipe_architecture.md)
uses pipeline-state hashes and downstream invalidation, including explicit
handling of external dependencies. The design is useful guidance, not a
drop-in implementation for this engine's coupled solver and effects.
[Qt's QThread documentation](https://doc.qt.io/qt-6/qthread.html#requestInterruption)
describes cooperative interruption; it does not terminate a running operation.
Use revision-aware cooperative checks rather than forced thread termination.

No candidate speedup or safe checkpoint key has been established by this run.
Next, add revision-linked input-to-presentation instrumentation and construct a
dependency-complete, budgeted experimental checkpoint; test each independently
against a no-change control before enabling either by default.

## Revision Instrumentation

With `DFEE_PREVIEW_TIMINGS` set, the desktop now logs a revision and monotonic
timestamp at request, dispatch, worker render start and the GUI ready callback.
This is diagnostic only: it neither cancels work nor suppresses stale output.
Render start for an open follows selection, decode and before-preview generation.
The ready callback is not a screen-presentation measurement; the image provider
is updated earlier on the worker. Revisions identify preview requests, not every
individual physical input event.

The existing five-open switch script completed without UI-script failures in
`test-outputs/revision-instrumentation-20261210/`; its log showed matching IDs
at all four checkpoints for each open. The spaced workload does not test rapid
supersession, stale-result rejection or frame presentation. The eight desktop
CTest targets passed with Qt and vcpkg runtime directories on `PATH`.

## Rapid-Request Baseline

The guarded run `test-outputs/rapid-edits-baseline-20261210/` uses
`desktop/tests/ui/performance_rapid_edits.script`: six scan-punch changes at
the UI harness's approximately 150 ms command cadence, followed by two fast
photo opens. It completed with no UI-script failures.

During the edit burst, revision 4 reached the ready callback after revisions
5, 6 and 7 were requested; revision 9 reached it after revision 10. The final
edit was rendered as revision 11 and reached ready about 1,051 ms after the
last user control request. Internal scheduling can increment the revision too,
so revision 11 is the settled render for that last edit, not another user input.
During rapid opens, revision 12 reached ready after 13 was requested, before 13
was dispatched. This establishes obsolete callback delivery, not actual display
of an obsolete image, and provides no p95 or screen-presentation timing.

The existing worker updates the image provider before posting the ready callback;
rejecting that callback alone would not reliably prevent stale images or scope
updates. A supersession experiment must make publication itself revision-aware
and test opens, errors, histogram, auto-balance, before image and busy state.

## Guarded Publication Experiment

`DFEE_RESEARCH_GUARDED_PREVIEW=1` enables an experimental GUI-thread revision
check that groups processed-image, auto-balance, histogram and ready publication.
Stale groups are discarded before changing the image provider. Default behavior
is unchanged. This does not cancel rendering and does not guard before-preview,
image metadata or error callbacks; it is not a production-ready scheduler.

The guarded run `test-outputs/rapid-edits-guarded-20261210/` used the same
script and inputs as the baseline. Revisions 4, 9 and 12 were discarded, and
the final edit and final photo reached ready. All seven generated preview JPEG
hashes matched their corresponding baseline outputs, including the final render.
The final edit reached ready about 998 ms after its control request compared
with 1,051 ms in the earlier run. These are single, non-interleaved runs, not a
demonstrated speedup, and neither ready callback measures actual presentation.
Both UI scripts completed without reported failures and all eight desktop CTest
targets passed. The script does not assert image-provider contents, scopes,
auto-balance, before-image behavior, error paths, export or starvation; these
need explicit tests before considering default enablement.

## Open-Boundary Supersession Probe

The opt-in `DFEE_RESEARCH_SKIP_OBSOLETE_OPEN=1` checks a thread-safe request
revision after source decode and before-preview setup, then skips the processed
render if a newer request exists. It leaves the established busy/dirty path to
dispatch the pending work. It does not interrupt decode, an in-progress film
pipeline, before-preview publication, metadata or errors. It is experimental
and independent of guarded publication.

The `performance_guarded_switch.script` workload passed with guarded publication
alone and with both flags enabled. It checks current filename, `hasImage` and
`hasBefore` after a missing-file open and rapid A/B switches. In the latter run
the obsolete A processed render was skipped and B's final preview JPEG hash
matched the guarded-only run. The skipped neutral render took about 85 ms in
the guarded-only trial; the two runs are not controlled performance samples.
The missing-file failure completed before the next open, so this does not test
an obsolete error callback. A boolean `hasBefore` assertion does not validate
before-preview pixels. No full cancellation, p95, presentation, memory or export
claim follows from this probe. All eight desktop CTest targets passed.
