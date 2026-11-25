# Clipped Highlight Diagnosis V1

Approved scope: diagnose the night lamp before correcting it. Camera-to-film work
is paused. The native exposure audit remains reports-only by default. This adds
an explicit offline observation path; no production decoder, development setting,
stock, saved edit, installer, grain or halation behavior changes.

## Startup

From `D:/Codebases/DFEE`, using the active build and existing shared OCIO dependency:

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_exposure_audit
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_exposure_audit.exe --self-test
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/lamp-diagnosis-NEW --limit-mib 64 -- python tools/clipped_highlight_reference.py --output test-outputs/lamp-diagnosis-NEW
python tools/research_storage.py status
```

Use a new output directory. Input defaults to the read-only night RAW
`E:/new_raws/4592278954.raf` and existing night-region manifest; `--raw` and
`--regions` override these explicitly. Exact CFA tracing currently qualifies only
unrotated, integer X-Trans input with an explicit default crop. Other inputs fail
visibly rather than reporting approximate alignment as exact.

Native CLI remains backward compatible:

```text
dfee_exposure_audit ROOT RAW REGIONS_JSON NEW_OUTPUT [--dump-evidence] [--trace-clipped-highlight]
```

Do NOT use `--dump-evidence` for this 64 MiB session. The optional trace generates
only six selected 384-square crop sets, not full-frame maps. The Python producer
renders fixed -2/0/+2 view EV comparisons with pinned ACES, verifies the matrix
independently with NumPy, hashes inputs, and prunes its owned float crops after
verification. Native-scale PNGs, scalar samples, original CFA footprints and
provenance remain. Manual review is required separately from numeric completion.

## Diagnostic Contract

`dfee.exposure-audit.v1` receives the additive `clipped_highlight_trace` member only
when requested, schema `dfee.clipped-highlight-trace.v1`. Existing stages retain
their meaning. The wrapper emits `dfee.clipped-highlight-reference.v1` with pinned
view/config identity, hashes, per-point viewing outputs, comparisons and retention.
There is no API or shipping native dependency change.

The trace checks every cropped CFA site against LibRaw `raw2image_ex(0)`, records
actual margins and 6x6 phase, and requires output geometry to match exactly. It
uses LibRaw black subtraction on local CFA footprints, then compares those codes
with the real decode's pre-scale values. Read-only observers record before-scale,
scaled/pre-demosaic and post-demosaic integer values. The complete instrumented
replay must equal every existing full-size camera channel exactly. It verifies
RGB channel description, identity integer output LUT and no prior applied WB.
RAW plateau, metadata white, scale denominator and actual stage maxima remain
separate measurements, not interchangeable declarations of sensor saturation.

Samples are nearest to authored ROI centres in their declared decoded-ceiling
class, with deterministic row-major ties: all-ceiling core, partial-ceiling
boundary, non-ceiling surrounding light, red signal/sign and blue sky controls.
These labels are not recovered object spectra or proof of radiometric reliability.
A 6x6 local footprint is not the entire interpolation support and does not imply
three independently measured channels at one sensor site.

WB-only camera coordinates are an isolated diagnostic. The applied technical
matrix ALREADY includes WB: actual processing is `M * camera`, not
`M * (camera / camera_white)`. The cap comparison is independently
`M * min(camera, camera_white)` with no exposure ramp, tone or look. It is NOT
Adobe Camera Raw ground truth. The existing Adobe-compatible renderer additionally
contains those other operations, so its appearance is not an isolated cap test.

Authored neutral/colored exposure ramps use the same production technical
characterization function and actual selected profile, with known independent
channel clipping at one. Neutral expectations permit the existing rounded PCS
white residual, explicitly measured. Tone/look/baseline mutations must leave
technical output exactly unchanged. Synthetic exposures are not estimates of
the lamp's missing brightness or color. No reconstruction or whitening occurs.

## Source References

- [LibRaw 0.22.1 raw2image](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/preprocessing/raw2image.cpp): crop handling and X-Trans six-site alignment.
- [LibRaw 0.22.1 black correction](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/preprocessing/subtract_black.cpp) and [processing order](https://github.com/LibRaw/LibRaw/blob/0.22.1/src/postprocessing/dcraw_process.cpp).
- [darktable highlight reconstruction](https://docs.darktable.org/usermanual/5.6/en/module-reference/processing-modules/highlight-reconstruction/): channel clipping and WB can produce false color; simple clipping can discard valid information. This supports the mechanism, not calibration of this RAW.

Findings, the manual review decision and evidence availability are recorded in
`clipped-highlight-diagnosis-v1-findings.md` after the guarded run completes.
