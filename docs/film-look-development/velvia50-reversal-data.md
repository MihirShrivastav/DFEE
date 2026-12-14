# Velvia 50 reversal density data

This note records where the `reversal_density` block in `profiles/stocks/velvia_50.yaml` comes
from. The method and trust rules are those of Provia 100F (`provia100f-reversal-data.md`), whose
bulletin also has raster figures. The numbers are read from the manufacturer's figures. They are
not measurements, and they make no claim about how closely a render matches the film.

## Source

The source is Fujifilm's **Product Information Bulletin** for *フジクローム Velvia 50
プロフェッショナル [RVP 50]*, in Japanese. Fujifilm hosts it at
<https://asset.fujifilm.com/www/jp/files/2024-04/7d7888aab11c548b2acd50f0fee9e504/datasheet_velvia50_01.pdf>.
The PDF is not committed.

The English bulletin **AF3-0221E2** (KAMIQ-07.3) carries the same scanned figures on page 8. Its
copy is at <https://www.macodirect.de/media/pdf/25/a7/d2/FV504P_Datenblatt_e.pdf>. Its images are
stored inverted (the PDF reverses them on display), so the Japanese images are the ones traced.
The English page was used to read the x-axis labels, which the Japanese image crops off.

Two figures on page 6 are used:

- **18. 特性曲線 (Characteristic Curves).** Daylight exposure, process CR-56, density measured on a
  Fuji FAD-30S (equivalent to Status A). A 1874×1488 image.
- **21. 色素の分光濃度曲線 (Spectral Dye Density Curves).** Separated exposure, process CR-56, each
  dye normalised to a peak of 1.0. A 1835×1209 image.

## Method

Run `tools/reversal_datasheet_data.py velvia_50 <pdf> <overlay.png>`. The raster mode is as for
Provia: gridline calibration, masking, nearest-guide pixel assignment and per-bin medians.

- **Curves calibration.** There are 10 vertical gridlines, log H −3.0 to 1.5, both frame edges
  included, about 183 px apart. There are 8 horizontal ones, D 0 to 3.5.
- **A calibration slip, fixed.** Declaring 9 vertical lines let the tool pick the most even
  window, one line to the right, which shifted every point by 0.5 log H. The trace then found
  no ink along the steep section. The overlay showed it, and the count is now 10.
- **Dyes calibration.** 400 to 700 nm every 100 nm, and D 0, 0.5 and 1.0.
- **Masking.** The exposure and process boxes, the legend and the three dye names are masked.
- **Line identity.** The legend gives R solid, G long dash and B short dash. The three curves
  separate only above D 3.0.
- **Tables.** The curves are sampled every 0.1 log H from −2.7 to 1.0. `aim` and `crosstalk` are
  derived exactly as for Velvia 100.
- **Overlay check.** The overlay, `velvia50-reversal-data-overlay.png`, draws the traced curves
  over the ink.

## Results

| | R | G | B |
|---|---|---|---|
| D-max | 3.34 | 3.79 | 3.69 |
| Clear film | 0.15 | 0.15 | 0.15 |
| log H at clear + 1.0 | −0.781 | −0.781 | −0.781 |

The dye peaks are yellow 448 nm, magenta 540 nm and cyan 654 nm. The crosstalk matrix has rows
Status A R, G, B and columns dye C, M, Y:
`[1.000, 0.204, 0.035, 0.215, 1.000, 0.153, 0.103, 0.194, 1.000]`.

**How it compares with the other Fuji slides** (green channel):

| | Velvia 50 | Velvia 100 | Provia 100F | Astia 100F |
|---|---|---|---|---|
| Slope from D 2.5 to 0.5 | 1.73 | 2.06 | 1.73 | 1.64 |
| D-max R/G/B | 3.34/3.79/3.69 | 3.39/3.82/3.69 | 3.28/3.42/3.33 | 3.30/3.43/3.50 |
| Clear film | 0.15 | 0.12 | 0.09 | 0.14 |
| Blue row crosstalk (C, M) | 0.10, 0.19 | 0.06, 0.04 | 0.22, 0.22 | 0.06, 0.04 |

- **Velvia 100's dense end.** Its D-max and layer spread (0.45 D, G highest, R lowest) match
  Velvia 100's. The deepest blacks pass a little more red than green: a magenta-red black.
- **Not a steeper mid-curve.** Its mid-scale slope is Provia's, gentler than Velvia 100's. Its
  punch in the data comes from the D-max, the hard shoulder (the curves drop from D 3.3 to 2.9
  within about 0.2 log H) and the dyes.
- **Older, less pure dyes.** Yellow keeps 0.45–0.55 D in the near UV. Magenta has a secondary
  hump of about 0.2 around 430–450 nm. These sit between Velvia 100's and Provia's. Unwanted
  absorption couples neighbouring colours, which is part of the "Velvia 50 look" in deep blues
  and greens. The bulletin calls the film "nearly identical in performance" to the original
  Velvia (RVP).

## Trust

- **The trace.** The trace sits on the printed lines, as the overlay shows. The figure is a scan
  of a print, so lines are thicker and less even than in the Provia figures. A dashed line's
  position is uncertain by about half a line width (about 0.015 D).
- **The yellow tail.** Beyond about 600 nm, the yellow dye's tail runs under the 600 nm gridline
  and alongside magenta's tail. The trace takes some magenta pixels there, so the red-row
  yellow entry (0.035) may be high by about 0.01–0.02.
- **The data itself.** These are the manufacturer's typical curves for one process and one
  densitometer. They do not cover the user's scene, scanner or lab.
