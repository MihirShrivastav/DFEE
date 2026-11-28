# K64 Acutance: Audit And Proposed Experiment

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Implementation follow-up: [32](implementation-32.md) records the subsequently
approved comparison, actual findings and remaining source-scale promotion gate.
The status below describes this original proposal, not the later implementation.

Status: **research/proposal for review, not implementation approval or a new
rendering result**. No renderer, profile, saved edit, dependency or default was
changed. Keep K64 v2 as the fixed local look; the balanced alternative from
[31](implementation-31.md) is not silently promoted.

## Goal And Meaning

Give resolved hair, cloth, paint and foliage convincing fine-detail definition
without broad clarity halos, exaggerated pores or amplified source noise.
This is authored appearance/readout shaping, not reconstruction of missing detail,
automatic focus recovery or calibrated emulsion MTF.

[Kodak E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf) describes K64 as
extremely sharp and fine-grained and includes modulation-transfer information.
That motivates a detail-response study; it does not specify a digital sharpening
amount. Camera lens, demosaic, film exposure, development, scanning and viewing
are different contributors. Do not invert the published film MTF and call the
result the appropriate correction for every digital camera.

## Current Code Findings

- `cpp_engine/src/renderer.cpp::FilmRenderer::apply_acutance_shaping` is a legacy
  display-bounded path. It always multiplies a middle detail band by 1.05, clamps
  Oklab lightness to [0,1], and optionally uses a contrast-adaptive 3x3 sharpener.
  Zero sharpness is not an identity setting for the whole stage. Reusing it on
  signed/HDR ProPhoto would violate the new input contract.
- Its Gaussian kernels are tuned to a roughly 1024-pixel preview, with explicit
  proxy scaling. That is not qualification of full-frame physical scale, tile
  borders or new preview/export parity. A small-kernel collapse can remove a band.
- `cpp_engine/src/film_character.cpp::render_character` currently AREA-reduces
  the requested source region, then computes local features/tone/color. A crop
  requested at native scale is a different sampling experiment from a reduced
  overview. Its core grid limit is 2048; the RAW tool's character overview request
  limit is 1024. Do not raise these or render a new full-frame float collection
  just to test a filter.
- The new optical `scene_spatial` stage operates before local character and
  before AREA/ROI selection. It does not implement acutance, and optical return
  transport is not a sharpening algorithm.
- Spatial analysis exposes noise/texture/edge estimates, but its noise confidence
  is explicitly heuristic. A global reduced-grid estimate is not a qualified
  per-pixel noise variance map, lens PSF or semantic focus/skin detector.
- Both installed native OpenCV modules and Python OpenCV 4.13.0 lack `ximgproc`;
  Python reports `hasattr(cv2, 'ximgproc') == False`. The native CMake target links
  core/imgproc/imgcodecs. Guided filtering is not currently a drop-in symbol.

## Established Options And Reuse Decision

| Option | Benefits | Limits / decision |
| --- | --- | --- |
| Gaussian unsharp masking using existing OpenCV imgproc | Small dependency/cost footprint; easy step/impulse analysis and fixed-support tiling | Enhances noise and can create halos. Use as an explicit comparator, not presumed film behavior. |
| OpenCV ximgproc guided-filter base/detail enhancement | Existing CPU library implementation; edge-aware smoothing and efficient local operations | Noise remains in the detail residual; edge awareness is not a guarantee of artifact-free sharpening. Recommended candidate to evaluate, not an accepted result. |
| Edge-aware multiscale wavelets | Separate fine/coarse contrast and noise handling | More controls, calibration and integration work. Defer until a simpler comparison demonstrates a concrete unmet requirement. Do not copy darktable's implementation into the shipping engine. |
| AMD CAS | Established contrast-adaptive sharpening reference; related to the legacy path | Output-restoration emphasis and fixed pixel neighborhood do not establish stock-specific detail or noise behavior. Defer GPU/CPU port and upstream source/license pinning rather than add another implementation now. |

Primary references:

