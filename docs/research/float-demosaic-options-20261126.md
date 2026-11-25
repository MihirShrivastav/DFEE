# FLOAT-01: Floating-Point Demosaicing Review

Date: 2026-11-26. Status: research complete; implementation proposal for review.
Supersedes no existing rendering default. Follow-up to the
[integer bridge qualification](mosaic-bridge-qualification-20261126.md).

## Recommendation

Qualify the **existing pinned darktable CPU RCD** implementation for Bayer first,
then **its Markesteijn implementation** for X-Trans. Keep both in an isolated GPL
research executable. Continue using our technical decoder, camera characterization
and pinned ACES viewing reference. Do not import darktable's entire RAW renderer.

This is a source-informed candidate recommendation, NOT a working implementation,
benchmark result or claim of accurate highlight reconstruction. No code, defaults,
dependencies or visual references changed during this review.

## Alternatives And Tradeoffs

| Route | Evidence | Decision |
| --- | --- | --- |
| Existing LibRaw integer demosaic | Working shared decoder, but explicit packing scales changed real-image detail in the previous experiment | Keep as comparison; do not retune the scale |
| OpenCV 4.12 demosaicing | Public implementation asserts 8-bit or 16-bit unsigned input | Not a float solution; do not write a custom float port |
| librtprocess | Convenient float API with Bayer and X-Trans routines; available MSVC import/export declarations | Plausible library, but float API alone is insufficient; not the first route |
| Pinned darktable CPU kernels | Existing research source/license boundary; RCD input helper does not impose an upper-one cap; dedicated float X-Trans path | Best candidate to qualify, not automatically promote |

The librtprocess README describes nominal input units 0-65535. Its RCD source
actually applies `LIM01(rawData / 65536)` at tile input. `LIM01` clamps to [0,1].
Feeding reconstructed headroom directly in those nominal units would therefore
discard it. Choosing a smaller global scale would require a new scale-sensitivity
qualification, not solve that issue by virtue of using floats. Its Markesteijn
code also retains a finite Lab lookup, so its float signature is not proof of
unbounded behavior. This is not a rejection of every algorithm in that library.

The librtprocess GitHub API resolved master to commit
`9a858270acb2096e2e403d932760ee688fcac425` (commit date 2023-06-28) during review.
Its README and CMake version labels disagree, reinforcing the need for commit/hash
pinning rather than inferring capabilities from a version number. No copy installed.

darktable's RCD `_safe_in` applies a lower-zero bound and normalization, not an
upper-one cap. Its output scales nonnegative float RGB back without a fixed
upper-one cap in the inspected CPU writeback. `CLIP` calls in its directional
weights are not sample-intensity clipping. Its PPG border path also needs inclusion
and testing; borders are not exempt from the headroom requirement.

This route still rejects negative mosaic observations as outside the present
technical decoder's contract. Signed values AFTER camera characterization remain
preserved. Do not claim negative-input support from the presence of a float buffer.

The pinned X-Trans Markesteijn source uses float intermediates and YPbPr for its
directional analysis rather than the original dcraw Lab calculation. It still has
local interpolation bounds, finite support and substantial geometry requirements.
No exact-scale covariance, arbitrary-layout safety or clipped-color success has
been demonstrated. RCD cannot substitute for X-Trans.

## Exact Sources

Use the already selected darktable commit:
`3c17b2976793303c186a5f64e8c9635ecf8b15d3`.
The following SHA-256 values were calculated from downloaded bytes in memory;
no new source cache, build tree or research artifact collection was created.

| File | Bytes | SHA-256 |
| --- | --- | --- |
| `src/iop/demosaicing/rcd.c` | 28584 | `e36a4a9827bf3b3d06d7c543af072d23055fd86a8115236c85ec737ec70c91ed` |
| `src/iop/demosaicing/ppg.c` | 8551 | `01ec9ed0feec4c004abc842c6b506cf07b6c45a4510a46f1ac816384d92ad53d` |
| `src/iop/demosaicing/xtrans.c` | 120519 | `c44d80214c75b8b502549214be84c5899bb28bb55fbb23eed180d38be90a8bc4` |

Primary references:

- [RCD CPU implementation](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/rcd.c).
- [PPG including border processing](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/ppg.c).
- [X-Trans implementation](https://github.com/darktable-org/darktable/blob/3c17b2976793303c186a5f64e8c9635ecf8b15d3/src/iop/demosaicing/xtrans.c).
- [darktable's algorithm tradeoffs](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/demosaic/).
- [librtprocess API and build guidance](https://github.com/CarVac/librtprocess/tree/9a858270acb2096e2e403d932760ee688fcac425).
- [librtprocess RCD](https://github.com/CarVac/librtprocess/blob/9a858270acb2096e2e403d932760ee688fcac425/src/demosaic/rcd.cc) and [math helpers](https://github.com/CarVac/librtprocess/blob/9a858270acb2096e2e403d932760ee688fcac425/src/include/rt_math.h).
- [librtprocess Markesteijn](https://github.com/CarVac/librtprocess/blob/9a858270acb2096e2e403d932760ee688fcac425/src/demosaic/markesteijn.cc).
- [OpenCV input-depth restriction](https://github.com/opencv/opencv/blob/4.12.0/modules/imgproc/src/demosaicing.cpp).

## Proposed Implementation Slices

### A. Qualify The Bayer Worker, Reconstruction Off

- Add a versioned, binary float-CFA/float-RGB research protocol with explicit CFA
  tile, dimensions, normalization convention and original-observation hash.
- Use unmodified pinned RCD/PPG CPU functions plus their actual required helpers.
  Only allocation, threading and framework adapters may be shimmed; do not
  translate/rewrite demosaicing math or replace border interpolation with our own.
- Reuse the existing shared research-vendor directory and active native build.
  Keep source hashes/license and a manifest of extracted function spans.
  Start single-threaded for deterministic debugging; optimization is a later gate.
- Audit C versus C++ compilation, alignment, tile constants, allocation failure
  handling and required framework helpers. Windows compilation is not yet verified.
- Pin a processing-reference normalization convention, initially unit scale for
  relative exposure, not image-maximum scaling. Record epsilon dependence rather
  than assuming an adaptive algorithm is exactly exposure-linear.
- Test uniform neutral/colored CFA at 0, .01, .5, 1, 2, 4 and 16; all four Bayer
  phases; ramps, edges, fine textures, impulses, tile seams and outer borders.
  Use non-multiple-of-three/six and odd dimensions as explicit geometry probes.
  Unsupported small shapes must fail visibly, not yield partial/uninitialized RGB.
- Check source immutability, finite output, observed-site fidelity where promised
  by upstream, black preservation, above-one retention and deterministic repeatability.
  Quantify exposure/normalization sensitivity separately from rounding; do not
  require strict linearity from directional interpolation or hide negative clipping.
- Deliberately bounded research output: 4 MiB, compact metrics/profile plots only.
  If it fails basic headroom/border checks, document the failure and stop this route.

### B. Connect Technical CFA Without Integer Round-Tripping

- Add a capture-only offline use of the existing shared decoder preparation and
  metadata extraction. Do not introduce another RAW decoder or pass reconstructed
  output back through `dcraw_make_mem_image`'s integer storage.
- Capture factual corrected CFA, exact tile registration, crop/orientation, levels,
  profile and WB context. Reuse common metadata logic rather than duplicating it.
  Verify source-code-to-CFA coordinates explicitly, not from the camera name.
- Establish WB context using the existing DCP characterization's camera white;
  distinguish it from as-shot neutral and undo exactly once before the unchanged
  camera-to-working transform. Keep original observations separate from estimates.
- Apply orientation to float RGB explicitly and test it against known geometry.
- First compare reconstruction-OFF float rendering to the existing technical
  control on the three Bayer RAWs. Differences are a demosaicer change, not a
  claimed repair; retain equal-scale native crops and the unchanged ACES view.

### C. Qualify X-Trans, Then Reconstruction

- Qualify the pinned float Markesteijn route independently, starting one-pass.
  Test all 36 six-by-six origin phases, crop offsets, borders and above-one input
  before the Fuji lamp. Keep sRAW unsupported by CFA algorithms.
- Audit opposed's arbitrary-dimension coarse-mask indexing independently. No
  silent padding/cropping, approximate X-Trans registration or kernel rewrite.
  A CFA demosaicer succeeding on arbitrary sizes does not close that separate gate.
- Only then connect reconstruction OFF/ON with identical float transport, WB,
  normalization, DCP and viewing. Inspect the Fuji lamp and three Bayer photographs,
  plus portrait/skin controls on a genuinely supported RAW path. The existing
  Canon sRAW portrait is not evidence of Bayer/X-Trans qualification.
- Keep clipping uncertainty explicit. These kernels cannot recover unknown source
  brightness or spectra; no whitening or stronger glow as a fallback.
- Real-image work stays sequential with a deliberate 64 MiB session artifact cap,
  the existing 1 GiB aggregate cap and 5 GiB reserve. Prefer in-memory/IPC full
  buffers; retain selected comparisons/reports and prune regenerable proxies.

## Review Gates And Boundaries

Acceptance is evidence-based: preserved known exposure/color, finite complete
geometry, localized boundary behavior and inspected photographs. Neither a float
signature nor a successful compile is an acceptance test. Record visual defects
separately from numerical checks. Do not compare different demosaicers as if their
difference measures reconstruction improvement.

GPL-3.0-or-later code remains in the isolated research program, never linked to
`dfee_core`, desktop, Python extension or installer. Process separation is the
research architecture, not a legal opinion about future distribution. Any shipping
reuse needs a separate licensing review. No full darktable installation, extra
dependency environment, global Python changes or duplicated builds are proposed.

No new startup command exists yet: this turn performed source research only.
After approval, slice A must deliver build/run commands, tests and a compact
accept/revise/hold decision before spending time on full-photo integration.

Plain English: the next candidate can keep very bright RAW estimates as decimal
values instead of squeezing them into integers. We will test the demosaicer alone
first, so any later highlight improvement is attributable to reconstruction rather
than an unnoticed change in the way the color image is assembled.
