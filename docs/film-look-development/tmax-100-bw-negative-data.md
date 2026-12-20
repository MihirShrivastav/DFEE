# T-Max 100 black-and-white negative data

This note records where the `bw_negative_density` block and the `spectral:` list for
`profiles/stocks/tmax_100.yaml` come from. The method and trust rules are the same as for
Tri-X 400 (see `tri-x-400-bw-negative-data.md`). The numbers are read from the manufacturer's
figures by a tool. They are not measurements, and they make no claim about how closely a
render matches the film. Task 2 adds the grey weights; Task 7 adds the push table and pull times.

## Source

Kodak publication **F-4016**, *KODAK PROFESSIONAL T-MAX 100 Film*,
<https://imaging.kodakalaris.com/sites/default/files/files/products/f4016_tmax_100.pdf>. The
figures are vector paths. Used:

- **Characteristic Curves** (page 8, bottom): daylight exposure, KODAK PROFESSIONAL T-MAX
  Developer, small tank, 20 °C, diffuse visual density; 6, 7, 10 and 12 minutes. This is the
  block's family (reference developer). The same page also has D-76 (6/7.5/10 min) and
  T-MAX RS (8/10.5/13/15 min) families; they are not traced.
- **Spectral Sensitivity Curves** (page 8): effective exposure 1.4 s, D-76, diffuse visual;
  two curves labelled on the figure "0.3 greater than D-min" (upper) and "1.0 greater than
  D-min" (lower), log sensitivity.
- Processing tables: page 3 (normal times), page 5 (push times).

Diffuse rms granularity is 8 (page 8, D-76).

## Method

Run `tools/bw_datasheet_data.py tmax_100 <f4016.pdf> <outdir>` with the research venv
(`python -I`). The axes are calibrated from the figure's tick and gridline paths, and the
curves are separated by dash pattern and named from the legend text (it read 12/10/7/6
minutes, as expected). The family is resampled at 0.1 log H on the overlap of its curves
(log H −3.10 to +0.30); the monotone clamp changed nothing.

The 12-minute curve leaves the top of the figure (D 3.0) at about log H +0.39. The other three
continue to about +0.65, but the shared grid ends at +0.30. Above that, the block has no
data; the engine holds the end values.

The spectral figure starts at 400 nm (no data below). Its upper curve ends at the 700 nm
gridline, and the 5 nm list runs from 400 to 695 nm.

Overlays:

- [`bw-traces/tmax_100_tmax_dev.png`](bw-traces/tmax_100_tmax_dev.png): all four rows sit on
  the printed lines.
- [`bw-traces/tmax_100_spectral.png`](bw-traces/tmax_100_spectral.png): both curves sit on
  the lines.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| `log_h` | −3.10 … +0.30, step 0.1 | manufacturer axis | The overlap of the four traced curves (limited by the 12-minute curve at D 3.0). |
| `development_minutes` | 6, 7, 10, 12 | manufacturer | Read from the legend text. |
| `density` rows | see block | manufacturer | Traced paths, diffuse visual, base + fog included. |
| `base_fog` | 0.243 | traced lower bound | Lowest traced density of the 7-minute row, the published time nearest the 7.5-minute normal. The 6- and 7-minute rows share it, and the 10- and 12-minute rows reach 0.298. The figure starts at log H −3.10 and the 7-minute curve still rises slightly there (0.246 at −3.00), so the true base + fog may be a little lower. |
| `normal_minutes` | 7.5 | manufacturer | Page 3 small-tank table, T-MAX (1:4) at 68 °F: 7 1/2 min. It is not one of the plotted times, so the engine interpolates between 7 and 10 min. |
| `push_minutes` 0 | 7.5 | manufacturer | As normal. |
| `push_minutes` +1 (EI 200) | 7.5 | manufacturer | Page 5 small-tank push table, T-MAX at 68 °F: 7 1/2 min, the same as normal; page 1 lists EI 200 as "Normal Processing". Kept as printed (see Push table). |
| `push_minutes` +2 (EI 400) | 12.25 | manufacturer | Page 5, T-MAX at 68 °F: 12 1/4 min, 0.25 min beyond the longest plotted curve (12 min); that row is already past the engine's 1.25 × normal cap, so the engine holds it (see Push table). |
| `push_minutes` −1, −2 | 5.44, 3.90 | derived | Not printed. From the page 9 contrast-index chart (see Push table). |
| `speed_iso` | 100 | manufacturer | Box speed. |
| `spectral` | upper curve (0.3 above D-min), 400–695 nm | manufacturer curve | Labelled on the figure, consistent with the sensitivity definition. |

