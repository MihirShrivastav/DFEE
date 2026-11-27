# Camera Color Review 01

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Decision: **accept inverse-ColorMatrix/Bradford as the next offline baseline
candidate; reject bounded DCP as scene-referred input; hold app promotion**.

This is the approved follow-up to [the flower diagnosis](raw-color-baseline-diagnosis-01.md).
The [versioned stage contract](camera-color-stage-v1.md) records the implementation
and native handoff still required. No film recipe, RAW source, saved edit, app
default, grain, halation or installer changed.

## Experiment

Decode each supported RAW once through the active full-size technical producer,
with the existing explicit auto highlight policy. Compare identical observations:

1. Current matrix-only camera characterization.
2. Matrix plus documented bounded DCP HueSat correction, without creative look/tone.
3. Standard inverse ColorMatrix/Bradford, with no table, clipping or creative look.

All routes use the same unchanged pinned ACES display processor. Compare at zero
and an explicit authored input placement, not fitted/matched brightness. Native
pixel-scale crops are also evaluated. No stock-specific tuning or image-name rule
is added to the color stage.

| Case | Camera | Placement | Photographic finding |
| --- | --- | ---: | --- |
| Flower | Panasonic DC-G99 | +2 EV | Both alternatives restore red/yellow petals, foliage and sky; inverse matrix no longer has the original bleached palette. |
| Canon car interior | Canon EOS 6D | +1 EV | Red upholstery remains strong; pink specular/wiper patches persist in both matrix routes. Their correctness is not established. |
| Portrait | Nikon D7000 | +1 EV | Smaller route differences; no reason to impose the flower's large saturation correction globally. This DCP has no HueSat tables. |
| Mountain landscape | Sony ILCE-7M3 | +1 EV | Both alternatives restore foliage color; inverse route retains HDR cloud information instead of clipping it upstream. |
| Night signals | Fujifilm X-Pro1 | +1 EV | No new broad color wash observed; lamp remains a clipped/uncertain source. Native crop shows the core/edge limitation; it is not declared solved. |
| Reflective red car | Nikon Z5_2 | +2 EV | Stronger red body color, with visible chrome detail; no claim of calibrated hue accuracy or recovered highlight brightness. |
| Daylight lighthouse | Nikon Z 9 | +2 EV | Less gray sky/landscape while the white structure stays broadly neutral; nominal zero-EV image is still dark. |

Inspected all seven overview grids plus native petal, lamp, Canon wiper and chrome
crops. Dark zero-EV images are diagnostics, not accepted final photographic tone.
No local-contrast or spatial effect was introduced. Existing pink speculars and
uncertain lamp colors are retained as open issues, not concealed by whitening.

The first batch reached the flower, then rejected the old Canon `0J5A9961.cr2`
as non-CFA sRAW. A read-only inspection of files already present found the
full-resolution Bayer `_MG_2862.CR2`; it supplies Canon coverage in the second
batch. This is a different photograph, not a claim that the pink portrait/sRAW
path now works. No new decoder, fixture copy or user upload request.

## Numerical Findings

For seven real-image input contexts:

- Inverse-route exposure scaling error at +2 EV: exactly zero in these controls.
- Worst matrix round-trip absolute error: 4.45e-16 (rounded upper bound).
- Worst normalized camera-neutral XYZ error: 2.29e-8; relative WB/white adaptation
  is consistent, not proof of measured camera radiometry.
- Exact black preserved. Signed and above-one coordinates remain available.
- Final stage matrices replay against the photographed candidate with zero change.

The bounded DCP reference clips real technical data before film:

| Overview | Negative channel values clipped | Above-one channel values clipped | Value-ceiling pixels after correction |
| --- | ---: | ---: | ---: |
| Flower | 0 | 0 | 0 |
| Canon interior | 0 | 53,079 | 24,857 |
| Nikon portrait | 0 | 0 | 0 |
| Sony landscape | 0 | 321,306 | 3,927 |
| Fuji night | 5,262 | 13,580 | 2,894 |
| Reflective car | 0 | 323 | 39 |
| Lighthouse | 0 | 0 | 0 |

These are channel/pixel counts at the 1024-edge proxy, not full-resolution counts
or proof of physical sensor saturation. Bounded DCP fails exposure homogeneity in
the stress controls because clipping is part of that standard rendering domain.
It is not an invalid photographic renderer; it is unsuitable as our unclipped
film-exposure input. A novel signed/HDR table extension is not approved or needed
to proceed with the established linear alternative.

All present nonempty corpus HueSat maps are 90x30x1. Value-dependent and encoded
tables are additionally tested synthetically, not falsely claimed real-photo coverage.
Nonlinear table correction is applied after overview reduction and independently
on native crops; this is not evidence that LUT rendering commutes with downsampling.
The selected linear matrix path has a separate AREA-commutation test.

