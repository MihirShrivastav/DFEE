# Character Consumer Review 01

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Status: approved by the user and implemented in [11](implementation-11.md).
This document preserves the reviewed design; see 11 for actual results/limits.

## Decision Requested

Build a native scene-referred authored character branch using the implemented
analysis API. Keep the optical negative/paper path as a separate comparator, not
a mandatory foundation or a result to cosmetically correct. Start with independent
exposure-dependent color controls and an explicitly authored test recipe; author
Portra 800 only after stage diagnostics and photographic review.

This is conventional image color processing, not a proposed chemistry solver.
No algorithm or rendering changes are implemented by this review document.

## Source Audit And Integration Traps

- `SceneAnalysis` is a native immutable-instance-bound object. The offline Python
  `SceneFilmPipeline` accepts flat RGB arrays and no native analysis object.
  Its JSON report cannot reconstitute native ownership or registered local maps.
  Passing that report as a nominal argument would not prove feature consumption.
- The native single-sample function already supplies signed Y, optional EV,
  Oklch, relative chroma, hue reliability and fixed-EV zone weights.
- `color_spaces.cpp::oklab_to_rgb` clamps RGB to [0,1]. It cannot serve as the
  inverse for a new signed/HDR scene-referred color branch. Preserve its legacy
  semantics and add a separately named, tested unclipped conversion pair.
- Legacy `apply_color_compression` has a reusable rational chroma shoulder, but
  also a hard-coded red/orange and blue/cyan lean. Reuse the established shoulder
  concept, not that palette assumption or the whole shipping renderer.
- Legacy hue-selective adjustment uses smooth circular hue-family weighting.
  Reuse the concept under the new profile contract; do not copy old stock gains,
  saturation units, clipping helpers or render-plan defaults.

## Established Approaches And Choice

Sources checked on 2026-11-27:

