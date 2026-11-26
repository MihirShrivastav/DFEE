# Implementation 04B: Material Readout And RAW Diagnostics

2026-11-26. Branch: `scene-analysis-v2`.

## Decision

**Accept the numerical boundary/readout as an explicitly authored diagnostic.
Hold photographic acceptance and app promotion.** The mapper's scoped benchmark
acceptance in [04A](implementation-04a.md) remains separate. Its supported lookup
domain is not evidence of recovered source spectra.

This completes the approved mapping/readout experiment, including actual RAW
review. It does not qualify a physical scanner, print chain or reversal projection.
Do not tune stock parameters to make these diagnostics attractive.

## Implementation

`material_diagnostic.hpp/.cpp` adds a checked producer result with explicit mapper,
source, exposure normalization, illumination and output-basis identity. A bounded
lookup, activated intensity floor, nonpositive Y or invalid exposure yields no
fabricated `FilmExposureInput`. Exact zero is explicit. This is a validator, not
a shipping native spectral mapper.

Samples carry a shared full-definition binding. Readout checks content, not just
revision text: material/process, record ordering, units, curves, reference, basis
and source evidence must agree. Independently created identical definitions remain
compatible. This binding is not a security signature.

The generic authored readout uses each material's own H/H_ref=1 reference:

```text
v_i = 0.18 * 10^(s * (D_i - D_ref,i)) * 2^viewEV
s = +1 for increasing density; -1 for decreasing density
```

It does not invert each curve, flatten all neutrals, balance each image or borrow
another film's palette. Film EV changes exposure before development; view EV
changes only positive coordinates. Unsupported density stays missing. The native
sample CLI accepts optional JSON probes, preserving its existing invocation.
Qualified perceptual features remain explicitly unavailable.

`tools/film_material_reference.py` reuses the pinned upstream mapper, shared venv
and full-resolution float-CFA technical handoff. It records the automatic
observed-plateau-else-nominal selection/evidence. Source RAWs are read-only; scene
input remains signed and immutable, with no intermediate Adobe-like rendering.

Each film uses its own sensitivity table, collapsed once to three records. Pixels
are mapped in bounded chunks without full-image wavelength tensors. Nominal tails
outside published sensitivity plots are assumed zero, not measured zero. One
fixed D50 white gain per record is followed by division by 0.18, so neutral scene
0.18 maps to H/H_ref=1. This is authored normalization, not film-plane calibration,
an illuminant-spectrum estimate or image-relative exposure placement.

E100's committed sensitivity fixture comes from pinned E-4000 page-4 vector plot
F009_0526AC, under E-6 / E.N.D.1.0 / 1/10 second conditions. Cubics use 256
subdivisions. The source plot/channel assignment was inspected: yellow-forming
response is blue-sensitive, magenta green-sensitive and cyan red-sensitive.
Six-decimal transcription is not measurement precision. Sensitivity and neutral
density use different test criteria; combining them into independent off-neutral
records remains an authored approximation.

Positive records are explicitly interpreted as linear ProPhoto/D50, converted to
linear sRGB, clipped for display and encoded once. No second ACES render. Negative
and above-one display coordinates are counted before clipping. Magenta/gray
checkerboard means **unavailable data**, not purple film color.

The runner completed a reports-only pass, then fixed -2/0/+2 Film EV comparisons
at 0 view EV: equal 1024-long-edge overviews and native-scale 384-square crops.
No exposure matching, whitening, tail extrapolation, halation, bloom or grain.
Technical highlight reconstruction retains its estimate/uncertainty provenance.

## Results

All-record support in overview pixels; percentages are rounded:

| RAW | Material | -2 Film EV | 0 Film EV | +2 Film EV |
| --- | --- | ---: | ---: | ---: |
| Night | Portra control | 59.24% | 98.80% | 99.25% |
| Night | E100 control | 7.38% | 55.61% | 97.85% |
| Reflective car | Portra control | 73.08% | 93.46% | 100.00% |
| Reflective car | E100 control | 46.28% | 73.13% | 93.46% |
| Lighthouse | Portra control | 95.79% | 99.96% | 100.00% |
| Lighthouse | E100 control | 71.44% | 95.87% | 99.96% |

The mapper supports 694,131 of 699,392 night-overview pixels (99.25%); 5,261
require forbidden coordinate bounding and remain unavailable. It supports all
699,392 overview pixels in each daylight case. Most additional material gaps at
lower exposure fall below published curve support, not mapper support.
The portrait is unsupported by float-CFA capture: no legacy fallback and no skin
qualification. Reports preserve the native rejection reason.

