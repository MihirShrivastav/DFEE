# Mapping And Readout Review 01

2026-11-26. Next-batch source/feasibility review after implementation 03.
Historical proposal, subsequently approved and executed. See
[implementation 04A](implementation-04a.md) and [04B](implementation-04b.md) for
the pinned venv/mapper and actual RAW/readout findings. Numerical controls are
accepted; photographic acceptance and app promotion are held. The environment
inventory below records the review-time state, not today's dependency installation.

## Verified Starting Point

- Independent numerical controls exist for Portra/Status M and E100/Status A, with
  explicit unsupported zero/tails and no camera mapper or photographic readout.
- The existing COL benchmark has fixed known spectra, split, integration/reference
  conventions, error gates and cached checksum-verified observer/illuminant files.
  The rejected constrained matrix stays rejected; identity remains a control.
- The shared research dependency directory contains OCIO only. Global Python has
  NumPy/SciPy but not Colour or opt_einsum. Do not import/install the whole external
  application simply to evaluate a mapping. No new environment is needed.
- Portra has an audited sensitivity fixture; E100 currently has characteristic
  curves only. Its Portra counterpart cannot supply its spectral sensitivity.

## Source Audit And Options

Primary sources rechecked online:

- [Pinned spektrafilm spectral mapping source](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/utils/spectral_upsampling.py)
  implements a chromaticity lookup times an intensity scale. It adapts input XYZ,
  divides by an intensity floor and bounds lookup coordinates. These operations
  must be audited, not inherited as a justified signed-input policy.
- [Pinned configuration](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/config.py)
  uses 380..780 nm at 5 nm, whereas our benchmark integrates 360..830 nm at 1 nm.
  Sampling/support mismatch needs its own error accounting, not changed targets.
- [Pinned scanning stage](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/scanning.py)
  requires material spectral-density machinery before optical conversion. It is
  not a drop-in readout for our effective status records.
