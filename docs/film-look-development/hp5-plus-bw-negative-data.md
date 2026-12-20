# HP5 Plus black-and-white negative data

This note records where the `bw_negative_density` block and the `spectral:` list for
`profiles/stocks/hp5_plus.yaml` come from. The method and trust rules are the same as for
Tri-X 400 (see `tri-x-400-bw-negative-data.md`). The numbers are read from the manufacturer's
figures by a tool. They are not measurements, and they make no claim about how closely a
render matches the film. Task 2 adds the grey weights; Task 8 adds the push table. **HP5's push and
pull are inferred, not data**: only the normal curve is published (see Push table, inferred).

## Sources

- Ilford **HP5 Plus fact sheet, July 2004 edition**,
  <https://125px.com/docs/film/ilford/HP5+-200407.pdf> (vector). Used:
  - **Characteristic Curves** (page 5): HP5 Plus 35 mm, ILFORD ILFOTEC HC (1+31),
    6 1/2 minutes, 20 °C, intermittent agitation; one curve; **relative** log exposure axis.
  - **Spectral sensitivity, wedge spectrogram to tungsten light (2850 K)** (page 1).
- Ilford **HP5 Plus technical information, November 2018 edition**,
  <https://125px.com/docs/film/ilford/HP5-Plus_201811.pdf> (raster figures). Used:
  - the same wedge spectrogram as a 515 × 264 image (page 1), traced as a cross-check;
  - the development-time table (page 3; the 2018 PDF has a text layer, so the table was read
    from it): ILFOTEC HC 1+31 lists EI 400, 800 and 1600 at 6 1/2, 9 1/2 and 14 min (EI 200
    and 3200 not printed), and Kodak HC-110 Dilution B at 5, 7 1/2 and 11 min. Task 8 uses both.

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
| `development_minutes` | 6.50, 9.50, 14.00 | manufacturer times | 6.5: the figure caption. 9.5 and 14: Ilford's EI 800 / 1600 times (2018 p. 3). |
| `density` | three rows | row 1 manufacturer; rows 2–3 **inferred** | Row 1: traced path, base + fog included. Ilford does not name the densitometry. The monotone clamp changed it by at most 0.0006. Rows 2–3: `infer-push` (Push table, inferred). |
| `base_fog` | 0.167 | manufacturer | The flat start of the curve. |
| `normal_minutes` | 6.5 | manufacturer | The caption, and the page 4 table (2018): ILFOTEC HC 1+31 at EI 400, 6 1/2 min. |
| `push_minutes` | 2.93, 4.69, 6.50, 9.50, 14.00 | −2/−1 inferred (derived time); 0/+1/+2 manufacturer | Pull times inferred (derived time; Ilford prints none); see Push table. |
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

## Push table (inferred)

**HP5's push is inferred, not data.** Ilford publishes one HP5 Plus curve (ILFOTEC HC 1+31,
6 1/2 min). The curves for EI 800 and 1600 below are not Ilford's: they are built from HP5's
normal curve and Kodak's Tri-X data, by `python tools/bw_datasheet_data.py infer-push hp5_plus`
(research venv, `-I`). Every inferred row and number is labelled "inferred" in the YAML too.

The profile's `push_minutes` (stops −2..+2) are `[2.93, 4.69, 6.50, 9.50, 14.00]` and its rows
are `[6.50, 9.50, 14.00]` min.

| Stop | EI | Minutes (ILFOTEC HC 1+31) | Row | Kind |
| --- | --- | --- | --- | --- |
| −2 | 100 | 2.93 | none: engine extrapolation | inferred (derived time: range rule; chart extended) |
| −1 | 200 | 4.69 | none: engine extrapolation | inferred (derived time: range rule) |
| 0 | 400 | 6.50 | traced curve | manufacturer |
| +1 | 800 | 9.50 | **inferred**, CI 0.786 | time manufacturer (2018 p. 3); row inferred |
| +2 | 1600 | 14.00 | **inferred**, CI 0.982 | time manufacturer (2018 p. 3); row inferred |

EI 3200 is printed for other developers but not for ILFOTEC HC 1+31, and it lies outside the
control's −2..+2 range.