- [Guided Image Filtering, authors' project](https://people.csail.mit.edu/kaiming/eccv10/index.html):
  established local-linear edge-preserving filter with a linear-time algorithm.
  Use the library, not a newly authored solver or copied research code.
- [OpenCV 4.13 filter API](https://docs.opencv.org/4.13.0/da/d17/group__ximgproc__filters.html):
  `guidedFilter` / `createGuidedFilter`, explicit radius, regularization and scale.
  Start at scale=1; fast subsampling must be a separately measured approximation.
- [darktable contrast equalizer](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/contrast-equalizer/):
  multiscale edge-aware processing illustrates both halo reduction and possible
  gradient reversals. Reference behavior only, no code reuse.
- [AMD CAS upstream](https://github.com/GPUOpen-Effects/FidelityFX-CAS) and
  [AMD overview](https://gpuopen.com/fidelityfx-cas/): comparator/reuse research,
  not a new dependency or claim that existing legacy code is a verified port.

## Proposed Boundary And Controls

First qualify an **offline readout-detail adapter**, after the sole pinned ACES
view and before added grain. Do not feed signed scene coordinates to a
display-bounded filter or apply sRGB encoding twice. Reuse the explicit display
normalization/transfer conventions from [21](implementation-21.md). The original
signed/HDR scene remains immutable; malformed controls fail visibly.

Compare identity, mild Gaussian-USM and mild guided-base/detail enhancement.
Both active methods should use the same declared luminance domain, gain and
noise-restraint/composition policy, so differences are not confounded by a
different tone curve or unrelated denoising. Candidate controls are radius,
detail gain, regularization and a documented residual threshold; none is measured
K64 chemistry or calibrated sensor noise. No large-radius clarity, deconvolution,
semantic masks or automatic stock retuning in this milestone.

Detailed composition/domain choices and safe bounds must be frozen before the
first photographic coefficient trial. Inspect material and readout statistics;
do not silently RGB-clip sharpened colors into gamut. A scalar luminance change
recomposed as a bounded linear-RGB gain is an option to test for chromaticity
preservation; it is not permission for an undocumented new color mapping.

Off must return the original encoded input exactly, without a transfer-function
round trip. Constant fields should remain unchanged within declared float
tolerance when active. Sharpening can generate signed detail residuals; it is
not the nonnegative optical scattering transport used for halation/bloom.

## Dependency Plan

Do not install contrib alongside the existing cv2 distribution. The
[OpenCV wheel instructions](https://pypi.org/project/opencv-contrib-python-headless/)
state that package variants share one namespace and only one should be installed
per environment. This is a concrete reason for one isolated acutance research
venv under the active build, not an excuse to skip the method or clone environments
for each benchmark.

At implementation preflight, select and pin a Windows CPython 3.13-compatible
`opencv-contrib-python-headless` wheel and required packages, verify wheel hashes,
record exact distribution/module versions, and test guidedFilter availability.
Do not alter global Python, the working film-reference environment, native vcpkg
configuration or shipping dependency closure. Reuse this one environment across
all acutance runs. Do not copy RAW fixtures or download the entire source tree.

[OpenCV's license page](https://opencv.org/license/) identifies Apache-2.0 for
current core releases. Inspect the pinned contrib component and bundled notices
before native reuse; do not assume every bundled third-party component has the
same license. Dependency disk usage and incremental RAM/time must be recorded,
not hidden merely because the active build is outside generated-artifact totals.

## Implementation Sequence And Gates

1. **Dependency/adapter contract:** pin the library; add an offline adapter,
   strict controls/provenance and exact-off tests. No app changes. Freeze v2 tone,
   palette and placement. Record the working domain and noise-restraint assumptions.
2. **Synthetic comparison:** constants, weak/strong steps, impulses, slanted edges,
   ramps, sinusoidal detail, known noise and deliberately blurred structures.
   Measure overshoot/undershoot, gradient reversal, halo width, noise amplification,
   chromaticity and spatial-frequency response. A slanted-edge response of this
   digital chain is not measured K64 MTF. Reject unstable controls before RAWs.
3. **Small photographic trial:** studio and sunlit portraits (hair/skin and fabric),
   van/foliage, and night sky/lamps. Use explicit native 384-pixel regions plus
   768/1024 overviews. Inspect pores, hair, cloth, leaves, bokeh, noisy sky and
   high-contrast edges. An automatic crop that misses the intended material is
   not qualifying evidence. Reuse native region reads; do not export full RAWs.
4. **Source-scale reference before integration:** if a method wins, construct an
   overlap-tiled reference with explicit full-frame origin, neighborhood support
   and halo handling. Fix scale in source/frame coordinates, not pixels of each
   independently resized preview. Native ROI rendering can supply pointwise
   tone/color/view tiles without a duplicate decoder or giant persistent buffer.
   Validate full-image versus halo-tile interiors on manageable authored images.
5. **Sampling/parity and decision:** compare source-first bypass, source-first
   filtered reduction and output-scale filtering at 768/1024 and native crops.
   Nonlinear viewing and detail processing do not commute with downsampling.
   Use explicit linear-display reduction for the source-viewed reference; report
   its difference from the existing AREA-scene-then-character baseline separately
   from the filter effect. No claim of parity from scaled radii alone. Then
   accept/revise/hold for offline assembly; native/app migration is a later gate.

The first photo comparison is deliberately an output-domain experiment. It must
not be presented as a source-scale film effect or preview/export-parity result.
If there is no useful gain over the off/control arm, document that and stop;
do not add stronger clarity, invent focus recovery or automatically escalate to
a custom solver. Edge-aware methods can still enhance defocused boundaries;
focus selectivity is a test requirement, not an existing guaranteed capability.

## Storage And Delivery

Current scan: 1010.63 MiB / 1024 MiB generated, D: free 18.35 GiB. This audit
creates no image artifacts. Before producers, review lossless archival or owned
regenerable evidence to reserve a deliberate 32 MiB session within the existing
1 GiB aggregate/5 GiB reserve; never spill to C:. Use the guarded runner and
sequential cases, retain compact JSON/selected comparisons, and hash/prune float
proxies after validation. Do not delete user photos/references or active builds.

Proposed delivery slices are adapter/synthetic tests, then photographic findings
and the source-scale integration decision, committed separately on this branch.
No acutance CLI exists yet: do not publish invented startup commands. Existing
baseline/reference commands in [31](implementation-31.md) remain applicable;
record real install/run commands when the approved tools are implemented.
