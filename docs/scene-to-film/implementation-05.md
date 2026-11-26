# Implementation 05: Source Audit And Optical Reference

2026-11-26, `scene-analysis-v2`. Executes the approved
[readout/support batch](readout-support-review-01.md).

## Decision

**Accept scoped optical math and the source audit. Hold material integration and
photographic/app acceptance.** This is an implemented, tested offline comparator,
not a proposed replacement for the app or an exact stock calibration.

The old `effective_status_M/A` outputs are deliberately rejected as inputs to the
new optical basis. No compatible bridge was established, and no guessed matrix,
inverse solver, stronger cast or whitening was substituted. The separate E100 and
Portra/paper processed-profile comparisons remain useful without that bridge.

## Source Coverage

`tools/optical_source_audit.py` verifies the existing Kodak PDF hashes, extracts
complete characteristic-vector paths, and audits the E100 dye chart. Original
profiles and previous reports are unchanged. New source-derived characteristic
vectors are committed in `cpp_engine/tests/fixtures/optical_source_vectors_v1.json`.

| Film | Additional low / high coverage beyond our previous sample extents |
| --- | --- |
| Portra | 0.00066 / 0.00113 stop |
| E100 | 0.11685 / 0.04621 stop |

This is not enough to resolve broad shadow-domain gaps. On 32 retained actual
image-derived probes per stock/case at 0 Film EV, full vectors newly support three night and
one reflective E100 probes, none in the lighthouse case, and none for Portra.
Those are **probe counts, not percentages of RAW pixels**. Full-frame coverage
was not remeasured; no full mapped-exposure arrays were retained in the earlier
storage-conscious pass. The four prepended fixed controls are explicitly excluded.

Previous rounded transcriptions agree with original-vector linear interpolation
to within 5e-5 density in their overlapping support. Original vectors are not
silently substituted into the existing PCHIP fixtures: that would also change
interior interpolation, not merely extend endpoints.

The reviewed E100 chart F009_0527AC contains yellow, magenta, cyan and a combined
neutral trace. Path assignments are 73/76/77/78 respectively; the combined trace
is not a fourth dye. Cubics use 256 subdivisions; compact output retains original
segment controls and 5 nm samples with actual vector support. Unplotted tails and
separate base density remain unknown. A 5000 K viewing source is not automatically
the exact CIE D50 spectrum. No endpoint-hold or fitted-toe policy was enabled.

## Optical Implementation

`tools/install_optical_reference.py` adds six byte-pinned upstream files/assets
to the existing vendor directory: 634,989 bytes, no full checkout or new venv.
It retains original code/license notices and complete embedded profile metadata.
Code is upstream GPLv3; profiles declare CC BY-SA 4.0. This is the approved private
research reuse, not a shipping/redistribution compatibility conclusion.

`tools/optical_readout_reference.py` executes intact pinned
`compute_density_spectral`, `density_to_light` and JIT `fast_interp` functions,
with explicit wrappers around their input assumptions:

```text
processed profile log exposure -> compatible optical amounts
  -> spectral basis + base density (exactly once)
  -> 10^(-density) * declared illumination
  -> observer integration -> diagnostic display encoding once

negative optical amounts -> enlarger light -> paper exposure
  -> separate paper development -> declared density-readout approximation
```

Optical amounts carry an identity bound to the complete pinned profile bytes.
Other profiles and effective Status vectors are incompatible even when they have
three coordinates. Original curve-minimum subtraction matches upstream development;
it is not a new measurement of D-min. Out-of-axis exposures, invalid amounts and
negative total optical density are rejected rather than clamped.

Scan and negative/paper calculations use 2,048-row spectral chunks; the primitive
rejects oversized requests. No full-frame wavelength tensor, creative correction,
per-image balance, black/white correction, glare, grain, halation, output gamut
compression or second ACES transform. Upstream profile curves are processed model
data, not newly established manufacturer measurements throughout their broad axis.

## Missing Spectra And Bounds

Profiles contain unknown channel/base bins. We do not inherit the helper's
NaN-to-zero behavior as physical knowledge. The comparator evaluates only common
finite bins and labels the result a partial spectral integral:

| Profile | Common finite range | Maximum missing-bin D50 Y contribution |
| --- | --- | ---: |
| E100 | 405..700 nm | 0.0004321 |
| Portra | 400..700 nm | 0.0004228 |
| Endura paper | 405..695 nm | 0.0006109 |

Values are relative to unobstructed D50 Y=1 on the declared 380..780 nm grid.
They are not relative color-error bounds in black regions. E100's missing-bin
XYZ widths are [0.0017364,0.0004321,0.0027716]. For passive, nonfluorescent film,
unknown-bin transmission in [0,1] gives explicit lower/upper integrated XYZ bounds
without a spectral guess or optimization solver. The known-band integral is a
lower bound, not a complete recovered spectrum or a selected best estimate.

