# Implementation 09: E100 Curve Candidate And Portra 800

Date: 2026-11-26. Branch: `scene-analysis-v2`. Offline only; shipping renderer,
profiles, saved edits, grain, bloom, halation and installer remain unchanged.

## Outcome

- Implemented a bounded E100 monotone candidate using an established library.
  It removes the diagnosed numerical reversals without changing the reference
  exposure or optical origin. Original curves remain the default comparator.
- Added Portra 800's own processed material and an explicit negative-to-paper
  reference. Produced actual daylight, night and genuine full-RAW portrait renders.
- **Accept E100's scoped correction candidate for offline use. Retain Portra 800
  as a conditional visual comparator; hold full spectral/stock calibration and
  app promotion.** Missing spectral support is not silently repaired.

## E100: Method And Boundaries

Compared endpoint holds, cumulative extrema and standard isotonic regression.
Endpoint holds do not remove interior reversals; cumulative extrema impose a
one-sided bias rather than minimizing deviation. Selected SciPy's existing
[decreasing isotonic regression/PAVA](https://docs.scipy.org/doc/scipy-1.17.0/reference/generated/scipy.optimize.isotonic_regression.html),
already in the pinned 1.17.1 research environment. No new solver or dependency.

`corrected_e100()` inserts the existing linearly interpolated logH=0 reference
point, runs decreasing PAVA independently on either side, and bounds each side
against that fixed anchor. Original grid samples have equal weights; these are
authored numerical weights, not measurement precision. The candidate retains
linear development interpolation, original spectral basis/base, sensitivity,
support and **original curve minimum**. Recomputing the minimum would silently
change all optical amounts and the reference, so it is explicitly avoided.

Declared maximum correction: 0.02 processed curve units. Actual maximum is
0.00155369. A distinct `dfee.e100-anchor-isotonic.v1` fingerprint binds the derived
grid/curves/origin to the source basis. Vendor files and source fixtures are not
edited; original metadata/attribution remains. This is an authored numerical
quality candidate, not a new measured film response or recovered chemistry.

Results:

| Control | Original | Candidate |
| --- | ---: | ---: |
| Increasing processed curve steps | 180 | 0 |
| Dense neutral Y-decrease steps | 86 | 0 |
| Supported atlas controls | 3,676 | 3,676 |
| Change at unit neutral reference | Baseline | 0 in the reference control |

Across supported atlas controls, maximum amount change is 0.00155263 and maximum
XYZ component change 0.00306121. The matched actual night comparison at 0 film EV
has maximum encoded change 4.08e-6 in the overview and 8.00e-6 in the selected sign
crop; the lamp crop differs only at floating-point noise. Inspected overview and
native comparisons: visually negligible, no new glow/rims or obvious cast.
This photo check is scoped to this source/setting, not all exposures or cameras.

`SceneFilmPipeline(curve_policy="monotone")` and the new optional
`--curve-policy monotone` enable the candidate. Omitting the option retains the
original pipeline. Disabled correction returns the exact original profile object;
incompatible profile-bound states are rejected. The E100 correction cannot be
applied to Portra 800.

## Portra 800: Independent Evidence And Readout

Reviewed Kodak's [January 2025 E-4040](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf):
daylight/electronic-flash EI 800, C-41, Status M characteristic data with logH
reference -1.74, sensitivity criterion 0.2 above D-min. Its spectral-density chart
shows minimum and midscale neutral, not independent complete dye spectra. Push
curves are separate conditions, not adopted by shifting exposure or gamma here.
The published tungsten filtering guidance is not automatically modeled from RAW
white balance; the RAW does not reveal the illuminant spectrum.

Added two exact files from upstream pin
`3bb2c2d2801ff68b92019cf1dbcbb133d60832bc` to the existing shared vendor:

- `data/profiles/kodak_portra_800.json`: 206,916 bytes, git blob
  `c05fefb7940de296bf79e823073a2382f5c2a6d9`.
- `data/filters/neutral_print_filters.json`: 22,195 bytes, git blob
  `d6fb4ec4ed7ed51fa262f8e7520f46123eb51c28`.

Source: [pinned Portra 800 profile](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/data/profiles/kodak_portra_800.json).
Embedded metadata identifies version 0.3.2, created 2026-05-28, broad source
attribution and CC BY-SA4 terms. It does not establish an exact hash/generation
match to the January 2025 publication. Code remains private offline GPL research
reuse; shipping/license review is still separate. No vendor modification or new
environment. The original three-profile iteration contract is preserved; Portra
800 is an additional explicitly supported identity, not a Portra 400 offset.

```text
technical scene -> declared D55 mapping with Portra 800 sensitivity
  -> film EV -> Portra 800 negative development / optical density
  -> fixed TH-KG3 printer + stock-specific CMY filtration
  -> Endura paper exposure / development -> restricted-band D50 positive XYZ
  -> readout EV -> display adaptation / OkLch mapping -> encoding
```

The per-stock upstream printer reference is CMY CC
`[0,65.88803031,66.08336378]`. It is authored/derived upstream, not a measured
physical enlarger or a fit to these photographs. One fixed scalar gain
`1.17640840` normalizes geometric-mean paper exposure at processed negative
logH=0. No per-photo/channel/EV balancing or automatic print compensation. Film EV
and final readout EV remain separate; paper is actually developed rather than
displaying the negative directly or applying a generic inversion/gamma.

API construction requires explicit `allow_incomplete_print=True`; the dedicated
`portra800_reference.py` runner always declares this conditional scope. Pre-readout
`material_xyz` in this branch means the positive **post-paper** readout, not a
transmission scan of the negative. Negative optical amounts retain their own
basis and stage hash. Default E100 behavior is unchanged.

## Spectral Qualification Limit

Portra 800's common finite density/base window is 405-695 nm. Forty signed basis
components occur within it; only total optical density is required nonnegative.
No arbitrary clipping of individual basis terms or unknown-bin filling.

Known paper exposures at the fixed reference are approximately
`[1.004365,1.000335,0.995321]`. Passive missing-bin upper contributions relative to
those known values are `[8.75264,0.23485,0.83227]`. These are conservative bounds,
not estimates of actual error. They remain too large for a full-spectrum print
claim. The paper also retains its previously documented missing density bins and
surface/readout approximation. A balanced-looking neutral does not close this gate.

The images are therefore genuine executions of the proposed negative/paper path
**conditional on its retained spectral band**, not verified real Portra 800 color.
This exploratory permission does not unpark the incomplete dataset as physical
ground truth or authorize app defaults. Grain/DIR coupling/halation are not added;
the distinctive texture of a complete Portra 800 emulation is not evaluated yet.

## Actual Photographic Findings

Technical full-size CFA decoding precedes proxy extraction. Each source is decoded
once, reused for -2/0/+2 film EV at fixed printer and zero readout EV, then its
regenerable PFM proxies are removed with hashes/sizes retained.

| Source | Subject verified by inspection | 0-EV support | Finding |
| --- | --- | --- | --- |
| `0992086920.nef` | Lighthouse/daylight | 699,392 / 699,392 | Coherent sky/building detail; dark at zero placement, opens at +2. Mild cool appearance is not a measured stock match. |
| `4592278954.raf` | Night lamp/signs | 699,392 / 699,392 | Near-neutral lamp, warm signs and dark blue sky. +2 opens shadows; no added red halation. 22 overview samples fall below curve support at -2. |
| `_MG_2862.CR2` | **Red car interior, not portrait** | 699,392 / 699,392 | Useful chrome/red stress control. Some underexposed highlights look pinker; needs input/material/print stage tracing, not automatic whitening. 144 samples below support at -2. |
| `DAO_5332.nef` | Genuine studio portrait | 695,296 / 695,296 | Full Nikon CFA supported. Inspected skin, hair, ear/specular and skin-detail crops. Zero-EV skin is coherent; +2 is much brighter/softer. Not a measured skin-color calibration. |

Portrait is entirely supported across all three overview brackets. All supported
overview outputs in these four cases have zero final clamp delta. Unsupported
tails retain diagnostic markers, not invented values. No general photographic
acceptance follows from the numbers alone.

The first Canon candidate was initially named `portrait_full` before visual
inspection. The original report/image paths retain that historical name, with a
separate review record correcting the subject. Current code calls it
`interior_canon`; default cases are now daylight/night/`portrait_nikon`. No image
was silently relabeled as skin evidence. The old Canon sRAW remains unsupported;
this new full Nikon portrait does not erase that separate limitation.

## Validation, Retention And Commands

**183 Python reference tests, seven storage tests and 11 active native Release
CTest targets pass.** Twelve new tests cover bounded correction, default identity,
fixed reference/origin, source immutability, monotonic luminance, basis rejection,
stock-specific filters, explicit conditional permission, actual paper-chain
equivalence, fixed-gain locality and exposure separation. Batch-versus-single
print results differ by ~2.22e-16 from numerical summation order; locality uses
the existing 2e-14 absolute tolerance, not a false bit-identity claim.

Authoritative outputs:

- `e100-monotone-reviewed-20261126`: controlled correction report. The earlier
  `e100-monotone-candidate-20261126` is historical, before a module-import cleanup.
- `e100-monotone-photo-20261126`: matched original/candidate night comparisons,
  finished in ~102.66 seconds.
- `portra800-install-20261126`: asset/source and reuse manifest.
- `portra800-raw-20261126`: 12 retained bracket images plus reports, ~12.89 MiB;
  four-case batch completed in ~264.87 seconds. Original case-name provenance
  predates the subject-label correction; rendering math is unchanged by that rename.

Portra run removed 14 new proxies (48.84 MiB); matched E100 removed five (14.75 MiB).
No source RAW, user render, golden, existing evidence or build removed. Artifact
aggregate after pruning is ~435.02 MiB / 1 GiB; D: ~19.60 GiB free. Each photo run
used a 64 MiB cap; installer/control runs 8 MiB. No runtime limit, duplicate build
or new dependency environment. Global Python and C: dependency state unchanged.

From repository root, PowerShell:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/portra800-install-review --limit-mib 8 -- python tools/install_optical_reference.py --output test-outputs/portra800-install-review
python tools/research_storage.py run --output test-outputs/e100-curve-review --limit-mib 8 -- $py tools/optical_curve_repair_reference.py --output test-outputs/e100-curve-review
python tools/research_storage.py run --output test-outputs/e100-photo-review --limit-mib 64 -- $py tools/scene_film_pipeline_reference.py --output test-outputs/e100-photo-review --cases night --curve-policy monotone
python tools/research_storage.py run --output test-outputs/portra800-review --limit-mib 64 -- $py tools/portra800_reference.py --output test-outputs/portra800-review --cases daylight night portrait_nikon
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use new children. Add `interior_canon` for the extra chrome/red case. No endpoint.

## Next Gate

Review the actual Portra 800 brackets as experimental color/rendering evidence.
Prioritize negative readout qualification, particularly spectral support and the
underexposed chrome cast, rather than copying another stock's hue/contrast or
adding distinctive grain to conceal color problems. A maintained alternative
readout/representation requires a concrete reuse decision; no new inverse solver
is authorized. Keep supported skin coverage and the useful E100 candidate. App
promotion still requires runtime, licensing and preview/export compatibility work.
