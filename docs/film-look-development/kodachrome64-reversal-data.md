# Kodachrome 64 reversal density data

This note records where the `reversal_density` block in `profiles/stocks/kodachrome_64.yaml` comes from and how much each number can be trusted. It supports the reversal stage in `docs/superpowers/specs/2026-12-12-reversal-pipeline-design.md`. The numbers are read from Kodak's published figures. They are not measurements of film, and they say nothing about how closely a render matches a real Kodachrome slide.

## Source

The source is Kodak publication **E-55**, *KODACHROME 25, 64, and 200 Professional Film*, June 2009 (minor revision 6-09), page 4: "KODACHROME 64 Professional Film". Kodak no longer hosts it. The copy used is at <https://125px.com/docs/film/kodak/e55-2009_06.pdf>, and the December 1996 edition is at <https://125px.com/docs/film/kodak/e55-1996_12.pdf>.

The page's figures are vector paths, so the curves were read directly from the PDF instead of being traced from pixels.

The run conditions printed on the sheet:

- **Characteristic Curves:** Daylight exposure, 1/50 second, Process K-14, Status A densitometry. Log exposure is in lux-seconds, plotted from −3 to 1; density from 0 to 4.
- **Spectral-Dye-Density Curves:** Dyes normalised to form a visual density of 1.0 for a 3200 K viewing illuminant.
- **Granularity:** Diffuse rms granularity 10, read at a diffuse visual density of 1.0.

## Method

The digitiser is `tools/reversal_datasheet_data.py kodachrome_64 <pdf> <overlay.png>`. It works in these steps:

1. **Curves.** It reads the three stroked paths inside the frame of the Characteristic Curves figure. It samples their cubic Bézier segments at 24 points each.
2. **Axes.** It maps those points to axis units through the frame, which has ticks at log E −2, −1, 0 and D 1, 2, 3.
3. **Channel names.** It names the curves by their density at the dense end: R highest, then G, then B. The sheet's own labels agree.
4. **Table.** It resamples all three curves on a shared grid from log H −2.4 to 0.3, in 0.1 steps, which is the range all three cover.
5. **Aim.** Each layer's aim is its own clear film + 1.0, the print model's LAD convention, balanced on clear film as a slide scanner is. Mid-grey and clear film then both project neutral, and the stock's colour comes from curve shape and crosstalk. Reached at log H −0.755 (R), −0.866 (G) and −0.932 (B). An earlier aim, all three curves read at green's aim exposure, left clear film orange (linear 1.40 / 1.00 / 0.84); the final review caught it.
6. **Crosstalk.** It reads the cyan, magenta and yellow dye paths from the Spectral-Dye-Density figure. It weights them by the ISO 5-3 Status A products, using the code from `tools/print_2383_data.py`, and divides each by its density in its own band, so the diagonal is 1.

The overlay `kodachrome64-reversal-data-overlay.png` plots the sampled points over the figure. All three channels sit on Kodak's strokes.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| D-max R/G/B (log H −2.4) | 3.68 / 3.45 / 3.33 | manufacturer data | Read from the plotted end of each curve. The real D-max at lower exposure is unplotted. The stage holds these values beyond the end. |
| Clear film R/G/B (log H 0.3) | 0.19 / 0.20 / 0.21 | manufacturer data | The plotted end of the shared grid. Red is still falling there (0.211 to 0.189 over the last 0.1 log H), so this is the truncation point, not a measured D-min. |
| Curve shape | 28 samples per channel | manufacturer data | Within a stroke width (about ±0.02 D, ±0.02 log H) of the figure. The figure shows typical coatings, not a given roll. |
| Aim | 1.189 / 1.203 / 1.208 | derived | Each layer 1.0 above its own clear film: a modelling convention, not a Kodak aim. |
| Crosstalk | R row 1, 0.207, 0.002; G row 0.049, 1, 0.066; B row 0.115, 0.271, 1 | derived | The dye curves are visually normalised and plotted from 420 nm. Band densities below 420 nm reuse the end value. |

## What it does not cover

- K-14 processing variation, and the drift of a real slide with age. Faded scans are a separate look.
- Spectral sensitivities. The Spectral-Sensitivity figure is not used: the stage works from working RGB, not a spectral scene.
- Grain on the slide. Slides keep the display-grain path for now (see the plan ledger).
- Kodachrome 25 and 200, which are on pages 3 and 5 of the same sheet and can be digitised the same way.
