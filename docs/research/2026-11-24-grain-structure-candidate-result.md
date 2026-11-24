# TEX-01C Candidate Result

2026-11-24. Branch `scene-analysis-v2`. Implementation `362e04a`.
Original run status: **PARKED / UNQUALIFIED / STRUCTURAL DEFAULT OFF**. Fixed warm-timing gates failed.
No model retuning or qualification rerun. Existing shipping grain stays enabled
through the reusable legacy field. [Frozen contract](grain-structure-candidate-v1-contract.md).

Superseded development/release decision: the user explicitly requests integration
of the improved model and accepts timing as non-blocking on their actively used
laptop. TEX-01D preserves these original failed results, fixes preview sampling,
checks cache/memory/correctness and enables the new structure. See the
[current integration account](2026-11-24-grain-integration.md); do not treat the
historical PARKED status below as an instruction to abandon this implementation.

## Complete Cost Qualification

Preserved current production reference binary before candidate build. Fresh
reference corpus COMPLETE in 257.235 seconds: all 344 rows / 24 fixtures / 80 cold /
240 warm samples; all 24 fixture hashes exactly match the prior legacy baseline.
Candidate COMPLETE in 208.541 seconds with the SAME corpus, counts, single-thread
policy and 900-second deadline. No competing build/native assay during either run.
All grain-off, distinct-seed and warm determinism checks pass within the corpus.
All 24 candidate fixtures intentionally differ; this is not extraction parity.

All eight cold gates and five of eight warm gates pass. Three failed warm gates:

| Geometry / Color | Reference p95 ms | Candidate p95 ms | Allowed ms | Excess ms |
| --- | ---: | ---: | ---: | ---: |
| 512x512 color | 20.6423 | 26.8914 | 21.674415 | 5.216985 |
| 2048x2048 color | 334.1516 | 366.9117 | 350.859180 | 16.052520 |
| 2304x2176 mono | 461.0628 | 684.4553 | 484.115940 | 200.339360 |

Other cases are sometimes substantially faster, and total run time is lower. This
does not cancel a failed case, prove a general speedup or establish the cause of a
warm miss. The application loop is unchanged; these sequential host measurements
cannot distinguish host variability from data/code-layout effects. Do not attribute
the failure to convolution alone: warm calls reuse the cached field. No profiler
causal evidence or repeated-timing study was collected, and none is inferred.

Cumulative process peak growth -389120 bytes (396627968 -> 396238848) passes the
unchanged 2 MiB allowance. Negative growth is only an observation. The COST-only
wrapper retains `exact_fixtures=false` and the unchanged extraction comparison's
failed verdict; its separate `cost_passed=false` records the timing failure.

Artifacts (ignored):

- `cpp_engine/out/build/tex01c-reference-20261124/`.
- `cpp_engine/out/build/tex01c-candidate-20261124/`.
- `cpp_engine/out/build/tex01c-cost-20261124.json`.

Reference report SHA-256:
`406edfc06b62552faa765bb00bb6a412cdff73ae3847e4624457ff80f349d046`.
Candidate report SHA-256:
`c3fc753d9cc94368de83ca4e875469921a2e81cf6596ff8415124df34230e0ab`.

## Memory And Functional Checks

Matched existing legacy and candidate memory assay executables, one/two calling
threads, same compute-thread policy. All four processes finish and every matched
startup/frame/cache-replacement/cache-only/thread-exit private/resident/peak growth
is below 2 MiB; largest positive matched growth is 40960 bytes. Full audit 8.594 seconds, preserved under
`cpp_engine/out/build/tex01c-memory-20261124/`. Plane capacity remains mono
28721152 bytes / color 86163456 bytes; arbitrary retained handles/thread counts
remain outside that single-field bound.

Candidate native Release build, direct spatial tests and assay self-test pass.
Eight scoped Release CTests pass in 6.33 seconds. Only `dfee_session_tests` legacy
appearance goldens are excluded: no new goldens were recorded for an unaccepted
candidate. Grain-off, mean/variance, mono behavior, invalid inputs, repeatability,
full/ROI/tile boundaries, ownership/thread lifetime and zero/epsilon/one roughness
checks pass. All 36 Python runner tests pass. Default golden verification is a
separate required restoration check, not implied by this scoped result.

Scoped candidate Debug spatial build/test also passes (48.11 seconds). No full
Debug result is claimed; legacy TEST-01 remains a separate concern.
Mean/variance above refers to the new THROWING field checks, not a claim that all
legacy assert-based core invariants execute in Release. Independently measured
flat linear-0.18 luma residual means over all 24 portrait probes have maximum
absolute value 0.00004502; this is one flat level, not every tone/exposure.

## Portrait And Outdoor Evidence

Portrait run `test-outputs/tex01c-portrait-candidate-20261124/` completes in
152.693 seconds, native exit 0. All 24 fixed-seed probes, four 4320x6480 TIFFs,
35 16-bit PNGs and four native JPEG previews independently validate; 43 files
hashed. Native report explicitly identifies `tex01c_candidate`. Grain-off TIFF
is byte-for-byte identical to the previous legacy portrait export.

Means across three seeds at strength 0.3 / roughness 0.5:

| Size | Candidate Sigma-4 Variance Ratio | Legacy Ratio | Candidate Flat Luma Stddev |
| --- | ---: | ---: | ---: |
| 0.48 | 0.003385 | 0.092931 | 0.017070 |
| 1.0 | 0.005146 | 0.280187 | 0.017072 |
| 1.5 | 0.006845 | 0.447822 | 0.017072 |

