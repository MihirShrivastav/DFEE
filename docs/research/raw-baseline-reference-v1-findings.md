# BASE-01A Findings And Decision

2026-11-25. Branch: `scene-analysis-v2`.

**Accept the offline reference implementation. Hold the photographic default and
production/film integration pending exposure-placement and input-reliability work.**
This is a controlled measurement/viewing foundation, not a calibrated camera
developer or accepted finished photographic look.

## Implemented And Tested

[Contract and commands](raw-baseline-reference-v1-contract.md). The existing
full-size technical RAW path is reused, with additive full-resolution statistics.
No decoder, profile, stock, film response, saved edit, app UI, halation, grain,
installer or native shipping dependency changed.

OpenColorIO 2.6.0's pinned wheel hash was verified before installation. Its 12.73 MiB
installation is only under the active build; the idempotent installer re-verifies
version/location/provenance. No global Python, new environment or external LUT pack.
Exact config/display/view identifiers and config/processor fingerprints are reported.

- **21 baseline Python tests pass:** actual OCIO processor; independently derived
  AP0 primaries/white matrix; independent per-pixel
  cone-response conversion; neutral adaptation; signed/HDR round-trip; exact black;
  exposure scaling; source immutability; encoding once; failure recording; retention.
- **44 existing Python tests pass:** exposure audit 7, storage guard 7, halation
  reference 22, halation inspector 8. Expected storage-termination errors in its
  tests are not evaluation failures.
- **Nine Release CTests pass**, including technical look/tone independence and
  density/session regressions, 49.69 seconds. No tolerances or goldens changed.
- Four real RAW evaluations complete at 1536px after full-size decode; the night
  also completes at 2048px. Every case verifies the scene SHA-256 unchanged by views.
- Single-RAW CLI is separately exercised at 1024px with scene EV +1 and view EV -1,
  verifying that explicit placement and display controls remain separate end to end.

The initial evaluation failed on OpenCV 5's uint8-only caption drawing. It remains
failed, NOT acceptance evidence. Captions now use a separate uint8 strip, keeping
image samples float until final quantization; a regression test covers this. All
accepted real-image results use `test-outputs/base01-reference-final`.

## Measurements

Synthetic AP0 neutral adaptation max error: `2.22e-16`. Matrix round-trip max
error: `5.33e-15`. Equal linear RGB 0 / .18 / 1 / 4 maps approximately to encoded
RGB 0 / .34919 / .70668 / .89987 in the pinned reference. These are viewing anchors,
not measured camera middle-gray placement.

Full-resolution technical input, before any viewing:

| Source | Minimum | Maximum | Negative channels | Channels above 1 |
| --- | ---: | ---: | ---: | ---: |
| Night RAF | -.193167 | 1.879725 | 336,686 | 254,584 |
| Portrait CR2 | 0 | 1.300296 | 0 | 597 |
| Reflective NEF | 0 | 1.415519 | 0 | 24,019 |
| Lighthouse NEF | .000166 | 1.175638 | 0 | 267 |

Signed/above-one coordinates survive characterization. They do NOT establish
original sensor headroom or nonnegative film-band energy. Full-resolution and
proxy extrema/counts differ and are reported separately, not substituted.

Full-camera/proxy AREA mean errors are below `3.5e-8` absolute per channel.
Halving the technical proxy preserves its mean to below `4e-15`. Display viewing
and reduction do not commute; normalized encoded-display differences are:

| Source | Mean absolute order difference | P99 difference |
| --- | ---: | ---: |
| Night | .000612 | .006803 |
| Portrait | .000273 | .004239 |
| Reflections | .001284 | .014651 |
| Lighthouse | .000159 | .002514 |

These are not exposure errors or perceptual calibration scores. Fine reflections
produce larger differences; exact preview/export parity is not established.

Night 1536 versus 2048: mean scene-channel differences `5.49e-8`, `3.21e-8`,
`4.52e-8` absolute; spatial scene-field relative L1 **2.2328%** after resampling.
Encoded display MAE **.001636**, P99 **.011855**, about .42 and 3.02 8-bit codes.
Consistent means do not imply identical fine detail or full-resolution parity.
Neither result justifies preview-specific gain or a golden rebaseline.

## Actual Image Review

Opened all four scene overviews, the night lamp at both resolutions, the portrait
forehead and reflective chrome. Rows are fixed view EV -2/0/+2; left is the clipped
technical sRGB diagnostic, right ACES. Scene EV remains zero; no exposure matching.

