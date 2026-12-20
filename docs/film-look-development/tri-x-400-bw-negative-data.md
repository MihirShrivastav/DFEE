# Tri-X 400 black-and-white negative data

This note records where the `bw_negative_density` block and the `spectral:` list for
`profiles/stocks/tri_x_400.yaml` come from. The numbers are read from the manufacturer's
figures by a tool. They are not measurements, and they make no claim about how closely a
render matches the film. Task 2 adds the grey weights to this note; Task 6 adds the push table
and pull times.

## Source

Kodak publication **F-4017** (2016), *KODAK PROFESSIONAL TRI-X 320 and 400 Films*,
<https://kodakprofessional.com/sites/default/files/wysiwyg/film/f4017_trix_320400.pdf>. The
figures are vector paths. Used:

- **Characteristic Curves, TRI-X 400 / 400TX, 35 mm** (page 8): KODAK PROFESSIONAL T-MAX
  Developer, small tank, agitation at 30-second intervals, 20 °C, diffuse visual density;
  6, 7, 9 and 11 minutes. This is the block's family (reference developer).
- **Characteristic Curves, TRI-X 400 / 400TX, 35 mm** (page 9): D-76, large tank, agitation at
  1-minute intervals, 20 °C; 6, 8, 10 and 12 minutes. Traced as evidence only.
- **Spectral Sensitivity Curves** (page 8): effective exposure 0.5 s, diffuse visual; two
  curves, log sensitivity (reciprocal of the exposure in erg/cm² giving the stated density).
- Processing tables: page 3 (normal times, aim contrast index 0.56), page 5 (push text),
  page 6 (EI 1600 and 3200 push times).

Diffuse rms granularity is 17 (page 7, HC-110 (B)).

## Method

Run `tools/bw_datasheet_data.py tri_x_400 <f4017.pdf> <outdir>` with the research venv
(`python -I`). For each figure:

- The axes are calibrated from two of the figure's own tick or gridline paths per axis
  (positions recorded in `SHEETS`). The log-exposure labels use bar notation (3̄.0 = −3.0).
- The curves are separated by the dash pattern of each path, matched to the legend's sample
  lines, and named by the number printed beside each sample. The legend read
  6/7/9/11 (T-MAX) and 6/8/10/12 (D-76) minutes, as expected.
- Each family is resampled at 0.1 log H on the overlap of all its curves (log H −3.40 to
  +0.30). The monotone clamp changed nothing (largest fix 0.0000).
- The spectral list is resampled at 5 nm.

Overlays (resampled points drawn over the printed lines; each row labelled at its end):

- [`bw-traces/tri_x_400_tmax_dev.png`](bw-traces/tri_x_400_tmax_dev.png): all four rows sit
  on the printed lines.
- [`bw-traces/tri_x_400_d76.png`](bw-traces/tri_x_400_d76.png): all four rows sit on the lines.
- [`bw-traces/tri_x_400_spectral.png`](bw-traces/tri_x_400_spectral.png): both curves sit on
  the lines.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| `log_h` | −3.40 … +0.30, step 0.1 | manufacturer axis | The overlap of the four traced curves. |
| `development_minutes` | 6, 7, 9, 11 | manufacturer | Read from the legend text. |
| `density` rows | see block | manufacturer | Traced paths, diffuse visual, base + fog included. |
| `base_fog` | 0.316 | traced lower bound | Lowest traced density of the 6-minute curve, at log H −3.40. The curve still rises slightly there (0.322 at −3.30), so the true base + fog may be a little lower. |
| `normal_minutes` | 6 | manufacturer | Page 3 small-tank table, T-MAX at 68 °F; Kodak's starting point aims at CI 0.56. |
| `push_minutes` 0 | 6 | manufacturer | As normal. |
| `push_minutes` +1 (EI 800) | 6 | manufacturer guidance (text) | Page 5 text: "underexpose by one stop and use normal processing times". No EI 800 T-MAX time is printed. Push +1 keeps the normal time (see Push table). |
| `push_minutes` +2 (EI 1600) | 8.75 | manufacturer | Page 6 small-tank table, T-MAX at 68 °F: 8 3/4 min. EI 3200 is "NR" at 68 °F. |
| `push_minutes` −1, −2 | 4.74, 3.79 | derived | Not printed. From the page 9 contrast-index chart (see Push table). |
| `speed_iso` | 400 | manufacturer | Box speed. |
| `spectral` | upper curve, 300–665 nm | manufacturer curve | See the legend finding below. Past about 665 nm the curve leaves the bottom of the figure (log sensitivity 0), so the red tail is unknown. |