**Method (the spec's "HP5's push is inferred, and labelled so").**

1. **Ilford's time per EI.** 2018 technical information, p. 3, 35 mm and roll film, 20 °C,
   transcribed from the PDF's text layer (manufacturer): ILFOTEC HC 1+31 at EI 400 / 800 / 1600
   = 6 1/2 / 9 1/2 / 14 min. The same table gives Kodak HC-110 Dilution B at 5 / 7 1/2 / 11 min.
2. **Time to contrast: Kodak's Tri-X HC-110 (B) curve** (F-4017 p. 9, "Contrast Index Curves",
   small tank, 20 °C, diffuse visual). Its line was traced from the vector path, with the legend
   sample matched by dash pattern and stroke width (0.72; D-76 (1:1) shares the dash pattern at
   0.43). The curve runs from (3.25 min, CI 0.530) to (11.92, 1.060), and the points are stored
   in the tool (`HC110_B_CI`).
   - **Why HC-110.** Of the developers on Kodak's chart (T-MAX, D-76, D-76 1:1, XTOL, XTOL 1:1,
     HC-110 (B), T-MAX RS), HC-110 is the one closest to ILFOTEC HC. Both are liquid
     concentrates, both are used here at 1+31 from concentrate, and Ilford lists HP5 in both
     at a nearly constant time ratio (6.5/5 = 1.30, 9.5/7.5 = 1.27, 14/11 = 1.27).
   - **Which time is read off it.** The CI ratio to normal is read at Ilford's own HC-110 (B)
     time for each EI: CI(7.5)/CI(5) = 1.285 and CI(11)/CI(5) = 1.604. Reading the ILFOTEC HC
     times straight off the HC-110 curve gives nearly the same +1 ratio (1.278). For +2,
     though, it needs 14 min, past the curve's last printed point (11.92 min), so Ilford's
     equivalents are used.
   - **Target CI** = HP5's normal window CI (0.612, the engine's definition) × the ratio:
     0.786 (+1) and 0.982 (+2).
3. **Shape: the Tri-X family's change.** The change in above-fog density between Tri-X's
   normal (6 min) and most pushed (11 min) T-MAX developer rows is placed on HP5's curve by
   aligning the two normal speed points. That change includes the family's speed gain. HP5's
   normal curve plus `a ×` that change, with HP5's base + fog kept at 0.167, is bisected on
   `a` until the row's window CI equals the target. Results: `a` = +0.629 (+1) and +1.282
   (+2). The +2 row therefore extrapolates the shape about 28% beyond the largest change the
   Tri-X family contains. Monotone fix: 0.
4. **Self-test (`--self-test`).**
   - **Tri-X +1:** Kodak's +1 for Tri-X (EI 800) is the normal time, so the inferred row is
     the normal row (`a` = 0).
   - **Held-out rows,** inferred from the 6-min row with the 6 → 11 shape:
     - 7 min: largest above-fog error 0.0057, mean 0.0023;
     - 9 min: largest above-fog error 0.0078, mean 0.0031;
     - bound 0.03.
   - Including base + fog, the errors are 0.018 and 0.046. That is Tri-X's fog rise with
     development (0.017 and 0.044), which the method leaves out by design.
   - **HP5 rows** are monotone, ordered by push, and their CI rises with push.
   - **Limit, outside the self-test.** The same T-MAX-developer shape applied to Kodak's Tri-X
     **D-76** rows (6 → 8 / 10 / 12 min) misses by 0.047, 0.091 and 0.143. The shape belongs
     to a developer, and moving it from Kodak's T-MAX developer to ILFOTEC HC is part of the
     inference.
5. **Where the change sits.** The Tri-X change is small in the toe. Measured from each row's
   own speed point, the gradient rises by +0.02 over the 0.5 log H below it. The change is
   largest 0.5 to 1.5 log H above the speed point (+0.39 and +0.30), where grey lies, and
   smaller in the upper straight line (+0.25, +0.12 and +0.14 over 1.5 to 3.0). The spec's
   wording, "most in the upper straight line", does not match the Tri-X data. The inference
   follows the data.
6. **Pulls: time only, no row.** Ilford prints no pull time.
   - **Times.** The target CI ratio is 1.80 / (1.80 + 0.30 n), the range rule used for Tri-X
     and T-Max 100: 0.857 and 0.750. The HC-110 (B) time that gives it is 3.66 min for −1, and
     2.29 min for −2, which extends the curve below its 3.25-min start. Ilford's mean ILFOTEC
     HC / HC-110 time ratio (1.280) converts these to 4.69 and 2.93 min. Both are inferred (derived time).
   - **Why no rows.** A first build also inferred pull rows, with negative `a` (−0.394 and
     −0.981). The Tri-X family holds only longer development. Run backwards, its shape strips
     HP5's toe: the −2 row's speed point moved 0.77 log H, about 2.5 stops, and its gradient
     from 4 to 2 stops under grey fell to 0.01. In the sweep, Push −2 at exposure 0 then
     raised mid separation (its shadows went to black), so "pull flattens" failed. That row
     is outside what the data support and was dropped.
   - **What the engine does instead.** It extrapolates below 6.5 min by a least-squares
     contrast-index trend over all three rows (about 0.049 per minute), anchored at the
     6.5-minute row and held at or above 0.75 × the normal CI, as for Tri-X and T-Max 100.
     Realised (engine output, derived): **0.855 of normal at 4.69 min** (chart target 0.857)
     and **0.750 at 2.93 min** (the cap; target 0.750). (Before the final-review fix the trend
     used only the 6.5- and 9.5-minute rows and realised 0.840 and 0.767.) Push +1 and +2 sit
     on their inferred rows: 1.286 and 1.607 of normal.

