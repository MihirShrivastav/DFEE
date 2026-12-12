# Velvia 100 reversal density data

This note records where the `reversal_density` block in `profiles/stocks/velvia_100.yaml` comes from. It uses the same method and trust rules as Kodachrome 64 (see `kodachrome64-reversal-data.md`). The numbers are read from the manufacturer's figures. They are not measurements, and they make no claim about how closely a render matches the film.

## Source

The source is Fujifilm's **Product Information Bulletin** for *FUJICHROME Velvia 100 Professional [RVP100]*, Ref. No. **AF3-202E**, printed in Japan in 2005 (EIGI-05.2). Fujifilm no longer hosts it. The copy used is the archive.org mirror at <https://archive.org/download/manualsonline-id-8a2be063-a576-9414-fd21-a085127eed70/8a2be063-a576-9414-fd21-a085127eed70.pdf>. The PDF is not committed.

Two figures on page 8 are used:

- **21. Characteristic Curves:** Daylight exposure, process E-6/CR-56, Status A densitometry.
- **24. Spectral Dye Density Curves:** separated exposure, process E-6/CR-56.

The bulletin also gives diffuse RMS granularity 8 and resolving power of 80/160 lines/mm, along with the spectral sensitivity and MTF figures, which are not used here. This is Velvia 100 (RVP100). It is not Velvia 100F (RVP100F), which is a different film.

## Method

Run `tools/reversal_datasheet_data.py velvia_100 <pdf> <overlay.png>`.

**Curve calibration.** The figure's gridlines are drawn every 0.5 log H and every 0.5 D, which sets the calibration:

- the plot box runs from log H −3.5 to 1.0, and from D 0 to 4.0;
- the gridline at −3.0 sits at x 107.57 and the one at 1.0 at x 281.80.

**Curves:**

- Each curve is a single path of four Béziers, 1.0 wide. R is solid, G is dash-dot and B is dashed.
- The 0.3-wide grid is excluded by stroke width.
- The curves are named by their density at the dense end, G > B > R, which matches the figure.

**Dyes:**

- The three dye curves form one path, and the tool splits it at each move.
- The wavelength axis comes from the 400–700 nm gridlines.
- The traced peaks are yellow 446 nm, magenta 553 nm and cyan 662 nm.

The overlay is `velvia100-reversal-data-overlay.png`. Each sample dot sits on its printed curve.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| D-max R/G/B (log H −3.3) | 3.38 / 3.82 / 3.69 | manufacturer data | Read at the plotted dense end of each curve. |
| Clear film R/G/B (log H 0.9) | 0.13 / 0.12 / 0.13 | manufacturer data | The plotted end of each curve. |
| Aim | 1.127 / 1.123 / 1.126 | derived | Each layer 1.0 above its own clear film, so grey and clear film project neutral. |
| Crosstalk | R row 1, 0.160, 0.002; G row 0.115, 1, 0.044; B row 0.058, 0.040, 1 | derived | Each dye's Status A band density relative to its own band, from the sheet's spectral dye curves. |

**What the figures show:**

- **A dense, steep slide.** Green reaches 3.82, the highest D-max of the stocks digitised so far, and blue reaches 3.69 (K64 3.68/3.45/3.33, E100 3.24/3.60/3.75).
  - Through the midtones the three layers fall together, within about 0.03 of each other near log H −1.0. They separate below about −1.4.
  - All three plateau near log H −2.5. Red's plateau is the lowest, at 3.38, so Velvia 100's deepest blacks keep a little red against green and blue, which gives a slightly warm-magenta black.
- **Purer dyes than K64.** Most off-diagonal crosstalk is smaller: magenta in red is 0.160 against K64's 0.207, magenta in blue 0.040 against 0.271, and cyan in blue 0.058 against 0.115. The exception is cyan in green, at 0.115 against 0.049. This is consistent with Fuji's claim that the new couplers cut "auxiliary absorptive components (which cause muddiness)". The engine removes less cross-absorption, so saturated colours stay cleaner.

## Limits

- The figure represents "general production runs", in Fuji's words, from 2005. Later emulsion batches may differ.
- Status A is a printing density for viewing slides. It is not the spectral response of a scanner.
- The bulletin's exposure corrections for long exposures (reciprocity) are not modelled. The engine has no exposure-time input.