Derived checks (the tool prints them; not in the block):

| Row | Speed point (D-min + 0.10) | 0.8 / H | Window gradient |
| --- | --- | --- | --- |
| T-MAX 6 min | log H −2.708 | 408 | 0.557 |
| T-MAX 7 min | −2.769 | 470 | 0.611 |
| T-MAX 9 min | −2.858 | 577 | 0.725 |
| T-MAX 11 min | −2.929 | 679 | 0.846 |
| D-76 6 / 8 / 10 / 12 min | −2.480 / −2.655 / −2.761 / −2.845 | 242 / 362 / 462 / 560 | 0.483 / 0.583 / 0.682 / 0.791 |

"Window gradient" is the mean gradient from the speed point over 2.0 log H: the fixed-window
definition the engine's `bw_contrast_index` uses. It is not Kodak's arc-method contrast index.
The normal 6-minute T-MAX row gives 0.557 against Kodak's stated aim of 0.56, and its speed point
gives 408 against ISO 400. These agree with the sheet, which supports the axis calibration.
The ISO conditions for speed (ΔD 0.80 over 1.30 log H) are not checked here.

**Legend finding (spectral).** The legend says dashed = D 0.3 above gross fog and solid =
D 1.0, but the solid curve is the upper one. Sensitivity is the reciprocal of the exposure
that gives the density, so the lower density criterion (0.3) must be the more sensitive,
upper curve. T-Max 100's figure, which labels its curves directly, follows that rule. The tool
therefore takes the upper curve as D 0.3 above fog and reports the contradiction; the
`spectral:` list is the upper curve. Grey weights are normalised, so only the curve's shape
matters to Task 2. The gap between the two curves runs from 0.991 (605 nm) to 1.132 (405 nm)
over 400–620 nm, so the choice of curve tilts the shape by up to about 0.14 log units. The
lower curve is kept as a comment in the output below.

## Push table

The profile's `push_minutes` (stops −2..+2) are `[3.79, 4.74, 6.00, 6.00, 8.75]`.

| Stop | Minutes | Kind | Source |
| --- | --- | --- | --- |
| −2 | 3.79 | derived | Contrast-index chart, T-MAX line, extended below its printed range (method below) |
| −1 | 4.74 | derived | As −2 |
| 0 | 6.00 | manufacturer | p. 3 small-tank table, T-MAX at 68 °F (aim CI 0.56) |
| +1 (EI 800) | 6.00 | manufacturer guidance (text) | p. 5: "underexpose by one stop and use normal processing times" |
| +2 (EI 1600) | 8.75 | manufacturer | p. 6 small-tank table, T-MAX at 68 °F: 8 3/4 min |

EI 3200 (+3) is outside the control's −2..+2 range. In T-MAX developer it is "NR" at 68 °F
(8 1/4 min at 75 °F only), so it is not used.

**Push +1 develops exactly as normal.** This follows Kodak's own guidance and is kept. The +1
sweep step therefore renders like 0 for Tri-X.

**Pull times (derived).** Kodak prints no pull times. They are read off the **Contrast Index
Curves** figure (p. 9, small tank, 20 °C, diffuse visual), whose T-MAX line is traced from the
PDF's vector path. Legend samples were matched to curves by dash pattern and stroke width,
because HC-110 (B) and D-76 (1:1) share a dash pattern. The script was a scratch driver over
`tools/bw_datasheet_data.py`'s helpers. Axis ticks: 0 min at x 365.92 and 25 min at x 519.58;
CI 0.0 at y 258.48 and 1.0 at y 104.73.

- **Traced T-MAX line.** Points (min, CI): (5.42, 0.520), (6.50, 0.584), (8.13, 0.681),
  (10.83, 0.856).
  - The least-squares straight line is CI = 0.1805 + 0.0621 t. Its largest residual is 0.005.
  - It reads CI 0.554 at 6 min, against Kodak's aim of 0.56 and the curve family's window
    gradient of 0.557.
  - It reads CI 0.721 at 8.75 min.