Derived checks (the tool prints them; not in the block):

| Row | Speed point (D-min + 0.10) | 0.8 / H | Window gradient |
| --- | --- | --- | --- |
| 6 min | log H −2.250 | 142 | 0.514 |
| 7 min | −2.255 | 144 | 0.592 |
| 10 min | −2.348 | 178 | 0.708 |
| 12 min | −2.366 | 186 | 0.799 |

The window gradient is the engine's fixed-window definition, not Kodak's contrast index. At
the 7-minute curve, 0.8/H gives 144 against the box speed of 100: about half a stop faster
than rated. The ISO speed conditions (ΔD 0.80 over 1.30 log H) are not checked, and the
sheet's curves are daylight exposures. This is recorded as a difference. It is not corrected,
because the engine anchors mid-grey on `speed_iso`.

The gap between the two spectral curves runs from 0.900 (455 nm) to 1.222 (620 nm) over
400–620 nm, so the choice of curve tilts the shape by up to about 0.3 log units. The lower curve is
kept as a comment in the output below.

## Push table

The profile's `push_minutes` (stops −2..+2) are `[3.90, 5.44, 7.50, 7.50, 12.25]`.

| Stop | Minutes | Kind | Source |
| --- | --- | --- | --- |
| −2 | 3.90 | derived | Contrast-index chart, T-MAX line, extended below its printed range (method below) |
| −1 | 5.44 | derived | As −2 |
| 0 | 7.50 | manufacturer | p. 3 small-tank table, T-MAX (1:4) at 68 °F: 7 1/2 min |
| +1 (EI 200) | 7.50 | manufacturer | p. 5 small-tank push table, T-MAX at 68 °F: 7 1/2 min; p. 1 calls EI 200 "Normal Processing" |
| +2 (EI 400) | 12.25 | manufacturer | p. 5 small-tank push table, T-MAX at 68 °F: 12 1/4 min |

EI 800 (+3) is outside the control's −2..+2 range (T-MAX developer: 75 °F only, 11 3/4 min),
so it is not used.

**Push +1 develops exactly as normal.** That is Kodak's printed table, and it is kept as data.
The +1 sweep step therefore renders like 0 for T-Max 100, as it does for Tri-X.

**Push +2 lies just past the data.** 12.25 min is 0.25 min beyond the 12-minute curve. The
engine's extrapolation cap is measured against the normal CI (0.615 at 7.5 min): a push may
not exceed 1.25 × normal, and never falls below the nearest row. The 12-minute row is already
1.304 × normal, past the cap, so +2 holds that row: realised 1.304 × normal (engine output,
derived). (Before the final-review fix the cap was measured against the 12-minute row and +2
realised 1.320.)

**The log H grid ends at +0.30.** The 12-minute curve leaves the top of the figure (D 3.0) at
about +0.39, so the shared grid ends at +0.30. The 6-, 7- and 10-minute curves continue on the
sheet to about +0.65, but in the block all four rows are held flat above +0.30. With grey at
log H −1.10 (0.8/S + 1.0 at ISO 100), the table covers about 4.6 stops above grey, against 6.6
for Tri-X. Scene values beyond that print at the row's end density.

**Pull times (derived).** Kodak prints no pull times. They are read off the **Contrast Index
Curves** figure (p. 9, top left: small tank, 68 °F, diffuse visual), whose T-MAX line is traced
from the PDF's vector path. Legend samples were matched to curves by dash pattern and stroke
width: D-76 (1:1) and T-MAX are both solid lines, at widths 1.08 and 0.72. The script is a
scratch driver over `tools/bw_datasheet_data.py`'s helpers, as for Tri-X. Axis ticks: 4 min at
x 77.44 and 16 min at x 235.49; CI 0.3 at y 273.72 and 0.8 at y 119.99.

