# Astia 100F reversal density data

This note records where the `reversal_density` block in `profiles/stocks/astia_100.yaml` comes from. The method and trust rules are the same as for Velvia 100 (`velvia100-reversal-data.md`), whose bulletin has the same layout. The numbers are read from the manufacturer's figures. They are not measurements, and they make no claim about how closely a render matches the film.

## Source

The source is Fujifilm's **Product Information Bulletin** for *FUJICHROME ASTIA 100F Professional [RAP100F]*, Ref. No. **AF3-149E** (EIGI-03.4, printed 2003). The copy used is the filmcolors.org mirror at <https://filmcolors.org/wp-content/uploads/2025/12/Fujichrome-Astia-100F-Professional-RAP100F_AF3-149E.pdf>. The PDF is not committed.

Two figures on page 8 are used:

- **20. Characteristic Curves.** Daylight exposure at 1/50 s, process E-6/CR-56, density measured on a Fuji FAD-30S (Status A).
- **23. Spectral Dye Density Curves.** Separated light, process E-6/CR-56.

The bulletin also gives diffuse RMS granularity 7 and resolving power of 60 lines/mm (1.6:1) and 140 lines/mm (1000:1). These are not used here.

## Method

Run `tools/reversal_datasheet_data.py astia_100 <pdf> <overlay.png>`.

The figures are **vector paths**, so no pixel tracing is needed.

- **Curves calibration.** The gridlines are 0.3 pt wide.
  - x: log H −3.0 is at 105.78 pt and 1.0 at 280.01 pt (43.56 pt per log unit). The frame's left edge, 84.00 pt, is therefore −3.5.
  - y: D 0.5 is at 349.73 pt and 3.5 at 219.07 pt. So D 0 is at 371.51 pt and D 4 at 197.29 pt.
- **Curve paths.** The three curves are 1.0 pt paths of four Beziers each: R solid, G dash-dot, B dashed, as the legend shows. They are told apart by their density at the dense end.
- **Dyes calibration.**
  - x: 400 to 700 nm runs from 348.57 to 525.76 pt.
  - y: D 1.0 is at 500.35 pt and 0.5 at 559.88 pt, which puts D 0 on the frame's bottom edge (619.40 pt).
- **Dye paths.** The three dyes are separate 1.0 pt paths.
- **Tables.** The curves are sampled every 0.1 log H from −3.3 to 1.0. `aim` and `crosstalk` are derived exactly as for Velvia 100.
- **Overlay check.** The overlay, `astia100f-reversal-data-overlay.png`, draws the sampled points over the figure. They sit on the printed lines.

## Results

| | R | G | B |
|---|---|---|---|
| D-max | 3.30 | 3.43 | 3.50 |
| Clear film | 0.14 | 0.14 | 0.14 |
| log H at clear + 1.0 | −1.091 | −1.097 | −1.094 |

The dye peaks are yellow 446 nm, magenta 553 nm and cyan 662 nm. The crosstalk matrix has rows Status A R, G, B and columns dye C, M, Y:
`[1.000, 0.160, 0.002, 0.115, 1.000, 0.044, 0.058, 0.040, 1.000]`.

**The dye figure is the same as Velvia 100's.** The three dye paths in AF3-149E match those in AF3-202E point for point, to 0.03 pt, once each frame is moved to the same origin. Fujifilm reused one figure for both bulletins. This fits section 16 of the bulletin, which describes the same new X, V and S couplers. Astia's crosstalk is therefore identical to Velvia 100's. In this data, the difference between the two stocks lies in the curves.

**How it compares with the other Fuji slides** (green channel):

| | Astia 100F | Provia 100F | Velvia 100 |
|---|---|---|---|
| Slope from D 2.5 to 0.5 | 1.64 | 1.73 | 2.06 |
| log H span of that range | 1.22 | 1.16 | 0.97 |
| D-max R/G/B | 3.30/3.43/3.50 | 3.28/3.42/3.33 | 3.39/3.82/3.69 |
| Clear film | 0.14 | 0.09 | 0.12 |

- **Gentlest curve.** Astia has the gentlest slope of the three. This matches Fujifilm's "softest tones … among FUJICHROME films".
- **Even D-max.** Its D-max is close to Provia's. Blue is the highest layer, by 0.07 D over green.
- **Shared curve.** The three curves coincide below about D 2.0.
- **Densest clear film.** Its clear film is the densest of the three.

## Trust

- **The trace.** The sampled points sit on the vector paths, as the overlay shows. The calibration error is under 0.01 D.
- **The data itself.** These are the manufacturer's typical curves for one process and one densitometer. They do not cover the user's scene, scanner or lab.