- **Target CI for a pull of n stops:** CI_n = CI_6 × 1.80 / (1.80 + 0.30 n).
  - Contrast index is chosen so the negative's density range fits the paper's log exposure
    range, so the CI is in proportion to 1 / (negative exposure range).
  - Kodak's normal development assumes an average scene of 2.20 log luminance (Jones) less
    about 0.40 flare, which leaves 1.80.
  - Overexposing by n stops and pulling is taken as fitting a range 0.30 n longer onto the
    same paper. The paper's range cancels in the ratio.
  - Sources:
    - The contrast index itself is defined in Niederpruem, Nelson and Yule, "Contrast Index",
      *Photographic Science and Engineering* 10 (1966).
    - The range relationship, worked as 1.05 / (2.20 − 0.40) = 0.58, is from an informal forum
      write-up, not a primary source:
      <https://www.photrio.com/forum/threads/methodology-and-curve-interpretation.189935>.
  - Trust: derived. This is a common sensitometric rule of thumb. It is not a Kodak pull
    table.
- **Results.** Pull −1: target CI 0.475, giving **4.74 min**. Pull −2: target CI 0.416, giving
  **3.79 min**. Both lie below the line's lowest printed time (5.42 min), so the line is
  extended. Kodak also warns that tank times under 5 minutes may give poor uniformity.
- **What the engine does with them.** Below 6 min the engine follows a least-squares CI trend
  over all four rows (about 0.058 per minute), anchored at the 6-minute row, and caps the
  target at [0.75, 1.25] × the normal CI. Realised (fixed-window CI of the developed curve,
  engine output, derived): 0.485 at 4.74 min and 0.430 at 3.79 min, **0.869 and 0.771 of
  normal** (CI 0.558 at 6 min), against chart targets 0.857 and 0.750. Both lie inside the cap.
  (Before the final-review fix the engine used only the 6–7-minute step, 0.054 per minute, and
  realised 0.886 and 0.799.)
- **Push +2** (8.75 min) lies between the 7- and 9-minute rows, so it is a blend, not an
  extrapolation: realised 1.276 × normal.

## Grey weights

Trust label: **derived** (computed from the traced `spectral:` list; not a manufacturer value).

```yaml
color_response:
  pan_weight_r: 0.1853
  pan_weight_g: 0.3643
  pan_weight_b: 0.4504
```

Method (`tools/bw_grey_weights.py tri_x_400 SPECTRAL_YAML`): for each linear-sRGB primary,
`w_c = Σ S(λ)·R_c(λ)·E_D65(λ)` over 380–720 nm at 5 nm, then the three weights are
normalised to sum to 1. `S` is `10**log_sensitivity` from the upper curve (D 0.3 above fog),
interpolated linearly in log. `R_c` is the Mallett–Yuksel reflectance spectrum of the unit
primary. `E_D65` is the CIE D65 relative spectral power.

Assumptions:
- **The red tail beyond about 665 nm is unknown.** The curve leaves the printed figure there,
  so `S` is treated as 0 above 665 nm. The curve is already at log sensitivity 0.11 at
  665 nm, against about 2.4 in the main band, so adding a plausible tail (−1.0 at 670 nm,
  −3.0 at 700 nm) leaves the weights unchanged at four decimals.
- The upper curve is used because the sensitivity definition (reciprocal exposure for D 0.3
  above fog) selects it; the legend's labelling is recorded above as contradicting this.
- Effective exposure 0.5 s, diffuse visual, as printed on the sheet.

Tooling record (Step 1 check, 2026-12-20):
- colour-science 0.4.7, installed into the research venv (not in the repo).
- Licence: BSD-3-Clause (package metadata, and the `LICENSE` in its dist-info).
- API: `colour.recovery.RGB_to_sd_Mallett2019(RGB)` takes linear sRGB (domain 1) and
  returns a reflectance `SpectralDistribution`; `colour.SDS_ILLUMINANTS["D65"]` exists.
  <https://colour.readthedocs.io/en/develop/generated/colour.recovery.RGB_to_sd_Mallett2019.html>

No accuracy claim is made: these are weights implied by a printed sensitivity curve and an
upsampling method, not a measured response to any scene.

## Traced output

