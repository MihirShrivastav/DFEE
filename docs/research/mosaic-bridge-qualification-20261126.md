# Full-CFA Headroom Bridge Qualification

Date: 2026-11-26. Branch: `scene-analysis-v2`.

## Decision

**Retain the observation/processor hook; HOLD the integer transport as a neutral
reference for reconstruction.** This is an adapter prerequisite, not completion
of the full-mosaic inpaint-opposed experiment and not a highlight correction.
No new reconstruction solver, application rendering/default change, saved-edit
change or installation dependency was introduced. The pinned GPL worker remains
separate and unchanged; it has NOT been connected to photographs here.

The bridge preserves controlled above-one exposure through the shared decoder,
but changing its integer packing scale also changes real demosaiced samples.
Those changes must not be attributed to a future reconstruction algorithm.
Do not select a scale by making the purple core look better.

## Implementation And Contracts

`MosaicReference` is an explicit offline API on the existing shared decoder.
The default decode branch is unchanged. Only pinned LibRaw 0.22.1, full-size RGGB,
three channels, cleared black correction, and no prior WB are currently accepted.
X-Trans, other Bayer phases, sRAW and incompatible geometry fail visibly.

1. The shared decoder applies its existing DefaultCrop and black correction,
   disables automatic scaling and automatic maximum adjustment, and records the
   actual corrected maximum. This is a processing reference, NOT sensor calibration.
2. The read-only audit remains at pre-interpolate iteration zero. The new processor
   runs at iteration one, after green-slot preparation but before demosaicing.
   An initial smoke test correctly failed when attached before green preparation;
   no photograph was processed with that incorrect attachment.
3. Current-image CFA coordinates, raw margins/extent, cropbox, orientation, levels,
   corrected maxima and ceiling-site counts are reported. Exact original-sensor
   sample registration beyond this shared-decoder geometry is not newly qualified.
4. Corrected camera samples are normalized by the factual processing maximum and
   multiplied by normalized inverse-camera-white gains. The callback receives
   this balanced float CFA plus geometry JSON. Identity audits use the recorded
   as-shot neutral, not a proposed replacement for DCP-derived WB.
5. Original CFA observations are kept separately and checked byte-for-byte after
   the callback. Returned estimates must be finite, nonnegative, same-size float
   CFA. Out-of-range estimates, source mutation and callback exceptions fail.
6. A fixed declared `codes_per_balanced_unit` encodes the estimate into LibRaw's
   integer image. Q4096 supports balanced exposure through 65535/4096; Q16384 has
   less headroom and finer precision. There is no image-dependent rescaling or
   clamping. Packing error is measured; zero input stays exactly zero.
7. LibRaw demosaics normally, without its highlight reconstruction, then supplies
   its usual orientation. An identity output LUT is required. Explicit channel
   scales undo packing and WB; DCP receives unbalanced camera coordinates.
   The scalar `integer_to_float_scale` is null on this path to avoid ambiguity.
   Reaching the output integer ceiling is an error, not evidence of safe headroom.

The processor can be reused for an isolated worker once its geometry and float
transport are qualified. It is not permission to link GPL source into the app.

## Evidence And Findings

Five authored test groups in the first run were expanded to six in the final
controls: black, valid near-ceiling colors, two white balances, above-one samples,
identity repeatability, exposure scaling/WB undo, shared nonzero-black correction,
simple edges, invalid controls/estimates/mutation, exceptions, exact integer-ceiling
rejection, and a deterministic high-frequency texture. All assertions pass.
These assertions verify transport contracts, NOT visual neutrality of demosaicing.

An exact-binary texture uses white 4096, unity WB and Q4096/Q16384. Both pack with
**zero input error**, but decoded RGB differs: max 0.000366211, mean 0.0000553551.
Thus even exact packing does not establish exact demosaicing scale covariance.
The much larger real-photo outliers below have not been individually traced to
specific homogeneity decisions; do not claim this small control explains their
entire magnitude or separates all rounding and adaptive-interpolation effects.

Three full-resolution RAWs ran sequentially, reconstruction OFF. Both scale cases
use identical levels, geometry, WB, profile and downstream viewing. No output
integer ceiling occurred. Full-camera absolute differences, Q4096 vs Q16384:

| Source | CFA Size | Mean RGB Error | Max RGB Error |
| --- | --- | --- | --- |
| Nikon `5648671659.nef` | 8256 x 5504 | 0.000168952 | 0.195056 |
| Sony `_DSC0027.ARW` | 6000 x 4000 | 0.000282816 | 0.312978 |
| Panasonic `7188822121.rw2` | 6000 x 4000 | 0.000336318 | 0.524962 |

All nine comparison sheets were manually inspected: equally scaled overviews,
native-scale worst-precision crops, and native-scale bright-control crops, each
at view EV -2/0/+2. Scene exposure stays zero. Underlying signed ProPhoto samples
go through the existing pinned ACES view without another encoding or exposure fit.
Overviews use AREA reduction BEFORE viewing; no claim that viewing commutes with it.

