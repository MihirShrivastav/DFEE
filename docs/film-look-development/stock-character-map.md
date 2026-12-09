# Film Stock Character Map

**Technical axis definitions:** [Stock Character Space: Technical Axes V1](stock-character-axes-v1.md).
This page is only the provisional inventory and research shortlist; it does not
provide the numerical response coordinates specified by that contract.

2026-12-02. A working map for planning FilmLab stock upgrades. This is not a
rendering change, a similarity score, or a claim that a stock's appearance has
been measured. Use [the evidence atlas](../scene-to-film/stock-evidence-atlas-01.md)
for product identity, sources and gaps; this map organizes the work by visible
character instead of brand, speed or assumed emulsion lineage.

## The Idea

A film look is a point in **many dimensions**, not a position on a single line
from muted to vivid. A stock can be close to another in grain and very different
in the way it renders blues, highlights or shadows. Use an anchor as a starting
reference for a **particular behavior**, not as the parent of the entire look.
All final stock responses remain independently authored and reviewed.

The subject, lighting, exposure, processing, scan/print and display affect the
result. A map coordinate therefore names a product generation and viewing
assumptions, and describes a range of plausible results, not an immutable color.
We cannot recover a light spectrum from a RAW, and a film scan alone cannot
separate the contributions of film and scanner.

## Dimensions

Use the same vocabulary for every stock; the values and ranges are stock-specific.
Do not reduce all axes to one scalar or translate them automatically to YAML.

| Dimension | What to record | Important distinction |
| --- | --- | --- |
| Tone and density | Black/white placement, midtone contrast, shadow density and separation, highlight detail | Dark shadows are not automatically a defect; slide density and a scan's black point are different things. |
| Toe and shoulder | Shape, length and transition across an exposure sweep | A soft shoulder is not permission to invent clipped RAW detail; a negative and a slide need not roll off alike. |
| Color families | Red, orange, yellow, green, cyan, blue and magenta: hue direction, colorfulness, density and separation | Record changes separately in low, middle and high exposure; do not use an object or skin mask. |
| Color compression | Response of strong colors and convergence of neighboring hues, including where color differences are retained | Compression, global saturation, hue shifting and display-gamut clipping are not synonyms. |
| Cast and crossover | Neutral bias and its change across exposure, separately from changes to chromatic colors | Record illumination and white balance; no automatic teal shadows, orange highlights or assumed illuminant spectrum. |
| Exposure and light | Film exposure sweeps under daylight, tungsten and mixed light, with output settings fixed | Day/night are test conditions, not stock categories; a night scene can have very bright highlights. |
| Grain | Visibility and structure in smooth areas, midtones and shadows; size, color variation and scale | Fit, 100% and export can differ. ISO alone does not determine grain. Scanning and resize matter. |
| Halation and bloom | Source, extent, color and intensity under documented lighting | Separate film halation from lens/scanner bloom; a glowing object is not necessarily a light source. |
| Monochrome color-to-tone | Response of red, green and blue subjects, filtration, contrast and tonal placement | Hue, color cast and color compression do not apply as color-film axes; developer matters. |

For each axis use explicit **low / middle / high** or direction only after
review; where unsupported, use `?`. Record exposure as a sweep, not just a
single coordinate. If a property varies with exposure, keep its trajectory and
transition separately: averaging it into a single number loses the behavior we
are trying to emulate.

## Evidence And Confidence

- **M**: manufacturer-described or published measurement, with product,
  conditions, generation and source. Do not equate a datasheet metric with a
  FilmLab control value.
- **V**: photographic observation, including its source and known lighting,
  exposure, processing and scan. A photo is not a matched calibration target.
- **A**: authored FilmLab target or existing profile intent. This can be useful
  without being evidence of the real stock.
- **?**: not yet established. Unknown is not neutral, zero, or an invitation
  to borrow a value from another stock.

The broad positions below are **A: starting hypotheses**, largely transcribed
from FilmLab's existing stock descriptions. They are a coverage and research
map, not verified actual-film coordinates. Even the two reviewed stocks still
need matched evidence to establish accuracy. Where a description says nothing
about an axis, the axis remains unknown. Check the product and process before
using a row; do not read its blurb as a scientific measurement.

## Color Stock Map

`Tone` and `Color` are broad authored starting descriptions; `Texture/light`
records only a currently stated intent. `?` means not established here. Every
row still needs exposure-dependent hue, compression, crossover, toe, shoulder,
and condition-specific review. Brackets name possible **behavioral reference
points to investigate**, not guaranteed similarities or profile dependencies.

