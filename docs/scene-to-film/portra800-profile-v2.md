# Portra 800: Authored Color Profile V2

Date: 2026-11-27. Branch: `scene-analysis-v2`.
Scope: opt-in offline appearance profile on the new character path, not a shipping
preset, measured film simulation or automatic app promotion.

For the detailed photographic description by color family, contrast, compression
and exposure, read the [color character guide](portra800-color-character-guide.md).
This record covers actual authored coefficients and experimental findings.

## Evidence And Intent

The objective is a convincing scan-like Portra 800 interpretation with present,
dense color and restrained skin, not a literal reconstruction of emulsion chemistry.
Targets stand in fixed exposure/hue/chroma/lightness coordinates, not as a list of
differences from another film. V1 is only a diagnostic comparator.

Sources checked for this batch:

| Source | Evidence / limit | Use |
| --- | --- | --- |
| [Kodak E-4040, January 2025](https://www.kodakprofessional.com/sites/default/files/2025-07/e4040.pdf) | Manufacturer description of balanced saturation, natural skin, latitude, daylight/flash and C-41; no numerical Oklab palette | Balanced color and skin constraints, not coefficients or cyan-shift measurements |
| [Kodak product page](https://www.kodakprofessional.com/photographers/film/color/kodak-professional-portra-800-film/528) | Product identity and qualitative appearance claims | Identify the intended stock; no calibration claim |
| [Richard Photo Lab exposure comparison](https://richardphotolab.com/blogs/post/find-your-film-stock-and-exposure-comparisons) | Lab's own open-shade Mamiya/incident-meter photographs, neutral-preference Noritsu scans; film and readout remain combined | Actually inspected its [Portra exposure strip](https://cdn.shopify.com/s/files/1/0094/5058/6197/files/3-kodakportra800-scans.jpg): dark blue fabric/red hair remain rich with restrained bright skin; underexposed versions differ visibly |
| [Carmencita Portra article, June 2017](https://carmencitafilmlab.com/blog/introduction-portra-family/) | Lab observations favoring strong color, rich blacks and restrained skin under suitable exposure; mixed photographic conditions, older source | Qualitative support, not a measured universal transfer function or coating-generation proof |
| User review of the prior renders | Rejected muted blues, reds/yellows and generic orange skin; requested cyan-like blues and dense colors | Explicit creative direction, not Kodak sensitometry |

The stronger cyanward-blue mapping is **authored**. Neither the manufacturer data
nor a web scan identifies a unique hue rotation, cast, spectral sensitivity or
readout. The profile's numbers below are all authored; response measurements are
derived from that authored operator. No other stock's coefficients are inherited.

The downloaded lab strip is compact review-only evidence under
`test-outputs/portra800-v2-evidence-20261127`, not a redistributed fixture or matched
RAW/film pair. No image fitting, LUT extraction, scanner inversion or new solver.
Manufacturer-described underexposure latitude and a lab's preferred exposure are
not the same claim; their disagreement does not authorize hidden normalization.

## Fixed Conditions And Targets

Input: qualified technical signed/HDR ProPhoto/D50, as-shot WB already applied.
Input placement is declared before the response, creative film EV is separate,
readout EV starts at zero. Pinned ACES from Implementation 15 remains unchanged.
Night output is not a simulation of unfiltered daylight-balanced film under a
recovered tungsten spectrum; that spectrum is unavailable.

Targets established for the first authored candidate:

| Feature-space pointer | Intended local response | Gate / caution |
| --- | --- | --- |
| Nominal blue h=240 degrees, moderate C/L | Visible cyanward displacement with stronger color and lower L at held C | Effective hue roughly 214-226 degrees; C/L gain above 1.25 at the native test pointer, not just negative node values |
| Warm low/moderate chroma h=50 degrees, C/L=0.10 | Restrained skin-range color without a semantic skin detector | C/L ratio 0.85-1.15 at test pointer; real skin checked independently |
| Red/yellow h=20/100 degrees, C/L=0.25 | Stronger color presence, independent of other stocks | C/L ratio above 1.10 at test pointers; do not merge red fabric/petals and skin through a global boost |
| Very high blue chroma C/L=1 | Smooth compression rather than neon growth | Output C/L below input while moderate blue expands |
| Green region | Modest yellowward palette displacement and color depth | Smooth continuous hue mapping, no semantic foliage detection |
| Neutral axis, black and HDR gray | Small declared cast; no blanket orange or teal | Exact black; neutral C/L below 0.003 in native controls |
| Exposure sweep | Rich nominal color, restrained high-exposure chroma, continuous behavior | Fixed native zones, no scene histogram retuning or mandatory highlight whitening |

These are authored control gates, not a comprehensive model of all skin colors,
all illuminants or real film latitude. Native sample-level tests use a declared
Oklab-L reference; the photographic atlas separately fixes luminance EV exactly
before float rounding. They must not be mistaken for one physical exposure test.

## Profile Implementation

Shared definition: `cpp_engine/include/dfee/research_character_profiles.hpp`,
`authored_portra800_v2()`, identity `authored:portra800-character.v2`.
Only research tools/tests include it. No shipping YAML or existing v1 definition
changed, and no new rendering algorithm or dependency was introduced.

All existing zero-default engine controls retain their meanings. The profile
uses smooth chroma curves instead of stacking another compression shoulder.
Its material tone is a modest relative adjustment before the unchanged final
view, not a second full display mapper or an exposure-calibration workaround.

Tone knots, input/output EV relative to Y=0.18:

```text
(-12,-12), (-8,-7.75), (-4,-3.65), (0,+0.10),
(2,1.96), (4,3.76), (8,7.76), (12,12)
```

This raises shadow/mid placement modestly and softens high exposure without an
artificial black pedestal. Unit-slope tails retain the existing supported policy.

Uniform periodic hue nodes at 0,30,...330 degrees:

```text
chroma gain: [1.35,.60,.65,1.30,1.20,1.10,1.10,1.35,1.45,1.20,1.12,1.30]
hue shift:  [0,0,0,-2,-5,-8,-6,-24,-30,-20,-6,0] degrees
L EV:       [-.12,0,0,-.10,-.18,-.22,-.15,-.30,-.42,-.28,-.16,-.12]
```

Gain is shared across three exposure groups. Hue-shift group multipliers are
0.8/1/0.75; selective-L multipliers are 0.75/1/0.5. Near-neutral hue reliability
remains the engine's existing qualifier. Broad kernel weights mean these nodes
are **not** literal isolated pixel outcomes; the native gates test effective output.

Per-group C/L response knots:

| Input C/L | Shadow output | Mid output | Highlight output |
| ---: | ---: | ---: | ---: |
| 0 | 0 | 0 | 0 |
| .03 | .03 | .03 | .03 |
| .08 | .088 | .095 | .085 |
| .16 | .18 | .205 | .18 |
| .30 | .33 | .37 | .31 |
| .60 | .50 | .56 | .47 |
| 1 | .70 | .78 | .68 |
| 2 | 1.20 | 1.32 | 1.20 |

Hue gain is applied **before** this curve, so the table is not a universal pixel
input/output table. Warm low-chroma attenuation balances the middle of the curve;
the same warm hue at higher chroma can retain strong red color. This is a smooth
color-space response, not a claim to identify human skin or objects.

Cast (a/L,b/L): shadow (-0.0006,-0.001), mid (0.0004,0.0015), highlight
(0.0002,0.0018). This is a small authored drift, not measured crossover. Local
selective lightness changes L at held a,b; it is not physical optical density.

## Evaluation Protocol And Commands

`tools/portra_color_reference.py` uses schema `dfee.portra-color-reference.v2`:

- One native decode per RAW: lighthouse, night, reflective car, portrait, flower.
- Same declared input placements as the accepted stage-ownership review.
- Identity, unchanged v1, v2 palette-only, full v2, then v2 film -1/+1 with opposite
  readout EV. Brackets test exposure response, not development pushing or inferred EI.
- Native full-operator atlas: identity/v1/palette/v2, five fixed Y-EV levels
  (-4,-2,0,+2,+4), C/L (0,.05,.1,.25,.6), hue every 15 degrees. One neutral per
  exposure. **1,940 samples** plus the pre-existing independent control atlas.
- Actual stage measurements use the independent D65 metrology, with material and
  display measured separately. Samples share the native image evaluator; exact
  final-float/image parity, immutable inputs and source/view-bound contexts checked.
- Final standalone v2 overviews plus fixed-scale comparison sheets and two useful
  proxy crops per RAW. No grain, bloom or halation in this local-color experiment.
- Invalid/reused output paths fail. Guarded 128 MiB session budget, aggregate 1 GiB
  limit and 5 GiB reserve; successful cases prune all regenerable PFM buffers.

```powershell
# D:\Codebases\DFEE; choose a new output child each time.
cmake --build cpp_engine/out/build/windows-msvc-vcpkg --config Release --target dfee_scene_input_tests dfee_float_raw_reference
$py = 'cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe'
& $py -m unittest discover -s tests -p 'test_*reference.py'
ctest --test-dir cpp_engine/out/build/windows-msvc-vcpkg -C Release --output-on-failure
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/portra-color-review-new --limit-mib 128 -- $py tools/portra_color_reference.py --output test-outputs/portra-color-review-new
python tools/research_storage.py status
```

Optional `--cases portrait flower`; manual overrides `--placement flower=2`.
No endpoint/service was added. Pink-clothes portrait remains an acknowledged sRAW
adapter gap; the file exists. No substitute TIFF or legacy pipeline was used.

## Completed Findings And Decision

Evidence: `test-outputs/portra800-color-v2-20261127`, complete in **180.425 seconds**
for all five RAWs and the 1,940-point atlas. The shared baseline, input placements
and output view were held fixed; no per-image coefficient tuning was performed.

Derived synthetic nominal Y-EV=0 measurements, independent D65 metrology:

| Input pointer | Input C/L | V2 scene C/L | V2 scene hue | V2 display C/L | V2 display hue |
| --- | ---: | ---: | ---: | ---: | ---: |
| Warm h=45, C/L=.1 | .099874 | .099282 | 44.967 | .109507 | 45.187 |
| Yellow/green h=105, C/L=.1 | .099856 | .144978 | 101.260 | .161053 | 101.395 |
| Blue h=240, C/L=.1 | .100195 | .176568 | 217.399 | .164857 | 217.595 |

This demonstrates selective shaping: warm low-chroma color is not given the same
expansion as blue/yellow. It does not establish universal skin protection or a
measured Portra transform. Small native/independent matrix differences are retained.

An actual flower sky proxy sample (384,115), under the fixed +2 input placement:

| Variant | Scene hue | Scene C/L | Display hue | Display C/L |
| --- | ---: | ---: | ---: | ---: |
| Identity | 253.230 | .059738 | 253.999 | .026662 |
| V1 | 251.787 | .061770 | 252.581 | .027877 |
| V2 | 235.047 | .087034 | 235.948 | .049449 |

The cyanward character is a real effective shift, not an assertion based only on
node settings. The view has its own measured chroma behavior; no universal
percentage of color loss is inferred from this sample.

At portrait proxy (254,384), display C/L is .114343 for identity, .135685 for v1,
and .114696 for v2. V2 hue is 41.754 degrees versus identity 41.645. This supports
restraint here, not qualification of every skin tone or illuminant.

Actual inspection covered all five overviews, the color atlas, flower petals,
portrait cheek, car chrome and lamp-core crops:

- Flower: more cyan-blue sky/sea, present red petals and livelier greens. Pale
  yellow petal ends remain pale rather than being painted saturated yellow.
- Portrait: restrained skin compared with v1 and the blanket foundation boost;
  warm hair/lips are not erased. Only one supported fair-skinned portrait tested.
- Car: stronger red paint with darker chromatic body; reflected sky moves cyanward
  while chrome retains its reflective structure. Colored reflections are not neutrals.
- Lighthouse: blue sky gains presence while masonry remains credible. The profile
  does not force an overcast scene to look sunlit or silently brighten its exposure.
- Night: dark blue remains available; warm emitters retain color. The inherited
  clipped lamp boundary and unknown source brightness remain unresolved. No extra
  glow, whitening or highlight reconstruction was used to conceal them.
- Brackets: response varies continuously under compensated film exposure. These
  are not physical push/pull results.

For nominal v2 overviews, final PNG clamp delta is zero except night at
0.000006676, the existing tiny view overshoot. Numerical passes do not prove
radiometric calibration, spectral accuracy or correct film chemistry.

Validation: **223 Python reference tests passed**, **11/11 native CTest targets
passed**, including **14 scene-input groups**. New gates cover effective blue
shift, moderate expansion/extreme compression, warm-range restraint, red/yellow
presence, neutral drift, exact black and no hue folds on the authored sweeps.
Trace/image parity and immutable source checks ran on every actual case.

**Decision: retain v2 as the stronger offline candidate for user review; hold app
promotion and final stock-appearance acceptance.** Next is photographic review and
bounded refinement, not another engine rebuild. Open tests include broader skin
tones, saturated pink fabric, more lighting/highlight colors, and later separate
grain/halation integration. No shipping profile/default changed.

All generated PFM proxies were pruned with hashes/sizes retained; zero remain in
this output. Aggregate research after the run: **612.41 MiB**, free workspace
volume **19.28 GiB**. This batch and small source strip added about **35.99 MiB**.
Original RAWs and committed references are unchanged. The reviewed lab strip hash:
`33ce6140de2b3aa13006c171d3658053effee0379cddd5a650586bcdb508757a`.
