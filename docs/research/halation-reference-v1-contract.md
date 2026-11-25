# Exposure-First Halation Reference V1

Status: offline research only, separate from all saved-edit and production APIs.
Branch: `scene-analysis-v2`. No stock calibration is claimed.

## Scope And Physical Motivation

[Kodak's Essential Reference Guide](https://www.kodak.com/content/products-brochures/Film/kodak-essential-reference-guide-for-filmmakers.pdf),
Film Structure, describes transmitted light returning from the base/emulsion
interface and creating secondary exposure. This establishes the mechanism, not
the fractions, scattering radius or sensitometry used here. All those numerical
parameters are authored test fixtures. No third-party film simulation code or
profiles are copied. Grain and optical bloom are excluded.

The default application RAW decoder is **Adobe-developed RAW**, already tone
rendered and display-limited before film emulation. The separate legacy decoder
also has a 16-bit output limit. Neither is an incident-exposure reference. This
corrects the earlier transport review's overly general description of the legacy
linear-sRGB decode. This experiment uses `dcp::decode_raw` in full-size camera RGB
with the technical matrix from `develop_scene_linear`, not either app render.

## Frozen Input Contract

- Schema: `dfee.halation-reference-input.v1`. Camera PFM and lossless TIFF
  ceiling coverage contain float RGB. OpenCV loads BGR and the Python adapter
  explicitly reverses channels. The native adapter verifies exact file round-trip;
  Python checks serialized exposure against full-resolution mean exposure.
  Deflate is requested for TIFF but compression is not assumed: the current
  OpenCV float writer produced approximately uncompressed-size files. Exact
  sample round-trip, not the requested codec flag, establishes losslessness.
- Synthetic inputs are nonnegative, finite three-band relative exposures, without
  an upper bound of one. Multiplication by two means one additional stop.
- RAW inputs are decoded **unbalanced camera RGB**, normalized integer samples.
  They are a nonnegative three-effective-band proxy, NOT radiometric band energy,
  spectra, or measured film-layer exposures. Camera bands are treated as the
  three effective layers by an explicitly authored identity assignment. Camera
  spectral overlap, layer cross-sensitivity and dye mixing remain unresolved.
- The technical camera -> ProPhoto/D50 -> linear-sRGB transform includes relative
  as-shot white balance and profile matrices. It is used **after** transport and
  development, only for viewing. Signed matrix coordinates never enter the
  energy ledger. Negative coordinates and values above one are counted, not
  clipped until fixed-EV sRGB display encoding.
- No automatic baseline exposure, look table, highlight reconstruction, whitening,
  negative-coordinate clamping, or inverse spectral estimation is introduced.
- Preserve the technical profile path/fingerprint, matrices, WB, decoder settings
  and full decoded dimensions in the input report. Reduced exposure uses AREA
  means over the entire full image, with full/proxy integral checks.
- Full-image virtual film gate: 36 x 24 mm landscape, 24 x 36 mm portrait. This
  is an authored comparison format, NOT the RAW camera's sensor size. No cropped
  inputs are accepted as full-frame references without a new geometry contract.
  Integer aspect rounding is handled by independent x/y pixel pitches.
- Processing-ceiling coverage is computed per channel BEFORE reduction at .999
  of the decoded integer range. This is a processing reliability warning, NOT a
  sensor saturation measurement. Unflagged channels are NOT proven reliable.
  The prior night CFA audit independently found 52,445 / 123,137 lamp-region sites
  at code 4094 with metadata white 4095; true brightness beyond that near-ceiling
  plateau is unknown. The .999 warning may miss lower sensor plateaus. Portrait
  non-mosaic sensor-site clipping is unsupported. No invented values replace them.

## Transport Equations

Per effective band, let incident exposure be `E`, direct absorption `a`, first-pass
transmission `t`, backing reflectance `r`, anti-halation absorption `h` on **each**
backing traversal, and effective return absorption `q`. Fractions are finite in
`[0,1]`, with `a+t <= 1`.

```text
direct = a E
return_at_emulsion = K * [t (1-h)^2 r E]
returned_absorbed = q return_at_emulsion
developed = F(direct + returned_absorbed)
```

The ledger separately records first-pass loss, outward backing absorption,
non-returning backing loss, inward backing absorption, frame escape, and return
not absorbed. Direct plus returned absorption plus losses equals incident energy
in this **effective-band model**; these are not measured joules or photon counts.
Direct exposure never loses an arbitrary amount to "make room" for a halo.

`K` is a separable nonnegative Gaussian integrated over destination pixel cells,
source cell represented at its centre, truncated beyond six sigma and normalized.
This is an analytical test family, not a measured film PSF. Physical sigma is in
mm; reject sigma < 1.25 pixels on either axis instead of silently changing gain.
The finite exposed aperture has zero exterior exposure; scattered return outside
it is accounted as escape. No mirrored or wrapped light sources are fabricated.
Frame-edge neighborhoods are boundary-condition dependent, not acceptance ROIs.
Uniform illumination is constant in the interior, with its uniform added density
explicitly reported. At the aperture boundary a return deficit is physical under
this chosen boundary, not a subtractive dark rim. No cropped-edge inference is made.

There is no red/orange-object promotion, spatial contrast gate, source-size veto,
hard highlight threshold, positive edge subtraction, or late screen blend.
Reflected surfaces may contribute in proportion to exposure, just like emitters.

## Development And Preview

Identity response tests transport alone. `synthetic_layers_v1` applies independent
monotonic authored curves: `D = Dmax * (H/(H+half))^gamma`, with RGB `Dmax`
`[1.7,1.8,1.75]`, `half=[.27,.31,.29]`, `gamma=[1.05,1.10,1.08]`. The illustrative
positive readout `1-10^-D` is NOT a calibrated negative-to-print/scanner transform.
The direct-absorption division for display is the same fixed gain in both views;
it is not part of photon accounting. A zero-return result equals its experimental
baseline exactly, for both responses. The current app renderer remains only an
historical comparison, never physical ground truth.

Reference-resolution transport followed by AREA reduction is the authoritative
preview of **exposure**. Independently blurring a reduced source is approximate;
reports quantify its relative L1 difference rather than silently accepting it.
Nonlinear development and reduction do not commute. A future app preview must
account for this too. The initial RAW AREA proxy preserves integrated incident
contribution, but loses subpixel structure; a higher-resolution convergence check
is required before integration. No peak pooling or compensating size/gain boost.

## CLI And Storage

Dependencies: existing native OpenCV/LibRaw build, existing Python NumPy/OpenCV.
No service, app endpoint, new environment, or copied RAW fixtures are required.

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_halation_reference_input
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/hal03-reference-synthetic --limit-mib 4 -- python tests/test_halation_reference.py --output test-outputs/hal03-reference-synthetic
python tools/research_storage.py run --output test-outputs/hal03-reference-night --limit-mib 96 -- python tools/halation_reference.py --raw E:/new_raws/4592278954.raf --regions docs/research/halation-night-regions.json --output test-outputs/hal03-reference-night
python tools/research_storage.py run --output test-outputs/hal03-reference-night-2048 --limit-mib 96 -- python tools/halation_reference.py --raw E:/new_raws/4592278954.raf --regions docs/research/halation-night-regions.json --output test-outputs/hal03-reference-night-2048 --long-edge 2048 --compare-to test-outputs/hal03-reference-night
python tools/research_storage.py status
```

All output paths must be new children of `test-outputs`; reruns need a new suffix.
The RAW adapter is excluded from default builds. Only compact camera/ceiling
proxies, JSON and fixed-scale PNG comparisons are written. Overviews use a fixed
768-pixel long edge; selected crops retain proxy pixel scale. No full-resolution
exports. Research storage supervisor applies the 1 GiB aggregate and 5 GiB free
limits. Each RAW evaluation deliberately reserves at most 96 MiB, not a new build
tree or fixture copy. Errors mark the report failed; failed reports are not evidence
of success. Old bulk audit evidence was pruned by the storage cleanup; retained
JSON/selected comparisons are indexed in `_retained/cleanup-20261125-021927-949`.

## Integration Gate

Do not integrate on numerical success alone. Inspect the lamp, signs, portrait and
reflective highlights for purple wash, scene-wide red shifts, dark rims, detached
edges and clipped-core failures. Missing RAW radiance, camera-band/film-band
mapping, measured return/PSF, dye/scanner response, color neutrality and preview
convergence are explicit open issues. Rejected output must be recorded, not hidden
with a stronger glow, neutralized core or reference rebaseline.
