# Kodak 2383: Print Data For The Density Model

Date: 2026-12-05. This file records where the numbers in
`profiles/print_stocks/kodak_2383.yaml` (`density.*`) come from, how they were read,
and how far to trust them. The design is in
`docs/superpowers/specs/2026-12-05-kodak-2383-print-model-design.md`.

## Sources

- **Kodak H-1-2383t, revised 3-22:**
  [KODAK VISION Color Print Film 2383/3383 data sheet](https://www.kodak.com/content/products-brochures/Film/KODAK-VISION-Color-Print-Film-2383-3383-data-sheet.pdf).
  - **Sensitometric Curves** (page 4): exposure 1/500 s tungsten with heat-absorbing glass,
    process ECP-2D, Status A densitometry.
  - **Spectral Dye Density Curves** (page 5): dyes normalised to a visual neutral of 1.0
    under a xenon-arc viewing illuminant.
- **Kodak H-61b**,
  [LAD for KODAK VISION Color Print Film](https://www.kodak.com/content/products-brochures/Film/LAD-for-KODAK-VISION-Color-Print-Film-H-61b.pdf):
  the LAD patch prints to Status A 1.09 R / 1.06 G / 1.03 B, a visual neutral of 1.0.
- **ISO 5-3:1984, table 3:** Status A log spectral products, from the public preview
  ([iteh sample](https://cdn.standards.iteh.ai/samples/20101/642e3ed0adfe43be85e67b2c413cca56/ISO-5-3-1984.pdf)).
  The band peaks are blue 430 nm, green 530 nm and red 610 nm.
- **Printer point:** 0.025 log₁₀ exposure, so 12 points = 1 stop
  ([printer point](https://en.wikipedia.org/wiki/Printer_point); Kodak H-61f uses the same
  0.025 log E per light).

## Method

All of this is done by `tools/print_2383_data.py`, run with the research venv python
against the data-sheet PDF.

**Sensitometric curves:**
1. Page 4 is rendered at 300 dpi.
2. The plot frame is located from its long dark lines. The frame spans exactly
   log E −3.0..3.0 and D 0..6.0, which calibrates the trace.
3. Each curve is tracked row by row, from D = 2.0 where the three curves are well separated
   (left to right: blue, green, red), up to D 4.05 and down to D 0.15.
4. The tracked core between D 0.25 and 3.9 is kept. The toe and shoulder are continued
   exponentially toward D-min and D-max, matching the slope at the join.
5. D-min and D-max come from the figure's flat toe and top plateau:
   - D-min: R 0.06, G 0.06, B 0.10;
   - D-max: about 4.11 for all three.
6. The result is sampled on log E −1.0..2.6 in 0.1 steps (37 points).

The traced core is sound. Each curve's density at four exposures:

| Density | Red log E | Green log E | Blue log E |
|---|---|---|---|
| 0.5 | +0.824 | +0.457 | +0.129 |
| 1.0 | +1.012 | +0.676 | +0.371 |
| 2.0 | +1.254 | +0.941 | +0.621 |
| 3.0 | +1.473 | +1.199 | +0.848 |

The mid-scale slope is about 4 density per log E. That is steeper than the "about 2.6" often
quoted for print gamma. The quoted figure is usually a print-through system or an
averaged slope, while Kodak's plotted Status A curves are what the model uses. Check the
system slope in Task 8 probes.

**Dye cross-talk:**
1. The cyan, magenta and yellow curves on page 5 were read by eye at 10 nm, 400–740 nm,
   to about ±0.05 density.
2. For each dye, the Status A band density in each channel is
   −log₁₀(Σ S(λ)·10^−D(λ) / Σ S(λ)), with S the ISO Status A response.
3. Each column is divided by the dye's density in its own band. The diagonal is 1.

Result (rows R, G, B; columns C, M, Y):

| | Cyan | Magenta | Yellow |
|---|---|---|---|
| R | 1.000 | 0.064 | 0.014 |
| G | 0.078 | 1.000 | 0.029 |
| B | 0.075 | 0.066 | 1.000 |

## Uncertainty And Limits

- **Trace accuracy:** about ±0.01 log E and ±0.02 density in the core, from the stroke
  width at 300 dpi.
- **Toe and shoulder** below D 0.25 and above D 3.9 are modelled continuations, not a
  trace.
- **Cross-talk** rests on eye-read dye curves, so the off-diagonal terms could be off by
  ±0.03. They are small either way: 2383's dyes are fairly pure in Status A bands.
- **Status A densities stand in for what the eye sees in projection.** They approximate it;
  they are not a colorimetric projection model.
- **The data sheet curves describe typical product,** not a standard. Kodak's notice says so
  explicitly.