| Stock ID | Tone | Color | Texture / light | Investigate against |
| --- | --- | --- | --- | --- |
| `astia_100` | Soft slide | Restrained, skin-oriented; not gray | ? | K64 for reversal contrasts; independent Astia target |
| `cinestill_400d` | Softer than Portra 400, tamed highlights, true black | Daylight; near-neutral greys, deeper reds, rich yellows and greens, violet-leaning blues; see [guide](cinestill-400d-character-guide.md) | Just above Portra 400's grain; no rem-jet, red-orange glow on overexposed highlights only | Distinct from Portra 400 (palette, glow), 250D (saturation, grain) and 800T (balance, halo) |
| `cinestill_50d` | ? | Clean daylight, crisp | ? | Ektar for clean color; 250D for daylight cinema |
| `cinestill_800t` | ? | Tungsten-balanced, lighting-dependent | Strong red halation hypothesis | 500T for lighting and process; do not copy its halo |
| `colorplus_200` | Gentle, Gold's curve | Close to Gold, quieter; dense reds, muted cyans; see [guide](colorplus-200-character-guide.md) | Just coarser than Gold (PGI about 44, unverified) | Gold, UltraMax and Portra 400 gallery anchors; Dehancer exposure test |
| `ektachrome_100` | Slide; ? curve | Clean/cool, blue emphasis hypothesis | ? | Provia for neutral slide; K64 for independent contrast |
| `ektar_100` | Punchy; E-4046 toe about 4 stops under, no shoulder to about +6.6 | Deepest blues, crimson reds, quieter greens; see [guide](ektar-100-character-guide.md) | Finest colour negative (PGI under 25) | Gold, UltraMax and Portra 400 gallery anchors; Velvia for vivid colour, but not the same positive response |
| `fujicolor_c200` | Soft | Slightly cool hypothesis | ? | Superia for Fuji-like colors; independent palette review |
| `fuji_eterna_250d` | Lowest contrast of the V2 negatives; high toe, flatter red record (8563) | Daylight; teal-fresh greens, crimson reds, mint highlights, faintly warm shadows; see [guide](fuji-eterna-250d-character-guide.md) | Just coarser than 250D; rem-jet, near-zero halation | Distinct from Vision3 250D (greens, reds, neutral split), not a muted copy of it |
| `gold_200` | ? | Warm yellow/gold hypothesis | ? | Superia for consumer color; Portra for warm color response |
| `kodachrome_64` | Dense, contrasty slide target | Rich reds and deep color target; exposure response still under review | Fine-grain target; correlated comparison pending | Reviewed anchor; not a universal slide template |
| `portra_160` | Soft | Natural warm-skin hypothesis | Fine-grain intent | Astia for gentle portrait appearance, not slide behavior |
| `portra_400` | Low contrast, long open toe | Creamy skin, clean whites, airy cyan-leaning blues; see [guide](portra-400-character-guide.md) | PGI 37 (Kodak E-4050) | Portra 160 and 800 gallery anchors; Pro 400H for soft portrait palette |
| `portra_800` | ? | Warm portrait / low-light hypothesis | More visible grain intent | Gold for warmth; 500T for low-light controls, not tungsten balance |
| `pro_400h` | Soft; AF3-176E toe about 3 stops under, straight about 7 over | Mint greens, green-leaning cyans, pink reds, neutral whites; see [guide](pro-400h-character-guide.md) | RMS 4 (Fujifilm), just coarser than Portra 400 | Portra 400 anchor; Lomography and Flickr galleries |
| `provia_100f` | Slide; ? curve | Neutral color hypothesis | ? | Ektachrome for clean slide; independent curve |
| `superia_400` | Consumer contrast target | Vivid consumer color, green/skin behavior under review | Visible grain target; model selection is separate | Reviewed anchor; not a generic Fuji template |
| `ultramax_400` | Firmer than Portra 400, deep blacks | Vivid everyday color; see [guide](ultramax-400-character-guide.md) | PGI 46 (Kodak E-7023) | Gold and Superia gallery anchors; own targets |
| `velvia_100` | Slide; ? curve | Vivid color hypothesis | ? | Velvia 50 or Ektar for colorfulness; independent hue/tonal review |
| `velvia_50` | Dense blacks hypothesis | Intense color hypothesis | ? | Ektar for vivid color; K64 for reversal contrast, independently |
| `vision3_250d` | Lowest V2 contrast, long shoulder (H-1-5207) | Quietest V2 palette, scanned ECN-2; see [guide](vision3-250d-character-guide.md) | Very fine; rem-jet, near-zero halation | Distinct from Eterna 250D and CineStill 400D |
| `vision3_500t` | Low contrast like 250D; parallel curves (H-1-5219) | Tungsten-balanced; quiet reds, prominent cyan, neutral greys; see [guide](vision3-500t-character-guide.md) | About twice 250D's rms; anti-halation undercoat, near-zero halation | Distinct from 800T (halos, contrast, reds) and 250D (grain, cyan, design light) |

