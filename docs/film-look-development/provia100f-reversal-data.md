# Provia 100F reversal density data

This note records where the `reversal_density` block in `profiles/stocks/provia_100f.yaml` comes from. The method and trust rules are the same as for Kodachrome 64 and Velvia 100 (see `kodachrome64-reversal-data.md` and `velvia100-reversal-data.md`). The numbers are read from the manufacturer's figures. They are not measurements, and they make no claim about how closely a render matches the film.

## Source

The source is Fujifilm's **Product Information Bulletin** for *フジクローム PROVIA100F プロフェッショナル [RDP III]*, in Japanese, ref. **163AR0129B** (printed 2017-05). Fujifilm hosts it at <https://asset.fujifilm.com/www/jp/files/2025-09/4fc51a5c0951d8692af25e0792e464de/datasheet_provia100f_01.pdf>. The PDF is not committed.

The English bulletin AF3-036E also exists, mirrored at digitaltruth.com, but the server refused the download (403), so it was not compared.

Two figures on page 6 are used:

- **18. 特性曲線 (Characteristic Curves).** Daylight exposure, process CR-56, density measured on a Fuji FAD-30S (equivalent to Status A).
- **21. 色素の分光濃度曲線 (Spectral Dye Density Curves).** Separated exposure, process CR-56, each dye normalised to a peak of 1.0.

The bulletin also gives diffuse RMS granularity 8 (48 µm aperture, at D-min + 1.0) and resolving power of 60 lines/mm (chart contrast 1.6:1) and 140 lines/mm (1000:1). These are not used here.

## Method

Run `tools/reversal_datasheet_data.py provia_100f <pdf> <overlay.png>`.

Unlike the Kodak sheets and AF3-202E, this bulletin's figures are **raster images**: 1930×1665 px for the curves and 1884×1418 px for the dyes. The tool's raster mode traces them as follows.

1. **Calibration.** The axes are set by straight-line fits through the detected gridlines.
   - **Curves:** 10 vertical gridlines (log H −3.5 to 1.0, every 0.5, about 186.3 px apart) and 9 horizontal ones (D 0 to 4.0, every 0.5, about 185.8 px apart).
   - **Dyes:** 400 to 700 nm every 100 nm, and D 0, 0.5 and 1.0. The dye figure's two D intervals measure 496 and 509 px, so the raster is not quite even. The fit leaves up to about ±0.007 D of error there.
2. **Masking.** The tool removes the gridlines (±6 px), the legend, the exposure and process box, the dye names, and the dye figure's right frame edge (traced only to 715 nm).
3. **Assigning pixels.** Every ink pixel is assigned to the nearest of three guide curves, which were read by eye from the figure (listed in the script). A pixel also counts for a second curve where the two lines coincide to within half a line width (about 10 px). Each curve is then the median of its pixels in 6 px column bins. This is refined over six passes, and bins left empty by the dash gaps are interpolated.
4. **Overlay check.** The overlay, `provia100f-reversal-data-overlay.png`, draws the traced curves over the ink so the trace can be checked by eye.

**Line identity.** The legend gives R as solid, G as long dash and B as short dash.
- G is the highest line at D-max and stays the outer line down the shoulder, joining R and B near log H −1.3.
- B sits just above R at D-max and merges with it by about log H −2.2.
- Below about D 1.9 all three coincide.

**Tables.** The curves are sampled every 0.1 log H from −3.3 to 0.9. Beyond those ends the stage holds the end values. `aim` and `crosstalk` are derived exactly as for Velvia 100.

## Results

| | R | G | B |
|---|---|---|---|
| D-max | 3.28 | 3.42 | 3.33 |
| Clear film | 0.09 | 0.09 | 0.09 |
| log H at clear + 1.0 | −1.057 | −1.057 | −1.057 |

The dye peaks are yellow 444 nm, magenta 541 nm and cyan 655 nm.

The crosstalk matrix has rows Status A R, G, B and columns dye C, M, Y:
`[1.000, 0.233, 0.032, 0.238, 1.000, 0.084, 0.224, 0.223, 1.000]`.

**How it compares with Velvia 100** (AF3-202E):
- **Lower and more even D-max.** Provia's three layers span 0.14 D (3.28–3.42); Velvia 100's span 0.44 D (3.39–3.82).
- **One shared curve.** Provia's three curves are a single curve from D 1.9 down to clear film, which fits Fuji's description of a neutral, faithful slide.
- **Higher crosstalk.** Its dye figure shows more unwanted absorption than Velvia 100's: magenta has a secondary hump near 435 nm, and the cyan tail is about 0.15–0.28 across the blue. Its blue-row crosstalk is 0.22/0.22, against Velvia 100's 0.06/0.04.

## Trust

- **The trace.** The trace sits on the printed lines, as the overlay shows. A raster figure is less exact than vector paths. Where lines touch, a dashed line's position is uncertain by about half a line width, about 0.013 D.
- **The data itself.** These are the manufacturer's typical curves "from tests we normally carry out" (the bulletin's note), for one process and one densitometer. They do not cover the user's scene, scanner or lab.
