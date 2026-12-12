# Ektachrome E100 reversal density data

This note records where the `reversal_density` block in `profiles/stocks/ektachrome_100.yaml` comes from. The method and the trust rules are the same as for Kodachrome 64 (see `kodachrome64-reversal-data.md`). The numbers are read from the manufacturer's figures. They are not measurements, and they make no claim about how closely a render matches the film.

## Source

The source is Kodak Alaris publication **E-4000**, *KODAK PROFESSIONAL EKTACHROME Film E100*, August 2018. The copy used is the one the Kodak Alaris product pages link to, hosted at <https://cdn.shopify.com/s/files/1/0339/5113/files/e4000_ektachrome_100.pdf>. Two figures are used:

- **Characteristic Curves** (page 3): Daylight 1/100 second, Process E-6, Status A.
- **Spectral-Dye-Density** (page 4).

Diffuse rms granularity is 8.

## Method

Run `tools/reversal_datasheet_data.py ektachrome_100 <pdf> <overlay.png>`. The axes are calibrated from the figure's tick marks: log E −3 to 1, D 0 to 4, wavelength 400 to 700 nm, dye density 0 to 1.4. The curves are named by their density at the dense end. Here B is highest, which matches the figure's labels. The overlay is `ektachrome100-reversal-data-overlay.png`.

## Values and trust

| Number | Value | Kind | Trust |
| --- | --- | --- | --- |
| D-max R/G/B (log H −2.8) | 3.24 / 3.60 / 3.75 | manufacturer data | Read at the plotted end of each curve. |
| Clear film R/G/B (log H 0.0) | 0.16 / 0.16 / 0.15 | manufacturer data | The plotted end of each curve. |
| Aim | 1.156 / 1.162 / 1.151 | derived | Each layer 1.0 above its own clear film, so grey and clear film project neutral. |
| Crosstalk | R row 1, 0.243, 0.008; G row 0.176, 1, 0.076; B row 0.104, 0.163, 1 | derived | From the ISO 5-3 Status A products. |

Unlike Kodachrome 64, E100's red layer has the lowest D-max. Its deepest shadows therefore keep a little red against blue: a neutral-to-warm black where K64 is cool.
