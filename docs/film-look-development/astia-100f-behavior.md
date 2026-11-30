# Fujichrome Astia 100F: look and evaluation guide

Status: research and targets, not a calibrated implementation. `astia_100` is
Fujichrome Astia **100F / RAP100F**, ISO 100 daylight color-reversal film for
E-6/CR-56 processing. The intended result is a convincing viewed transparency
or faithful scan, not a claim to simulate every chemical process.

## Evidence and what it can establish

- **Manufacturer:** [Fujifilm bulletin AF3-149E](https://filmcolors.org/wp-content/uploads/2025/12/Fujichrome-Astia-100F-Professional-RAP100F_AF3-149E.pdf)
  describes soft tones and subdued color within the Fujichrome range, portraits
  and fashion, smooth skin gradations, faithful subtle colors and fine grain.
  Its curves are film measurements, not ready-made RGB display curves.
- **Photographer observation:** [Alex Burke's Astia landscape examples](https://www.alexburkephoto.com/blog/2013/02/25/color-film-choices-for-landscapes)
  include a filtered sunrise and an unfiltered snowy forest; the photographer
  reports warm/yellow tendencies. Lighting, filters, scanning and editing are
  confounders; this is not proof of a universal yellow cast.
- **Photographer example:** [ShootTokyo's Astia 100F walk](https://shoottokyo.com/blog/shooting-film-fuji-astia-100f)
  supplies further real-film images; capture and scan details are incomplete.
  Evaluate photos as qualitative references, not numeric calibration targets.
- **Unknown:** matched scene, exposure, fresh stock, processing and scan for our
  RAWs. No claim of exact hue shifts, measured profile coefficients or objective
  authenticity follows from these examples. Digital camera Astia simulations are
  not evidence of the original transparency's response.

## Tone and exposure targets

**Manufacturer-described:** smooth transitions and restrained rendering relative
to other Fujichrome stocks. **Authored targets:** photographs should still have
clear midtone separation, deep but differentiated shadows, plausible bright
highlights and the presence of a slide, not a gray veil or a blocked black mass.
Skin should retain form and delicate highlight-to-shadow gradation. Specular
highlights can approach white without a false gray or colored rim.

Build a continuous toe and shoulder around a useful midtone curve. Underexposure
may deepen shadows and change color; overexposure may lose transparency detail.
Do not impose one universal clipping point or assume a negative-film shoulder.
Check -1, 0 and +1 EV at the film exposure stage, keeping output viewing fixed;
then inspect optional output compensation separately. RAW clipping and lighting
are not reversible by a stock curve. A color cast should not be invented merely
because an image is dark. Daylight balance is not immunity to tungsten or mixed
light; WB metadata does not supply a spectrum.

## Color families: working hypotheses, not measurements

| Family | Review target | Guardrail |
| --- | --- | --- |
| Neutrals | clean whites and grays with subtle, smooth transitions | no unconditional warm/green cast or hue jump at low chroma |
| Skin, peach and orange | gentle warmth, believable complexion and separated highlights | do not bleach skin or compress orange until it becomes gray |
| Reds and pinks | distinct reds and delicate fabric/flower variation | avoid blanket red muting, neon clipping and merged hues |
| Yellow | recognizable warm yellows with highlight detail | avoid gray straw and universal yellow wash |
| Greens | natural separation of foliage, including yellow-green | avoid all greens collapsing into olive, gray or a single hue |
| Cyan and blue | clear sky and water, restrained but still colored | avoid automatic steel-blue/gray conversion or cyan highlights |
| Magenta and violet | retain color distinctions without overpowering skin | avoid pink-to-gray collapse or purple highlight artifacts |
| Deep colors | perceptible color and local separation as exposure falls | avoid black crush or uniform desaturation of all shadows |

These are independent visual goals, not directions to force every pixel toward a
particular hue. The real response depends on light, exposure, viewing and scan.
Fine grain matters, but Fujifilm's RMS granularity 7 is a specific measurement;
it is not the same quantity as the authored PGI 27 in the current profile. Do
not change grain or add artificial glow to compensate for tone/color weakness.

## Existing FilmLab profile audit

`profiles/stocks/astia_100.yaml` is authored, not a Fujifilm measurement. It
sets reversal characteristic gamma 1.18 and latitude 6.4 stops; tone controls
include midtone contrast 0.92, toe 0.36 and shoulder 0.66. Actual ownership and
which curve/channel controls run depend on the selected rendering path; don't
assume every listed control is active or directly equate them to film density.

Potential cumulative color loss deserves an operator-by-operator test:
`saturation_boost` 0.94, red/orange compression 0.38, yellow/green muting 0.12,
cyan/blue highlight compression 0.18, highlight desaturation 0.38, chroma
coupling (highlight 0.55, shadow 0.42), plus density 0.72 and compression 0.62.
The renderer's v2 fixed-exposure zone weighting changes where some of these
operate compared with v1's relative zones. Profile crossover is near neutral;
solver placement and the input baseline are separate possible contributors.
These are hypotheses, not proof any single coefficient is wrong. The reported
crushed/desaturated appearance requires individual stage and visual checks.

Focused active-build Astia comparisons show the first large v1/v2 difference at
color response, not baseline or tone, for a portrait and flower; see the
[contract evidence](analysis-emulation-contract-v1.md#evidence-and-limits).
On visual inspection, the portrait has strong separation but deep clothing
shadows; the flower has subdued red petals and blue water. Neither single image
establishes failure against a matched film reference or explains the cause.

## Evaluation before promoting an upgrade

Use the same RAWs, settings, crop, viewing and output scale for current and
candidate. Start with one portrait, one daylight flower/foliage/sky, one saturated
color scene and one difficult-shadow scene; add different cameras and lighting
before release. Include neutral/colored ramps and neighboring color pairs. Sweep
film exposure -1/0/+1 EV while keeping output exposure fixed, and report any
compensated views separately. Inspect skin, fabric, sky, foliage, warm colors,
white objects and near-black texture at fit and useful crop scales.

First isolate input conversion and placement, then tone, then individual color
operations and their combination; evaluate the full image before optimizing
profile numbers. Require smooth neutral and hue transitions, no detached color
bands, no arbitrary subject-driven changes, and preview/export agreement. A
numerical pass is not a visual pass. Compare to real-film examples with their
unknown lighting/scan caveats; avoid claiming a unique ground-truth scan. Ask
the user to review representative comparisons before adopting the upgraded look.
