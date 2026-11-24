# HAL-02 Halation And Bloom Audit

2026-11-24, branch `scene-analysis-v2`. User parked grain and approved an audit
before rendering changes. Production renderer, solver, profiles and app unchanged.

Follow-up: user approved HAL-02A / BLOOM-01. See the
[implementation result](2026-11-24-halation-locality-bloom-memory-result.md).
The unchanged-production statement above describes this historical audit, not
the subsequent implementation. Small-emitter and bloom-product decisions remain open.

## Reference And Existing Architecture

Primary references checked during this review:

- [Kodak essential reference guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf):
  film backing suppresses light reflected back into the emulsion. This supports
  stock-dependent halation, not one universal halo amplitude.
- [Dehancer halation reference](https://www.dehancer.com/learn/article/halation):
  local warm halos and broader diffusion are separate adjustable characteristics.
- [Dehancer bloom reference](https://www.dehancer.com/learn/article/bloom):
  source brightness, diffusion extent and highlight protection are distinct;
  bloom can inherit source color. Vendor descriptions are design references,
  not measured calibration data for our engine.

The previous HAL-01 threshold-direction and .85 ceiling fixes remain in place;
do not repeat or undo them. Both native preview and full export construct the
filmic emitter before the tone/color curve, then composite it after acutance.
The preview constructs that source from an already-reduced image; the export
uses full-resolution developed pixels. The max-pooled 1024px emitter proxy cannot
recover lights lost before its input.

There are TWO bloom implementations in the active stock path:

1. `solver.cpp` gives the material stage bloom strength 0.10 before amount/warning
   adjustments. Setting halation strength to zero does not disable that bloom.
2. `session.cpp::apply_post_bloom_filmic` implements the separate Bloom slider
   from post-film pixels, with different onset/radii and another shoulder.

This is a control/architecture ambiguity, not proof that all double-stage bloom
is undesirable. Decide what slider zero means before merging stages or changing
defaults. No new radius UI is proposed: currently stock radii are core parameters.

## Reproduced Observations

New offline target `dfee_halation_audit` calls the shipping material functions.
It is excluded from normal builds and saves a JSON report plus RGB16 PNGs.
The source is synthetic linear RGB, not RAW and not an end-to-end app test.
Output: `test-outputs/hal02-material-audit`, status complete.

| Case | Emitter Sum | Maximum Absolute Linear RGB Change |
| --- | --- | --- |
| Bright square, halation only | 14461.9 | 0.335095 |
| Bright square, material bloom only | 14461.9 | 0.0516692 |
| Both off | 0 | 0 exactly |
| Saturated red, no emitter qualifies | 0 | 0.0104132 |
| One-pixel white light, full 2048x1024 input | 0.88 | 0.0289257 |
| Same light after 2x area reduction | 0 | 0 exactly |

Bright-square images were inspected: local warm halation and broader largely
neutral bloom are present. No claim that the overall image delta is halo strength:
it includes the existing source shoulder/core changes.

The no-emitter case is RGB (0.98,0.10,0.10), luminance below the .55 onset.
`renderer.cpp::apply_filmic_halation_bloom` still compresses any output channel
above .92 globally, even when emitter/source and all blur values are zero.
This is an effect-locality bug, not a reason to increase halation gain.

The small-light test separates threshold-before-reduction from
reduction-before-threshold. It demonstrates a preview/export failure mechanism,
not how much it affects an unprovided original problematic RAW. Existing max
pooling can also overrepresent source energy; carrying its result into previews
without reviewing area/coverage would trade one inconsistency for another.
Developed RAW drafts already discard some native detail before this stage, so
draft-based emitter preservation alone cannot promise exact full-RAW parity.

## Efficiency Findings

- The material compositor unconditionally computes two halation and three bloom
  blurs when either effect is enabled. Independent branches can avoid unused work.
- `apply_post_bloom_filmic` allocates source RGB (3 planes), luminance (1, written
  but never subsequently read), mask (1), masked RGB (3), three restored full-size
  blurred RGB images (9), and output RGB (3): 20 float planes / 80 bytes per pixel.
  At 6048x4032 this is 1,950,842,880 bytes, about 1.82 GiB, before caller buffers
  and temporary allocation overhead. This is a code-derived live-buffer estimate,
  NOT measured peak RSS or an out-of-memory reproduction.
- Although blur computation uses small proxies, the helper restores all three
  results to full size, so it does not bound compositing storage.
- No timing gate or new performance claim is attached to this audit. Grain and
  its accepted laptop-timing decision remain untouched.

## Proposed Roadmap For Review

1. **HAL-02A correctness and effect locality.** Make an enabled stage a true no-op
   when no source qualifies; ensure distant uninfluenced saturated pixels do not
   receive an unrelated shoulder. Add direct and session tests, including both-off,
   one-effect-only, threshold direction, warm edge and source-core preservation.
   Do not simply move the same global compression to another stage.
2. **BLOOM-01 memory and CPU.** Remove the unused luminance allocation, skip inactive
   blur families, and compare streaming restored blurs with proxy-sampled compositing.
   Streaming is the more conservative output-parity first step; direct proxy
   sampling saves more storage but must match interpolation/edge behavior. Measure
   isolated peak memory and compare pixels before choosing. Keep export guards.
3. **HAL-02B small emitters.** Capture emitter evidence before preview reduction
   using available cached decode, with explicit coverage/energy handling. Keep
   tone/analysis stable and avoid full RAW redecode on each slider edit. Test 1px,
   2px and larger emitters across phases/resolutions, colored lights and broad skies.
   Full sensor-resolution emitters beyond the draft remain a separate limitation.
4. **BLOOM-02 product behavior.** Decide whether Bloom zero disables all diffusion
   or only extra post-film diffusion. Compare keeping an explicitly documented
   material baseline versus one shared source/compositor. Do not silently remove
   the baseline or double the default effect in pursuit of visibility.
5. **Real-image acceptance.** Use the original outdoor NEF's reflections, a portrait,
   and a point-light scene; compare lossless Fit/detail, full exports and real TIFF
   Lightroom inputs. Verify meaningful controls and restrained defaults. No stock
   retuning or claim of physical calibration without evidence. Assess compatibility
   deliberately; audit any changed goldens, never weaken tolerances to force a pass.

Suggested first implementation: HAL-02A, followed by bounded BLOOM-01. This fixes
an actual color-side-effect and reduces memory risk before expanding visibility.
Implementation is pending roadmap review. No new app or installer build required
for this diagnostic-only change; no endpoint/request schema changes.

## Commands And Checks

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_audit --parallel 4
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe test-outputs/NEW-HALATION-AUDIT
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
```

Output directory must be new. Errors are logged to stderr; failures after startup
persist status/error in `report.json`. A complete report means the observations
were captured, NOT that the diagnosed behaviors passed correctness acceptance.
The assay explicitly checks finite output and exact all-off bypass. Existing
nine native regression targets pass (31.27 seconds); no goldens rewritten.
