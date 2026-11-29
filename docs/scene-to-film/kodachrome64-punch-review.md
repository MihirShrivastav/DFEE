# K64 Density And Contrast Reassessment

2026-11-29, `scene-analysis-v2`. Authored appearance work, not measured K-14
calibration. This reopens the earlier claim that the offline K64 look was
finished. A passing mid-gray contrast check did not establish a convincing
whole-image appearance.

## References And Reuse Decision

Reviewed actual photographer-identified K64 scans, not digital simulation recipes:

| Photograph | Attribution / license | Qualitative use |
| --- | --- | --- |
| [Bora Bora church, 1985](https://commons.wikimedia.org/wiki/File:Bora_Bora,_local_church_-_French_Polynesia.jpg) | Jim Gateley / CC BY 2.0 | Dense foliage and blue sky coexist with bright white siding. |
| [Ferrari, Watkins Glen, 1978](https://commons.wikimedia.org/wiki/File:Carlos_Reutemann_Walkins_Glen_Ferrari_1978.jpg) | Bill Walendzinski / CC BY-SA 3.0 | Red paint has body; rubber and foliage are dark without making white paint gray. |
| [Gandan monastery portrait, 1981](https://commons.wikimedia.org/wiki/File:Lama_in_the_Gandan_Monastery_in_Ulan_Bator,_Mongolia,_1981.jpg) | Hans Bernhard / author offers CC BY-SA licensing | Warm skin and clothing, strong illuminated-to-shadow separation. Hard sunlight is not a stock effect to invent on softly lit portraits. |
| [Radio City at night, 1984](https://commons.wikimedia.org/wiki/File:Radio_City_Music_Hall_Night_-_June_19,_1984.jpg) | Ted Quackenbush / CC BY-SA 3.0 | Colored lights retain distinction against dense surrounding architecture. |

The pages identify the stock and authors. Scanning, exposure, processing and
editing are not controlled; these images are qualitative checks, not numerical
targets. Do not infer that every K64 exposure must have the same black occupancy,
skin warmth or saturation. Small unmodified JPEG review copies and source URLs
are retained in `test-outputs/k64-punch-review-20261129`.

[Kodak E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf) identifies a daylight
reversal film, natural subtle colors, fine grain and high sharpness. It does not
calibrate the coefficients below. [ACES chroma compression documentation](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
explains brightness-dependent color compression, distinct from gamut mapping.
Reuse existing monotone EV curves and hue-family gain/density controls. No new
solver, inverse-ACES compensation, decoder or local-contrast algorithm is needed.

## Diagnosis And Two Iterations

The retained v2 measurements showed strong central contrast but much weaker
bright-region separation. In 56 retained bright colored samples, tone alone
reduced median displayed C/L by 0.01612; this is a coordinate measurement, not a
perceptual saturation percentage. The bloom/halation/grain finish is too small
to explain the broad appearance complaint; it stays unchanged.

Four controls use one shared RAW decode, identical explicit exposure and the
same pinned ACES view: baseline / tone-only / color-only / combined. No histogram
placement, brightness matching, per-scene coefficients or semantic selection.

1. `punch01`: lower upper-mid lift plus moderately stronger selective color
   density. All four overviews inspected. Portrait/car improve, but daylight
   still looks too close to v2. Rejected as sufficient resolution of the complaint.
2. `punch02`: retain gray placement and deep tails, deepen lower-middle tones,
   restore greater separation above +1 EV, and strengthen blue/green density.
   Warm nodes remain the restrained first-pass values. Existing hue trajectories,
   chroma-compression curves, neutral cast and input reliability handling remain.

Implementation: `authored_kodachrome64_punch01/02` in
`cpp_engine/include/dfee/research_kodachrome64.hpp`. Baseline remains exact v2.
Complete profiles and stage measurements are retained in each report.
The new curve is an authored digital appearance response, not digitized film
density or a universal requirement that all slide films share this shape.

| Neutral input EV | v2 display-linear Y | punch02 combined Y |
| --- | --- | --- |
| -3 | 0.0029 | 0.0022 |
| -2 | 0.0126 | 0.0082 |
| -1 | 0.0466 | 0.0328 |
| 0 | 0.1477 | 0.1477 |
| +1 | 0.3699 | 0.3345 |
| +2 | 0.5466 | 0.5558 |
| +3 | 0.7233 | 0.8349 |
| +5 | 0.9113 | 0.9524 |

This is not a uniform darkening or a uniform contrast increase. Bright-tone
separation is redistributed; far highlights still approach the view's white
limit. At the authored blue coordinate, displayed C/L changes 0.3232 -> 0.3795
at 0 EV and 0.1240 -> 0.1584 at +2 EV. Green changes 0.2784 -> 0.2944 at 0 EV;
yellow is approximately unchanged. These are synthetic coordinate controls, not
measured scene-object colors or historical stock calibration.

## Checks And Photographic Evidence

8,213 exposure/hue/chroma coordinates per control, independent stage replay,
exact baseline profile, control isolation, exact black, signed/HDR safety and
local response independence are checked. Neutral output increases strictly over
-8..+5 EV and never decreases over -12..+12 EV. The display white plateau at
extreme HDR values is allowed and explicitly recorded, not falsely called strict.

The first harness attempt rejected a 2D array passed to an HxWx3 decoder. The
second incorrectly rejected v2's fully white plateau above +9.5 EV. These were
evaluation mistakes, not rendering fixes. Failed reports remain distinguishable
from completed batches; no references were rebaselined to accept a candidate.

- `k64-punch-review-r3-20261129`: completed first revision, four RAWs.
- `k64-punch2-review-20261129`: completed stronger revision, same four RAWs.
- Layout: baseline / tone on top, color / combined below. Effects off throughout.
- Flower/daylight and car use +2 EV, portrait and night +1 EV, unchanged between
  arms. View and readout EV remain zero.
- Stronger revision: four overviews and four crop grids inspected. Daylight blue
  and foliage gain density; portrait shadows gain body; car paint remains strong;
  the lamp remains white rather than being recolored or given new glow.
- Auto portrait crop covers an ear, not a full face: it cannot qualify facial
  microcontrast or diverse skin. Skin appearance here is an overview-level check.
- Chrome and some red-paint highlights remain bright/flattened. Do not claim
  recovered detail, gamut-wide color accuracy or elimination of all highlight
  limitations. Night is already dark; this is not license for further crushing.

The final full research run passed 489 tests with no failures, errors or skips.
Fourteen native suites passed; the scene-input test target was then rebuilt
against the changed header and passed again. After correcting the complete
profile hash, all 15 focused renderer/punch checks passed again. Numerical safety
is separate from photographic acceptance.
Two additional fixed-profile RAWs completed in
`k64-punch2-holdouts-20261129`: lighthouse and boat at +2 EV. Both paired
overviews and both crop grids were inspected. Blue skies gain density, the
white tower/hull remain distinct, and no coefficients were changed after those
holdouts. These are additional scenes for this revision, not a statistically
independent photographic calibration corpus.

**Decision: accept the stronger combined appearance for the offline `k64`
command; do not call the stock perfectly reproduced or promote the desktop app.**
Contract recipe `kodachrome64-punch-combined02`, profile
`authored:kodachrome64-punch-combined.v2`, canonical SHA256
`58476e9e04a41999a341ce480884e1f6bdfb2c7ec02bbdcfb5c4f2b01ff7c9f0`.
Existing finish settings and Portra remain unchanged. The previous v2 profile
and both study revisions remain available; saved edits and old exports are not
rewritten. Next: user review, wider skin/illumination coverage and source-scale
parity before any app promotion. No additional engine stage is justified merely
because another increment in saturation is possible.

The first finished-export attempt was correctly rejected: its contract hashed
the compact sample-CLI profile rather than the full RAW-adapter profile, which
also includes response revision, evidence and hue-kernel metadata. Coefficients
matched. The full-profile hash above replaces it, and the regression now verifies
that complete contract. The failed run is not counted as a successful export.

The subsequent finished CLI export completed and was opened:
`user-exports/k64-deeper-flower/render.png`, +2 EV, 640-pixel long edge, existing
stock finish enabled. Its adjacent `settings.json` retains the complete profile,
source, viewing and finish provenance. It is visibly denser in blue/green than
the prior finished flower export without changing source exposure. This is a
successful command smoke/visual check, not full-resolution parity qualification.
Final research usage: 1011.17 / 1024 MiB; D: free 18.15 GiB. All new float proxies
were pruned, and selected comparisons/reports were retained.

## Reproduction And Storage

```powershell
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/k64-punch-next --limit-mib 18 -- $py tools/kodachrome64_punch_reference.py --output test-outputs/k64-punch-next --revision 2
python tools/research_storage.py run --output test-outputs/k64-punch-holdouts-next --limit-mib 12 -- $py tools/kodachrome64_punch_reference.py --output test-outputs/k64-punch-holdouts-next --pair --cases daylight boat
```

Use fresh directories and check available aggregate headroom first. Producers
run sequentially by case, prune float proxies and gzip native trace reports.
Existing top-level historical measurement reports were losslessly archived to
reserve space; records are in `k64-punch-retention-20261129` and
`k64-punch-retention2-20261129`. Images, source RAWs, per-case technical inputs,
user exports and active builds were preserved. No new environment or dependency.
