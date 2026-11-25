# Offline RAW Headroom Reference V1

Approved experiment: [design and gates](raw-headroom-candidate-v1-plan.md).
This contract describes implemented research commands, not shipping APIs.
[Findings and integration decision](raw-headroom-reference-v1-findings.md).

## Decoder Contract

`RawReferenceMode::Existing`, `FixedScaledV1` and `DeferredNormalizationV1` are
explicit native research modes. Existing three/four-argument `decode_raw` calls
still choose the original path. There is no request/UI/saved-edit field that
selects the experiment. All modes share file decoding, crop, demosaic, memory-image
orientation and camera-profile characterization code.

Fixed modes disable automatic maximum adjustment. Deferred mode additionally
disables scale_colors and normalizes returned integer codes by the observed
black-corrected nominal maximum in float. It is not a floating-point demosaicer.
The decoder requires LibRaw 0.22.1, 16-bit output, an identity lookup across all
65536 codes, a valid denominator, no residual black fields and no declared prior
as-shot WB requiring unqualified inversion. Failures return a diagnostic rather
than an adjusted exposure or reconstructed highlight.

The optional `reference_decode` context uses `dfee.raw-reference-decode.v1`:
named mode, denominator, LUT verification, authored synthetic override (zero for
real RAWs), `above_one_is_storage_clipping=false`, and calibration unknown.
`decoded_maximum_codes` counts actual integer output-ceiling codes. Values above
reference white are counted separately and may be interpolation overshoot;
neither count alone proves sensor saturation or recovered scene exposure.

Fixed research modes also observe `before_pre_interpolate`: actual maxima of the
four integer image channels and processing extent. This read-only observation
supports distinguishing interpolation output from pre-demosaic code headroom.
The existing observation mode does not gain this extra stage, preserving its
previous contract and context comparisons.

`decode_bayer_reference` feeds authored 16-bit RGGB buffers through the SAME opened
decoder implementation using LibRaw open_bayer. It is limited to even 32..1024px
dimensions, known nominal white/black and matching storage. Its synthetic white
override updates both active and LibRaw's saved rawdata color metadata because
raw2image restores the latter. Real RAW levels are never overridden.

## Native Assay

Excluded-from-default-build target: `dfee_raw_headroom_reference`.

```text
dfee_raw_headroom_reference --self-test NEW_OUTPUT
dfee_raw_headroom_reference INPUT_RAW REGIONS_JSON NEW_OUTPUT LONG_EDGE
dfee_raw_headroom_reference --stage-audit INPUT_RAW NEW_OUTPUT
```

All output directories must be new. Long edge is 256..1536. Region JSON is a
dictionary of at most five safe alphanumeric/underscore labels and normalized
`[left,top,right,bottom]` bounds. Native crops are centered on those boxes and
bounded to 384px without resizing; full source rectangles are recorded.

Three-mode evaluation retains full-resolution camera statistics and paired
differences, exact camera fingerprints, context, signed technical matrices,
AREA proxies, named native crops and the maximum-difference crop. Quantile upper
bounds use full-resolution histogram bins of width 1/65536 with explicit overflow;
they are not exact sorted quantiles. A changed-channel count above one output unit
is descriptive, not a photographic acceptance threshold. At most two decoded
camera fields are retained for pairwise comparisons; temporary technical transform
buffers can add memory. The 192 MiB limit is disk-artifact storage, not RAM.

Schemas: `dfee.raw-headroom-synthetic.v1`, `dfee.raw-headroom-input.v1`,
`dfee.raw-headroom-stage-audit.v1`. None masquerades as the prior HAL adapter schema.
The stage-audit command produces compact JSON only, including a full camera
fingerprint for comparison with a previously rendered candidate.

## Viewing And Retention

`tools/raw_headroom_reference.py` supports one RAW or `baseline_smoke_v1`, using
the existing four read-only sources and shared pinned OCIO installation. Cases
run sequentially. It verifies equal geometry, technical matrices and fixed-mode
denominators, then makes ACES comparisons at view -2/0/+2 EV with scene EV zero.
The underlying scene buffers are hash-checked unchanged. No brightness matching,
white-core replacement, film, grain, halation or bloom is applied.

When available, `--control-evidence` verifies the existing full-camera fingerprint
against the previous exposure audit. Missing/unmatched evidence is not reported
as a successful historical-invariance check. Aggregate status is numerical
completion only; its default decision is HOLD pending separate actual-image review.

Reports: `dfee.raw-headroom-reference.v1`, `dfee.raw-headroom-case.v1`.
Float PFM proxies/crops are exact-roundtrip checked, then pruned after encoded
comparisons are written and validated. The explicit file list is containment,
link, size and duplicate checked before deletion; SHA-256 retention manifests
remain alongside context/reports. Reviewed PNGs and compact JSON remain available.
No broad deletion, RAW copies, cloned builds or new dependencies are involved.

## Startup And Tests

Run from the repository root, using a new output child each time:

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_raw_headroom_reference
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/headroom-new --limit-mib 192 -- python tools/raw_headroom_reference.py --corpus baseline_smoke_v1 --output test-outputs/headroom-new
python tools/research_storage.py status
```

Replace `--corpus baseline_smoke_v1` with `--raw 'E:/new_raws/4592278954.raf'` for
single-RAW mode. `--raw-root`, `--native`, `--control-evidence`, and long edge
1024/1536 are explicit controls. Existing output paths are rejected.

```powershell
python tools/research_storage.py run --output test-outputs/headroom-synthetic-new --limit-mib 4 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_raw_headroom_reference.exe --self-test test-outputs/headroom-synthetic-new
python tools/research_storage.py run --output test-outputs/headroom-unit-new --limit-mib 4 -- python tests/test_raw_headroom_reference.py --output test-outputs/headroom-unit-new
python tools/research_storage.py run --output test-outputs/headroom-stage-new --limit-mib 4 -- cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_raw_headroom_reference.exe --stage-audit E:/new_raws/4592278954.raf test-outputs/headroom-stage-new
```

App startup, current defaults, saved edits and installer behavior are unchanged.
