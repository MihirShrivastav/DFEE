# Kodachrome 25 reversal density data

This note records where the `reversal_density` block in `profiles/stocks/kodachrome_25.yaml`
comes from. The method and trust rules are those of Kodachrome 64
(`kodachrome64-reversal-data.md`), from the same Kodak publication. The numbers are read from
the manufacturer's figures. They are not measurements, and they make no claim about how
closely a render matches the film.

## Source

The source is Kodak publication **E-55**, *KODACHROME 25, 64, and 200 Professional Film*,
June 2009, page 3: "KODACHROME 25 Professional Film". The copy used is at
<https://125px.com/docs/film/kodak/e55-2009_06.pdf>. The PDF is not committed.

Page 3 has:
- **Characteristic Curves.** Daylight, 1/25 s, process K-14, Status A.
- **Spectral-Dye-Density Curves.** Dyes normalised to a visual density of 1.0 for a 3200 K
  viewing illuminant.
- **Diffuse rms granularity.** 9, against 10 for Kodachrome 64.

## Method

Run `tools/reversal_datasheet_data.py kodachrome_25 <pdf> <overlay.png>`. The figures are
vector paths.

- **Curves calibration.** The frame runs from x 86.6 to 271.1 pt, which is log E −2.0 to 2.0.
  The tick labels −2.0 and 2.0 sit at 86.5 and 270.8 pt. On page 4, Kodachrome 64's axis
  runs −3 to 1. The frame runs from y 319.9 to 135.4 pt, which is D 0 to 4.
- **Curve paths.** The three curves are 0.72 pt paths. R, G and B are ordered by their density
  at the dense end, R highest, as the figure labels show.
- **Dyes calibration.**
  - x: 400 to 700 nm runs from 368.4 to 552.7 pt.
  - y: D 0 is at 318.0 pt and D 1.0 at 190.5 pt, from the tick labels. The frame top is
    therefore D 1.445.
  - The Kodachrome 64 entry uses its frame top as D 1.0. Crosstalk is a ratio of band
    densities, so a uniform y scale cancels out.
- **Visual neutral.** The fourth dye path is the visual neutral. It never drops below D 0.3,
  so the tool leaves it out.
- **Overlay check.** The overlay, `kodachrome25-reversal-data-overlay.png`, shows the sampled
  points on the printed lines.

**Plotted range.** Kodak plots the K25 curves only from about log E −1.8 to 0.6. The table runs
from −1.7 to 0.6, and the stage holds the end values beyond that. At the bright end the
curves stop at D 0.21/0.19/0.20, still falling slightly. Clear film is therefore taken a
little denser than the film's true D-min.

## Results

| | R | G | B |
|---|---|---|---|
| D-max (plotted end) | 3.74 | 3.41 | 3.31 |
| Clear film (plotted end) | 0.21 | 0.19 | 0.20 |
| log H at clear + 1.0 | −0.344 | −0.466 | −0.493 |

The crosstalk matrix has rows Status A R, G, B and columns dye C, M, Y:
`[1.000, 0.208, 0.001, 0.051, 1.000, 0.066, 0.119, 0.275, 1.000]`. It is within 0.004 of
Kodachrome 64's: same K-14 process, same dyes. The dye peaks are yellow 444 nm, magenta
541 nm and cyan 641 nm.

**How it compares with Kodachrome 64:**
- **Speed.** The curves sit 0.41 log H to the right of Kodachrome 64's (the aim points are
  −0.344 and −0.755 for red). That is log₁₀(64/25) = 0.41, the ISO difference, which is a
  check on the calibration.
- **Red layer.** Its curve runs about 0.1–0.15 log H to the right of green and blue through
  the whole mid-scale. Kodachrome 64's red separation is similar. At the dense end, red is
  well above green and blue (3.74 against 3.41 and 3.31). Deep shadows pass the least red,
  so they lean cool or cyan-blue, like K64's.
- **Slope.** Kodachrome 25's mid-scale is steep: red falls about 2.1 D per log H between
  D 3.1 and 1.0.

## Trust

- **The trace.** The sampled points sit on the vector paths. The calibration error is under
  0.01 D.
- **The data itself.** These are Kodak's representative curves for one process and one
  densitometer. Kodachrome 25 was discontinued in 2002, and K-14 processing ended in 2010.
  Surviving slides have also aged.
