# Implementation 06: Optical Exposure Contract And Printer Conditions

Date: 2026-11-26. Branch: `scene-analysis-v2`. Offline only; no app, stock,
saved-edit, grain, halation, bloom or installer changes.

## Decision

**Accept the separate processed-profile exposure handoff and scoped optical math;
revise before photographic adoption. Hold the complete negative/paper model.**

This delivery actually connects scene samples to an E100 optical material. It does
not relabel the earlier effective Status A/M records as dye amounts. The E100
photographs are a processed-profile comparator, not an exact stock calibration.
Printer illumination/filtering is now explicit and tested, but does not resolve
the missing spectral evidence. No new solver, tail extrapolation, automatic
balancing, photo-specific fit or shipping promotion was introduced.

## Research And Reuse

Reuse remains the private offline scope and licensing decision in [05](implementation-05.md).
The maintained upstream reference is [spektrafilm](https://github.com/andreavolpato/spektrafilm),
pinned to `3bb2c2d2801ff68b92019cf1dbcbb133d60832bc`; floating main is not executed.
The installer adds five unmodified, hash-verified files (47,664 bytes) to the same
vendor directory: color filters, KG3 CSV, filming stage, printing stage and profile
loader. The last three are audited provenance, not imported runtime stages.
No environment duplication or additional Python package was needed.

Relevant source contracts:

- [Filming](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/filming.py)
  maps using the profile sensitivity and reference illuminant, then applies film
  EV. Its optional corrections/spatial effects are not adopted here.
- [Forward mapping](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/utils/spectral_upsampling.py)
  explicitly expects already-normalized processed sensitivities. The profile
  loader validates/deserializes; it does not rebalance them at runtime.
- [Printer](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/runtime/stages/printing.py)
  separates filtered illumination from scalar print exposure. Its fixed-reference
  geometric-mean normalization is distinct from per-image automatic exposure.
- [Filters](https://github.com/andreavolpato/spektrafilm/blob/3bb2c2d2801ff68b92019cf1dbcbb133d60832bc/src/spektrafilm/model/color_filters.py)
  provide an authored analytic dichroic approximation, not measured filters for
  our enlarger. KG3 CSV attribution does not establish glass thickness or an
  independently measured physical printer. Do not upgrade these to measured data.

Original selected function/class ASTs execute intact, avoiding the upstream GUI,
plotting imports and unrelated filter databases. CSV loading uses the same unique-
wavelength selection and SciPy Akima interpolation as upstream `load_filter`.
The pin and source hashes are included in each report. GPLv3 code and CC BY-SA4
profile notices remain; offline isolation is not a shipping-license exemption.

## New Exposure Boundary

`tools/optical_material_reference.py` implements:

```text
signed linear ProPhoto / native D50 PCS
  -> CAT16 to the profile's declared D55 reference assumption
  -> strict published lookup-domain qualification
  -> existing Hanatos table / unmodified processed profile sensitivities
  -> film EV multiplier
  -> ProcessedExposure v1, bound to exact profile bytes
  -> supported-domain log10 exposure / original JIT curve interpolation
  -> profile-bound OpticalAmounts
  -> optical density + base once -> transmission -> restricted-band D50 XYZ
  -> diagnostic sRGB conversion / encoding once
```

`dfee.processed-profile-relative-exposure.v1` carries profile basis, convention,
three linear exposure records and sample status. It rejects incompatible basis/
convention and malformed input. Existing `MappingRuntime` supplies only the
technical color-space/lookup infrastructure; its earlier material normalization
and Status-state evaluator are not used. No stock-relative contrast or palette
definition enters this contract.

No extra per-record white gains or division by 0.18 are applied. Scene RGB
`[0.184,0.184,0.184]` maps to approximately `[1.000265,0.999955,1.000355]` using
the processed profile alone. This is a reproducible relative convention, **not
camera radiometric calibration or absolute film-plane lux-seconds**. The same
scene treatment applies regardless of unrelated image content.

Exact black remains exposure zero. Its missing curve asymptote is flagged, not
converted into an invented finite log exposure. Signed/HDR input is retained;
unsupported lookup coordinates, invalid predictions and out-of-curve exposures
are flagged rather than clipped, silently endpoint-held or spectrally solved.
Missing density bins retain the passive bounds and restricted-band scope of 05.

The D55 assumption is not a recovered scene illuminant spectrum. Upstream E100
metadata's 0.2-over-minimum criterion versus the source sheet's E.N.D.1.0 remains
unresolved provenance. No assertion of matching datasheet normalization is made.
The earlier fixed spectral benchmark qualified D50 conditions; these D55 profile
controls do not transfer that spectral-accuracy verdict to E100 automatically.

## Printer Qualification

The explicit TH-KG3 source uses the original upstream 3400 K Planck function and
KG3 filter, then mean-normalizes the source on the 380-780 nm, 5 nm grid. Its CMY
filters use the original error-function bands and CC-to-transmittance conversion.
Filtering is passive; **no post-filter renormalization restores removed energy**.
CMY CC values are finite within [0,200]; source and spectrum validation fail loudly.

`paper_chain(..., printer_light=...)` adds a validated explicit spectrum. Omitting
it preserves the previous unfiltered D55 comparator exactly. Scalar printer gain
remains separate. The reference uses one scalar geometric-mean gain at processed
negative log H=0 for each declared light/filter setup, never per-channel balancing
or per-image fitting. This negative reference is still a synthetic exposure ramp,
not a connected camera-negative photographic model.

| Source / CMY CC | Fixed gain | Known paper exposures at reference | Missing-bin upper / known exposure |
| --- | ---: | --- | --- |
| D55 / 0,0,0 | 0.330005 | 0.3543, 1.3969, 2.0203 | 4.9754, 0.2581, 0.4876 |
| TH-KG3 / 0,0,0 | 0.352544 | 0.4951, 1.4778, 1.3667 | 4.1003, 0.1771, 0.5027 |
| TH-KG3 / 0,65,55 | 0.955438 | 1.1119, 0.8638, 1.0412 | 4.9409, 0.2314, 0.5041 |

These are conservative passive unknown-bin bounds, not measured actual errors.
The filtered ramp looks much closer to neutral, with a residual cool/green region;
unfiltered D55 is orange and unfiltered TH-KG3 is pink/red. Neither appearance nor
matching the paper's declared TH-KG3 reference proves a correct complete print.
Filtering does not close the spectral support gate: the first record's unknown
contribution could still exceed its known contribution several-fold. The warm
cast cannot be assigned solely to missing bins or illumination from these bounds.

## Actual Photographic Review

Sequential full-size technical decode, bounded existing highlight treatment with
recorded auto ceiling policy, 1024-pixel overviews and two native-scale 384-pixel
crops per supported case. Film EV is -2/0/+2; view EV is always zero. No ACES,
automatic brightness match, new grain or spatial effects. Existing source image
noise/glow remain in the technical input.

| Case | 0 EV overview support | Finding |
| --- | --- | --- |
| Fuji night | 694,892 / 699,392 | 4,500 samples fail lookup coordinate support. Lamp crop is entirely supported and near-neutral, not purple. Dark at 0 EV; +2 opens sky and sign detail. Sky has substantial negative sRGB components, reported before diagnostic clipping. |
| Reflective car | 699,392 / 699,392 | 0 EV is dark with deep shadows; +2 opens body/chrome and lightens/desaturates red paint. At -2 EV, 2,273 overview pixels leave curve support. |
| Daylight lighthouse | 699,392 / 699,392 | Sky/building/chrome remain coherent but dark at 0 EV. +2 opens them; no new obvious purple cast in inspected controls. |
| Portrait sRAW | Unsupported | Existing decoder explicitly rejects this layout. No substituted image and no skin acceptance claim. |

Inspected controls, all three overviews and lamp/car-chrome/lighthouse-highlight
native crops. Other retained crops are available but are not all individually
signed off. Bright magenta markers on the night signal are **unsupported lookup
samples**, not a claim that the new material rendered purple. At 0 EV, the night
overview has 114,095 negative linear-sRGB components among supported samples;
car and lighthouse have zero. An output-gamut policy remains necessary.

The material route now produces actual photographic output rather than the
earlier authored Status readout. It is not yet a better calibrated finished
render. Relative film exposure placement, the low-light/reversal response,
display gamut handling and sensitivity provenance remain separate open issues.
Do not adopt +2 EV as a new default just because these examples look brighter.

## Validation, Storage And Reproduction

146 Python reference tests, seven storage tests and all 11 active Release native
targets pass. Six new tests cover unchanged upstream mapping, relative neutral
placement, scaling, black, locality, immutability, typed/domain rejection,
independent Planck/filter expectations, passive filtration and separate gain.
Original Numba JIT remains enabled. Optional Colour plotting and existing PyMuPDF
warnings remain visible; no numerical test was skipped for a library conflict.

Authoritative evidence: `test-outputs/optical-material-raw-20261126`, containing
source identities, technical transport records, metrics, control chart and nine
comparison images. It took approximately 104.84 seconds on this shared machine;
timing is not an acceptance gate. `optical-contract-install-20261126` records the
asset increment. `optical-material-reviewed-20261126` is the earlier controls-only
run; the initial `optical-material-controls-20261126` failed on the image encoder's
HxWx3 contract and is not a passing result. That wrapper shape was corrected.

Eleven new regenerable PFM proxies (37.51 MiB) were pruned after conversion, with
byte sizes and SHA256s retained per case. No user photo/reference or build was
removed. Artifact total is 384.00 MiB / 1 GiB; D: has 19.68 GiB free. The RAW run
used a 64 MiB session cap; installer/control runs used 8 MiB. No new persistent
test dependency/environment was added on C:.

From repository root, PowerShell:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/optical-contract-install-review --limit-mib 8 -- python tools/install_optical_reference.py --output test-outputs/optical-contract-install-review
python tools/research_storage.py run --output test-outputs/optical-material-review --limit-mib 64 -- $py tools/optical_material_reference.py --output test-outputs/optical-material-review --cases night reflective lighthouse portrait
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use new output children. Omit `--cases` for controls only. No service or endpoint.

## Next Gate

Update: [Implementation 07](implementation-07.md) assembles explicit exposure and
gamut-policy stages and qualifies actual-image domain handling. Absolute/relative
calibration and source provenance remain open; no brighter default was adopted.

Keep this working optical handoff. Review a general, explicit relative film
exposure placement and output-gamut/domain policy against neutral/colored sweeps
and varied photographs. Research maintained options first; do not tune to this
lamp or conceal unsupported samples. Resolve E100 sensitivity provenance before
stock-calibration claims. For the negative route, investigate the original
processed spectral support/data provenance before any full photographic bridge;
if the missing information cannot be qualified, record that limitation and park
that dataset rather than repeatedly balancing its ramp. Skin needs a supported
full-CFA fixture. No automatic app integration is authorized by these passes.