**HP5's normal curve against Tri-X's (data, not inferred).** At normal development, the
published HP5 curve is not softer than Tri-X's:
- window CI 0.611 (ILFOTEC HC 6 1/2 min) against 0.557 (Tri-X, T-MAX developer 6 min);
- gradient one stop either side of the engine's grey 0.672 against 0.575;
- 2 to 4 stops over grey 0.645 against 0.608, a straight line with no shoulder.

The two films are in different developers, and Ilford states no aim CI, so this compares two
sheets, not two films. The softer HP5 shows only in the web scans (review 01).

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

The `#` comment lines are tool output from the Task 1 trace, verbatim (Task 2 reads the
`spectral:` list). The `bw_negative_density` block is the shipped block, copied from
`profiles/stocks/hp5_plus.yaml` with its labels (rows 2-3 inferred; see "Push table
(inferred)" above); it replaces the tool's emitted single-row block, whose `base_fog` label and
empty `push_minutes` predated the push table.

```yaml
# Ilford HP5 Plus fact sheet, July 2004 edition (vector)
# https://125px.com/docs/film/ilford/HP5+-200407.pdf
# Read from the PDF's vector paths by tools/bw_datasheet_data.py (manufacturer data unless marked).
# Derived: relative axis shifted by -3.776 (speed point at relative log H 1.077 placed at log10(0.8/400) = -2.699).
# p. 5, Characteristic Curves, HP5 Plus 35 mm, ILFOTEC HC (1+31) 6 1/2 min: 1 row(s) [6.5] min, log H -3.70..0.30 (overlap of all curves), overlay hp5_plus_ilfotec_hc.png
#   6.5 min: D-min 0.167, D at end 2.129, speed point log H -2.697 (0.8/H = 399), window gradient 0.611, monotone fix 0.0006
bw_negative_density:
  # Derived axis: Ilford prints a relative log exposure axis; it is anchored so the speed point
  # (base + fog + 0.10) sits at log10(0.8 / 400), the ISO 6 speed relation (shift -3.776).
  log_h: [-3.70, -3.60, -3.50, -3.40, -3.30, -3.20, -3.10, -3.00, -2.90, -2.80, -2.70, -2.60, -2.50, -2.40, -2.30, -2.20, -2.10, -2.00, -1.90, -1.80, -1.70, -1.60, -1.50, -1.40, -1.30, -1.20, -1.10, -1.00, -0.90, -0.80, -0.70, -0.60, -0.50, -0.40, -0.30, -0.20, -0.10, 0.00, 0.10, 0.20, 0.30]
  # Rows (minutes, ILFOTEC HC 1+31): only 6.50 is a published curve (manufacturer, traced).
  # 9.50 (EI 800) and 14.00 (EI 1600) are Ilford's printed times (2018 p. 3), but their rows are
  # INFERRED by `tools/bw_datasheet_data.py infer-push hp5_plus`: HP5's normal curve with its
  # above-fog density reshaped by the Tri-X T-MAX-developer family's 6 -> 11 min change, scaled
  # to a contrast index from Kodak's Tri-X HC-110 (B) curve (F-4017 p. 9) at Ilford's HC-110 (B)
  # time for the same EI. Not HP5 data; see the data note.
  development_minutes: [6.50, 9.50, 14.00]
  # Diffuse density incl. base + fog, row-major, one row per time (row 1 traced, rows 2-3 inferred).
  density: [0.167, 0.167, 0.167, 0.167, 0.168, 0.173, 0.182, 0.196, 0.214, 0.238, 0.266, 0.301, 0.342, 0.388, 0.441, 0.500, 0.564, 0.632, 0.703, 0.772, 0.838, 0.904, 0.969, 1.035, 1.100, 1.165, 1.230, 1.295, 1.360, 1.424, 1.489, 1.553, 1.617, 1.682, 1.746, 1.810, 1.874, 1.938, 2.002, 2.065, 2.129, 0.167, 0.167, 0.167, 0.167, 0.173, 0.184, 0.199, 0.222, 0.251, 0.291, 0.338, 0.394, 0.460, 0.532, 0.613, 0.699, 0.789, 0.881, 0.975, 1.067, 1.155, 1.242, 1.327, 1.410, 1.493, 1.575, 1.656, 1.734, 1.810, 1.883, 1.955, 2.024, 2.092, 2.162, 2.231, 2.301, 2.372, 2.444, 2.515, 2.585, 2.658, 0.167, 0.167, 0.167, 0.167, 0.177, 0.195, 0.217, 0.248, 0.290, 0.345, 0.413, 0.492, 0.582, 0.682, 0.791, 0.906, 1.023, 1.140, 1.258, 1.374, 1.485, 1.593, 1.698, 1.800, 1.901, 2.001, 2.098, 2.191, 2.278, 2.359, 2.439, 2.513, 2.586, 2.660, 2.735, 2.811, 2.890, 2.969, 3.048, 3.126, 3.208]
  # Manufacturer: flat start of the traced 6 1/2-min curve.
  base_fog: 0.167
  # Manufacturer: p. 5 caption (2004) and p. 3 table (2018), ILFOTEC HC 1+31 at EI 400.
  normal_minutes: 6.5
  # Stops -2..+2 (minutes, ILFOTEC HC 1+31):
  #   -2 = 2.93, -1 = 4.69: inferred (derived time). Ilford prints no pull time; target CI ratio
  #        1.80 / (1.80 + 0.30 n) as for Tri-X, timed on the HC-110 (B) curve (extended below its
  #        3.25-min start for -2) and converted by Ilford's mean HC / HC-110 time ratio 1.28.
  #        No row: the engine extrapolates below 6.5 min by its all-row contrast-index trend,
  #        capped at 0.75x the normal CI. Realised (fixed-window CI / CI at 6.5 min):
  #        -1 = 0.855x (target 0.857x), -2 = 0.750x (the cap; target 0.75x). [derived, engine output]
  #    0 = 6.5: manufacturer (EI 400).
  #   +1 = 9.5, +2 = 14: manufacturer times (2018 p. 3, EI 800 / 1600); their rows are inferred.
  #        Realised at the rows themselves: +1 = 1.286x, +2 = 1.607x normal.
  push_minutes: [2.93, 4.69, 6.50, 9.50, 14.00]
  # Manufacturer: box speed.
  speed_iso: 400
  reference_developer: "ILFORD ILFOTEC HC (1+31), 20 C, intermittent agitation"
  grey_weights_source: "Ilford HP5 Plus wedge spectrogram to tungsten light (2850 K), via tools/bw_grey_weights.py --tungsten-2850"
# p. 1, Spectral sensitivity, wedge spectrogram to tungsten light (2850 K): wedge outline; overlay hp5_plus_spectral.png
# spectral: relative log sensitivity to 2850 K tungsten (the wedge outline height, axis as printed).
spectral: [[355, 0.013], [360, 0.098], [365, 0.181], [370, 0.263], [375, 0.343], [380, 0.421], [385, 0.496], [390, 0.567], [395, 0.628], [400, 0.672], [405, 0.704], [410, 0.728], [415, 0.747], [420, 0.763], [425, 0.776], [430, 0.788], [435, 0.799], [440, 0.808], [445, 0.815], [450, 0.820], [455, 0.822], [460, 0.824], [465, 0.824], [470, 0.822], [475, 0.819], [480, 0.814], [485, 0.808], [490, 0.798], [495, 0.785], [500, 0.779], [505, 0.780], [510, 0.787], [515, 0.801], [520, 0.819], [525, 0.838], [530, 0.858], [535, 0.878], [540, 0.897], [545, 0.916], [550, 0.935], [555, 0.953], [560, 0.967], [565, 0.976], [570, 0.980], [575, 0.981], [580, 0.977], [585, 0.966], [590, 0.943], [595, 0.923], [600, 0.913], [605, 0.908], [610, 0.908], [615, 0.916], [620, 0.929], [625, 0.934], [630, 0.915], [635, 0.769], [640, 0.549], [645, 0.348], [650, 0.168], [655, 0.023]]
# Raster check, 2018 edition wedge (515x264 image): 355..655 nm; against the 2004 vector trace over 355..655 nm: mean |diff| 0.004, max |diff| 0.028 at 655 nm; overlay hp5_plus_spectral_2018_raster_check.png (blue 2018 raster, red 2004 vector)
```