These proposed cross-references are shortlists for asking questions, not
neighbors computed from data. Particularly, similarity on one axis does not
imply proximity on the remaining axes. Do not use a stock's manufacturer name
as a matching criterion. Kodak's current 5219 data describes an anti-halation
undercoat, so its construction must not be silently equated with older remjet
or with CineStill; see the [evidence atlas](../scene-to-film/stock-evidence-atlas-01.md).

## Monochrome Stock Map

These are also **A: unvalidated existing-description hypotheses**, not
measured stock coordinates. All require color-to-tone, developer, exposure,
toe/shoulder and 100% grain review. `?` is deliberately retained rather than
guessing spectral response from a name or ISO.

| Stock ID | Tone hypothesis | Grain / detail hypothesis | Behavioral comparison to investigate |
| --- | --- | --- | --- |
| `delta_100` | Clean/crisp; curve ? | Fine | T-Max 100 for fine structure, not assumed identical |
| `delta_3200` | Atmospheric; curve ? | Coarse | Tri-X for grain character at declared exposure/development |
| `delta_400` | Clean modern tones | ? | T-Max 400 for tonal and grain comparison |
| `eastman_double_x` | Deep cinema shadows | ? | Tri-X for contrast; identify developer and EI |
| `fp4_plus_125` | Rich midtones | Fine | Acros and T-Max 100 for fine grain, separately assess toe |
| `hp5_plus` | Forgiving, soft hypothesis | Visible | Tri-X for contrast and grain, independently |
| `neopan_acros_100` | Silvery midtones | Very fine | FP4 and T-Max 100; establish original versus II |
| `pan_f_plus_50` | High contrast | Extremely fine | K64 only for tonal contrast questions, not color or process |
| `tmax_100` | Smooth | Very fine | Delta 100 and Acros for detail/texture |
| `tmax_400` | Clean modern tones | Sharp/clean | Delta 400 for tonal and grain comparison |
| `tri_x_400` | Punchy | Visible/gritty | HP5 and Double-X for individual tonal and grain axes |

## Anchor Selection

We have two practical starting anchors, not two complete descriptions of the
whole space: [Superia 400](superia-review-brief.md) for a vivid negative target
and [K64](kodachrome64-filmlab-review-01.md) for a contrasty reversal target.
Both were reviewed with the user; K64 grain remains incompletely qualified.
Neither has matched-exposure film calibration. Their stock identifiers and
authored film responses remain independent.

The next anchors should fill **demonstrated gaps**, not a brand quota:

1. A gentle professional color negative with credible skin, color-family and
   highlight behavior. Portra 400 is a candidate, not an automatic winner.
2. A warm consumer negative with independently reviewed exposure-dependent
   color and crossover. Gold 200 is a candidate; its earlier experimental
   version is not evidence that this gap is solved.
3. A tungsten-balanced cinema negative reviewed in tungsten, daylight and mixed
   light. VISION3 500T is a candidate, with generation and process specified.
4. A clean or highly vivid E-6 slide response if it adds a region not covered
   by K64; investigate Ektachrome/Provia or Velvia based on evidence.
5. A monochrome anchor with characterized color-to-tone response, tonal curve
   and grain under a declared developer, for example Tri-X or HP5 after review.

Evaluate coverage on each axis before adding an anchor. A stock can be a good
anchor for one dimension without being the nearest stock overall. Real film
similarity is a hypothesis to test, not an inheritance tree.

## Using The Map To Develop A Stock

1. Identify the exact product and generation, processing, format, lighting,
   exposure range and scan/print assumptions. Record sources and missing data.
2. Describe the stock independently first: tone, each hue family, compression,
   crossover, exposure, grain and light. Mark each observation M, V, A or ?.
3. Pick references **per dimension** using only documented behavior. A warm
   palette does not authorize copying another stock's shadows or grain.
4. Trace the existing FilmLab rendering and identify specific gaps against the
   target. Change the responsible controls or established engine behavior;
   do not apply image-global statistics to silently redesign the stock.
5. Review portraits, foliage, sky, saturated colors, difficult shadows and
   bright sources across exposure. Include grain-off and 100% grain checks,
   fixed output settings and both preview and export where relevant.
6. Document visual gains, tradeoffs and remaining unknowns. A numerical test
   protects behavior but cannot certify a look; scanners and light vary.
   Stop after two unsuccessful attempts at the same issue and reassess.

Only after evidence is sufficient should we assign explicit ranges or calculate
similarity. Any future distance calculation must report its included axes,
conditions, evidence confidence and missing dimensions. It must not treat
unknown values as zero, average away opposite hue shifts, or silently make
stocks dependent on an anchor. This map itself changes no profiles or app.