- [Jakob/Hanika 2019](https://rgl.epfl.ch/publications/Jakob2019Spectral) is a
  reflectance-upsampling reference, not unique recovery of unknown RAW spectra.
  Do not reopen a per-pixel inverse solver under that citation.

GitHub's pinned tree lists the precomputed spectra array as 5,972,096 bytes and
its alternative coefficient LUT as 4,194,741 bytes. The proposed experiment needs
only the former, not both or a full checkout. File size is not a memory-cost
measurement: conversion to float64 expands the array, so keep processing chunked.
No asset was downloaded during this review.

[Code license](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/LICENSE)
and [profile/data terms](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/SPEKTRAFILM_LICENSE.txt)
must stay distinct. The spectral-table directory has no separate notice in the
pinned tree; profile-specific text does not by itself settle that asset's scope.
Before fetching/reusing it, record applicable notices/provenance and the concrete
research-use decision. Unresolved permission stops asset adoption, not unrelated
material/readout controls. Do not treat process isolation or LUT export as a
license exemption or a decision about shipping compatibility.

| Option | Decision |
| --- | --- |
| New constrained/authored RGB matrix | Do not repeat the failed fit or label an eye-tuned matrix calibration. |
| One pinned chromaticity-table reference | Recommended offline candidate, conditional on asset/dependency review; no automatic native/app adoption. |
| Full external film application and profiles | Reject for this batch: unnecessary dependency/readout assumptions and unreviewed asset reuse. |
| Physical optical readout from our status records | Hold: missing qualified spectral/dye/scanner information. |
| Fixed authored effective-record diagnostic | Recommended control readout; explicitly not a calibrated scanner, print or spectral transmission. |

## Proposed Combined Batch

### 1. Mapping Reference And Domain Verdict

Use an isolated research worker under the active build, not external code linked
into `dfee_core`. Pin source/asset bytes and notices before use. If required,
install only hash-pinned minimal research dependencies into the shared research
directory; no global Python change, GUI package or duplicate environment.

Start with the existing Portra sensitivity fixture and exact COL corpus/splits.
Keep the original 1 nm targets, D50 reference gains, nominal/stress tail assumptions
and D65/A stress cases. Separately quantify the candidate's spectral-grid/support
approximation. Do not reduce the target wavelength range to improve the score.
Keep optional sensitivity corrections and creative gamut compression off.

Predeclare the established gate: >=20% lower held-out D50 median record EV error
than identity, no worse p95, under both tail assumptions. Report each record/family,
maxima, exclusions and illumination stress. No refitting on acceptance examples.
Separate spectral-hypothesis error from compact-table/interpolation error.

Test zero, exposure scaling over -10..+10 EV, HDR intensity, hue-domain boundaries,
negative RGB with usable tristimulus coordinates and nonpositive Y. Signed RGB is
not automatically invalid, and positive Y is not sufficient spectral validity.
Report coordinate bounding, intensity-floor activation and any negative/nonfinite
mapped exposure. The strict new boundary must not silently accept a clipped lookup
as an unchanged valid color. Any proposed domain repair needs separate review.

If this one candidate fails, record reject/hold and why; do not tune the lamp,
introduce another fit, strengthen casts or revive the parked spectral solver.

### 2. Generic Boundary And Diagnostic Readout

Implement typed mapping results with supported/unsupported status, basis,
normalization/illumination identity, source revision and per-stage domain counts.
Return no fabricated exposure for unsupported samples. Extend sample-state
identity with material/process/record-order compatibility where needed before
readout; the current revision string alone must not permit a mismatched readout.

Use one explicit authored record view, independent of stock names. Proposed
control: `v_i = 0.18 * 10^(s * (D_i - D_ref,i))`, where D_ref is this material's
supported H/H_ref=1 sample, and s=+1 for increasing-negative controls, -1 for
decreasing-reversal controls. Require consistent declared direction, typed basis
and record order. The factor/exponent and interpretation of records as positive
color coordinates are authored diagnostic choices, not physical scan optics.

This anchors one reference point without flattening every neutral exposure or
inverting each stock curve back to its input. Keep Film EV upstream and separate
view EV downstream. No per-image/per-hue balancing or fitting to another stock.
Propagate unsupported density instead of replacing it with black or white.
Use explicit color conversion and display encoding once for diagnostic panels;
report negative/out-of-display-range coordinates. No automatic second ACES render.

Test both material fixtures and synthetic controls. Neutral/cast/color metrics
from this view remain labeled authored-readout-conditioned, not intrinsic or
measured photographic appearance. Physical print/scan/transmission stays a later
data-qualification milestone, not a name assigned to this formula.

### 3. Bounded RAW Handoff And Review

With a passing candidate, audit E100's own sensitivity data before mapping E100;
do not borrow Portra's basis. Reuse the existing technical RAW runner and
provenance; evaluate night, reflective car and lighthouse, plus supported CFA skin
if available. Keep sRAW unsupported. Unit film normalization remains an explicitly
authored control; camera metadata does not certify film-plane exposure.

First report domain/material support at -2/0/+2 Film EV without images. Then
produce equally scaled selected diagnostic crops where support permits, with
separate support visualization. Unsupported pixels may be marked in a clearly
labeled diagnostic, never blended with a legacy render and called complete.
If the mapper fails its gate, skip candidate RAW rendering; the generic diagnostic
readout and synthetic controls remain independently useful deliverables.

Inspect skin/foliage/sky/lamps/chrome/shadows; trace failures by stage and preserve
highlight estimate provenance. These are diagnostic model checks, not exact stock
reproduction. New source hypotheses or repairs require review, not hidden defaults.

## Delivery And Boundaries

Two implementation slices after approval: isolated mapping evaluation/decision,
then generic readout/boundary and conditional RAW diagnostics. Native material,
source-transcription, exposure, storage and halation regressions must remain green.
No app/default/preset/installer, grain, bloom or halation integration in this batch.

Use sequential guarded research runs: 64 MiB session, 1 GiB aggregate, 5 GiB reserve.
Keep compact reports, source notices and a few crops; reference RAWs read-only and
reuse the existing build/cache. No full-frame wavelength tensors, duplicate source
collections or large package checkout. Record accept/revise/hold separately for
mapping, numerical readout, diagnostic photographs and eventual app promotion.
