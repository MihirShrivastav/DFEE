# HP5 Plus black-and-white negative data

This note records where the `bw_negative_density` block and the `spectral:` list for
`profiles/stocks/hp5_plus.yaml` come from. The method and trust rules are the same as for
Tri-X 400 (see `tri-x-400-bw-negative-data.md`). The numbers are read from the manufacturer's
figures by a tool. They are not measurements, and they make no claim about how closely a
render matches the film. Task 2 adds the grey weights; Task 8 adds the inferred push rows.

## Sources

- Ilford **HP5 Plus fact sheet, July 2004 edition**,
  <https://125px.com/docs/film/ilford/HP5+-200407.pdf> (vector). Used:
  - **Characteristic Curves** (page 5): HP5 Plus 35 mm, ILFORD ILFOTEC HC (1+31),
    6 1/2 minutes, 20 °C, intermittent agitation; one curve; **relative** log exposure axis.
  - **Spectral sensitivity, wedge spectrogram to tungsten light (2850 K)** (page 1).
- Ilford **HP5 Plus technical information, November 2018 edition**,
  <https://125px.com/docs/film/ilford/HP5-Plus_201811.pdf> (raster figures). Used:
  - the same wedge spectrogram as a 515 × 264 image (page 1), traced as a cross-check;
  - the development-time table (page 4), which Task 8 uses. ILFOTEC HC 1+31 lists EI 400,
    800 and 1600.

ilfordphoto.com refused automated download, so both editions come from the 125px.com mirror.

## Method

Run `tools/bw_datasheet_data.py hp5_plus <hp5_2004.pdf> <outdir> --raster-check <hp5_2018.pdf>`
with the research venv (`python -I`).

- **Curve.** The axes are calibrated from the figure's gridline paths (relative log exposure
  1 and 4) and tick paths (density 1.0 and 2.0). The curve is the one 1.5-pt path in the
  figure. There is no legend, so its time comes from the caption.
- **Absolute exposure axis (derived).** Ilford's axis is relative. The tool places the curve so
  that its speed point, base + fog + 0.10, sits at log10(0.8 / speed_iso) = log10(0.8/400) =
  −2.699 log lux-s. This is the ISO 6 relation between speed and the exposure at that point.
  The speed point is at relative log H 1.077, so the axis shifts by −3.776. The resampled curve
  then gives 0.8/H = 399. That is the anchor reproducing itself, not an independent check.
  The traced curve runs from relative 0.0 to 4.12, and the block covers log H −3.70 to +0.30.
- **Wedge spectrogram (vector, 2004).** The axes are calibrated from the tick paths (400 and
  650 nm; 0.5 and 1.0). The outline is the one 1.51-pt path, traced 355–655 nm.
- **Wedge spectrogram (raster, 2018), cross-check.** The existing raster mode
  (`reversal_datasheet_data.raster_trace`) cannot calibrate this figure: it needs evenly
  spaced gridlines on both axes, and the wedge has only a frame and outside tick marks.
  `raster_wedge` instead finds the frame from rows and columns that are mostly ink, and
  calibrates from the six wavelength ticks and two sensitivity ticks outside it. The outline
  is the median ink row per column, and no guide points are used. Against the vector trace
  over 355–655 nm, the mean absolute difference is 0.004 and the maximum is 0.028, at the
  steep red edge (655 nm). The two editions print the same curve, so the vector trace is used.

Overlays:

- [`bw-traces/hp5_plus_ilfotec_hc.png`](bw-traces/hp5_plus_ilfotec_hc.png): the points sit on
  the printed curve. They are drawn on Ilford's relative axis.
- [`bw-traces/hp5_plus_spectral.png`](bw-traces/hp5_plus_spectral.png): the points sit on the
  wedge outline.
