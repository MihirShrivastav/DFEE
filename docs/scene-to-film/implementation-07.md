# Implementation 07: Offline Pipeline Assembly

Date: 2026-11-26. Branch: `scene-analysis-v2`. This batch builds on
[06](implementation-06.md), without changing the app or its shipping profiles.

## Tasks And Scope

1. **Exposure ledger:** completed in `cdbaf39`. Explicit relative scene, film and
   readout exposure controls, all defaulting to zero.
2. **Input/output gamut stages:** completed in `6253ca7`. Independently selectable
   strict and authored technical policies, reusing pinned upstream numerical code.
3. **Assembled E100 runner and qualification:** implements the complete local chain
   below, with synthetic controls and bounded actual RAW comparisons. Findings and
   the acceptance decision are recorded in the following sections.

No new spectral solver, automatic brightness placement, stock-relative parameter
definitions, film response retuning, negative spectral tail filling, app migration,
saved-edit change, spatial effect, grain integration or installer change.

## Research And Reuse Decision

Reviewed the maintained upstream gamut implementation at the existing pinned
commit `3bb2c2d2801ff68b92019cf1dbcbb133d60832bc`:
[gamut_compression.py](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/utils/gamut_compression.py).
The shared vendor gains one unmodified 53,504-byte source file, hash-verified by
`install_optical_reference.py`. Existing original numerical bodies/constants are
selected intact; no GUI/plotting import or new environment is needed. GPLv3/private
research scope and the profile CC BY-SA4 notices remain as documented in 05/06;
this is not a shipping-license decision.

Compared the following approaches:

| Approach | Decision and reason |
| --- | --- |
| Keep strict input + final channel clipping | Retain as diagnostic comparator; explicitly exposes unsupported samples and clipping. |
| Upstream xy input compression | Evaluate as named authored input preparation: inexpensive, luminance-preserving, exposure-homogeneous, local and smooth. Not recovered scene spectra or a film response. |
| Upstream OkLch output compression | Evaluate as named display policy: cacheable output-gamut boundary, no change to material state. Perceptual-hue approximation and finite table resolution remain limitations. |
| ACES reference gamut compression as display fix | Not adopted: its AP1 scene-data role is not a substitute for display gamut mapping. See [ACES RGC specification](https://docs.acescentral.com/rgc/specification/). |
| Complete ACES output transform after developed film | Not adopted here; would add a complete rendering transform on top of an already developed/read-out material. See the separate [display encoding stage](https://docs.acescentral.com/system-components/output-transforms/technical-details/display-encoding/). |
| Custom inverse spectral repair | Not approved or needed for this batch. |

The upstream xy and OkLch implementations are authored approximations, not a claim
of exact ACES/CSS conformance or Kodak chemistry. Constant direction in xy is not
the same as exact constant perceptual hue. Display chroma reduction is distinct
from exposure-dependent film color compression.

## Assembled Stages

```text
immutable technical SceneInput samples (signed/HDR native ProPhoto/D50)
  -> scene EV (explicit, no image-statistics fit)
  -> strict input OR authored xy compression under declared profile D55
  -> pinned forward table + unmodified processed E100 sensitivity
  -> film EV -> typed ProcessedExposure
  -> strict supported-domain development -> typed OpticalAmounts
  -> spectral density/base -> restricted-band D50 material XYZ
  -> readout EV (linear XYZ, material state unchanged)
  -> Bradford D50 PCS-to-display D65 adaptation
  -> linear sRGB -> diagnostic channel clamp OR authored OkLch compression
  -> one sRGB encoding / explicit final storage clamp
```

`ExposureLedger` (`dfee.film-exposure-ledger.v1`) separates three operations:

- Scene EV scales the signed technical input before mapping.
- Film EV scales the mapped film exposures before development.
- Readout EV scales developed/read-out XYZ before output gamut handling.

Each control is finite within [-16,16]; the photographic runner limits the film
bracket center to [-14,14]. The 18.4% reference remains the processed profile's
relative convention. It does not establish camera exposure calibration or film-
plane lux-seconds. None of these controls silently fits median image brightness.
The default remains 0/0/0 despite dark photographic results in 06.

`SceneFilmPipeline.render()` returns exposure, developed amounts, pre-readout
material XYZ, validity, encoded display samples and a versioned stage report.
Reports retain per-stage hashes, original/prepared lookup status, remapping count,
material support, output residual/clamp diagnostics, exposure ledger and timings.
Data returned by the pipeline remains inspectable; no image-wide feature silently
retunes an individual film sample. This is an offline Python contract, not a new
native/app endpoint or a complete freeze of all F2 design interfaces.

### Input Policy

`strict` preserves input samples exactly. `xy` applies the original upstream
radial compressor with threshold=0, limit=1 and power=6, toward the reference
white inside the CIE 1931 visible-locus polygon. It reconstructs XYZ at the same
adapted Y and transforms back to the technical working space before mapping.

Positive-Y/nonfloored-total samples can be remapped, including physically
unrealizable chromaticities from technical color coordinates. Nonpositive-Y,
floored-total samples and exact black are not given invented luminance. Original
statuses and remap counts survive qualification. The original scene buffer is
not changed. The full-range knee can gently alter already-supported colors too;
it is not an invisible operation restricted to failed pixels.

No object identity, hue-based light promotion or spatial selection is used.
Zero exposure and unsupported characteristic-curve tails remain unknown material
asymptotes. Diagnostic magenta marks unavailable samples; it is not film color.

### Output Policy

`clip` retains unclipped linear output until diagnostic encoding/clamping and
reports the loss. `oklch` calls the original upstream output compressor with the
same 0/1/6 knee and its original cached 64x720 boundary table / 18 bisections.
This output boundary computation is maintained upstream code, not a new spectral
inverse solver. It runs after material readout and cannot alter film amounts.

No additional lightness/tone rolloff is enabled in the RAW comparisons. The API
can explicitly request the upstream authored one-sided readout rolloff for HDR
display tests; it is not a film highlight response or default brightness fix.
Residual out-of-range values and final clamping are measured, not presumed zero.
The strict comparator here shares the explicit D50-to-D65 display conversion;
small differences from 06's direct ICC PCS matrix inversion are not film changes.

The optional HDR neutral control exposed a small drift: approximately 0.000941
linear-RGB channel spread at the brightest tested neutral. Tracing identified
Colour's rounded sRGB matrices and nonzero OkLab D65 chromatic axes, amplified by
the optional upstream lightness remap. The encoded neutral error is below one
8-bit code value in the tested ramp. The test now checks that explicit visible-
error bound, not a false exact-neutral assertion. No neutral-specific correction
was introduced. This is a numerical approximation limit, not measured stock cast.

## Controls And Reproduction

The new tests cover exposure validation, signed/HDR/black preservation, immutable
input, exact strict reference material equivalence, input Y conservation and
exposure homogeneity, independent radial-knee expectations, continuity, output
hue-wrap periodicity, single encoding, local response across spectral chunk
boundaries, and policy validation even when all material samples are unavailable.

Ordering controls prove that readout exposure and output policy changes leave
mapped exposure, developed amounts and material XYZ unchanged. Film EV changes
development rather than multiplying the developed image. No library-conflict
fallback or skipped numerical test is used. Optional Colour plotting and existing
PyMuPDF warnings remain visible.

From repository root, PowerShell:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/pipeline-gamut-install-review --limit-mib 8 -- python tools/install_optical_reference.py --output test-outputs/pipeline-gamut-install-review
python tools/research_storage.py run --output test-outputs/pipeline-assembly-review --limit-mib 64 -- $py tools/scene_film_pipeline_reference.py --output test-outputs/pipeline-assembly-review --cases night reflective lighthouse sony portrait --scene-ev 0 --film-ev 0 --readout-ev 0
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use a new output child. Omit `--cases` for controls only. RAWs are read-only, cases
sequential, with one technical decode per case reused across policy comparisons.
No full-frame spectral image buffers or per-pixel optimization. Selected crops
and overviews survive; exact regenerable PFM proxies are pruned with hashes and
sizes recorded. No user sources/references or active builds are removed.

## Photographic Findings And Next Gate

The authoritative run is `test-outputs/pipeline-assembly-raw-20261126`. Controls
are also retained in `pipeline-assembly-controls-20261126`; installer provenance
is in `pipeline-gamut-install-20261126`. A separate final review record accompanies
the actual-image evidence; producer reports do not equate numerical passes with
visual approval.

Outstanding gates remain relative exposure placement,
processed E100 sensitivity provenance and D55 spectral-accuracy qualification.
Negative/paper data with unresolved spectral support stays parked rather than
being repeatedly balanced or silently filled. Spatial/halation/grain integration
and shipping promotion remain separate milestones.

### Actual Findings

| 0-EV overview | Strict valid / total | xy valid / total | xy remapped samples | Final xy/OkLch clamp delta |
| --- | --- | --- | ---: | ---: |
| Night | 694,892 / 699,392 | 699,392 / 699,392 | 671,800 | 0 |
| Reflective car | 699,392 / 699,392 | 699,392 / 699,392 | 406,361 | 0 |
| Lighthouse | 699,392 / 699,392 | 699,392 / 699,392 | 560,467 | 0 |
| Sony mountain/foliage | 699,392 / 699,392 | 699,392 / 699,392 | 459,371 | 0 |
| Portrait sRAW | Unsupported input | Unsupported input | Not evaluated | Not evaluated |

The remapped-sample counts include small changes from the full-range knee, not
only formerly unsupported samples. These counts must not be called recovered
pixels or measured scene corrections.

Reviewed all four policy overviews, native lamp/sign/chrome/lighthouse-highlight/
Sony sky-boundary crops, and the night film bracket. The other retained crops and
brackets are available, but not every image is individually visually signed off.

- Night: the earlier 4,500 unsupported signal/surround samples now map through
  the material; the diagnostic magenta patches disappear at 0 EV. Lamp remains
  near-neutral. After xy preparation, 112,986 negative display components become
  zero residual out-of-range components through OkLch, with no final clamp needed.
  Reds soften under the authored policies; this is not a measured E100 color match.
- Car/lighthouse: chrome, building and sky boundaries remain coherent in inspected
  comparisons, with subtle color changes rather than an image-wide brightness fit.
  Deep shadows remain dark. No obvious new red glow, detached outlines or purple
  wash in these inspected local-only comparisons; no new spatial effect exists.
- Sony: mountain, foliage, bright sky and reflected sky provide an additional
  supported camera/scene check. Policies are visually close in the inspected
  overview/boundary crop. This is not a skin fixture.
- At -2 film EV, 37 night and 2,273 car overview samples still fall below curve
  support and remain diagnostic markers. The input compressor does not pretend
  to solve material tails. Lighthouse/Sony overviews remain entirely supported
  across -2/0/+2. All supported candidate overview samples in these brackets have
  zero measured final clamp delta; this is not a universal gamut guarantee.
- 0 EV remains dark in several photographs; +2 EV opens them. No default exposure
  change, median fit, stock curve adjustment or white normalization was made.
  Sensitivity/source conventions and relative exposure placement are not resolved
  by this batch, nor does the earlier D50 mapping benchmark qualify D55 accuracy.

### Validation And Retention

**163 reference Python tests, seven storage tests and all 11 active Release CTest
targets pass.** Seventeen new tests cover the assembled stages and invariants.
The standalone controls runner also passes; scene-versus-film exposure maximum
absolute difference is zero in its reference control. Readout/output policy
changes preserve material-stage arrays and hashes.

The real-image batch completed in approximately 284.49 seconds on this shared
machine. No timing limit or failure was imposed. One original technical decode
per case was reused for policy/film-bracket comparisons. The existing native
Release binaries were tested; no shipping native code was changed or rebuilt.

Sixteen comparison PNGs and compact JSON/technical transport reports occupy
approximately 26.54 MiB. Fourteen regenerable PFM proxies (48.89 MiB) were removed
from this run only, with original sizes/hashes retained per case. Final aggregate
research storage is approximately 410.55 MiB / 1 GiB, with 19.65 GiB D: free before
the tiny review record. The declared run cap was 64 MiB; dependency source install
and controls used 8 MiB. No user photos, source references or existing evidence
were deleted, and no new persistent dependency environment was added on C:.

### Decision And Next Work

Update: [Implementation 08](implementation-08.md) completes the next independent
optical response atlas and documents inherited plateau reversals. The next targeted
quality gate supersedes the general measurement task below; existing renders remain.

**Accept the assembled local offline pipeline and the two authored gamut policies
for further controlled experiments. Keep strict comparisons. Hold app promotion
and exact-stock/calibrated-exposure claims.** This closes pipeline assembly and
the tested unsupported-color/display-domain issue without hiding original status
or claiming film chemistry from gamut compression.

Next work should use this runner to qualify the material response itself:
neutral and colored exposure trajectories, exposure placement/source conventions,
and a supported skin fixture. Keep the independent response as the control before
adding cross-record interaction. Do not rebuild this pipeline again to tune those
responses. Negative development/readout needs qualified spectral evidence or a
separately reviewed established representation; the parked incomplete dataset
must not be made usable by arbitrary balancing or invented tails. New spatial
transport and app preview/export integration remain distinct future tasks.