The broadness ratio drops sharply while total variation stays comparable, not
simply weaker. Actual lossless shipping-export crops of cheek, forehead and red
background show much less cloudy mottling. Grain remains fine as size rises.
The new band-pass structure also yields negative correlation at some lags; lower
broadness alone is NOT proof of realistic film. Whether the finer, more uniform
appearance and reduced size response are desirable still needs visual acceptance.
No measured Portra calibration, new stock values or physical-particle claim.

Comparison sheets under the portrait `review/` directory:
`legacy_vs_candidate_background.png`, `legacy_vs_candidate_cheek.png`,
`legacy_vs_candidate_forehead.png`. These are labeled 8-bit 100% viewing copies,
not measurement masters. The original 16-bit images remain unchanged.

Outdoor candidate run `test-outputs/tex01c-outdoor-candidate-20261124/` completes
in 192.709 seconds on `E:/new_raws/0905196799.nef`, `developed_raw`, Portra 800.
All four 6048x4032 16-bit TIFFs and four 1024-edge JPEG previews validate and are
hashed. Default preview visually renders the red car, foliage and fine detail;
this is not a desktop UI test or an export-performance qualification. Individual
export times were 23.402 / 26.050 / 27.400 / 97.707 seconds. Later host inspection
found unrelated activity; the timing spread is not attributed solely to grain.

## Preview-Scale Blocker

The candidate portrait native preview looks grainier than the full export fitted
to the same 683x1024 view. A diagnostic compares on-minus-off decoded RGB luma
residuals in the smooth background crop `(538,174,632,268)` of each view. The
full TIFF is converted to RGB8 and resized with Pillow Lanczos for this DISPLAY
comparison, not used as a linear/16-bit measurement master.

| Setting | Native JPEG Preview Residual Stddev | Fitted Export Residual Stddev |
| --- | ---: | ---: |
| Default | 4.965 byte levels | 0.556 byte levels |
| Size 1.5 | 4.532 byte levels | 0.711 byte levels |

JPEG quantization/compression, source resolution and resizing affect this assay;
it does not measure exact integrated film variance or prove pixel equivalence.
Nevertheless, the visible disparity and large residual difference block an
enablement claim. See `review/preview_vs_fitted_export.png`.
The fine kernel's 0.30-pixel minimum and generation independently at each render
geometry do not establish source-pixel integration. Source review suggests a
sampling/footprint issue; no causal patch or arbitrary-zoom adapter is implemented.
Legacy outdoor run `test-outputs/tex01c-outdoor-legacy-20261124/` also completes,
native exit 0, 100.567 seconds; all eight TIFF/preview files independently validate.
Its grain-off TIFF is byte-identical to the outdoor candidate's. Smooth hood crop
`(390,215,470,250)` and textured road crop `(100,300,180,360)` in 1024x683 views
show an inherited visibility gap which the candidate accentuates:

| Default Setting / Region | Legacy Preview / Fit Stddev | Candidate Preview / Fit Stddev |
| --- | ---: | ---: |
| Hood | 4.455 / 2.142 | 4.552 / 0.824 |
| Road | 6.193 / 3.943 | 6.188 / 1.398 |

Same display/JPEG caveats apply; no exact integrated-variance claim. Full-resolution
hood/road crop sheets under the candidate outdoor `review/` show that fine detail
remains visible, while the hood's coarse mottling is replaced by finer stippling.
This may still look too uniform/pitted and has not been accepted as realistic film.
Preview/export integration therefore deserves its OWN review before more tuning.

## Restoration And Evidence Integrity

Normal native cache restored to reusable field ON / structural candidate OFF;
Release targets and diagnostic tool rebuilt. All nine default Release CTests pass,
including legacy appearance goldens, in 25.38 seconds. No golden or assertion was
changed. Desktop was NOT rebuilt; its existing legacy-grain executable is unchanged,
and the new structural option remains unset/default OFF in its separate cache.
Installer unchanged. The candidate Release spatial/structure/memory executables
are preserved under distinct names beside their dependency DLLs; scoped Debug
verification above refers to the candidate binary built before cache restoration.

All native report/image hashes were independently rechecked against manifests:
43 portrait candidate, eight outdoor candidate and eight outdoor legacy files.
The diagnostic now distinguishes full portrait scope from export-only scope and
rejects mismatched scope; original 39-file diagnostic artifacts remain readable.
Parent report hashes preserve actual source versions used, not rewritten history.

Additional SHA-256 evidence:

- Cost comparison: `4e0de85039c7a3dc467623a009483cfa5f41231deacfeb54d576314ec56df0b5`.
- Memory report: `ec3ad2c495c3505f3defc840c68d22f9efc715381d9711008d59ddc66d84d588`.
- Portrait report: `cc3e21615bb21c5afc6173dba7486d3be66e989888deda8a4fe17fe593899101`.
- Outdoor candidate: `c13494c5d0e6762d6f6a7d5bad2dc109c27f35b9397f6d7ed076cf96a07358cc`.
- Outdoor legacy: `2c3ca04567998781db00d04fae0ffea5661ee850e68ad87de3ac5aca4786eed5`.

## Decision

Timing and scale findings exercise the stop rule: keep this one candidate PARKED,
isolated and unqualified. Declared evidence collection is now complete. Do not enable
it, weaken budgets, silently alter saved looks or rerun until a passing sample
appears. A future timing-method/profiler review is a separate explicitly approved
task, not a reason to continue this model-tuning loop. Prioritize a separate review
of grain source coordinates and preview/export sampling before more appearance
tuning; do not automatically implement a new sampling engine. Density-conditioned grain,
HAL-02 and the PARKED spectral route retain their separate status.
