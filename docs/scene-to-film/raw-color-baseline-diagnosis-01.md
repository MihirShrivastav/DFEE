# RAW Color Baseline Diagnosis 01

Date: 2026-11-27. Decision: **hold Portra tuning and CURVE-02 until camera-color
conversion and viewing are qualified together**. This supersedes the next-task
recommendation in Implementation 16, not its recorded numerical results.

## Why This Was Necessary

The user rejects the flower as bleached/desaturated, compared with Windows Photos.
That rejection is valid photographic evidence. The previous identity comparison
also had an explicit +2 EV input placement; its caption showed creative film and
readout EV, not this placement. Identity did not mean zero-exposure baseline.
More contrast or palette gain cannot diagnose a deficient camera-color input.
Future Portra comparison captions now include `in` placement alongside film and
readout EV, with a crop-width regression check. No existing image was rebaselined.

Source: `E:/new_raws/9503186366.rw2`, Panasonic DC-G99, 5184x3888 visible pixels.
No source, installed profile, stock recipe, renderer, saved edit or app default
was changed. Grain/halation/bloom are absent from all new diagnostics.

## Confirmed Mechanisms

### 1. The Matrix-Only Camera Path Omits Profile Color Corrections

`develop_scene_linear()` uses the selected DCP's forward matrix and white balance,
but not its `ProfileHueSatMapData1/2`. The Panasonic Adobe Standard DCP has both
90x30x1 correction tables. These are separate tags from its creative look table
and tone curve. Excluding all tables conflated those distinct responsibilities.
This does **not** prove that Adobe's corrections are measured colorimetry or the
only acceptable scene characterization; it proves we used only part of that profile.

The read-only profile audit matches the installed DCP's byte count and FNV identity
to the native producer, then records SHA-256. SciPy RegularGridInterpolator samples
the documented periodic hue/saturation grid, interpolating the two illuminants
with the native producer's recorded weight. No new solver or bulk LUT copy.
These are patch-mean probes, not a full-image correction or implementation approval.

| Authored probe | DCP saturation gain | DCP value gain | Matrix-only scene C/L | After table C/L |
| --- | ---: | ---: | ---: | ---: |
| Yellow petals | 1.5871 | 1.1299 | 0.0672 | 0.1164 |
| Red petals | 1.2898 | 1.2787 | 0.1979 | 0.2815 |
| Foliage | 1.5926 | 1.1260 | 0.0631 | 0.1081 |
| Sky | 1.5686 | 1.1438 | 0.0661 | 0.1248 |

C/L is the existing D65 Oklab diagnostic, not universal saturation or measured film
response. These substantial changes occur before any Portra processing. Annotated
probe coordinates are retained; the first exploratory run's petal labels missed
the actual petals and are explicitly superseded by the stage-audit run.

An independent standard inverse-ColorMatrix/Bradford diagnostic, applied to the
same recovered camera samples at the same exposure, produces much stronger red,
yellow, foliage and sky. Its scene C/L is respectively 0.3287, 0.1168, 0.1060 and
0.1259. This demonstrates sensitivity to camera characterization; it is **not**
proof that the inverse matrix is a universal fix or that the forward matrix is
incorrect. No alternate transform was promoted.

### 2. Placement And Viewing Further Reduce Bright Color

Identical float samples were viewed at 0, +1 and +2 EV, with no film recipe.
The retained scene does not mutate, and uniform exposure leaves scene C/L unchanged.
With matrix-only input, viewed yellow C/L falls from 0.0816 at 0 EV to 0.0485 at
+2 EV; sky falls from 0.0716 to 0.0330. This is an exposure/view interaction, not
loss of source chroma in the float buffer. ACES deliberately changes colorfulness
as a function of lightness; its chroma compression is not a neutral encoding.

Simple matrix-to-sRGB/encoding retains more bright color but clips clouds and
petals at +2 EV. It remains a labeled diagnostic, not the proposed final renderer.
Replacing ACES with hard clipping would exchange one failure for another.

### 3. Highlight Reconstruction Is Not The Global Cause

Repair on/off uses the same captured CFA identity. Only three CFA sites change;
the technical overview changes in 43 channel samples, mean absolute difference
4.1621e-8. All four probe measurements are unchanged. The widespread desaturation
exists with reconstruction disabled. This does not validate unrelated clipped
lamp cases or prove sensor saturation; that distinction remains intact.

### 4. The RAW Contains A Colorful Embedded Preview

LibRaw/rawpy extracts a 1920x1440 JPEG, 509630 bytes, Exif ColorSpace=1 (sRGB),
no ICC profile. Its 1024-edge review PNG has vivid yellow/red petals, blue sky and
green foliage, consistent with the user's comparison. It is a rendered camera
preview, not calibrated scene data. We did not establish whether Windows Photos
used that preview or developed the RAW in the user's particular viewing session.

## Scientific And Photographic Limits

- Actual images and native-scale petals were inspected, not just unit tests.
- The omission and its material effect at selected probes are established. A
  camera-independent correction, full-pipeline stock match and final viewing choice
  are not established by one Panasonic RAW.