- [`bw-traces/hp5_plus_spectral_2018_raster_check.png`](bw-traces/hp5_plus_spectral_2018_raster_check.png):
  the 2018 raster (blue) and the 2004 vector trace (red) over the 2018 image, at half
  resolution.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| `log_h` | −3.70 … +0.30, step 0.1 | **derived** | Ilford's relative axis, anchored by the ISO 6 speed relation at the box speed (above). The curve's shape and spacing along the axis come from the manufacturer; its absolute position does not. |
| `development_minutes` | 6.5 | manufacturer | The figure caption. |
| `density` | one row | manufacturer | Traced path, base + fog included. Ilford does not name the densitometry. The monotone clamp changed it by at most 0.0006. |
| `base_fog` | 0.167 | manufacturer | The flat start of the curve. |
| `normal_minutes` | 6.5 | manufacturer | The caption, and the page 4 table (2018): ILFOTEC HC 1+31 at EI 400, 6 1/2 min. |
| `push_minutes` | null × 5 | TODO for Task 8 | **Inferred**, not data. Task 8 builds HP5's push rows from Ilford's per-EI times (page 4, 2018) and the Tri-X time-to-contrast relationship, and labels them inferred. |
| `speed_iso` | 400 | manufacturer | Box speed (ISO 400/27°). |
| `spectral` | wedge outline, 355–655 nm | manufacturer curve; units assumed | See below. |

Derived check (not in the block): window gradient 0.611. This is the engine's fixed-window
definition: from the speed point over 2.0 log H.

**Wedge units (concern for Task 2).** The ordinate is labelled "Sensitivity" with ticks 0.5
and 1.0, and 0 at the frame bottom. A wedge spectrogram's outline height is proportional to
log sensitivity, but Ilford states neither the wedge constant nor the zero. The `spectral:`
list keeps the printed values and treats one axis unit as one log10 unit of sensitivity to
2850 K tungsten. If the true scale differs, the spectral shape after `10**x` changes, and so
do the grey weights. Task 2 should record this assumption with the weights.

## Grey weights

Trust label: **derived** (computed from the traced wedge outline; not a manufacturer value).

```yaml
color_response:
  pan_weight_r: 0.1344
  pan_weight_g: 0.3332
  pan_weight_b: 0.5324
```

Method: `tools/bw_grey_weights.py hp5_plus SPECTRAL_YAML --tungsten-2850`. The wedge
spectrogram is to 2850 K tungsten, so `S` is `10**wedge(λ)` divided by the Planck 2850 K
spectrum (an equal-energy basis), then integrated against the Mallett–Yuksel sRGB primaries
under D65 over 380–720 nm at 5 nm and normalised to sum to 1. The formula, colour-science
version, licence and API page are recorded in the Tri-X 400 note.

Assumptions:
- **One axis unit is one log10 unit of sensitivity** (the wedge-units assumption above).
  Ilford does not state the wedge constant or zero. As a spread check, halving or doubling
  the axis scale moves the weights to (0.1403, 0.3198, 0.5399) and (0.1322, 0.3657, 0.5021).
- The trace spans 355–655 nm; `S` is 0 above 655 nm. The outline is at 0.023 there and
  falling, so the cut loses little.
- Skipping the Planck division would give (0.2218, 0.4559, 0.3223); it is the largest single
  influence on this stock's weights.

No accuracy claim.

## Traced output

Tool output, verbatim (Task 8 pastes the block and Task 2 reads the `spectral:` list):