## Delivery And Remaining Work

Implemented reusable offline camera-color stage, structured DCP audit/interpolation,
seven-case guarded runner, retained-report replay and explicit analysis invalidation.
The original source buffer/context stay distinct from corrected data. Excluding
creative Adobe looks does not require accepting an inadequately qualified camera
characterization, nor does correction mean reproducing Lightroom appearance.

The next bounded implementation batch is:

1. Native offline route selection with direct camera-to-working computation;
   preserve existing defaults and source reliability evidence.
2. Rebuild the scene input and rich analysis on corrected pixels, with a new
   revision/provenance. Do not attach old matrix-only analysis to new color data.
3. Rerender the unchanged Portra/curve controls to isolate input improvement.
4. Reassess explicit placement and tone/viewing before palette tuning. ACES remains
   a controlled viewing reference; this study neither proves its appearance ideal
   nor selects a replacement. Keep uncertain highlights and Canon sRAW separately open.

No scene-aware color solver, saturation fudge, JPEG fitting or automatic exposure
matching is introduced. No claim of exact Portra color or recovered spectra.

## Validation

146 Python tests passed: 125 shared-venv regression tests, 18 camera-stage/runner
tests and three existing host profile-audit tests. Covers baseline, exposure audit,
storage guards, scene/film handoffs, halation reference, curve and Portra controls.
All 11 active-build native CTest targets pass; no native implementation changed.
One initial test command named a nonexistent module; the corrected command includes
the actual scene/film pipeline suite and passes. No tests were skipped for conflicts.
No dependency installations, duplicate environments or builds were created.

## Reproduction

From `D:/Codebases/DFEE` with the existing host Python (tifffile/SciPy/OpenCV plus
the verified shared OCIO and Colour dependencies loaded by the runner):

```powershell
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/camera-color-NEW --limit-mib 128 -- python tools/camera_color_reference.py --output test-outputs/camera-color-NEW
python -m unittest discover -s tests -p 'test_camera_color*.py'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
```

Optional `--cases` selects unique named corpus cases. Report schema:
`dfee.camera-color-reference.v1`. `--replay REPORT [REPORT ...]` writes a compact
`dfee.camera-color-contract-review.v1` report without new RAW decodes; use a new
output path and a 2 MiB guarded budget. Example retained source reports:

```powershell
python tools/research_storage.py run --output test-outputs/camera-replay-NEW --limit-mib 2 -- python tools/camera_color_reference.py --output test-outputs/camera-replay-NEW --replay test-outputs/camera-color-seven-20261127/report.json test-outputs/camera-color-six-20261127/report.json
```

No server endpoint, service startup or shipping dependency changed.

## Retention

- `camera-color-seven-20261127`: first batch status **failed** at the unsupported
  Canon sRAW; completed flower comparisons are retained and explicitly included.
- `camera-color-six-20261127`: remaining six cases completed in 185.74 seconds.
  No timing acceptance gate; the laptop may be in concurrent use.
- `camera-color-contracts-final-20261127`: authoritative final contract/matrix
  replay for all seven cases. Earlier `camera-color-contracts-20261127` remains a
  small historical metadata-only replay, not another rendered corpus.

Keep each case's overview grid, native crop grid and inverse-route overview,
plus metadata/commands. All regenerable PFMs were pruned immediately after case
validation. After inspecting the cleanup plan, removed 14 redundant standalone
baseline/sRGB diagnostic images (29.68 MiB), only direct files in this turn's
two known run folders, with link/ancestry checks. No recursive deletion, ownership
allowlist expansion, source deletion or reference rebaselining.
Final generated aggregate: 877.37 MiB; D: free 18.73 GiB, within the 1 GiB/5 GiB rules.

## Sources And Reuse

- [Adobe DNG reference implementation](https://android.googlesource.com/platform/external/dng_sdk.git/+/master/source/dng_reference.cpp):
  bounded camera rendering and HueSat mapping semantics; reviewed, not copied.
- [Adobe-authored DNG specification](https://www.kronometric.org/phot/processing/DNG/dng_spec_1.4.0.0.pdf),
  camera-to-XYZ and HSV mapping: established forward/inverse alternatives,
  white adaptation, table order and value/saturation limits.
- [SciPy RegularGridInterpolator](https://docs.scipy.org/doc/scipy/reference/generated/scipy.interpolate.RegularGridInterpolator.html):
  reuse linear interpolation, no custom LUT solver.

The maintained dependency versions actually loaded are recorded in each report;
the research does not add an Adobe SDK binary or copy profile tables into shipping assets.
