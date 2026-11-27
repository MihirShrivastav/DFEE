# Readout And Color Depth Review 02

Date: 2026-11-27. Status: diagnostic replay complete; proposed photographic batch
for review. No film parameter, exposure default or rendering-contract change.

## Why This Is Next

[Implementation 17](implementation-17.md) corrected camera color before analysis.
Do not compensate for its rejected predecessor when authoring the film look.
This review follows CURVE-02 in [curve/readout design 01](film-curves-readout-design-01.md).

Audited `film_character.cpp`, `character_exposure.py`, `tone_readout_reference.py`
and the retained native traces. Current order is:

```text
corrected camera scene -> explicit input/film EV -> local feature selection
  -> luminance EV curve -> hue/chroma response -> held-chroma lightness adjustment
  -> neutral-axis cast -> explicit readout EV -> pinned ACES view -> encoded RGB
```

There is no newly discovered duplicate exposure application or double sRGB
encoding in this audit. The field `density_mapped` names authored Oklab lightness
shaping, not physical negative density. Its Y change depends on color; it can
oppose the neutral curve even with a numerically correct implementation.

## Measured Evidence, Not Whole-Image Statistics

New reports-only tool: `tools/character_readout_audit.py`. It replays retained
float stage traces using the existing metrology, exposure ledger and pinned OCIO
view. It verifies source/view/revision/profile/exposure correspondence and saved
stage measurements before comparing fixed readout offsets 0, +0.5 and +1 EV.
It checks source-buffer immutability and never decodes another RAW or fits exposure.

Five cases, six variants, nine fixed grid points per overview: 270 traces. These
are deliberately sparse, nonsemantic samples. Medians below describe those nine
points only; they are not photograph brightness, skin or foliage measurements.

For the existing `standard` control, median pointwise stage changes in stops:

| Case | Exposed -> tone | Tone -> chroma | Chroma -> depth | Depth -> cast |
| --- | ---: | ---: | ---: | ---: |
| Flower | +0.424 | +0.018 | -0.199 | approximately 0 |
| Portrait | +0.091 | +0.000 | -0.032 | approximately 0 |
| Lighthouse | +0.227 | +0.009 | -0.255 | approximately 0 |
| Reflective car | +0.122 | +0.000 | -0.043 | approximately 0 |
| Night | -0.236 | +0.000 | -0.160 | approximately 0 |

Individual points differ: flower depth changes span -0.290..-0.053 EV; lighthouse
-0.271..0 EV. These are per-stage sample extrema, not a bound for all pixels.
The standard tone curve does not simply darken every case. The depth stage is a
concrete contributor to color darkening; whether that contribution is aesthetically
excessive requires photographic ablation, not a conclusion from these medians.

Existing ACES viewing applied after fixed +0.5 EV readout changes these samples:

| Case | Median display-linear Y, 0 -> +0.5 EV | Median display C/L, 0 -> +0.5 EV |
| --- | --- | --- |
| Flower | .2969 -> .3840 | .1063 -> .0893 |
| Portrait | .0992 -> .1470 | .1068 -> .0916 |
| Lighthouse | .1463 -> .2078 | .0740 -> .0618 |
| Reflective car | .0150 -> .0266 | .0588 -> .0649 |
| Night | .0026 -> .0051 | .2126 -> .2121 |

C/L is the report's Oklab relative-chroma diagnostic, not a universal saturation
metric. Brightening before the nonlinear view need not increase displayed color
depth; it also does not have the same effect for every color/exposure. Do not
infer ideal exposure from the table or force a night scene toward daylight.

## Established Techniques And Reuse Decision

Rechecked primary documentation for this review:

- [ACES tone mapping](https://docs.acescentral.com/system-components/output-transforms/technical-details/tone-mapping/):
  the output transform includes its own tone response and subsequent color/gamut
  handling. Retain it as the sole display renderer in this next bounded batch;
  do not invert it or add a second complete display shoulder.
- [OCIO 2.6 grading transforms](https://opencolorio.readthedocs.io/en/v2.6.0/api/grading_transforms.html):
  maintained linear grading already exists and is wrapped by our `Readout` helper.
  It is a viable later comparison, but the current exposure contract deliberately
  rejects nonidentity grading. Do not bypass that check just to brighten a render.

Options and tradeoffs:

1. Explicit readout EV: already supported; cheapest, preserves material samples
   and feature selections, but changes their subsequent viewed chroma/contrast.
2. Existing held-chroma lightness-control ablation: isolates an actual darkening
   stage without inventing a new algorithm. May remove useful palette depth;
   strong colors and skin must be inspected together.
3. OCIO shadow/contrast grading: established and available, but adds ownership and
   color-response questions. Defer until the first two controls are understood;
   requires a separately versioned, processor-bound grading ledger.
4. New tone family, autoexposure, sharpening or view replacement: not justified by
   this evidence. No custom solver or spatial correction proposed.

## Proposed Photographic Batch

Hold the inverse camera route, fresh analysis, standard v2 tone knots, hue/chroma/
cast controls, existing per-case input placement and pinned view fixed. Use the
existing engine's lightness control; no new native response formula is necessary.
Create explicitly experimental recipe IDs, preserving shipping and retained recipes.

| Arm | Existing depth-control amplitude | Additional readout EV | Purpose |
| --- | ---: | ---: | --- |
| A | 100% | 0 | Exact retained standard baseline |
| B | 100% | +0.5 | Isolated small late brightness change |
| C | 100% | +1 | Brightness stress control, not a proposed default |
| D | 0% | 0 | Isolated depth-stage removal |
| E | 50% | 0 | Isolated intermediate depth control |
| F | 50% | +0.5 | Explicit combined treatment after isolated arms |

Depth amplitude means scaling only `hue_lightness_ev` on a copied research
profile. B/C reuse A's material image and F reuses E's; four material variants per
case, one decode per case. Early input/film exposure is not altered to disguise a
late brightness adjustment. All evidence is authored, not stock sensitometry.

Use all five existing cases, 768px overviews and selected 256px native crops;
inspect skin, foliage, water/sky, petals, red paint/chrome, lamps and deep shadows.
No histogram match, semantic exception or per-image optimization. Record numeric
stage changes separately from photographic judgments, including lost depth,
harsh skin, flat color, highlight chroma loss and unwanted shadow lifting.

Acceptance: A reproduces the retained material/view within explicit float/PNG
tolerance; D changes no upstream features or tone/chroma stage; E lies between
the authored depth controls (not guaranteed between final RGB values); exact
disabled identity, black and signed/HDR safety remain. Verify all output ledgers,
source immutability and display encoding. Existing native/exposure/storage tests
must pass. Reject global promotion if improvements conflict strongly across cases.

Stop after this batch and at most one bounded revision. Choose an authored
tone/readout direction or record why it failed; do not repeat unbounded flower
tuning. Spatial acutance, halation, grain, final stock matching and app migration
remain separate gates. **Review this batch before changing rendering controls.**

## Evidence, Tests And Startup

Evidence: `test-outputs/character-readout-audit-final-20261127/report.json`, generated in
under five seconds including the storage guard. Stage replay agrees within 3e-6
in L/C/Y with saved measurements. No new photographic renders were produced;
readout-bracket photographic acceptance is explicitly not performed. All 42
focused audit/exposure/foundation/Portra/curve/storage tests pass; native rendering
code is unchanged, so this milestone does not claim a new native regression run.

The tool schema is `dfee.character-readout-audit.v1`. Input is explicit per-case
reports plus adjacent `technical/report.json`, not a possibly interrupted batch
master. Output must be a new directory; duplicate cases, stale revisions, changed
view/profile/exposure, malformed traces and replay mismatches fail visibly.
It is an offline CLI, not an endpoint or service.

```powershell
cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe -m unittest tests.test_character_readout_audit tests.test_character_exposure_reference
python tools/research_storage.py status
python tools/research_storage.py run --output test-outputs/readout-audit-NEW --limit-mib 4 -- cpp_engine/out/build/windows-msvc-vcpkg/research-python/film-reference-venv/Scripts/python.exe tools/character_readout_audit.py --output test-outputs/readout-audit-NEW --reports test-outputs/portra-native-camera-20261127/flower/report.json test-outputs/portra-native-camera-20261127/portrait/report.json test-outputs/portra-native-camera-20261127/daylight/report.json test-outputs/portra-native-camera-20261127/reflective/report.json test-outputs/portra-native-night-20261127/night/report.json
```

The preliminary and final verified diagnostic reports add approximately .86 MiB:
951.47 MiB aggregate, 18.54 GiB free on D: at review. Both contain compact numeric
evidence, no proxies or RAW copies. The proposed photographic batch should reserve 64 MiB, process
sequentially, prune PFMs after validation and retain only useful comparisons and
reports. Recheck aggregate storage before launching; do not spill onto C: or
duplicate environments, builds or RAW collections.
