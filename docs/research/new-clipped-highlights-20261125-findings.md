# Three New Clipped-Highlight RAWs

Date: 2026-11-25. Decision: **cross-camera technical-baseline failure reproduced;
no correction or application promotion**.

## Result

The issue is **not specific to Fuji or X-Trans**. All three newly supplied files
report ordinary Bayer layouts (`filters=2492765332`, not X-Trans 9), non-sRAW input
and no previously applied WB. Each has decoded all-channel ceiling samples whose
camera-to-working transform produces a non-neutral result before ACES or film.
This establishes failure in these three additional cases, not every camera.

| File / Verified Camera | Scene | Any Decoded Channel At Ceiling | All Three At Ceiling | Sampled Core: Linear ProPhoto/D50 |
| --- | --- | ---: | ---: | --- |
| `5648671659.nef` / Nikon Z 9 | Sun through trees, stream | 96,697 | 47,207 | [1.494512, 1.071691, 1.448574] |
| `credit @ryanbreitkreutz _DSC0027.ARW` / Sony ILCE-7M3 | Mountain landscape and bright sky | 3,658,778 | 997 | [1.961365, 1.250731, 1.640997] |
| `7188822121.rw2` / Panasonic DC-S5M2X | Lanterns, signs and night lighting | 337,505 | 66,844 | [1.317417, 1.011793, 2.648695] |

Counts are full-resolution decoded output pixels at camera values >=1, not sensor
saturation counts. All nine selected sample points are camera [1,1,1]; their
ProPhoto values independently match matrix multiplication in NumPy. They differ
by camera characterization and as-shot WB, rather than a purple-specific rule.
All three matrices map their own declared camera neutral to approximately
[1.000118,.999952,1.000248], so this is not a simple neutral-normalization failure.

The Adobe-compatible production developer produces approximately
[.999905,1,.999873] encoded sRGB at these selected core points. Its camera-white
cap plus subsequent tone/exposure/look handling conceals the colored plateau.
That does not validate the blanket cap or recover original highlight information.

## Actual Image Review

Opened all three overviews, the primary native-scale crop for each, and both
additional Panasonic crops. Auxiliary Nikon/Sony crops are nearby overlapping
ceiling components, not independent scene validations. All PNG hashes verified.
The overview viewer may resize its large comparison sheet; the stored native
crop sheets retain one original source pixel per image pixel.

- **Nikon:** the sun core is pink/magenta, obvious at view -2 EV and still tinted
  through ACES at 0 EV. Simple technical sRGB clips it toward white at higher EV,
  hiding the color rather than resolving it. The old production view is white.
- **Sony:** the sky becomes pink/mauve in the reduced technical exposure and the
  ACES view. There are 3,657,781 partially ceiling-limited pixels versus only 997
  all-channel-ceiling pixels: this is not merely a tiny fully clipped point-source
  case. Selected all-ceiling samples prove the core mechanism; they do not alone
  characterize every partially clipped sky pixel or establish the true sky color.
- **Panasonic:** the sign's nominally light lettering and bright lamp have strong
  blue/violet plateaus. A luminous vertical panel has a violet patch surrounded
  by warmer values. The old developer renders these areas near-white; colored
  lanterns remain visibly warm. Their exact spectra/colors are not independently known.
- Technical/ACES and the old production developer differ substantially in global
  brightness and contrast. Production is fixed at its existing exposure in every
  row; there is no brightness fitting. It is an appearance comparison, not truth.

## Controls And Limits

The offline tool calls the unchanged full-size technical decoder/developer and
existing `develop_raw_file`, with the repository's baseline exposure table. No
film, halation, grain, bloom, reconstruction or corrective whitening is added.
The technical scene EV is zero; view EV offsets are -2,0,+2. Production output is
already sRGB encoded and is not encoded again. Full decoded geometries agree
between developers, including the portrait-oriented Sony frame.

For inspection only, select up to three largest connected regions where all
decoded channels reach one; if none exist, use any-channel regions or a maximum
sample. Choose a member nearest the component centroid, with deterministic ties.
This selection does NOT classify sensor clipping, identify white objects or drive
any rendering. No filename, camera-model special case or output hue selects a repair.

Do not collapse the original/raw/processing white conventions. The recorded
pre-scale metadata shows differences already worth carrying into REL-01:

| Camera | Applied Scale Maximum | Pre-scale Data Maximum | Reported linear_max RGB |
| --- | ---: | ---: | --- |
| Nikon | 15,375 | 15,375 | [15,311,15,311,15,311] |
| Sony | 15,871 | 15,871 | [15,360,15,360,15,360] |
| Panasonic | 15,807 | 15,871 | [16,319,16,319,16,319] |

These are factual decoder fields at the named stage, not calibrated physical
sensor limits. Unlike the earlier Fuji diagnosis, this run does not trace original
CFA codes or prove exact crop-to-CFA registration for these cameras. Source
plateaus, lost brightness and physical clipping remain separately uncertain.
No conclusion about X-Trans boundary reconstruction follows from Bayer success.

## Reproduction

```powershell
& 'C:/Program Files/CMake/bin/cmake.exe' --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_highlight_comparison
cpp_engine/out/build/windows-msvc-vcpkg/Release/dfee_highlight_comparison.exe --self-test
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/new-clipped-NEW --limit-mib 64 -- python tools/raw_highlight_comparison.py --raw E:/new_raws/5648671659.nef 'E:/new_raws/credit @ryanbreitkreutz _DSC0027.ARW' E:/new_raws/7188822121.rw2 --output test-outputs/new-clipped-NEW
python tools/research_storage.py status
```

The Python command accepts any explicit list of RAW files and a fresh output.
It uses the existing shared pinned OCIO dependency and active build. Native CLI:
`dfee_highlight_comparison ROOT RAW NEW_OUTPUT`, or `--self-test`.
Both developers run sequentially, full resolution, without changing source files.

Schemas: `dfee.highlight-comparison-input.v1` (native),
`dfee.raw-highlight-comparison.v1` (case),
`dfee.raw-highlight-comparison-session.v1` (session). Each records processing
context and evidence; wrapper reports source/profile/native hashes, point viewing
traces, fixed comparisons and owned-float retention. No app API changes.

## Evidence, Tests And Next Gate

Authoritative session: `test-outputs/new-clipped-three-20261125/report.json`.
Case folders 01/02/03 correspond to Nikon/Sony/Panasonic. Retain their compact JSON,
three overviews and nine selected crop sheets. Float intermediates were verified
then pruned: 24 files, **82,207,062 bytes** total, with per-case hash manifests.
Session peak **64,109,417 bytes (61.14 MiB)** under the 64 MiB limit.
The initial Nikon-only baseline run in `new-clipped-nikon-20261125` is supplemental,
not a fourth camera or an independent validation; its generated proxies are pruned.

Five new Python checks pass; combined relevant suites: **97 Python tests**.
Native deterministic component/no-ceiling checks pass. All nine Release CTests
pass in **39.43 seconds**. This adds an excluded offline tool, not core behavior.
Source hashes were checked before and after each run; none changed.

Next: general channel-reliability and partial-clipping qualification under
[REL-01](raw-highlight-reliability-v1-plan.md), not a Fuji-only fix and not more
camera-specific tuning. New photographs strengthen cross-camera coverage; they
do not supply known-unclipped truth or independently calibrated source exposure.
The exact correction remains unapproved/unimplemented; renderer promotion stays HOLD.
