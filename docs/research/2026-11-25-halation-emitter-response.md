# HAL-02C: CineStill Emitter Response

**Status: user-rejected.** The historical implementation/test record below is not
visual acceptance. HAL-02D found that the contrast gate rejects the brightest
lamp and red-channel promotion admits warm surfaces. See the
[measured diagnosis and next proposal](2026-11-25-halation-source-diagnosis.md).

## Goal And Stop Condition

User rejects the weak/pale 800T result even at Strength 200, Threshold 0,
Saturation 200 and Color -100, and approves diagnosing/upgrading the emitter
response. Goal: visibly stronger localized red spill with independent bloom,
preserved bright cores and bounded working memory. Grain is explicitly untouched.
Stop after this bounded implementation, regression checks and rebuilt-app review;
do not keep increasing gains to imitate a different scene's lighting or scan.
The reference photos are visual targets, not matched-exposure calibration data.

## Root Causes And Ruled-Out Cause

- RAW emitter measurement previously happened AFTER `apply_raw_baseline_develop`.
  That stage's luminance shoulder approaches one and its gamut-safe RGB scaling
  limits the maximum channel to one. Over-white exposure separation was therefore
  unavailable to the emitter measurement even though stock tone had not run yet.
- Final upstream inspection also found `apply_pre_film_normalization` returning
  through a clamped OKLab-to-RGB conversion. Merely moving ahead of baseline
  development was insufficient. Final capture is ahead of BOTH operations.
- The emitter used photopic luminance and a hard source clamp. Saturated red
  practicals can have low luminance despite a strong red channel; highlight
  growth could also flatten before the scattering stage.
- Saturation transforms an RGB triplet; it cannot recover missing emitter energy.
- The actual night RAW's full export report has large-highlight-area ratio
  0.011667 and default halation strength 0.400000. The diffuse suppression rule
  (threshold 0.10) is NOT active. It remains unchanged, not falsely blamed/fixed.

Pre-change production core was `967890c`; an offline report-capable executable
was frozen before production edits as `dfee_halation_audit_pre_hal02c.exe`.
It reads runtime profiles, so its later use would require the OLD profiles too.
The captured baseline completed before profile edits.

## Implementation And API

800T opts into a new material response using profile numeric fields:

| Profile Field | Default If Absent | 800T |
| --- | --- | --- |
| `halation.scene_response` | 0 (legacy) | 1 |
| `halation.exposure_gain` | 1, clamped 0..8 | 3 |
| `halation.radius_outer` | existing stock value | 32 -> 48 |

Strength 0.40, threshold 0.68, core/fringe weights 0.65/1.70 and material bloom
0.06 are retained from HAL-02B. All other stock profiles are unchanged.

`FilmRenderer::build_filmic_halation_source` adds an optional final parameter,
`const Image* scene_exposure = nullptr`. Dimensions/channels must match the
developed input; this optional two-input convenience is exercised by direct tests.
Production uses a two-phase capture to avoid retaining a third full-size image:
first measure halation from the existing pre-film image BEFORE normalization,
using normalization exposure compensation plus the film exposure shift (combined
source stops are clamped to -4..4). Then run the unchanged normalization/baseline
operations and measure only bloom from that developed image using the film shift.
Move the developed bloom field into the captured halation source. This applies
normalization exposure gain once to the emitter, not twice. A bloom-disabled
profile skips the second source capture entirely. TIFF inputs follow the same
ordering on their available developed values; missing RAW headroom cannot be
reconstructed. Upstream manual temperature/tint conversion can still limit gamut.

Emitter energy is `max(Y, 0.85 R + 0.15 G)`, an authored red-sensitive RGB
approximation, not measured spectral sensitivity. Smooth onset remains around
the stock threshold. Deposited source energy grows with exposure/gain using
`q / (1 + q/6)`, avoiding the old hard clamp while remaining below six.
Peak pooling remains bounded to a 1024px-long-edge proxy.

A local contrast gate rejects broad, approximately uniform emitter fields. Its
background estimate is computed at at most 256px and restored to the emitter
proxy. Contrast below 2 is rejected, 2..3 transitions smoothly, above 3 is retained.
This is a heuristic, not semantic light-source recognition: bright reflective
details can still halate, and extended luminous surfaces may be attenuated.

The opted-in composite maps positive red/core/fringe contributions through
`a/(1+a)` before screen blending, and omits the previous source-driven core
dimming. The existing baseline-anchored output knee remains. Colors interact with
the underlying scene: red spill over a blue sky can appear magenta/pink. No
background recoloring or forced red ring is applied.

Bloom is independently peak-pooled by deposited luminance, and never receives
the new scene emitter energy or halation color controls. Its deposited-luminance
pooling differs from the legacy common-winner pooling only for opted-in stocks.
The material bloom's former core dimming is also omitted by the new response;
therefore zero-halation/bloom-only 800T output is not claimed pixel-identical.
Post-film Bloom math is unchanged. All-stocks legacy behavior is retained when
`scene_response` is absent/off.

Export report `render_plan.material_effects` adds `halation_scene_response`
(boolean) and `halation_exposure_gain` (number). No user-facing slider/range or
HTTP endpoint is added. This is a native C++/desktop pipeline change; HAL-02B's
Python/HTTP slider exposure limitation remains.

## Efficiency