- **Portrait:** correct orientation and recognisable skin/fabric variation. At +2
  view EV, ACES retains forehead texture more gently than the clipped diagnostic.
  At zero EV it remains dark/more contrasty; not an accepted photographic default.
- **Car/chrome:** fine reflections remain, with darker/more saturated red under
  ACES. +2 EV demonstrates different highlight compression, not a calibrated gain
  recommendation. No new spatial glow, detached outline or filtering rim.
- **Lighthouse:** correct geometry, sky and tower detail. Zero-EV foreground stays
  dark. The +2 view aids inspection, but a white tower/frame median is not a known-
  exposure gray-card measurement.
- **Night:** a flat magenta/pink lamp core persists in both resolutions, including
  -2 EV. It is present in the technical diagnostic before ACES. Increasing view EV
  does not establish its original color/brightness. No source whitening was used.

### Darkness And Contrast By Stage

1. Technical RAW uses relative decoder/profile scale without Adobe development
   exposure offsets or tone/look processing. Zero experimental EV is not yet a
   camera-calibrated photographic middle-gray placement.
2. The old diagnostic applies clipped display conversion, not scene-to-display
   highlight mapping. It can appear flatter while clipping detail; it is not log.
3. The identified ACES tone/color-volume transform shapes shadows/midtones. Its
   .18 neutral displays near .349 encoded, versus about .461 for simple sRGB
   encoding. That explains part of the darker appearance, not a reason to re-fit
   the matrix or ACES to Lightroom brightness.

This identifies display behavior and the missing exposure convention, not the
unique physical cause of every dark area. The earlier source plateau and technical
WB/profile treatment both matter to the lamp; neither supplies missing radiance
or spectrum. Controlled known-light captures remain unavailable.

## Evidence And Storage

Reports: `test-outputs/base01-reference-final/report.json` and its `night`,
`portrait`, `reflective`, `lighthouse`, `night_2048` case reports. Test metrics:
`test-outputs/base01-unit-release/report.json`. Manual decision:
[review record](raw-baseline-reference-v1-review.json).

Eight reviewed comparisons remain in `test-outputs/_retained/base01-reviewed/`:
`night_overview.png`, `night_lamp.png`, `night_2048_lamp.png`,
`portrait_overview.png`, `portrait_forehead.png`, `reflective_overview.png`,
`reflective_chrome.png`, `lighthouse_overview.png`. Its `retention.json` maps original
paths to retained names, SHA-256 and sizes; copies were hash-verified before pruning.

Corpus peak: **123.63 MiB**, within 192 MiB. Cases were sequential; only both night
proxies coexisted for convergence. Exact owned proxy paths were validated and
non-recursively pruned, with per-input retention manifests. After visual review,
the established cleanup script was dry-run, its 18 exact targets reviewed, then
applied to failed-run proxies and redundant PNGs. Manifest:
`_retained/cleanup-20261125-163042-450/cleanup-manifest.json`.
The separately completed single-RAW smoke report is retained at
`test-outputs/base01-single-smoke/report.json`; its two duplicate diagnostic PNGs
were dry-run/reviewed and pruned under
`_retained/cleanup-20261125-163605-294/cleanup-manifest.json`.

**Proxy PFM/TIFFs and original PNG paths referenced by reports are pruned.** Use
the retained paths above. Reproducing numerical proxy analysis needs a fresh guarded
run from read-only originals. JSON/context and failed-run status remain preserved.

Research storage started at 108.56 MiB and finishes at 123.66 MiB, with 20.71 GiB
free on D:. The separately bounded shared dependency occupies 12.73 MiB in the
active build. No build clones, RAW copies, duplicate environments or C: bulk files.
Case times 11.12..26.34 seconds are informational, not acceptance gates.

## Next Gate

BASE-01A is complete as an offline reference. **Do not promote its zero-EV
appearance to the app or begin stock tuning against it.**

Next bounded segment: audit camera exposure placement and reliability before
qualifying film-layer conversion. Compare declared RAW/DNG exposure and LibRaw
normalization/WB conventions; distinguish avoidable processing loss from the night
plateau; establish an explicit operational reference with honest uncertainty.
Do not infer absolute lux-seconds from EXIF/scene averages, fit per-image brightness
to Lightroom, or claim saturated-color reconstruction.

Then BASE-01B may qualify effective film records and separate negative/reversal
readouts. Retain density infrastructure and HAL-03 transport; the failed matrix
remains rejected, the spectral solver parked, and grain separate.