Broad appearance and orientation match. Tree/foliage detail and sign edges contain
localized differences. In zero-EV worst-precision crops, maximum encoded-channel
differences are 30/255, 51/255 and 84/255; 99th percentiles are respectively
2/255, 9/255 and 3/255. These are selected difficult regions, not whole-photo rates.
Pink sun/sky and violet sign highlights remain in BOTH controls, as expected with
no reconstruction. No portrait/skin, Fuji lamp or reflective-car qualification
is claimed. Numerical success is separate from those unresolved visual failures.

Real reports record the actual executable hash used. They precede a final
metadata clarification (scalar scale becomes null) and moving the existing
runner's output-ceiling rejection into the core hook too. The final controls
exercise that stronger rejection. The photographs were not rerun merely to
duplicate numerically unchanged evidence. JSON review flags remain
`requires_manual_review`; this document records the human-in-the-loop inspection
and HOLD decision, not automatic reference rebaselining.

## Primary Source Audit

Pinned LibRaw sources, inspected before choosing the insertion point:

- [Processing order and callback positions](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp).
- [Green preparation and iteration-zero/one notifications](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/demosaic/misc_demosaic.cpp).
- [Integer output, orientation and output LUT](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/mem_image.cpp).
- [AHD integer interpolation, Lab lookup and homogeneity selection](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/demosaic/ahd_demosaic.cpp).

AHD uses a nonlinear Lab lookup normalized to 65535 and discrete directional
choices. Therefore a globally reversible integer scale is not proof of a
reversible end-to-end demosaic. This source inspection supports the observed
limitation, not a claim to have traced every real-image outlier.

## Reproduction

Use the active build only; no app/server startup is required.

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_mosaic_bridge_reference -j 4
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/mosaic-controls-NEW --limit-mib 1 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_mosaic_bridge_reference.exe --self-test test-outputs/mosaic-controls-NEW
python tools/research_storage.py run --output test-outputs/mosaic-real-NEW --limit-mib 64 -- python tools/mosaic_bridge_reference.py --output test-outputs/mosaic-real-NEW --raw E:/new_raws/5648671659.nef 'E:/new_raws/credit @ryanbreitkreutz _DSC0027.ARW' E:/new_raws/7188822121.rw2
python tools/research_storage.py status
```

The native `INPUT_RAW NEW_OUTPUT` command is reports-only unless explicitly
passed `--dump-evidence`. The Python evaluator uses that option for compact
linear overviews/crops, verifies and renders them, then prunes the float proxies.
The native hook returns `RawInput` or an error, preserving existing entry points.
Its JSON contract is `dfee.raw-mosaic-bridge.v1`; evaluation/session contracts are
`dfee.mosaic-bridge-review.v1` and `dfee.mosaic-bridge-session.v1`.

## Validation And Retention

- 119 focused Python checks pass (previous 113 plus six bridge report checks).
- Nine native CTests pass, 32.01 seconds.
- Exposure-audit, highlight-selection and deferred-headroom native self-tests pass.
- Final bridge controls: `test-outputs/mosaic-bridge-controls-ceiling-20261126`.
- Real evidence: `test-outputs/mosaic-bridge-real-20261125` (run began before midnight).
- Nine PNG sheets and compact native/review reports retained: 20,923,491 bytes.
- Eighteen regenerable PFMs, 71,590,146 bytes, pruned with hashes and byte counts.
  Historical references to these PFMs are NOT evidence they still exist.
- Real session peak: 43,397,223 bytes, below its 64 MiB deliberate cap.
- Aggregate research storage after validation: 292.88 MiB; D free 20.37 GiB.
- Initial failed attachment and intermediate control reports are tiny retained
  diagnostic records, not a second RAW collection or cloned build.

## Next Gate

1. Keep this integer route parked as a measured comparison, not a neutral transport
   guarantee. Do not spend repeated runs tuning Q around the lamp.
2. Research and compare established floating-point demosaicing implementations
   and their licensing/build boundaries before implementing another route.
   Prefer extending the isolated research process, not a custom demosaicer.
3. Audit full-image opposed mask indexing for dimensions not divisible by three
   and exact X-Trans phase. Current photographs have such dimensions. No silent
   padding, cropping, approximate phase or post-demosaic substitution is authorized.
4. Only after those gates: connect the pinned reconstruction and run paired
   reconstruction-off/on photos with identical transport, DCP and viewing. Add
   skin and legitimate saturated lights; retain uncertainty in clipped sources.

Plain English: this adds a controlled place to test repairing clipped RAW data
before it becomes a color image. The first way of carrying brighter estimates
through the existing decoder is not completely neutral, so it stays experimental.
Nothing in the application has been promoted on the strength of this test.