```yaml
# Ilford HP5 Plus fact sheet, July 2004 edition (vector)
# https://125px.com/docs/film/ilford/HP5+-200407.pdf
# Read from the PDF's vector paths by tools/bw_datasheet_data.py (manufacturer data unless marked).
# Derived: relative axis shifted by -3.776 (speed point at relative log H 1.077 placed at log10(0.8/400) = -2.699).
# p. 5, Characteristic Curves, HP5 Plus 35 mm, ILFOTEC HC (1+31) 6 1/2 min: 1 row(s) [6.5] min, log H -3.70..0.30 (overlap of all curves), overlay hp5_plus_ilfotec_hc.png
#   6.5 min: D-min 0.167, D at end 2.129, speed point log H -2.697 (0.8/H = 399), window gradient 0.611, monotone fix 0.0006
bw_negative_density:
  # log_h: absolute log10 lux-seconds (derived: relative axis anchored by speed).
  log_h: [-3.70, -3.60, -3.50, -3.40, -3.30, -3.20, -3.10, -3.00, -2.90, -2.80, -2.70, -2.60, -2.50, -2.40, -2.30, -2.20, -2.10, -2.00, -1.90, -1.80, -1.70, -1.60, -1.50, -1.40, -1.30, -1.20, -1.10, -1.00, -0.90, -0.80, -0.70, -0.60, -0.50, -0.40, -0.30, -0.20, -0.10, 0.00, 0.10, 0.20, 0.30]
  development_minutes: [6.50]  # manufacturer (legend / caption)
  # density: diffuse density incl. base + fog, row-major (one row per development time); manufacturer curves.
  density: [0.167, 0.167, 0.167, 0.167, 0.168, 0.173, 0.182, 0.196, 0.214, 0.238, 0.266, 0.301, 0.342, 0.388, 0.441, 0.500, 0.564, 0.632, 0.703, 0.772, 0.838, 0.904, 0.969, 1.035, 1.100, 1.165, 1.230, 1.295, 1.360, 1.424, 1.489, 1.553, 1.617, 1.682, 1.746, 1.810, 1.874, 1.938, 2.002, 2.065, 2.129]
  base_fog: 0.167  # manufacturer: lowest traced density of the curve nearest the normal time
  normal_minutes: 6.5  # manufacturer (processing table / caption)
  push_minutes: [null, null, null, null, null]  # TODO Task 8: inferred from Ilford's per-EI times
  speed_iso: 400  # manufacturer (box speed)
  reference_developer: "ILFORD ILFOTEC HC (1+31), 20 C, intermittent agitation"
  grey_weights_source: "Ilford HP5 Plus wedge spectrogram to tungsten light (2850 K), via tools/bw_grey_weights.py --tungsten-2850"
# p. 1, Spectral sensitivity, wedge spectrogram to tungsten light (2850 K): wedge outline; overlay hp5_plus_spectral.png
# spectral: relative log sensitivity to 2850 K tungsten (the wedge outline height, axis as printed).
spectral: [[355, 0.013], [360, 0.098], [365, 0.181], [370, 0.263], [375, 0.343], [380, 0.421], [385, 0.496], [390, 0.567], [395, 0.628], [400, 0.672], [405, 0.704], [410, 0.728], [415, 0.747], [420, 0.763], [425, 0.776], [430, 0.788], [435, 0.799], [440, 0.808], [445, 0.815], [450, 0.820], [455, 0.822], [460, 0.824], [465, 0.824], [470, 0.822], [475, 0.819], [480, 0.814], [485, 0.808], [490, 0.798], [495, 0.785], [500, 0.779], [505, 0.780], [510, 0.787], [515, 0.801], [520, 0.819], [525, 0.838], [530, 0.858], [535, 0.878], [540, 0.897], [545, 0.916], [550, 0.935], [555, 0.953], [560, 0.967], [565, 0.976], [570, 0.980], [575, 0.981], [580, 0.977], [585, 0.966], [590, 0.943], [595, 0.923], [600, 0.913], [605, 0.908], [610, 0.908], [615, 0.916], [620, 0.929], [625, 0.934], [630, 0.915], [635, 0.769], [640, 0.549], [645, 0.348], [650, 0.168], [655, 0.023]]
# Raster check, 2018 edition wedge (515x264 image): 355..655 nm; against the 2004 vector trace over 355..655 nm: mean |diff| 0.004, max |diff| 0.028 at 655 nm; overlay hp5_plus_spectral_2018_raster_check.png (blue 2018 raster, red 2004 vector)
```
