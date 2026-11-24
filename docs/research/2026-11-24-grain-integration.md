# Grain Integration: Source-Referenced Preview

## Objective And Decision

User explicitly requests integration of TEX-01C, preserving its demonstrated
reduction of cloudy grain. Previous qualification failures are open engineering
work, not grounds for discarding the improved texture. The original reports and
their failed verdicts remain intact.

## Review And Bounded Implementation

The old preview creates normalized noise at preview dimensions; export creates
noise at export dimensions. The candidate's minimum fine-kernel sigma makes this
especially visible. Reducing slider amplitude by an empirical factor would hide
the issue without preserving the source coordinates.

Chosen first integration: generate the existing bounded source-resolution tiles,
then box-average their periodic extension over each preview pixel. Integral images
allow constant-cost rectangular integration, including fractional pixel edges.
OpenCV documents this operation in its
[integral-image API](https://docs.opencv.org/4.9.0/d7/d1b/group__imgproc__misc.html).
Unlike expanding and resizing full source noise planes, this retains the existing
tile storage limit and needs only one transient double-precision tile integral.
An analytical variance-only amplitude correction was rejected because it cannot
preserve the actual source field or its tile seams.

Roadmap:
1. Add exact area-projected field API, brute-force mathematical tests, identity,
   cache reuse, fractional scales, color/mono and tiled boundaries.
2. Retain upright cropped source extent through TIFF/developed/legacy RAW draft
   decoding. Connect experimental session preview/proxy to projected source grain.
3. Validate portrait/outdoor RAW previews against unchanged candidate exports;
   record preview sampling timings, not just whole-export elapsed time.
4. Record cost and memory evidence before default enablement and desktop rebuild.
   The later user decision below explicitly makes timing non-blocking; do not
   resume timing qualification. Installer packaging is a separate task.

## API And Commands

`FilmRenderer::project_filmic_grain_field(source, view_width, view_height)` accepts
positive sizes no larger than the source. Identity shares storage. Reduced noise
is not normalized back to unit variance. The existing region renderer accepts the
returned view in view-pixel coordinates. This is whole-frame box projection, not
an arbitrary zoom/crop interface. Session geometry is still applied after grain.

One thread-local last projection weakly identifies its source and caches the
reduced output. It does not pin an obsolete full-size source after the main field
cache replaces it. Up to three view float planes are retained in addition to the
existing last-source-field cache. Caller-held handles can retain
more; this is not a process-wide memory bound. A 2048-square double integral is
approximately 32 MiB transient, one plane at a time. No full-source noise image,
extra worker pool, or per-source-pixel density transform is allocated.

Projected fields carry measured channel variances for the existing log-normal
mean compensation; retaining the unit-variance correction after averaging would
bias brightness. This is still an approximate log-RGB model: averaging density
noise before nonlinear inversion is not identical to averaging rendered RGB.
Print/post processing and JPEG/resizing differences also prevent pixel parity.
Flat-patch/output tests and actual image measurements must characterize the gap.

Internal decoded source extent is not new public JSON metadata. RAW draft extent
uses LibRaw visible dimensions, the decoder's DefaultCrop rule, and upright flip;
full decode uses actual output dimensions. Special decoder geometries must be
checked rather than assuming sensor dimensions always equal final output.

```powershell
cmake -S cpp_engine -B cpp_engine/out/build/windows-msvc-vcpkg -DDFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=ON
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_spatial_tests dfee_grain_structure_assay --parallel 4
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_spatial_tests.exe
python cpp_engine/tools/grain_structure.py --binary cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --root . --raw RAW_PATH --output NEW_DIRECTORY --exports-only --timeout-seconds 900
```

Initial integration kept the structure flag OFF until checks. The user's subsequent
explicit decision accepts timing observations on their actively used laptop as
non-blocking. Default enablement is now in progress with correctness/preview/memory
checks retained; historical benchmark verdicts are not rewritten. Export kernel, profiles,
seed policy and tone envelope are unchanged. No API endpoint or saved-look changes.

## Open Work

- Nonlinear rendering/filter differences: evaluate residual texture, not exact
  preview/export equality; box integration is not Lanczos reconstruction.
- Source extent: validate portrait orientation, actual RAW full outputs and TIFF.
- Cache replacement and handle lifetimes: additional retained/transient memory
  must be measured, not hidden behind the old source-only 82.17 MiB bound.
- Existing three warm timing failures: no causal attribution yet.
- Physical stock calibration/density-conditioned grain remains separate.

## Initial Portrait Result

`test-outputs/tex01d-portrait-integration-20261124/` completed four lossless
full-resolution exports and four native previews in 260.976 seconds. Comparison
against the original TEX-01C portrait is recorded in
`test-outputs/tex01d-portrait-initial-comparison-20261124.json`, with four review
sheets beside it. All four TIFF SHA-256 hashes are exactly unchanged, including
grain-off and all three grain settings. This run precedes the stock-response
loop hoist and warm-preview instrumentation; it is not a speed qualification.

Background ROI (538,174)-(632,268), signed RGB8 luma grain-on minus grain-off
standard deviation within each view:

| Setting | Previous Preview | Area-Sampled Preview | Fitted Export |
| --- | ---: | ---: | ---: |
| Default | 4.96546 | 0.81905 | 0.55613 |
| Size 1.0 | 4.57642 | 0.87124 | 0.62004 |
| Size 1.5 | 4.53166 | 0.92712 | 0.71068 |

The old roughly 6-9x excess is substantially reduced, not eliminated. Native JPEG
and fitted-export filtering differ; no exact parity or physical calibration claim.
The default sheet was visually inspected: the exaggerated coarse-looking preview
texture is reduced and now much closer to the fitted export. Full-resolution
candidate texture is preserved byte-for-byte. This is evidence to continue
integration, not a reason to discard or restart the improved model.

Further implementation moves frame-invariant stock-zone string dispatch and
response clamps outside the pixel loop. The frozen, complete 344-row cost corpus
completed with the original 80 cold/240 warm samples and a 900-second limit,
also checking all 24 output fixtures against the pre-hoist candidate. This is a
concrete optimization test, not a retry of the unchanged original candidate.

`cpp_engine/out/build/tex01d-integration-cost-20261124/report.json` is complete:
249.012 seconds including validation, 344 rows, all 24 floats exact to TEX-01C.
Against the original legacy reference, cost-only comparison
`cpp_engine/out/build/tex01d-cost-comparison-20261124.json` is FAILED: six of eight
cold and five of eight warm gates pass. Cumulative peak 396201984 bytes passes
the old source-renderer memory gate (growth -425984 bytes); this corpus does not
exercise projection and cannot qualify its added storage. The failed cases are
2048-square mono cold/warm, 2048-square color warm, and 2304x2176 mono cold/warm.
Some other cases improve substantially; neither total time nor selected faster
cases establish a general speedup. The unchanged evidence remains a performance
work item, not a rationale for discarding the visual improvement.

## User Decision: Timing Is Non-Blocking

The user reports actively using the laptop and explicitly instructs that timing
limits must not block integration. Treat them as observations and an accepted
release constraint, not a performance pass or proven diagnosis of every outlier.
No more fixed timing qualification runs are requested. Correctness, bounded memory,
cache reuse and error handling still apply. Keep the legacy build fallback and
existing golden images; new model references must be separate.

`DFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT` now defaults ON in CMake and the header.
Existing cached OFF builds need explicit ON. To restore pre-structure grain, set
it OFF and rebuild; the reusable-field flag can remain ON. To restore the original
pre-field renderer too, set BOTH grain flags OFF. No runtime control or saved-look
schema is added; existing looks intentionally render with the improved grain.

```powershell
cmake -S desktop -B desktop/out/build -DDFEE_ENABLE_GRAIN_STRUCTURE_EXPERIMENT=ON
cmake --build desktop/out/build --config Release --target DFEE --parallel 4
./desktop/out/build/Release/DFEE.exe
```

New session golden images live in `cpp_engine/tests/golden/preview_grain_structure_v1`.
The original `preview` directory is untouched and selected when structure is OFF.
All 24 new references were recorded; three no-film PNGs are byte-identical to the
old references, with 21 intentional film-grain changes. Existing comparison
tolerances are unchanged. The historical halation-only audit explicitly requires
structure OFF rather than conflating new grain with the earlier halo threshold fix.
All nine enabled Release CTests pass (19.15 seconds), including the session golden,
proxy, RAW-analysis and spatial-session suites. All 38 Python grain tests pass.
No full Debug suite is claimed.

Final cache-lifetime refinement: projection caches now weakly identify their source,
so replacing the main field cache does not pin an obsolete full-size field. Final
audit `cpp_engine/out/build/tex01d-projection-weak-cache-audit-20261124/report.json`
completes thirty storage-sharing cache hits. Private bytes are 89346048 after source
preparation, 98119680 after projection, 98295808 after replacing the source BEFORE
replacing the old projected view, and 98299904 after projection replacement. The
intermediate snapshot confirms the old projection does not retain another source's
roughly 82 MiB of planes. Peak resident is 248991744 bytes during source generation;
this remains an observation with overlapping temporaries, not a global memory cap.
All nine final Release CTests pass again (15.95 seconds), including unchanged new
goldens after the ownership-only refinement. Desktop Release rebuilt successfully
with FIELD=ON / STRUCTURE=ON; installer is not rebuilt by this task.

Final desktop smoke: real NEF, Portra 800, custom grain strength 0 then 2.
`cpp_engine/out/build/tex01d-final-smoke-20261124/` retains throwaway settings/catalog,
script and both 1280x800 captures. Diagnostic log
`%LOCALAPPDATA%/Film Lab/Film Lab/Logs/film-lab-20261124-173856-2464.log` ends
`UISCRIPT DONE failures=0`; render completions precede both captures. Photo-only
ROI (260,103)-(952,566) mean absolute RGB difference is 1.01366/0.88183/1.12608
byte levels. Final grain-on photo pixels exactly match the earlier pre-weak-cache
smoke. The final capture was visually inspected and is nonblank. The PowerShell
process handle did not expose an exit code; script completion and render/capture
evidence, not an inferred exit 0, establish the smoke result. No real Lightroom
save-back or installer upgrade test was performed in this task.

Source-extent checks pass against actual full decodes for portrait CR2 in both
`developed_raw` and legacy `raw`, outdoor NEF in `developed_raw`, and portrait TIFF
in `rendered`. Portrait extent is 4320x6480; outdoor is 6048x4032. These do not prove
every camera-specific crop/aspect mode; special geometries remain an open check.

## Outdoor, Cache And Memory Checks

`test-outputs/tex01d-outdoor-integration-20261124/` completes in 210.247 seconds
with four full NEF exports, four previews and identical repeated warm-preview JPEGs.
All four TIFF hashes exactly match the pre-integration TEX-01C outdoor exports.
In default grain, hood residual deviation improves 4.552 -> 1.730 (fitted export
0.824); road 6.188 -> 2.868 (fitted export 1.398). This is improved, not exact parity.
Comparison and review sheets: `test-outputs/tex01d-outdoor-comparison-20261124.*`.

Separate source-field/projection stages confirm cached full-frame fields are reused.
Observed first projections are 170-186 ms; repeated projection stages 0.0004-0.0019
ms. These illustrate reuse, not stable latency guarantees on an active laptop.

`cpp_engine/out/build/tex01d-projection-audit-20261124/report.json` checks 4320x6480
to 683x1024 color projection, thirty identical-storage cache hits, then source/view
replacement at 6048x4032 to 1024x683. Source planes 86163456 bytes; retained view
8392704 bytes. Private usage rises 89321472 -> 98091008 after projection, and to
98283520 after replacement. Replacement peak resident 248983552 bytes includes
overlapping generation/cache lifetimes, not just the transient integral. This is a
single-caller observation, not a global multithreaded memory cap or leak proof.

Additional audit command (new output directory only):

```powershell
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_grain_structure_assay.exe --projection-audit NEW_DIRECTORY
```
