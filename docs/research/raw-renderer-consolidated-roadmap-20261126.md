# Consolidated RAW Renderer Direction

Date: 2026-11-26. Branch: `scene-analysis-v2`.
User direction: batch meaningful implementation and evaluation together; stop
fragmenting progress into repeated synthetic-only milestones.

Implementation checkpoint: [integrated Bayer findings](float-raw-integrated-20261126.md).
Shared float CFA capture, full-size Bayer RCD, opposed OFF/ON and five actual
photo comparisons are now implemented/reviewed. Do not repeat those prerequisites.
Full cross-sensor acceptance remains held: Markesteijn integration is incomplete,
Fuji's coarse-mask/plateau handling needs a reviewed upstream follow-up, and the
Canon sRAW is not a CFA skin test. Resume camera-to-film records on supported
inputs while tracking those explicit gaps, rather than restarting method surveys.

Subsequent checkpoint: [X-Trans integration and ceiling decision](xtrans-float-integration-20261126.md).
Markesteijn and a separately versioned upstream bounds-only backport are now
implemented and evaluated on the Fuji RAW. The plateau experiment improves its
core but is not qualified as automatic saturation detection. Do not repeat float
transport prerequisites. Proceed to [the camera-to-film boundary review](camera-to-film-boundary-review-20261126.md),
retaining clipping uncertainty and missing genuine CFA skin qualification.

## Method Decision

Select **pinned darktable inpaint-opposed** as the working highlight-repair method
for the integrated offline renderer. This closes the method-search phase. It is
a selected implementation direction, NOT photographic acceptance or an app default.

Reasons grounded in completed experiments:

- Unlike the rejected unmasked LibRaw rebuild, opposed preserved the tested valid
  CFA sites when given the authored true clipping point.
- It operates before demosaicing, where clipped channel information must be
  distinguished from later interpolation/color-conversion artifacts.
- Existing upstream Bayer/X-Trans support gives a practical cross-sensor direction.
  Our current wrapper has NOT yet qualified X-Trans or actual full RAW processing.
- The tested float RCD worker now provides a Bayer transport candidate without the
  integer packing round-trip. Markesteijn is the selected X-Trans direction, not
  another demosaicer search.

Use factual RAW/decoder level evidence, not a universal .987 multiplier. A decoder
processing ceiling is not automatically physical sensor saturation. Keep that
distinction in metadata and tests; do not block all progress waiting for unavailable
camera calibration photographs.

Original observations and reconstruction estimates remain separate. Valid CFA
sites below the supplied clipping level must remain untouched by repair; demosaiced
RGB around repaired sites may change because it is interpolated. Fully clipped
brightness and color remain estimates, not recovered measurements. No orange/red
object promotion, global whitening or exposure matching is part of this decision.

Known opposed risks are retained: global chroma coupling between different lights,
border behavior and dependence on correct clipping evidence. Float RCD also shows
hard colored-edge excursions, particularly at image borders. The integrated photo
evaluation decides whether these are acceptable; choosing a method does not erase
them. Change direction only for a documented failure in that evaluation, not another
open-ended method survey or a sweep fitted to the Fuji lamp.

Reference: [completed opposed screen](inpaint-opposed-screen-20261125.md),
[completed float worker qualification](float-demosaic-worker-20261126.md), and
[upstream method descriptions and limitations](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/).

## What We Were Building

The main task is our own **scene-referred RAW foundation for film emulation**, not
a clone of Lightroom's finished rendering. The technical RAW decoder and camera
characterization already exist. A controlled offline ACES viewing reference also
exists, but is not an accepted photographic default or proof of exposure calibration.

We paused camera-to-film work because clipped camera channels produced false pink/
purple highlights before film or viewing. Handling those unreliable inputs became
a detour through reconstruction and demosaicing. This detour must now produce an
end-to-end result, rather than become the project itself.

Intended order, with WB applied/undone exactly once as required by each stage:

```text
RAW decode + factual black/white levels + channel reliability
    -> CFA highlight repair in its declared WB/exposure context
    -> float demosaicing
    -> technical camera characterization / scene representation
    -> camera-to-film effective exposure records
    -> separate negative or reversal development
    -> output/view transform
```

The last three film stages remain later work. The pinned ACES view is used to
inspect the no-film scene representation, not as film chemistry. Signed scene
coordinates are not automatically nonnegative film-layer exposure. Camera-to-film
conversion must address that explicitly without restarting the rejected matrix or
parked spectral solver. Grain remains parked; halation integration follows the
exposure-first ordering, not a late glow overlay.

## Next Complete Implementation Batch

Deliver one integrated offline RAW comparison, not another synthetic component:

1. Capture technical full-resolution CFA and metadata through the existing decoder,
   without reconstructed data round-tripping through integer output. Retain exact
   CFA registration, level evidence, WB/profile identity, crop and orientation.
2. Complete the selected float routes: RCD for Bayer and Markesteijn for X-Trans.
   Qualify full-photo dimensions and geometry. Audit opposed's partial coarse-mask
   cells; do not silently pad/crop, change indexing, rewrite source mathematics or
   substitute post-demosaic RGB. Surface any required upstream correction explicitly.
3. Connect inpaint-opposed before demosaicing, with reconstruction OFF/ON sharing
   identical transport, WB, DCP characterization and viewing. Preserve the existing
   renderer only as a labeled diagnostic, not physical truth.
4. Process a fixed small corpus sequentially: Fuji night lamp, Nikon/Sony/Panasonic
   clipped-highlight RAWs, and appropriate skin/daylight/reflective controls. Canon
   sRAW is not a CFA fixture: retain its technical control/bypass and report repair
   as unsupported rather than pretending it qualifies Bayer/X-Trans behavior.
5. Inspect actual overviews and native crops in the same batch. Record valid-color
   damage, boundary fringes, unrelated colored-light coupling, clipped cores and
   retained detail. Use fixed scene/view exposure, never a brightness fit to hide
   errors. Deliver a single accept/revise/hold decision for this input path.

No application/default/preset/installer promotion is implied. The GPL research
boundary remains unchanged; shipping reuse needs its own licensing decision.
An unsupported sensor or a confirmed geometry defect is a specific open issue,
not permission to mark the complete RAW path accepted.

## Then Resume The Main Renderer

With the integrated input decision documented, move to **camera-to-film effective
records and negative/reversal readouts**. Reuse the established scene-analysis and
film-density work, rather than restarting it. Keep estimated highlight values
explicitly distinguishable from measured samples when spatial effects use them.

Do not make every film task wait for perfect reconstruction of information absent
from the RAW. The interface must carry uncertainty and unsupported cases so film
work can use reliable samples and declared limits. If the fixed corpus exposes a
hard blocker, document and isolate it; resume work on supported inputs rather than
repeatedly tuning one lamp or inventing brightness/spectra/detail.

## Efficient Execution

- No rerun of completed experiments unless changed code invalidates their evidence.
- Run focused tests during edits; run the full relevant regression set at the
  integrated checkpoint, not after every unrelated helper change.
- Reuse source/dependency caches and the active build. Share decoded/prepared input
  within a case where safe; no duplicated RAW collections or giant disk map caches.
- Batch fixed-corpus comparisons and issue one consolidated report. Report progress
  during execution, but do not require a separate user approval for each test.
- Keep compact evidence under the standing 1 GiB aggregate/5 GiB reserve rules;
  use guarded producers and explicit per-session limits. Timing on the occupied
  laptop is not an acceptance blocker or a reason to discard a sound method.
- Do not broaden the method search unless a concrete integrated failure warrants it.

This document records the consolidated choice and implementation roadmap. No new
render, benchmark, renderer change or claim of repaired photographs was made while
writing it. Existing startup commands remain in the component reports; the next
batch must deliver one command for its complete evaluation.
