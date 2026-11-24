# HAL-02A / BLOOM-01 Result

User approved the [audit roadmap](2026-11-24-halation-bloom-audit.md). Scope:
material effect locality, inactive blur work and output-preserving post-bloom
memory reduction. Grain, profiles, exposure analysis and UI controls unchanged.

## Correctness

New Release regression failed against the original renderer with:
`enabled halation with no qualifying emitter must be an exact no-op`.

The material compositor now bypasses an empty emitter proxy and anchors its final
highlight knee to the incoming pixel. It applies only the change in compression,
not a fresh global compression of the original bright channel. This also avoids
a discontinuity when scattered light tends to zero. The existing source shoulder,
halo gains, colors, threshold mapping and radius law remain in place.

Tests cover material-halation-only and material-bloom-only no-source exact bypass,
distant untouched saturated pixels with a real emitter elsewhere, positive spill
not darkening a saturated receiver, and 1e-7 emitter continuity. Existing threshold,
strength, warm fringe and both-off tests still pass.

Audit output `test-outputs/hal02a-material-candidate`: the previous no-emitter
maximum RGB change 0.0104132 becomes exactly zero. Bright-square halo/bloom peak
changes remain 0.335095 / 0.0516692. Source-pixel differences are intentionally
changed by baseline-anchored highlight protection, not a stock strength increase.

## Efficiency And Pixel Parity

Material stage skips the two halation blurs when halation is inactive and the
three bloom blurs/RGB proxy copy when material bloom is inactive. Comparing all
six captured material audit images before/after this optimization is byte-exact:
`hal02a-material-candidate` versus `hal02a-conditional-blurs`.

The post-film Bloom slider retains its existing source mask, radii, weights,
warmth, shoulder and gain. Changes are storage/iteration only:

- Read-only input view instead of a full RGB copy.
- Remove the unused full-frame luminance buffer; recompute a cheap source weight
  during composition instead of retaining a second full mask.
- Accumulate restored blurs in the original arithmetic order, one at a time.
- Release the masked image before allocating output; write directly into the
  returned `Image` instead of allocating and copying another RGB result.

The established named-float-buffer count drops from 20 simultaneous planes to
at most 9 (plus small blur proxies). At 6048x4032, that is a code-derived change
from about 1.82 GiB to 0.82 GiB, excluding caller buffers, allocator caching and
helper overhead. These are not measured 24MP process peaks.

Fresh-process before/after assay at widths 512 and 2048, maximum 2048x1365:

| Observation | Frozen Baseline | Streamed |
| --- | --- | --- |
| Final process peak resident memory | 527.64 MiB | 385.35 MiB |
| RGB8 Bloom 0/100 outputs, both widths | reference | all pixel-exact |
| RGB16 TIFF exports, width 2048, Bloom 0/100 | reference | all pixel-exact |

Measured process peak is about 27% lower in this small corpus. It includes decode,
session caches, PNG/TIFF IO and export; it is not an isolated stage allocation
measurement or a general memory/speed guarantee. Timing samples are observational
only, not a renewed laptop-performance gate.

Evidence: `test-outputs/bloom01-baseline`, `test-outputs/bloom01-streamed`.
Frozen pre-edit executable hash/provenance is recorded with the new independent
`cpp_engine/tests/golden/post_bloom_v1` references. Tests require exact reference
pixels, exact on/off cache integrity, and repeated deterministic results.
Do not describe quantized parity as full float-buffer equality.

## Verification

- Native full Release build and all nine CTests pass (33.10 seconds).
- Existing preview references unchanged: 21/24 bit-exact. Only Velvia changes:
  ramp max 4 / mean 0.0292882, bright max 7 / mean 0.042934, lowkey max 7 /
  mean 0.028941, measured in decoded RGB8 units. All remain inside the pre-existing
  max-8/mean-0.5 tolerances, which were not changed. New log lines make these
  differences visible; no old reference was rerecorded or weakened.
- Desktop Release rebuild succeeds. Real `0905196799.nef` offscreen script at
  CineStill 800T, grain 0, 2048px detail completes with zero failures. Captures:
  `C:/Users/mihir/AppData/Local/Temp/filmlab-ui-d0c858ecb37741b49cee65b09034aeaf`.
  Inspected bright reflections show warm local halation distinct from broader
  bloom. The zero-slider capture is NOT all-effects-off: material bloom remains.
- Full-resolution `0905196799.nef` export succeeds with CineStill 800T, grain 0,
  halation control 200, threshold control 0 and Bloom slider 100. Output
  `test-outputs/hal02a-bloom01-real-raw.tif` is 6048x4032 RGB16; inspected a crop
  around reflections. Native report copy is
  `test-outputs/hal02a-bloom01-real-raw-report.json` (the native API also wrote its
  normal report beside the input). Resolved material strength/threshold are
  0.8 / 0.51; material bloom remains 0.1, independent of the post-film slider.
  Export guards stayed enabled; no override, downscale or process killing.
- No full Debug suite, sensor-domain calibration or Lightroom save/return is
  claimed. Installer unchanged. No endpoint or Python/server request schema change.

## Startup And Offline API

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --parallel 4
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
cmake --build desktop/out/build --config Release --target DFEE --parallel 4
./desktop/out/build/Release/DFEE.exe
```

Offline audit additions (new output directory required):

```powershell
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_audit --parallel 4
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe test-outputs/NEW-MATERIAL-AUDIT
./cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_halation_audit.exe --post-bloom . test-outputs/NEW-BLOOM-AUDIT
./desktop/tests/run_ui.ps1 -Script desktop/tests/ui/v2_halation_bloom.script -SampleA E:/new_raws/0905196799.nef -TimeoutSec 240
```

Audit logs include progress; failures persist status/error in JSON and log stderr.
The post-bloom mode renders neutral deterministic TIFF fixtures, saves lossless
detail PNGs, exports RGB16 TIFFs at width 2048, and records cumulative process peak
memory. It does not render arbitrary RAW inputs or claim a physical film match.

## Remaining Work / Stop Boundary

HAL-02B small-emitter preview preservation remains open; the reduction-before-
threshold example still loses its point light. This change intentionally does not
hide that limitation with increased gain. Do not repeat HAL-01 threshold fixes.

The two bloom stages remain separate. Post-film Bloom still has its original
global highlight knee, including its analogous locality concern for bright
low-luminance colors; BLOOM-01 deliberately preserves those pixels for a bounded
memory-only comparison. A follow-up correctness change must assess that separately
and explicitly audit reference changes rather than corrupting this parity result.
This update fixes material-stage locality, not every bloom-shaping issue.

Next: HAL-02B emitter preservation review and post-bloom locality, then decide the
meaning of Bloom zero before consolidating stages. Grain stays parked. No more
automatic appearance changes or benchmark retries in this segment.