- Table-probe testing is qualified only for finite nonnegative RGB within [0,1]
  and value-independent tables. It does not silently extend DNG clipping behavior
  to signed/HDR scene data. An unchanged port of the legacy clamping evaluator
  would violate our scene contract.
- Camera color correction, film palette and display rendering must have distinct
  ownership. Do not compensate a camera-specific omission with global Portra gains.
- No camera JPEG fitting, automatic exposure matching, guessed spectra, automatic
  whitening, new spatial filter or change to historical reference images.

## Next Implementation Gate: Camera Color Before Film

Proposed batch for user review:

1. Compare the complete DCP camera-correction route with the established inverse
   ColorMatrix/Bradford route on Panasonic, Canon, Nikon, Sony and Fuji controls.
   Reuse existing profile loading/interpolation where qualified, not a new solver.
2. Define an explicit versioned camera-correction stage before film. Keep original
   matrix-only scene data and provenance available. Qualify neutral/exposure
   invariants, signed/HDR extension, value-dependent tables, hue wrapping and
   reliability handling before selecting a route. Corrections are not creative
   look/tone tables and are not automatically measured calibration.
3. Recheck placement and ACES viewing on the corrected input. Compare material
   output separately from the final display; do not select a view from flower alone.
4. Rerun film tone/palette controls on the qualified input before further Portra
   profiling. The previous curves can remain reusable controls, but are not accepted
   stock defaults merely because numerical tests pass.

No renderer change is approved by this diagnostic delivery.

## Reproduction And Retention

From `D:/Codebases/DFEE`, use new output names on every invocation:

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/raw-view-NEW --limit-mib 96 -- $py tools/raw_view_diagnostic.py --source E:/new_raws/9503186366.rw2 --output test-outputs/raw-view-NEW --probe yellow:0.48:0.49 --probe red:0.462:0.414 --probe green:0.27:0.85 --probe sky:0.25:0.16 --color-matrix-comparison
python tools/research_storage.py run --output test-outputs/raw-profile-NEW --limit-mib 8 -- python tools/raw_profile_audit.py --stage-report test-outputs/raw-view-NEW/report.json --output test-outputs/raw-profile-NEW
```

The optional matrix diagnostic does not change the selected technical transform.
The companion metadata audit uses already-installed host rawpy 0.27.0, tifffile
2025.8.28, Pillow and SciPy; no new environment or global installation. Its DCP
reader emits a missing-image-offset notice because the profile is not an image;
the required profile tags and producer identity are verified explicitly.

Retained evidence:

- `test-outputs/raw-view-flower-stage-audit-20261127`: complete 69.35 s; reports,
  two overview grids, annotated probes, original ACES +2 overview, inverse-matrix
  diagnostic +1 overview and one native petal comparison. No PFM remains.
- `test-outputs/raw-profile-flower-audit-verified-20261127`: final profile hash-bound
  report and embedded-preview PNG. These are the authoritative profile findings.
- `raw-view-flower-diagnosis-20261127`: exploratory report only, superseded probe
  positions. `raw-profile-flower-audit-20261127`: preliminary metadata report only.

After an inspected exact-directory cleanup plan, removed 18 exploratory images
(26.80 MiB), 28 redundant stage images (36.45 MiB) and one hash-identical preliminary
preview (0.94 MiB). Only direct PNG children of this turn's three generated folders
were removed, after link/ancestry checks; no recursive deletion or allowlist changes.
Final aggregate 833.46 MiB, 18.79 GiB free on D:. Native build/source photos untouched.

Verification: 80 focused Python tests pass, covering the new diagnostics, table
interpolation/hue wrap, existing RAW baseline/metrology/exposure, storage guard,
Portra runner/captions, curves and float handoffs. Tests run in the existing shared
research venv, except the three profile-reader tests using installed host metadata
libraries. No native code changed or native rebuild/regression run was needed.
Optional Matplotlib is not installed; these diagnostics use OpenCV, not a skipped
plotting/review step. An initial host dotted-test invocation hit an unrelated
installed `tests` package; discovery runs the intended profile tests successfully.

## Sources And Reuse Decision

- [Adobe DNG SDK camera-profile definitions](https://android.googlesource.com/platform/external/dng_sdk/+/refs/heads/master/source/dng_camera_profile.h):
  distinct illuminant-specific HueSat corrections, LookTable and ToneCurve.
- [DNG specification, Adobe-authored v1.6 copy](https://paulbourke.net/dataformats/dng/dng_spec_1_6_0_0.pdf),
  camera-to-XYZ and HSV mapping sections: established inverse/forward alternatives,
  white adaptation and table ordering. No source code copied.
- [ACES chroma compression](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/):
  viewing changes colorfulness, including lightness-dependent compression.
- [Microsoft WIC previews](https://learn.microsoft.com/en-us/windows/win32/wic/-wic-rawguidelines-thumbnail-previews):
  embedded previews are an established Windows codec path, not proof of this session.

Reuse existing native decode/profile matrices, pinned OCIO, Colour metrology and
SciPy interpolation. Do not invent film-specific input corrections or a new solver.