Portra has 51 negative processed basis components; these are not individually
passive absorbers. Actual total density must still be finite/nonnegative. Tests
exercise an out-of-domain amount combination producing negative density and verify
it is rejected, not rendered or repaired. This does not imply ordinary processed
profile samples are invalid.

**Small visual missingness does not imply small paper-exposure uncertainty.**
For the test enlarger, unknown negative bins could add up to approximately
[1.7630,0.3606,0.9852] paper-record exposure units. At the declared reference, this
is 4.98/0.26/0.49 times the respective known-band contributions. These conservative
upper bounds are not measured errors, nor proof of the actual cast's cause. Full
nonlinear paper-output XYZ bounds are not propagated; paper output remains
conditional on its restricted-band calculation.

## Controlled And Visual Results

Zero spectral density returns the exact declared illuminant. More nonnegative
density never increases transmitted energy. Independent scalar-sum integration
agrees within 6.94e-18 XYZ. Base is counted once; inputs remain unchanged; changing
unrelated samples has no effect. Paper exposure scales linearly with enlarger
gain, while paper development remains separate. Chunk-boundary results agree.

Inspected neutral ramps (-8..+8 processed EV), 18 colored log-exposure controls per
path, and the source dye chart. Color-control coordinates are authored record
offsets, not perceptual hue or recovered scene spectra. E100's restricted-band
neutral ramp is visually near-neutral without exposure-by-exposure neutralization.
The Portra/paper comparator has a pronounced warm cast. Neither result establishes
photographic stock accuracy.

The enlarger is an explicitly chosen **unfiltered D55 test**, not the paper's
declared TH-KG3 reference. One fixed scalar gain 0.33000462 sets geometric mean
paper exposure to one at processed negative log H=0. No channel-wise color balancing
or image fit. The paper uses the upstream density-readout approximation, not a
measured paper BRDF. Printer illumination/filtering, basis provenance and missing
spectral support must be qualified before interpreting this as a proper print.

RAW images were not rendered through an invented bridge after these gates failed.
Skin/foliage/lamp/chrome photographic acceptance remains the earlier unresolved
gate, not an implied pass from control swatches. No library-conflict test was skipped.

## Validation And Retention

140 Python reference tests, seven storage tests and all 11 active native CTest
targets pass. Ten optical/source tests cover physics, independent integration,
base/missingness, basis rejection, source consistency, strict domains, locality,
paper exposure and bounded chunking. Optional Colour plotting/PyMuPDF warnings
remain visible. No shipping source, profile, visual golden or installer changed.

Authoritative outputs:

- `test-outputs/optical-source-compact-20261126`: source audit, reviewed chart,
  probe counts and retention record.
- `test-outputs/optical-reference-reviewed-20261126`: typed optical experiment,
  passive bounds and neutral/color control chart.
- `test-outputs/optical-install-20261126`: asset hashes and research reuse decision.

Two duplicate dense 256-subdivision reports were pruned, retaining original hashes
and byte counts in `retention.json`. Their metrics, segment controls and reviewed
source evidence survive in the compact audit. The failed straight-segment-only dye
extraction remains a historical failed run, not a successful result. No source RAW
or active build was removed. Research artifacts total 373.40 MiB of the 1 GiB budget;
D: has 19.69 GiB free. Each producer ran sequentially under an 8 MiB session cap.

## Reproduction

From the repository root in PowerShell, after the shared setup in [04A](implementation-04a.md):

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/optical-install-review --limit-mib 8 -- python tools/install_optical_reference.py --output test-outputs/optical-install-review
python tools/research_storage.py run --output test-outputs/optical-source-review --limit-mib 8 -- $py tools/optical_source_audit.py --output test-outputs/optical-source-review --probe-root test-outputs/material-raw-views-20261126
python tools/research_storage.py run --output test-outputs/optical-review --limit-mib 8 -- $py tools/optical_readout_reference.py --output test-outputs/optical-review
& $py -m unittest discover -s tests -p 'test_*reference.py'
& $py -m unittest discover -s tests -p test_research_storage.py
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Use new output children. `--probe-root` is optional; omit it when those earlier
probes are unavailable. No endpoint/service or shipping native dependency added.

## Next Gate

Update: [Implementation 06](implementation-06.md) implements the separate optical
exposure handoff and explicit printer controls described below. Its findings
supersede this historical next gate; spectral provenance remains unresolved.

Keep the verified optics. Review a versioned optical-material representation and
its E100 provenance/normalization, rather than relabeling existing Status vectors.
For negatives, qualify the printer illumination/filtering and relevant spectral
support before any balancing or photographic claim. The comparison is not a dead
end in optical math; it establishes which representation/data are missing. No new
inverse solver, automatic curve extrapolation, photo-specific correction or app
promotion is approved by these numerical passes.