Each of six overview/material combinations also checks 36 exposures against
native development/readout, including actual mapped samples and fixed zero,
reference and extreme probes. Densities/positive values agree within absolute
and relative tolerance 2e-11, with exact agreement of support labels.

## Visual Review And Cause Limits

Inspected all six overviews, both native lamp comparisons, reflective chrome detail
and the E100 source plot. This document is the manual review record. The automated
report retains `not_visually_reviewed`; it was not rewritten to imply acceptance.

- **Negative control:** muted and compressed, including daylight sky/foliage.
  Its local output log-slope is 0.537/0.551/0.634 stops per input stop near the
  reference. This is derived directly as `s*log2(10)*dD/dEV`, not a complete positive
  print response. Missing low-exposure data cannot be judged as rendered blacks.
- **Reversal control:** steep (1.970/2.151/2.121 at the reference), with aggressive
  contrast, cyan chrome/sky and saturated red paint. At +2 EV in the reflective
  overview, 141,572 display components exceed one and 90,012 are negative before
  clipping. These are photographic diagnostic failures, not numerical test failures
  or evidence E100 intrinsically has this appearance.
- **Neutral drift:** equal record exposures do not remain neutral away from the
  one anchor. Portra's positive records at +2 EV are [0.38334,0.38793,0.43548],
  versus [0.18,0.18,0.18] at 0 EV. Independent curves plus one reference balance
  already create drift before display encoding; this is not qualified crossover.
- **Lamp:** pale-magenta in the negative diagnostic at 0 EV, clipping toward white
  at +2 EV. Reversal produces a different core color and loses core support at
  +2 EV. The established drift mechanism and stage ranges expose limitations but
  do not uniquely attribute this particular core's complete error. Pixel-level
  source/mapping/readout attribution remains open; no highlight fix is justified.
- **Spatial detail:** checkerboard holes/edge speckling mostly indicate support
  failure, not added glow. No spatial transport was added. Fine lamp/chrome color
  fringes remain questionable; upstream versus local-response causes are not closed.
- **Coverage:** sky, foliage, lamps, chrome and shadows inspected. Supported CFA
  skin remains missing. Visible input noise is not newly simulated film grain.

Contrast and non-reference neutral drift have demonstrated mechanisms. Not every
photographic color error is closed. Clipping the display cannot qualify the model.

## Validation And Retention

130 Python reference tests pass, including native/Python agreement, exposure
separation, input immutability, local independence, missingness and source mismatch.
Seven storage tests pass. All 11 active Release native test targets pass after
rebuilding the material reference/test targets. No dependency-related test skips.
Optional Colour plotting/PyMuPDF deprecation warnings remain visible.

- Initial support audit: `test-outputs/material-raw-domain-20261126`.
- Final statistics, native probes and 18 comparisons:
  `test-outputs/material-raw-views-20261126`.
- Final report SHA256:
  `a15b7c820b764f0a90a5d534f4c4d567a577b301a0e01e94743db4af386ff31c`.
- Source plot/audit: `test-outputs/e100-sensitivity-vectors-20261126`; its
  numerical transcription is committed as `e100_sensitivity_v1.json`.

Each RAW is decoded once per pass. Exact regenerable PFM proxies are pruned after
processing, with names/sizes/hashes in each case report: 37.51 MiB per corpus pass.
No source photo or active build was removed. Generated research totals 372.66 MiB
of 1 GiB; D: has 19.72 GiB free. Producers ran sequentially under 64 MiB session
budgets. Timing is recorded, not an acceptance gate on this shared laptop.

## Reproduction

From the repository root in PowerShell; use new producer output children:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_material_reference dfee_independent_material_tests
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/material-domain-review --limit-mib 64 -- $py tools/film_material_reference.py --output test-outputs/material-domain-review --reports-only
python tools/research_storage.py run --output test-outputs/material-views-review --limit-mib 64 -- $py tools/film_material_reference.py --output test-outputs/material-views-review
python tools/research_storage.py status
```

Native optional probes:
`dfee_material_reference.exe material.yaml new-report.json sample-probes.json`.
Probe JSON contains `basis`, nonempty `source_revision` and `samples` (relative
effective exposures). No endpoint, service or installer changes.

## Next Gate

Research/review a declared positive readout and curve-support policy before
changing material response or adding coupling. Compare maintained implementations
and required source data. Effective Status M/A records are not isolated dye
densities. Print/scan or reversal readout needs its own evidence and assumptions;
an authored alternative must remain labeled and must not silently renormalize
each image or neutral exposure. No custom solver or invented tails approved here.

Open: low-exposure support, off-neutral qualification, film-plane calibration,
signed-domain repair, supported skin and individual highlight/fringe attribution.
Do not reopen the rejected matrix/parked solver or compensate with stronger glow.
