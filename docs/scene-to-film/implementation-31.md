# K64 Bounded Tone And Color Interaction Review

Date: 2026-11-29. Branch: `scene-analysis-v2`.
Decision: **hold promotion; retain the response controls for comparison**. V2 is
unchanged. The combined alternative gives modest shadow/bright-color benefits,
but reduces upper brightness further and misses an additional original target.
This is not a new accepted K64 default or proof of historical stock fidelity.

## Diagnosis Before Adjustment

Reused eleven retained RAW reports: six from [29](implementation-29.md), five
from [30](implementation-30.md). All 243 nominal v2 sample traces were checked;
the study did not select glowing objects or introduce a new image-analysis model.
The same measurements are collected before tone/color and after the pinned view.

Among sampled colored coordinates, 25 fall in the diagnostic -8 to -2 EV range
and 56 in +1 to +5 EV. Median current tone lift is -0.2324 EV and +0.9929 EV,
respectively. Median displayed C/L change from tone alone is -0.00162 and
-0.01612. These are diagnostic subsets of retained pixels, not semantic shadow/
highlight masks, film measurements or representative full-image statistics.

The bright-tone lift helps explain paler displayed colors without proving that
the source or palette lost color. [ACES documents](https://docs.acescentral.com/system-components/output-transforms/technical-details/chroma-compression/)
its brightness-dependent chroma compression separately from gamut mapping. We
kept that view fixed and tested a small change to our own upstream tone, not an
inverse-view compensation or automatic saturation increase.

[Kodak E-88](https://125px.com/docs/film/kodak/e88-2009_06.pdf) describes a daylight
K-14 transparency film, natural subtle color and high sharpness. It does not
supply these digital curve coefficients. The alternatives below are explicitly
authored appearance trials using our existing monotone response implementation;
no new solver, dependency, decoder or camera-profile fallback was introduced.

## Frozen Contract And Controls

Exact authoring record: [response study v1](kodachrome64-response-study-v1.json).
The baseline is `authored:kodachrome64-character.v2`, not an older palette.
All hue shifts, chroma gains/curves, selective depth, neutral cast and exposure
features are identical in all four controls.

| Control | Output-EV knot deltas relative to v2 |
| --- | --- |
| baseline | None |
| shadow | -5: +0.20; -3: +0.12; -2: +0.04 |
| upper | +2: -0.20; +3: -0.25; +5: -0.15 |
| balanced | Both sets above |

Native builder: `authored_kodachrome64_response01(name)`. Added offline RAW recipes
`kodachrome64-response-shadow01`, `kodachrome64-response-upper01`, and
`kodachrome64-response-balanced01`. Previous recipes and defaults are unchanged.

`dfee_kodachrome64_tone_reference --response-samples` uses request schema
`dfee.k64-response-samples.v1`, response `dfee.k64-response-controls.v1`.
`tools/kodachrome64_response_reference.py` validates the authored manifest and
emits `dfee.k64-response-reference.v1`; numerical safety gates precede RAW work.

The existing holdout helper now accepts explicit recipes, per-arm exposure and
regions/grid layout. Its default three-arm CLI remains unchanged, including
scalar `film_ev`; a new `variant_film_ev` map records individual settings. IDs,
grid and exposures are validated before decoding. No HTTP endpoint or shipping
native dependency changed.

## Numerical Results And Acceptance Limits

8,241 primary swatches/control, 32,964 across four controls, plus neutral/stress
and retained-photo samples. **49 safety/isolation checks pass**. Baseline v2
replays all 243 retained outputs exactly. Maximum normalized stage-replay error
is 1.70e-14 or less; material hue and C/L remain within declared float tolerances.
Scene and viewed neutral ramps are monotone. Exact black, negative-Y bypass,
signed/HDR handling and viewing-buffer immutability pass.

All controls have gray display-linear Y = 0.1477067937 and exact scene-EV tangent
1.4210526316 at gray. Their **quarter-stop composite display slopes differ**:
baseline 1.53618, shadow 1.53756, upper 1.54528, balanced 1.54666. PCHIP changes
neighboring interpolation intervals; an unchanged knot/tangent is not unchanged
finite-width contrast. This difference is recorded, not hidden by a relaxed test.

Across the same retained diagnostic subsets, balanced versus v2 gives median
displayed C/L delta +0.00112 for the 56 bright colored samples and a median
display-linear Y ratio 1.2097 for the 25 shadow samples. Neither is a perceptual
saturation/brightness percentage or proof of improved film fidelity. Material
C/L did not increase: the final color change comes from tone/view interaction.

**Original authored neutral windows were not changed.** Numerical safety is not
acceptance against those windows. Results derived from the fixed neutral grids
are retained in `k64-response-review-20261129/report.json` and in subsequent
numerical reports as an independent target ledger.

| Control | Original windows missed | Y at input +2 / +3 / +5 EV |
| --- | --- | --- |
| v2 baseline | -1, +2, +3 | 0.54663 / 0.72330 / 0.91134 |
| shadow | -1, +2, +3 | 0.54663 / 0.72330 / 0.91134 |
| upper / balanced | -1, +2, +3, +5 | 0.50942 / 0.68518 / 0.90171 |

The upper alternative is dimmer in exchange for modestly more visible color.
That tradeoff is why this study does **not** automatically replace v2. Original
windows are authored, not immutable chemistry, but revising them requires an
explicit appearance decision rather than declaring every passing safety test
an accepted stock look.

## Actual Photographic Review

Evidence: `test-outputs/k64-response-photos-final-20261129`. Columns are v2 and
balanced. Rows are nominal, -1 and +1 early film EV. Placement is flower +2,
studio portrait +1, night +1, sunlit portrait +2; view/readout remain zero.
Overviews have 384-pixel long edges. Explicit 128x128 source-coordinate regions
produce **native-proxy-scale** 128-pixel crops, unlike the reduced automatic
crops in the preceding holdout trial. Grain/bloom/halation/acutance remain off.

All four overviews and four crop comparisons were opened. All four nominal v2
overview scene hashes exactly match their earlier render hashes; changing crops,
adding exposure arms and rebuilding tools did not drift the control image.

- Flower: small improvement in bright-color body, most apparent in the exposed
  petal comparison. Overexposure still makes petals and surrounding colors paler;
  no near-white source color was invented or automatically recolored.
- Studio portrait: small skin/hair tonal changes, with slightly less pale bright
  rendering. This is not new skin hue handling or diverse-skin qualification.
- Night: deep values remain deep, with modest opening of existing dark tones.
  The inspected lamp remains neutral, with no new purple wash or glow/rims seen
  at review scale. The lamp-boundary crop is not a dedicated shadow-detail crop;
  numerical shadow metrology does not close that photographic coverage gap.
- Sunlit portrait: modest change in cheek/shadow and bright facial planes; strong
  red shirt remains strong. +1 exposure can still produce very pale highlights;
  this does not reconstruct clipped skin detail or finish warm-material handling.

The change is subtle, not a newly established K64 signature. Retain the controls
without further incremental curve tweaking until the user's appearance review.
None of the color-family coverage rows becomes fully qualified by this pass.

## Regression, Failed Attempts And Retention

**458 research tests pass**, no failures, errors or skips; 82.22 seconds.
Final report: `k64-response-regressions-final-20261129/report.json`. The earlier
458-test run also passed, before adding the explicit old-target ledger assertions.
Eight new response tests cover exact v2 control, isolated knots/fixed palette,
gray tangent, monotone curves, independent replay/locality, signed/HDR, retained
target misses and validation before decode. All fourteen native suites pass;
CTest wall time 37.17 seconds. Co-running work is not a timing benchmark.

Two failed attempts remain explicitly non-passing:

- Initial numerical checking conflated the exact gray tangent with a quarter-stop
  display interval, and its verbose report exceeded a 3 MiB session limit. The
  checks were separated; redundant per-control stage metrics were reduced, with
  the original audit retained. The old failed report is recoverable from gzip.
- Initial photographic variant IDs contained spaces, rejected by the native
  contract before character rendering. IDs now use validated lowercase letters,
  digits and hyphens, with a pre-decode regression test. Failed technical proxies
  were pruned; that attempt is not counted among the four successful RAWs.

Final photo guard completed, exit zero: 16 MiB budget, 14,217,321-byte peak.
All 56 PFM proxies (34,707,848 bytes) were hash-recorded and pruned. After lossless
compression of the main report, 4,604,111 bytes / 18 files remain. Eight PNGs,
technical reports and source/transport provenance are retained; no source RAW,
visual reference or active build was removed or duplicated.

Lossless retention records are under `k64-response-retention-20261129`,
`k64-response-numerical-retention-20261129`,
`k64-response-audit-retention-20261129`,
`k64-response-photo-retention-20261129`, and
`k64-response-final-retention-20261129`. They record original/archive hashes and
byte sizes for the diagnostic attempts, final numerical/photo reports and these
completed historical top-level reports: `character-foundation-20261127`,
`portra800-color-v2-20261127`, `curve01-shadow-v2-20261127`,
`curve01-five-raw-20261127-r2`. Original JSON bytes are recoverable with gzip.
The review supplement references the original photo-report byte hash, preserved
by that lossless archive. Final storage scan: 1010.63 MiB / 1024 MiB,
D: free 18.36 GiB; no C: artifact spill.

## Reproduce And Next Gate

From the repository root; use fresh output paths. The full 16 MiB reservation
currently requires reviewed headroom, not a higher aggregate limit.

```powershell
python tools/research_storage.py status
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_float_raw_reference dfee_kodachrome64_tone_reference --parallel 2 -- /v:q
python tools/research_storage.py run --output test-outputs/k64-response-metrics-next --limit-mib 3 -- $py tools/kodachrome64_response_reference.py --output test-outputs/k64-response-metrics-next
python tools/research_storage.py run --output test-outputs/k64-response-photos-next --limit-mib 16 -- $py tools/kodachrome64_response_reference.py --output test-outputs/k64-response-photos-next --photos
python tools/research_storage.py run --output test-outputs/k64-response-tests-next --limit-mib 1 -- $py tools/run_engine_regressions.py --output test-outputs/k64-response-tests-next --group research
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
```

Next major feature gate is a separately researched acutance/detail-response
proposal, with useful-size images and genuine native crops. Compare existing
methods and costs before implementation. Reject halos, noise amplification,
crispy skin and sharpening of intentionally out-of-focus areas. Do not use
grain or clarity to hide tone/color deficiencies. Wider skin/material coverage,
illumination behavior, RX10 V characterization and app integration remain open;
this bounded pass does not reopen them or claim them complete.