- [darktable color equalizer](https://docs.darktable.org/usermanual/development/en/module-reference/processing-modules/color-equalizer/):
  hue-selective hue/chroma/brightness processing, weighting near low saturation
  and noise-versus-edge tradeoffs. This supports the control approach, not an
  assertion that our Oklab implementation is darktable's algorithm. Its guided
  filtering is not added by default; inspect noise before choosing spatial work.
- [OCIO 2.6 grading transforms](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html):
  maintained primary and monotonic curve transforms support authored looks;
  scene-linear grading curves use stop coordinates relative to 0.18. These are
  useful reference comparators, but do not directly consume our native local
  feature bundle. Do not add a shipping OCIO dependency for this milestone.

| Approach | Advantage | Cost / limitation | Decision |
| --- | --- | --- | --- |
| Native scene-referred character + existing view | Direct native feature use; no incomplete paper-data dependency | Requires unclipped inverse conversion and explicit look/view separation | Recommended first branch |
| Correction after optical paper readout | Retains current experimental appearance | May compensate for readout defects; Python/native handoff needs extra plumbing | Comparator, not first production foundation |
| OCIO grading only | Existing maintained controls and CPU processor | Not a stock model or direct native feature consumer; new native dependency if shipped | Offline control reference |
| One 3D LUT | Fast, useful later | Poor initial parameter traceability; does not encode external adaptive context | Defer until evaluated controls can be baked |

No copied third-party implementation, custom solver or new dependency environment
is selected. Research reuse is of established operations and existing local code.

## Proposed Processing Contract

```text
immutable technical SceneInput + validated SceneAnalysis
    -> declared relative film/exposure placement, once
    -> native local feature consumer on the actual render grid
    -> authored scene-referred character RGB, still signed/HDR
    -> existing pinned viewing reference, once
    -> encoded preview

original input -> unchanged optical negative/paper comparator
```

Native entrypoint proposal: process the bound input, analysis, versioned character
profile and declared render-grid/exposure options. Return a new float image plus
a report of attached/consumed capabilities, changed/unsupported samples and stage
statistics. Do not mutate input or silently route through legacy developed RAW.

Full-frame, proxy and crop grids must be explicit. For proxy previews, reuse the
technical producer's AREA-reduced RGB and compute local features on those actual
samples, not downsample hue/EV maps or broadcast a histogram. Validate the parent
SceneInput/analysis binding first. Reuse existing C++ sample primitives; do not
reimplement native feature math independently in Python. Stream/tile the consumer;
do not allocate full-resolution maps for every feature.

Source analysis remains bound to the technically processed input. Exposure for
the look is source EV plus explicit film EV, with gain applied exactly once to
the look branch. Output/view EV changes viewing only. A branch-specific film-EV
coordinate is not a measured film-record exposure or a camera calibration.

### First Controls

Use independently switchable modules, evaluated from frozen input coordinates:

1. **Chroma gain:** continuous shadow/mid/highlight weighting plus hue-selective
   controls. Defaults are unity; hue-selective action fades with coordinate hue
   reliability. Keep global chroma gain distinct from hue-targeting reliability.
2. **Hue displacement:** small authored circular hue offsets, blended continuously
   over hue/exposure. No inferred skin identity or mandatory teal/orange palette.
3. **Color compression:** reuse a monotonic rational shoulder on declared relative
   chroma: above threshold t, r' = t + (r-t)/(1+k(r-t)); below t, identity.
   k=0 is identity; k>=0 and finite t prevent reversal. These are authored controls,
   not measured chemistry. This compresses radial chroma, not all possible
   neighboring-color differences and not the display gamut.
4. **Neutral-axis cast:** separately controlled opponent-axis offsets proportional
   to positive lightness, blended by exposure. Do not gate these away merely
   because the original sample is neutral. Exact black stays black.

Candidate safety envelope for review: hue displacement within +/-30 degrees,
chroma gain 0..2, compression k 0..4 with t 0.02..0.8 in the declared C/L units,
opponent-axis cast magnitude at most 0.05 times positive Oklab lightness. These
are conservative authored test limits, not Portra settings or physical bounds.

Identity/disabled profiles return original pixels exactly without a color-space
round trip. Preserve signed and above-one output until the declared view. Do not
claim constant physical luminance from holding Oklab lightness constant; report
both Y and chroma changes. Nonpositive-Y or unsupported color coordinates retain
input and receive explicit bypass counts, rather than an invented log floor.
An exact inverse of the chosen forward matrix chain is needed for active controls;
qualify signed/HDR round trips independently of disabled-profile identity.

Tone shaping stays identity in the first color-consumer control run so that hue/
chroma changes can be isolated. Tone and readout diagnosis is part of the same
evaluation batch, before Portra authoring; do not call the color-only recipe a
complete film emulation or stack a second display transform onto paper output.

### Explicit Feature Use

Local exposure controls response strength; hue/chroma select palette behavior;
hue reliability stabilizes hue-selective processing near neutral/dark coordinates.
Global occupancy/tonal statistics support coverage and diagnostics initially, not
silent retuning. Spatial estimates are attached but not consumed by local color.
Capture reliability is summary-only: no false clipped-pixel protection claim.
The report must name what was used, not just say that analysis was attached.

## Batched Implementation And Review

1. Add unclipped conversions and native consumer/profile validation/tests. Use
   identity and authored single-control recipes, not stock defaults.
2. Extend the existing offline native adapter additively to emit selected bounded
   candidate proxies/crops and consumed-feature reports. Do not rehydrate native
   bundles in Python or rebuild another RAW decoder.
3. In one sequential batch, compare original, color-only and component-disabled
   variants on daylight/night/portrait/chrome. Use the same declared view/exposure;
   retain the original optical comparator and trace color losses by stage.
4. Review skin, foliage, sky, bright lamps, neutral chrome, shadows and source
   noise. Then establish Portra 800's researched own-profile parameters and tone
   treatment; do not label a stress recipe as Portra.

Gates: exact disabled bypass, active round-trip error bounds, no [0,1] clipping,
finite bounded controls, hue-wrap/near-neutral continuity, black preservation,
monotonic compression, exposure ownership, wrong binding/grid rejection,
fixed-mode locality, identical native/preview control interpretation and no
new color banding, colored rims or noise amplification hidden by smoothing.

Retain compact reports and selected comparisons under a 64 MiB guarded session,
the 1 GiB aggregate budget and 5 GiB reserve. Reuse active build/shared dependency
environment. No app promotion, preset migration, grain, bloom or halation changes.

Next decision: approve this native scene-referred character branch and bounded
test-control envelope. If approved, implement the whole control/adapter/review
batch before asking for stock-tuning decisions.