- **Traced T-MAX line.** It runs from (7.70 min, CI 0.560) to (14.50 min, 0.820) and curves
  slightly upward.
  - The least-squares straight line over the traced points is CI = 0.2611 + 0.0379 t. Its
    largest residual is 0.010.
  - It reads CI 0.545 at the 7.5-minute normal (just below the printed start) and 0.725 at
    12.25 min.
  - F-4016 prints no aim CI. All lines on the figure start at CI 0.56; the T-MAX line starts
    at 7.70 min, slightly later than the 7.5-minute table time. Recorded, not reconciled.
- **Target CI for a pull of n stops:** CI_n = CI_7.5 × 1.80 / (1.80 + 0.30 n), the same rule as
  the Tri-X note (average scene 2.20 log less 0.40 flare; a pull of n stops fits a range
  0.30 n longer onto the same paper). Trust: derived, a sensitometric rule of thumb, not a
  Kodak pull table. Sources as in the Tri-X note.
- **Results.** Pull −1: target CI 0.467, giving **5.44 min**. Pull −2: target CI 0.409, giving
  **3.90 min**. Both lie below the line's lowest printed time (7.70 min), so the line is
  extended. 3.90 min is under the 5-minute time that Kodak warns may give poor uniformity.
- **What the engine does with them.** Both times are below the first plotted curve (6 min),
  whose window gradient (0.514) is already 0.837 × normal (0.615 at 7.5 min, a 7/10-minute
  blend). The engine follows a least-squares CI trend over all four rows (about 0.046 per
  minute; the chart's line is 0.038), anchored at the 6-minute row, and holds a pull at or
  above 0.75 × the normal CI.
  - At 5.44 min: CI 0.489, **0.795 of normal** (chart target 0.857).
  - At 3.90 min the trend gives about 0.42, below the cap, so −2 is held at 0.75 × normal:
    CI 0.461, **0.750 of normal** (target 0.750).
  - Realised values are engine output (derived). −1 stays flatter than the chart target because
    the traced 6-minute curve is itself flatter than the target; the traced curves are not
    changed. (Before the final-review fix the engine used the 6–7-minute step, 0.078 per
    minute, capped against the 6-minute row, and realised 0.773 and 0.650 of normal.)

## Grey weights

Trust label: **derived** (computed from the traced `spectral:` list; not a manufacturer value).

```yaml
color_response:
  pan_weight_r: 0.1749
  pan_weight_g: 0.3885
  pan_weight_b: 0.4366
```

Method: `tools/bw_grey_weights.py tmax_100 SPECTRAL_YAML`. The same computation as the Tri-X
400 note ("Grey weights" there records the formula, colour-science version, licence and API
page): `S` is `10**log_sensitivity` from the upper curve (D 0.3 above D-min), integrated
against the Mallett–Yuksel sRGB primaries under D65 over 380–720 nm at 5 nm, then
normalised to sum to 1. The printed curve runs 400–695 nm, so `S` is 0 for 380–395 nm
(the curve is high there, 1.5 log at 400 nm, so this drops a little blue weight); the red end
is covered through 695 nm. Effective exposure 1.4 s, D-76, diffuse visual. No accuracy claim.

## Traced output

The `#` comment lines are tool output, verbatim (Task 2 reads the `spectral:` list). The
`bw_negative_density` block is the shipped block, copied from `profiles/stocks/tmax_100.yaml`
with its labels; it replaces the tool's emitted block, whose `base_fog` label and
`push_minutes` (nulls for the pulls) predated the push table.

```yaml
# Kodak F-4016, KODAK PROFESSIONAL T-MAX 100 Film
# https://imaging.kodakalaris.com/sites/default/files/files/products/f4016_tmax_100.pdf
# Read from the PDF's vector paths by tools/bw_datasheet_data.py (manufacturer data unless marked).
# p. 8, Characteristic Curves (daylight), T-MAX Developer, small tank: 4 row(s) [6.0, 7.0, 10.0, 12.0] min, log H -3.10..0.30 (overlap of all curves), overlay tmax_100_tmax_dev.png
#   6 min: D-min 0.243, D at end 1.762, speed point log H -2.250 (0.8/H = 142), window gradient 0.514, monotone fix 0.0000
#   7 min: D-min 0.243, D at end 1.973, speed point log H -2.255 (0.8/H = 144), window gradient 0.592, monotone fix 0.0000
#   10 min: D-min 0.298, D at end 2.542, speed point log H -2.348 (0.8/H = 178), window gradient 0.708, monotone fix 0.0000
#   12 min: D-min 0.298, D at end 2.879, speed point log H -2.366 (0.8/H = 186), window gradient 0.799, monotone fix 0.0000
bw_negative_density:
  # Manufacturer axis: absolute log10 lux-seconds, the overlap of the four traced curves. It
  # ends at +0.30 because the 12-min curve leaves the figure at D 3.0; the 6-10 min curves
  # continue to about +0.65 on the sheet but are held flat above +0.30 here.
  log_h: [-3.10, -3.00, -2.90, -2.80, -2.70, -2.60, -2.50, -2.40, -2.30, -2.20, -2.10, -2.00, -1.90, -1.80, -1.70, -1.60, -1.50, -1.40, -1.30, -1.20, -1.10, -1.00, -0.90, -0.80, -0.70, -0.60, -0.50, -0.40, -0.30, -0.20, -0.10, 0.00, 0.10, 0.20, 0.30]
  # Manufacturer: p. 8 characteristic curves (daylight), T-MAX Developer, small tank (legend text).
  development_minutes: [6.00, 7.00, 10.00, 12.00]
  # Manufacturer curves (traced): diffuse visual density incl. base + fog, one row per time.
  density: [0.243, 0.246, 0.249, 0.252, 0.257, 0.266, 0.279, 0.299, 0.327, 0.360, 0.392, 0.425, 0.467, 0.519, 0.575, 0.629, 0.681, 0.731, 0.780, 0.829, 0.881, 0.936, 0.990, 1.043, 1.098, 1.154, 1.212, 1.274, 1.339, 1.406, 1.475, 1.544, 1.615, 1.688, 1.762, 0.243, 0.246, 0.249, 0.252, 0.257, 0.266, 0.279, 0.299, 0.327, 0.363, 0.407, 0.457, 0.513, 0.573, 0.633, 0.692, 0.750, 0.807, 0.863, 0.918, 0.974, 1.031, 1.088, 1.147, 1.209, 1.274, 1.344, 1.417, 1.492, 1.568, 1.647, 1.726, 1.807, 1.889, 1.973, 0.298, 0.302, 0.308, 0.316, 0.329, 0.345, 0.364, 0.385, 0.410, 0.446, 0.495, 0.558, 0.629, 0.703, 0.779, 0.855, 0.930, 1.004, 1.075, 1.144, 1.212, 1.280, 1.350, 1.423, 1.499, 1.579, 1.667, 1.762, 1.863, 1.968, 2.079, 2.194, 2.311, 2.427, 2.542, 0.298, 0.302, 0.306, 0.312, 0.320, 0.334, 0.354, 0.384, 0.424, 0.477, 0.540, 0.615, 0.696, 0.782, 0.871, 0.961, 1.049, 1.134, 1.215, 1.292, 1.367, 1.441, 1.516, 1.593, 1.674, 1.760, 1.855, 1.958, 2.071, 2.193, 2.324, 2.461, 2.601, 2.742, 2.879]
  # Traced lower bound: lowest traced density of the 7-min curve (log H -3.10), the plotted
  # time nearest the 7.5-min normal; the 6- and 7-min rows share it, the 10- and 12-min rows
  # sit at 0.298. The figure starts at -3.10, so the true base + fog may be a little lower.
  base_fog: 0.243
  # Manufacturer: p. 3 small-tank table, T-MAX Developer (1:4) at 68 F: 7 1/2 min. Not a
  # plotted time; the engine blends the 7- and 10-min rows.
  normal_minutes: 7.5
  # Stops -2..+2 (minutes):
  #   -2 = 3.90, -1 = 5.44: derived. Target CI = traced CI at 7.5 min x 1.80 / (1.80 + 0.30 n)
  #        (average scene 2.20 log less 0.40 flare; a pull of n stops lengthens the range at
  #        fixed paper exposure range), read off the T-MAX line of the p. 9 small-tank
  #        Contrast Index Curves extended below its lowest printed time (7.70 min). Kodak warns
  #        tank times under 5 min may give poor uniformity (-2 is under 5 min).
  #        Realised in the engine (fixed-window CI of the developed curve / CI at 7.5 min): the
  #        6-min row is already 0.837x normal, so below it the engine follows the all-row CI trend
  #        from that row: -1 = 0.795x (target 0.857x), -2 = 0.750x (the 0.75x-normal cap; target
  #        0.75x). [derived, engine output]
  #    0 = 7.5: manufacturer (normal).
  #   +1 = 7.5: manufacturer, p. 5 small-tank push table, EI 200, T-MAX at 68 F (7 1/2 min,
  #        the same as normal; p. 1 lists EI 200 as "Normal Processing"). Push +1 therefore
  #        develops as normal.
  #   +2 = 12.25: manufacturer, p. 5 small-tank push table, EI 400, T-MAX at 68 F
  #        (12 1/4 min), 0.25 min past the 12-min curve. The 12-min row is already 1.304x the
  #        normal CI, past the 1.25x-normal cap, so the engine holds that row: realised 1.304x.
  push_minutes: [3.90, 5.44, 7.50, 7.50, 12.25]
  # Manufacturer: box speed.
  speed_iso: 100
  reference_developer: "KODAK PROFESSIONAL T-MAX Developer (1:4), small tank, 20 C, agitation at 30 s"
  grey_weights_source: "Kodak F-4016 p. 8 Spectral Sensitivity Curves, via tools/bw_grey_weights.py"
# p. 8, Spectral Sensitivity Curves (effective exposure 1.4 s, D-76, diffuse visual): no legend; upper curve is D 0.3 above D-min by the sensitivity definition; overlay tmax_100_spectral.png
# spectral: log sensitivity (log10 of 1 / (erg/cm^2)), upper curve (0.3 above fog / D-min).
spectral: [[400, 1.500], [405, 1.474], [410, 1.446], [415, 1.414], [420, 1.382], [425, 1.351], [430, 1.322], [435, 1.295], [440, 1.269], [445, 1.245], [450, 1.215], [455, 1.184], [460, 1.155], [465, 1.125], [470, 1.094], [475, 1.061], [480, 1.027], [485, 1.001], [490, 0.987], [495, 0.981], [500, 0.983], [505, 0.991], [510, 1.005], [515, 1.026], [520, 1.051], [525, 1.074], [530, 1.091], [535, 1.099], [540, 1.100], [545, 1.100], [550, 1.100], [555, 1.101], [560, 1.109], [565, 1.125], [570, 1.143], [575, 1.153], [580, 1.152], [585, 1.138], [590, 1.117], [595, 1.090], [600, 1.060], [605, 1.030], [610, 1.002], [615, 0.978], [620, 0.967], [625, 0.976], [630, 0.992], [635, 0.987], [640, 0.905], [645, 0.715], [650, 0.433], [655, 0.121], [660, -0.156], [665, -0.390], [670, -0.603], [675, -0.807], [680, -1.008], [685, -1.214], [690, -1.419], [695, -1.593]]
# lower curve (1.0 above fog / D-min), evidence: [[400, 0.500], [405, 0.497], [410, 0.487], [415, 0.467], [420, 0.444], [425, 0.422], [430, 0.400], [435, 0.379], [440, 0.360], [445, 0.339], [450, 0.315], [455, 0.284], [460, 0.250], [465, 0.214], [470, 0.178], [475, 0.140], [480, 0.102], [485, 0.066], [490, 0.037], [495, 0.017], [500, 0.008], [505, 0.011], [510, 0.021], [515, 0.036], [520, 0.054], [525, 0.074], [530, 0.091], [535, 0.099], [540, 0.104], [545, 0.109], [550, 0.106], [555, 0.089], [560, 0.065], [565, 0.046], [570, 0.031], [575, 0.021], [580, 0.020], [585, 0.031], [590, 0.042], [595, 0.046], [600, 0.024], [605, -0.029], [610, -0.102], [615, -0.184], [620, -0.255], [625, -0.307], [630, -0.345], [635, -0.375], [640, -0.408], [645, -0.467], [650, -0.600], [655, -0.832], [660, -1.096], [665, -1.373]]
```
