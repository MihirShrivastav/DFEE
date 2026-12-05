# Kodak 2383: Print Guide

Date: 2026-12-05. This guide covers how FilmLab prints a colour negative through Kodak
VISION Color Print Film 2383: the model, the default timing and the measured result.
The data behind the curves is in [kodak-2383-print-data.md](kodak-2383-print-data.md).
The design is in `docs/superpowers/specs/2026-12-05-kodak-2383-print-model-design.md`.

## Intent

2383 is the cinema release-print stock: the "Hollywood" print of a camera negative. The
default should look like a warm projected print:
- golden highlights and skin;
- dense blacks;
- stronger contrast and saturation than the scan.

Neutral is one adjustment away: set the printer lights to zero.

Print films print from colour negatives only. The Print tab is disabled for slide and B&W
stocks, and when no film is chosen.

## Model (`print_pipeline: print_density_v1`)

For each pixel, after the film stage and the scan:

1. **Recover the negative.**
   - Invert the camera stock's film tone stage back to scene exposure, in stops.
   - That inversion mirrors the stage that actually ran: strength, Shadows and Film exposure
     headroom, as the session adjusted them (`sync_print_inversion`).
   - Negative density per channel is `0.6 × 0.30103 × stops_c`, where 0.6 is the ECN-2
     negative's slope.
2. **Print exposure.** For each layer:

   `log H = base − D_neg + 0.025 × (density + light) + auto`

   - `base` prints the stock's mid-grey at Kodak's LAD: Status A 1.09 / 1.06 / 1.03.
   - One printer point is 0.025 log E, so 12 points make 1 stop.
3. **Print density.**
   - Per-dye analytical curves are derived from Kodak's traced integral curves.
   - Status A crosstalk is then applied.
   - Contrast scales log H about `base` (±15%).
   - Paper black softens only the densest half of the range.
4. **Projection.** Transmission is mapped to display so that LAD lands on 0.18 and the film
   base lands on white.
5. **Viewing surround.** A print is made for a dark cinema, where end-to-end contrast of
   about 1.5 looks right; a desktop in a lit room wants about 1.1 (Poynton; Bartleson and
   Breneman). The projection eases contrast in log luminance by 1.1/1.5 on both sides of
   mid-grey, toward fixed ends at D-max black and clear-base white, blended in over the first
   stop. Black and white do not move, so there is no haze lift.

**Auto timing** is an integrate-to-grey analyser:
- It takes the centre-weighted mean negative density, damping saturated areas, and times
  that to LAD.
- It is off by default (see Timing).

## Measurements before the viewing surround (probe chart, Vision3 250D, developed-TIFF path at 80, neutral lights)

Display luminance of the neutral ramp:

| EV | 250D alone | 250D + 2383, Auto off | 250D + 2383, Auto on |
|---|---|---|---|
| −4 | 0.0147 | 0.0023 | 0.0041 |
| −2 | 0.0535 | 0.0191 | 0.0557 |
| 0 | 0.1876 | 0.2225 | 0.4079 |
| +1 | 0.3309 | 0.4698 | 0.6537 |
| +2 | 0.5980 | 0.7197 | 0.8790 |

System slope, d log Y / d log E:

| | −2..0 | 0..+1 | +1..+2 |
|---|---|---|---|
| 250D alone | 0.90 | 0.82 | 0.85 |
| 250D + 2383, Auto off | 1.77 | 1.08 | 0.62 |

What the measurements show:
- **Print character.** The print adds dense blacks, a steep lower mid-tone and a soft top.
  Saturation rises about 1.2–1.35× in reds, oranges, yellows and greens, and about 1.0–1.1×
  in blues and violets.
- **Mid-grey.** With neutral lights it prints about 0.3 stop brighter than 0.18. This comes
  from the colour stages between the film tone and the print, which raise mid-grey slightly
  before the inversion reads it.
- **Auto timing on the chart.** It brightens the chart by more than a stop. The chart is
  mostly dark patches, which is the analyser's classic subject failure.

Reports:
- `test-outputs/print-2383-probe-20261205-plain/`
- `test-outputs/print-2383-probe-20261205-fix-auto/`
- `test-outputs/print-2383-probe-20261205-fix-noauto/`

## Viewing surround (added 2026-12-05 after user review)

On a portrait the print read too contrasty and crushed: the dark-cinema projection shown on a
desktop. With the surround compensation (probe, Auto off, neutral lights):

| | −2 EV Y | +1 EV Y | +2 EV Y | slope −2..0 | slope 0..+1 | slope +1..+2 |
|---|---|---|---|---|---|---|
| 250D alone | 0.0535 | 0.3309 | 0.5980 | 0.90 | 0.82 | 0.85 |
| 2383 before | 0.0191 | 0.4698 | 0.7197 | 1.77 | 1.08 | 0.62 |
| 2383 now | 0.0269 | 0.4191 | 0.6692 | 1.51 | 0.94 | 0.68 |

The print stays denser and richer than the scan, as a print should. Sheets:
`test-outputs/print-2383-raws-20261205-surround2/sheet_{van,garden,building}.jpg`;
probe: `test-outputs/print-2383-probe-20261205-surround2/`.

## Bug found during tuning

The first probe printed +2 EV near paper white (Y 0.93).
- **Cause:** the print plan copied the film stage at solve time. The developed-TIFF path then
  lowered the tone strength to 0.44, so the print inverted a curve that had not run, and
  +2 EV read as about +3.8 stops.
- **Fix:** the inversion is now re-derived from the final plan (commit e4c28f9).

Known limitation: with Film exposure above 0 on a TIFF, the film stage itself dips between
about +2 and +2.5 EV, so the same output comes from two exposures. The print takes the lower
exposure. The dip belongs to the film stage and is not fixed here.

## Timing (approved on RAWs, 2026-12-05)

Three RAWs were rendered on 250D + 2383: van, garden and building, from `E:/new_raws`.
- **Auto timing on** printed too bright and pulled colour toward magenta: a green garden
  turned skin and flowers pink. The RAW exposure placement has already exposed and balanced
  the frame, so the analyser double-corrects.
- **Default:** Auto timing is **off**. It remains a switch for badly exposed negatives.
- **Default timing:** density 0, cyan 0, **magenta +1, yellow +2** points. This gives golden
  highlights and skin, and keeps the blacks neutral-dense. +2/+4 read clearly amber, which
  is too much for a default.

Sheets (plain, Auto off, warm +1/+2, warm +2/+4):
- `test-outputs/print-2383-raws-20261205-warm/sheet_{van,garden,building}.jpg`;
- the Auto-on comparison is in `test-outputs/print-2383-raws-20261205/`.

## Not established

- The curves are traced from the data-sheet plots. They are not measured film, so the ± a few
  hundredths of density from tracing carry through.
- There is no flare model for projection or display surround. Real theatres lift the deepest
  blacks slightly.
- The density print is defined against the characteristic-curve film stage (filmic_v4). On
  legacy pipelines the inversion is approximate.
- There was no independent model comparison: a spektrafilm cross-check was planned and
  skipped. Kodak's data is the anchor.
- No accuracy or parity claim is made. The look was approved on three photographs.