The `#` comment lines are tool output, verbatim (Task 2 reads the `spectral:` list). The
`bw_negative_density` block is the shipped block, copied from `profiles/stocks/tri_x_400.yaml`
with its labels; it replaces the tool's emitted block, whose `base_fog` label and
`push_minutes` (nulls for the pulls) predated the push table.

```yaml
# Kodak F-4017 (2016), KODAK PROFESSIONAL TRI-X 320 and 400 Films
# https://kodakprofessional.com/sites/default/files/wysiwyg/film/f4017_trix_320400.pdf
# Read from the PDF's vector paths by tools/bw_datasheet_data.py (manufacturer data unless marked).
# p. 8, Characteristic Curves, TRI-X 400 / 400TX 35 mm, T-MAX Developer: 4 row(s) [6.0, 7.0, 9.0, 11.0] min, log H -3.40..0.30 (overlap of all curves), overlay tri_x_400_tmax_dev.png
#   6 min: D-min 0.316, D at end 2.078, speed point log H -2.708 (0.8/H = 408), window gradient 0.557, monotone fix 0.0000
#   7 min: D-min 0.333, D at end 2.257, speed point log H -2.769 (0.8/H = 470), window gradient 0.611, monotone fix 0.0000
#   9 min: D-min 0.360, D at end 2.620, speed point log H -2.858 (0.8/H = 577), window gradient 0.725, monotone fix 0.0000
#   11 min: D-min 0.386, D at end 2.991, speed point log H -2.929 (0.8/H = 679), window gradient 0.846, monotone fix 0.0000
# p. 9, Characteristic Curves, TRI-X 400 / 400TX 35 mm, D-76 Developer, large tank, agitation at 1 min: 4 row(s) [6.0, 8.0, 10.0, 12.0] min, log H -3.40..0.30 (overlap of all curves), overlay tri_x_400_d76.png
#   6 min: D-min 0.270, D at end 1.709, speed point log H -2.480 (0.8/H = 242), window gradient 0.483, monotone fix 0.0000
#   8 min: D-min 0.290, D at end 2.067, speed point log H -2.655 (0.8/H = 362), window gradient 0.583, monotone fix 0.0000
#   10 min: D-min 0.307, D at end 2.399, speed point log H -2.761 (0.8/H = 462), window gradient 0.682, monotone fix 0.0000
#   12 min: D-min 0.327, D at end 2.725, speed point log H -2.845 (0.8/H = 560), window gradient 0.791, monotone fix 0.0000
# Evidence only (d76), not in the block:
#   log_h: [-3.40, -3.30, -3.20, -3.10, -3.00, -2.90, -2.80, -2.70, -2.60, -2.50, -2.40, -2.30, -2.20, -2.10, -2.00, -1.90, -1.80, -1.70, -1.60, -1.50, -1.40, -1.30, -1.20, -1.10, -1.00, -0.90, -0.80, -0.70, -0.60, -0.50, -0.40, -0.30, -0.20, -0.10, 0.00, 0.10, 0.20, 0.30]
#   6 min: [0.270, 0.272, 0.273, 0.276, 0.282, 0.291, 0.304, 0.321, 0.341, 0.365, 0.393, 0.425, 0.461, 0.500, 0.542, 0.586, 0.632, 0.678, 0.725, 0.776, 0.831, 0.887, 0.944, 1.001, 1.057, 1.113, 1.167, 1.220, 1.273, 1.326, 1.378, 1.431, 1.482, 1.532, 1.581, 1.628, 1.671, 1.709]
#   8 min: [0.290, 0.294, 0.299, 0.305, 0.315, 0.328, 0.348, 0.375, 0.408, 0.449, 0.496, 0.548, 0.602, 0.657, 0.713, 0.771, 0.829, 0.888, 0.948, 1.010, 1.075, 1.140, 1.206, 1.270, 1.335, 1.401, 1.465, 1.528, 1.589, 1.650, 1.710, 1.768, 1.824, 1.877, 1.929, 1.978, 2.024, 2.067]
#   10 min: [0.307, 0.313, 0.320, 0.330, 0.344, 0.363, 0.392, 0.430, 0.479, 0.535, 0.599, 0.666, 0.735, 0.803, 0.874, 0.946, 1.018, 1.089, 1.160, 1.231, 1.304, 1.377, 1.451, 1.525, 1.598, 1.670, 1.742, 1.815, 1.886, 1.956, 2.022, 2.084, 2.141, 2.195, 2.249, 2.302, 2.352, 2.399]
#   12 min: [0.327, 0.336, 0.346, 0.359, 0.378, 0.406, 0.446, 0.499, 0.564, 0.639, 0.720, 0.805, 0.892, 0.980, 1.067, 1.153, 1.237, 1.319, 1.401, 1.483, 1.565, 1.648, 1.730, 1.811, 1.890, 1.968, 2.044, 2.120, 2.197, 2.273, 2.343, 2.406, 2.466, 2.522, 2.577, 2.629, 2.678, 2.725]
bw_negative_density:
  # Manufacturer axis: absolute log10 lux-seconds, the overlap of the four traced curves.
  log_h: [-3.40, -3.30, -3.20, -3.10, -3.00, -2.90, -2.80, -2.70, -2.60, -2.50, -2.40, -2.30, -2.20, -2.10, -2.00, -1.90, -1.80, -1.70, -1.60, -1.50, -1.40, -1.30, -1.20, -1.10, -1.00, -0.90, -0.80, -0.70, -0.60, -0.50, -0.40, -0.30, -0.20, -0.10, 0.00, 0.10, 0.20, 0.30]
  # Manufacturer: p. 8 characteristic curves, 35 mm, T-MAX Developer (legend text).
  development_minutes: [6.00, 7.00, 9.00, 11.00]
  # Manufacturer curves (traced): diffuse visual density incl. base + fog, one row per time.
  density: [0.316, 0.322, 0.328, 0.337, 0.349, 0.366, 0.389, 0.418, 0.455, 0.498, 0.546, 0.598, 0.650, 0.703, 0.758, 0.812, 0.868, 0.924, 0.982, 1.041, 1.103, 1.165, 1.227, 1.289, 1.351, 1.413, 1.475, 1.535, 1.595, 1.654, 1.712, 1.769, 1.825, 1.879, 1.931, 1.982, 2.031, 2.078, 0.333, 0.340, 0.348, 0.359, 0.373, 0.393, 0.421, 0.458, 0.503, 0.554, 0.610, 0.669, 0.729, 0.790, 0.852, 0.914, 0.976, 1.038, 1.102, 1.166, 1.234, 1.303, 1.371, 1.438, 1.504, 1.570, 1.634, 1.698, 1.761, 1.822, 1.882, 1.939, 1.995, 2.051, 2.106, 2.158, 2.208, 2.257, 0.360, 0.370, 0.382, 0.396, 0.416, 0.444, 0.482, 0.531, 0.589, 0.655, 0.728, 0.804, 0.881, 0.958, 1.035, 1.111, 1.188, 1.265, 1.341, 1.418, 1.497, 1.577, 1.656, 1.732, 1.807, 1.880, 1.951, 2.019, 2.085, 2.149, 2.212, 2.274, 2.337, 2.397, 2.455, 2.511, 2.566, 2.620, 0.386, 0.400, 0.416, 0.435, 0.461, 0.497, 0.545, 0.606, 0.677, 0.759, 0.850, 0.945, 1.041, 1.135, 1.228, 1.319, 1.411, 1.502, 1.593, 1.683, 1.773, 1.863, 1.952, 2.039, 2.122, 2.201, 2.276, 2.347, 2.415, 2.481, 2.546, 2.612, 2.677, 2.743, 2.807, 2.869, 2.930, 2.991]
  # Traced lower bound: lowest traced density of the 6-min curve (log H -3.40); the curve
  # still rises there, so the true base + fog may be a little lower.
  base_fog: 0.316
  # Manufacturer: p. 3 small-tank table, T-MAX Developer at 68 F (aim CI 0.56).
  normal_minutes: 6
  # Stops -2..+2 (minutes):
  #   -2 = 3.79, -1 = 4.74: derived. Target CI = traced 6-min CI x 1.80 / (1.80 + 0.30 n)
  #        (average scene 2.20 log less 0.40 flare; a pull of n stops lengthens the range at
  #        fixed paper exposure range), read off the T-MAX line of the p. 9 Contrast Index
  #        Curves extended below its lowest printed time (5.42 min). Kodak warns tank times
  #        under 5 min may give poor uniformity.
  #        Realised in the engine (fixed-window CI / CI at 6 min; below the 6-min row it follows
  #        the all-row CI trend): -1 = 0.869x (target 0.857x), -2 = 0.771x (target 0.75x).
  #        [derived, engine output]
  #    0 = 6: manufacturer (normal).
  #   +1 = 6: manufacturer guidance (text): p. 5, "underexpose by one stop and use normal
  #        processing times" (EI 800). Push +1 therefore develops as normal.
  #   +2 = 8.75: manufacturer, p. 6 small-tank EI 1600 table, T-MAX at 68 F (8 3/4 min).
  #        Inside the published rows (a 7/9-min blend): realised 1.276x normal.
  push_minutes: [3.79, 4.74, 6.00, 6.00, 8.75]
  # Manufacturer: box speed.
  speed_iso: 400
  reference_developer: "KODAK PROFESSIONAL T-MAX Developer, small tank, 20 C, agitation at 30 s"
  grey_weights_source: "Kodak F-4017 p. 8 Spectral Sensitivity Curves, via tools/bw_grey_weights.py"
# p. 8, Spectral Sensitivity Curves (effective exposure 0.5 s, diffuse visual): legend labels the upper curve D=1; this CONTRADICTS the sensitivity definition (lower criterion needs less exposure); overlay tri_x_400_spectral.png
# spectral: log sensitivity (log10 of 1 / (erg/cm^2)), upper curve (0.3 above fog / D-min).
spectral: [[300, 2.488], [305, 2.506], [310, 2.525], [315, 2.545], [320, 2.567], [325, 2.590], [330, 2.614], [335, 2.637], [340, 2.657], [345, 2.673], [350, 2.685], [355, 2.693], [360, 2.698], [365, 2.703], [370, 2.707], [375, 2.710], [380, 2.711], [385, 2.710], [390, 2.707], [395, 2.703], [400, 2.698], [405, 2.693], [410, 2.687], [415, 2.680], [420, 2.671], [425, 2.660], [430, 2.646], [435, 2.631], [440, 2.614], [445, 2.596], [450, 2.575], [455, 2.551], [460, 2.521], [465, 2.485], [470, 2.446], [475, 2.404], [480, 2.361], [485, 2.319], [490, 2.281], [495, 2.251], [500, 2.230], [505, 2.225], [510, 2.231], [515, 2.248], [520, 2.270], [525, 2.294], [530, 2.317], [535, 2.341], [540, 2.363], [545, 2.383], [550, 2.401], [555, 2.418], [560, 2.432], [565, 2.444], [570, 2.452], [575, 2.453], [580, 2.445], [585, 2.428], [590, 2.403], [595, 2.382], [600, 2.372], [605, 2.376], [610, 2.393], [615, 2.409], [620, 2.414], [625, 2.392], [630, 2.324], [635, 2.180], [640, 1.927], [645, 1.512], [650, 1.033], [655, 0.655], [660, 0.358], [665, 0.111]]
# lower curve (1.0 above fog / D-min), evidence: [[300, 1.208], [305, 1.217], [310, 1.231], [315, 1.251], [320, 1.279], [325, 1.317], [330, 1.365], [335, 1.416], [340, 1.459], [345, 1.485], [350, 1.502], [355, 1.514], [360, 1.526], [365, 1.543], [370, 1.562], [375, 1.578], [380, 1.585], [385, 1.585], [390, 1.580], [395, 1.573], [400, 1.566], [405, 1.561], [410, 1.557], [415, 1.553], [420, 1.546], [425, 1.535], [430, 1.522], [435, 1.509], [440, 1.498], [445, 1.490], [450, 1.481], [455, 1.467], [460, 1.443], [465, 1.408], [470, 1.365], [475, 1.319], [480, 1.276], [485, 1.238], [490, 1.208], [495, 1.188], [500, 1.180], [505, 1.188], [510, 1.209], [515, 1.237], [520, 1.266], [525, 1.293], [530, 1.316], [535, 1.336], [540, 1.354], [545, 1.371], [550, 1.386], [555, 1.398], [560, 1.408], [565, 1.413], [570, 1.415], [575, 1.412], [580, 1.405], [585, 1.394], [590, 1.383], [595, 1.375], [600, 1.375], [605, 1.385], [610, 1.400], [615, 1.405], [620, 1.393], [625, 1.359], [630, 1.298], [635, 1.194], [640, 1.034], [645, 0.803], [650, 0.489], [655, 0.077]]
```