No new full-resolution blur or full-resolution working image is introduced.
Opted-in active halation requires an extra source-reading pass to separate
pre-normalization emitters from developed bloom. This is a deliberate CPU/memory
tradeoff, NOT a zero-cost change: holding pre-film, normalized and baseline images
together would cost another full-resolution RGB float image. Instead, the early
capture retains only its bounded proxy while the usual full-size buffers are
released at their original boundaries. Other stocks and halation-off requests
retain a single source pass. Preview/export stage timers identify scene-emitter
capture separately.

Extra contrast work is bounded to the 1024px scalar proxy, with reduced blur
planes at <=256px. There is no new persistent source plane or full-size mask.
Rational source/blend responses avoid per-pixel exponentials. Halation-off skips
the new emitter calculations and background blur; bloom remains independent.
No isolated speedup/peak-memory benchmark claim is made. Memory guards remain on.

## Evidence And Rejected Candidates

- `test-outputs/hal02c-night-baseline`: completed old-core proxies plus full
  default/red RGB16 exports and feature reports, using an owned RAW copy.
- `hal02c-night-candidate1`: max-channel/luminance blend was too indiscriminate;
  replaced with a red-sensitive energy approximation.
- `hal02c-night-candidate2`, `hal02c-portrait`, `hal02c-reflections`: stronger
  ungated emitter response visibly warmed broad skin/painted surfaces. Rejected.
- `hal02c-*-localized`: initial contrast gate improved the portrait but left
  excessive reflective-surface response. Tightened compact-source contrast,
  not another global gain increase. These captures are intermediate, not final.
- `hal02c-night-compact` / `hal02c-reflections-compact`: final contrast response
  preview review. Bright reflective details can still produce localized spill;
  no claim of perfect separation of practical lights from reflections.
- The initially named `hal02c-night-final`, `hal02c-portrait-final` and
  `hal02c-final-golden-audit` predate the additional normalization-clamp discovery;
  they are superseded intermediate evidence, NOT final acceptance. The
  `hal02c-*-pre-normalization` runs verify the corrected capture ordering.

The assay now supports the exact screenshot extremes (`red_extreme`). Full-export
mode copies the RAW into its newly-created owned output directory, preserves
per-case feature reports there, and reads each export back to verify RGB16 and
dimensions. It never writes diagnostic reports beside the user's original RAW.
Every run has incremental status/error JSON and refuses existing directories.

## Final Validation

All nine native Release CTests pass, 36.01 seconds; compiler `getenv` warnings
remain, with no suppression or tolerance relaxation. Direct throwing tests cover
over-white growth, finite bounded output, bright-core preservation, saturated-red
response, blue-only rejection, flat-field rejection, isolated-light proxy pooling,
bloom independence and exact legacy fallback. Session tests verify report fields
and preview/proxy/export controls. The new Film Exposure test records red-spill
sums 39094 / 45740 / 47990 at 0 / +1 / +2 EV: growth survives normalization and
display clamping. These are synthetic response checks, not film calibration.

The final 24-case audit is `test-outputs/hal02c-release-golden-audit`: 18 exact
old references, the same three known small Velvia deltas, and three intentional
800T changes (ramp/bright/lowkey max 50/14/55; mean 0.482405/1.45678/0.270660).
Only the three 800T references are copied to separate `preview_800t_halation_v3`.
Original and HAL-02B references remain untouched; tolerances stay max 8 / mean 0.5.

Final night assay `hal02c-night-release` completes all nine proxy cases and full
default/extreme-red RGB16 TIFFs at 4894x3264, read back successfully, with reports
retained and memory guards enabled. Final portrait assay is
`hal02c-portrait-release`; the car/reflection corrected-source check is
`hal02c-reflections-pre-normalization`. Default skin, night lights, reflections,
and synthetic bright/lowkey references were visually inspected. The main lamp's
pale pre-existing flare remains a visible limitation, not a solved red ring.

Desktop Release rebuild succeeds. Final RAW UI control/persistence/reset script
passes with zero failures; captures are in temporary directory
`filmlab-ui-f75bf563594846eda6a6b0cd878a3028`. The final TIFF UI run also passes
with zero failures; captures are in `filmlab-ui-b6009a265ed349deaf798772d8535cb7`.
Python fallback rendering is not
updated/qualified by this native change. Installer unchanged.

## Commands

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release
& 'C:/Program Files/CMake/bin/ctest.exe' --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
& 'C:/Program Files/CMake/bin/cmake.exe' --build desktop/out/build --config Release --target DFEE
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe --stock-export . E:/new_raws/4592278954.raf test-outputs/NEW_DIRECTORY
./desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_halation_color.script -SampleA E:/new_raws/4592278954.raf -Ui v2 -TimeoutSec 240
./desktop/out/build/Release/DFEE.exe
```

`--stock-look` skips full exports. In-app controls remain under Grain & light >
Halation. Installer unchanged.

## Open Issues And Next Work

1. User review of the final default/extreme renders before further tuning. This
   is a stronger authored approximation, not a calibrated CineStill match.
2. Already-baked pale optical flare remains, particularly around the big lamp.
   This update does not remove existing flare or force it red.
3. Small emitters can still be lost BEFORE emitter construction by upstream
   preview/decode reduction. Proxy peak pooling preserves lights that reach it;
   that does not solve upstream loss or establish full preview/export parity.
4. Extended light sources, bright colored reflective surfaces and varying source
   sizes need a wider visual corpus before another emitter-classification change.
5. Separate post-film Bloom global knee locality and native-resolution ROI preview
   remain open. Grain and spectral recovery are still parked.
