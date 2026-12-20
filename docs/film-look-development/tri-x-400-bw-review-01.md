# Tri-X 400 black-and-white review 01 (2026-12-20)

Tone fit of `profiles/stocks/tri_x_400.yaml` on the black-and-white negative stage. The
profile uses the `bw_negative_density` block from Kodak F-4017 (`tri-x-400-bw-negative-data.md`)
and the derived grey weights. The target is
`docs/scene-to-film/tri-x-400-tone-character-guide.md`.

## What was compared

- **Renders.** `test-outputs/k64-review/render.sh tri_x_400` (filmic_v5, analysis v2, Auto scan,
  Rendered Input 100, so the stage runs at strength 0.55) on the 19 review RAWs.
  - r0 is the old profile from `fec3d348`, restored temporarily for its render only.
  - r1 is the new profile.
- **Sweep.** `dfee_bespoke_portra800.exe` on portrait_window (`1100570.RW2`) and skyline_a
  (`3176300982.cr3`):
  - Film exposure −2..+2 at Push 0;
  - Push −2..+2 at exposure 0;
  - EI 1600 as shot (exposure −2, Push +2).
- **Metrics.** `measure_mono` from `tools/reversal_reference_metrics.py`, on OKLab L. A scratch
  scorer added three separations, measured on a 128 px box-downsampled L so that grain does
  not count as detail:
  - `sh_sep` = p25 − p2;
  - `mid_sep` = p75 − p25;
  - `hi_sep` = p99 − p75.
- **Corpus.** `tri_x_400-reference-metrics.json`: 121 scans measured, 107 main, 4 pushed and
  10 tagged as filtered.
- **Limits.**
  - The review RAWs are digital captures developed through the film model.
  - The corpus is web scans, usually levelled.
  - The numbers show directions, not accuracy. No parity claim is made.

Contact sheets (r0 left, r1 right) are in [`bw-review/`](bw-review/):
- `tri_x_400_portrait_window.jpg`, `tri_x_400_portrait_indoor.jpg`, `tri_x_400_skyline_a.jpg`;
- `tri_x_400_red_food_board.jpg`, `tri_x_400_flowers_a.jpg`, `tri_x_400_car_e.jpg`;
- `tri_x_400_sweep.jpg`. Its rows are exposure −2..+2, then push −2..+2, for each photo.

## Rounds (median over the 19 renders; corpus median with IQR)

| Metric | Corpus | r0 (old) | r1 (kept) |
|---|---|---|---|
| black_p1 | 0.085 (0.000–0.137) | 0.000 | 0.000 |
| black_p5 | 0.150 (0.107–0.207) | 0.000 | 0.000 |
| hi_p95 | 0.949 (0.898–0.994) | 0.802 | 0.808 |
| hi_p99 | 0.991 (0.967–1.000) | 0.876 | 0.898 |
| top_decile_sep | 0.093 (0.038–0.144) | 0.108 | 0.137 |
| mid_slope_25_75 | 0.795 (0.642–0.964) | 0.891 | 0.733 |
| local_gradient | 0.043 (0.030–0.057) | 0.039 | 0.036 |
| shadow_gradient_energy | 0.039 (0.024–0.053) | 0.024 | 0.031 |
| sh_sep / mid_sep / hi_sep | (not measured) | 0.154 / 0.403 / 0.212 | 0.226 / 0.348 / 0.219 |
| bands L 0–.2 / .2–.4 / .4–.6 / .6–.8 / .8–1 | .111 / .215 / .182 / .179 / .194 | .319 / .166 / .218 / .175 / .050 | .202 / .252 / .251 / .144 / .056 |

- **r0** (hand-authored curve, gamma 1.26, old weights 0.33/0.51/0.16) is punchier than the
  corpus median, and it blocks up the shadows: 32% of pixels fall in the lowest band.
- **r1** moves the shadows toward the corpus. The lowest band drops from 0.319 to 0.202,
  shadow separation rises from 0.154 to 0.226, and shadow gradient energy from 0.024 to 0.031.
  Mid slope falls to 0.733, inside the corpus IQR and a little under its median.
  - Per frame, mid slope falls on 17 of 19. It rises on portrait_street (0.280 to 0.409) and
    skyline_b (0.454 to 0.520).
  - Skin and foliage print darker, and skies lighter, as the blue-heavy weights predict
    (guide table).
- **Kept: r1. No fit rounds r2–r4 were run.**
  - Grain is the only free parameter that is in scope. A flat-area grain probe (high-pass
    std of 8-bit L, mid-tone flat regions) shows r0 and r1 at the same level: skyline_a 7.5
    and 7.7, skyline_b 8.2 and 9.7, car_a 12.7 and 11.4, portrait_window 5.6 and 4.6.
  - The corpus gives no grain target: local_gradient mixes subject detail, scanner
    sharpening and grain.
  - No weight adjustment is supported by data. The blue-heavy lean is the traced spectral
    curve's.

## Sweep (r1, Auto scan on, strength 0.55)

| Setting | portrait_window sh / mid / hi sep | top_decile_sep | skyline_a sh / mid / hi sep | top_decile_sep |
|---|---|---|---|---|
| exp −2 | 0.000 / 0.545 / 0.263 | 0.144 | 0.085 / 0.460 / 0.144 | 0.153 |
| exp −1 | 0.000 / 0.576 / 0.275 | 0.145 | 0.129 / 0.444 / 0.146 | 0.161 |
| exp 0 | 0.134 / 0.472 / 0.288 | 0.137 | 0.168 / 0.435 / 0.154 | 0.172 |
| exp +1 | 0.178 / 0.486 / 0.240 | 0.105 | 0.205 / 0.455 / 0.130 | 0.122 |
| exp +2 | 0.209 / 0.461 / 0.231 | 0.124 | 0.155 / 0.438 / 0.119 | 0.168 |
| push −2 | 0.182 / 0.428 / 0.260 | 0.134 | 0.209 / 0.394 / 0.138 | 0.153 |
| push −1 | 0.159 / 0.451 / 0.272 | 0.134 | 0.191 / 0.412 / 0.144 | 0.163 |
| push +1 | as push 0 | 0.137 | 0.168 / 0.431 / 0.154 | 0.175 |
| push +2 | 0.122 / 0.488 / 0.309 | 0.129 | 0.154 / 0.449 / 0.173 | 0.186 |
| exp −2, push +2 (EI 1600) | 0.000 / 0.556 / 0.302 | 0.141 | 0.085 / 0.471 / 0.166 | 0.171 |

**Directions.**
1. **Underexposure loses shadow separation: holds, strongly.**
   - sh_sep goes 0.134 → 0.000 (portrait) and 0.168 → 0.085 (skyline) at −2. Shadow gradient
     energy goes 0.012 → 0.003 and 0.023 → 0.016.
   - Blacks stay black (black_p1 0.000), so nothing goes milky.
   - The frame also prints darker overall at −2, because Auto scan recentres only within the
     latitude limits.
2. **Overexposure compresses highlights: holds.** hi_sep goes 0.288 → 0.240 → 0.231
   (portrait) and 0.154 → 0.130 → 0.119 (skyline) at +1 and +2.
3. **Push raises mid/upper contrast more than shadows: holds, but small.**
   - From Push 0 to +2:
     - mid_sep +0.016 / +0.014;
     - hi_sep +0.021 / +0.019;
     - sh_sep −0.012 / −0.014 (the shadows thin out and print darker).
   - Auto scan keeps it, so the pushed frame stays contrastier.
   - The change is a 3% rise in mid separation and a 7–12% rise in highlight separation
     (hi_sep 0.288 → 0.309 portrait, 0.154 → 0.173 skyline_a). The mid change is hard to see
     side by side at preview size.
   - Push +1 develops exactly as normal by Kodak's data (EI 800 at normal time). That step
     is therefore identical to 0 on portrait_window; skyline_a differs by grain noise only.
     This was not "fixed".
4. **Pull flattens: holds.** mid_sep goes 0.472 → 0.451 → 0.428 and 0.435 → 0.412 → 0.394;
   hi_sep falls too. Pulled shadows separate more, as a softer negative should.
   - The pull contrast was corrected after these renders (final-review fix: all-row CI trend,
     cap against normal); realised CI against normal went 0.886 → 0.869 at −1 and
     0.799 → 0.771 at −2. The sheets and this table were not re-rendered.

## Grade sanity check (shared scan grade 1.60)

- The Tri-X r1 median mid slope is 0.733. The Tri-X corpus gives 0.795, IQR 0.642–0.964.
- The render sits inside the IQR, about 8% under the median. That fits Task 4's note that an
  average-gradient grade prints a little soft.
- Scans are often contrast-adjusted, so the gap does not show that the grade is wrong.
- Only the Tri-X corpus exists so far. The pooled three-stock check waits for T-Max 100 and
  HP5. The grade was not changed.

## Accepted deviations and open points

- **Darker, lower-key than the corpus.**
  - Renders hold fewer near-white pixels than the scans: band .8–1 is 0.056 against 0.194, and
    hi_p99 0.898 against 0.991.
  - Two causes contribute. The shared paper-highlight toe starts at display 0.50, and scans
    are levelled to white.
  - The toe is shared engine behaviour and is out of scope for a profile fit.
- **Hard black share.**
  - About 20–24% of pixels are at 8-bit L ≤ 2 on the dark-shadow frames (car_a, skyline_a,
    portrait_window, flowers_a), in r0 and in r1 alike.
  - The same RAW path gives 15–16% for Portra 400 and the old-path HP5 on car_a, so most of
    this comes from the developed-RAW path, not the stage.
  - The corpus scans hold black_p1 0.085. The renders were not lifted, by rule (no milky
    blacks). Raised for the user.
- **Push visibility at strength 0.55.** The direction holds, but the effect is small; see
  sweep direction 3. Reported to the user. The attenuation is unchanged.
- **Pushed corpus shortfall.**
  - Only 4 pushed scans were measured, against an aim of 10 or more. Their medians (mid slope
    0.552, black_p5 0.233) are not used.
  - A second register run with pushed queries was refused by Openverse (HTTP 429), and
    Lomography was refused (Cloudflare 403).
- **Pull times are derived and extended** below Kodak's printed contrast-index range
  (data note, Push table).

## Run record

- **Register: 11 min 53 s.** That is over the 6-minute limit.
  - Commons answered `cirrussearch-too-busy`, and an Openverse 429 back-off held a single
    query.
  - The time budget then only stopped further queries: 5 of 6 were skipped.
  - Fixed afterwards: the budget is now a deadline inside the page loops and the back-off.
- **Pushed register:** about 3 min, 0 items (429 on every query).
- **Corpus measurement:** 272.5 s, 121 items, 0 failed.
- **Renders:**
  - r0: 54 s;
  - r1: about 55 s;
  - sweep: 52 s for 20 renders.


## Addendum: Lomography corpus (2026-12-20)

Measured here, after the review above. Lomography's film pages were read in a visible browser
session at the user's request (the site's Cloudflare check cleared on its own; nothing was
solved or worked around), sampled across the whole "Recent" listing as
`tools/lomography_reference_register.py` does, and parsed by that tool unchanged. Only links,
metadata and metrics are kept: `tri_x_400-lomography-register.json`, `tri_x_400-lomography-metrics.json`.

- Film page: `https://www.lomography.com/films/871959685-kodak-tri-x-400-35-mm/photos` (Film field "Kodak Tri X 400 (35 mm)").
- Register: 69 photos from 34 photographers after the usual exclusions.
- Measured: 66 (66 main, 0 pushed, 0 filter-tagged,
  0 not monochrome); 4 downloads failed. Lomography's image server was
  intermittently returning 522 errors, so measurement stopped at the per-run time limit across
  2 runs rather than covering the whole register.

| Metric | Lomography median | Openverse/Commons median |
|---|---|---|
| black_p1 | 0.137 | 0.085 |
| black_p5 | 0.187 | 0.150 |
| hi_p95 | 0.893 | 0.949 |
| hi_p99 | 0.964 | 0.991 |
| mid_slope_25_75 | 0.751 | 0.795 |
| local_gradient | 0.031 | 0.043 |
| shadow_gradient_energy | 0.025 | 0.039 |

The r1 render median mid slope for this stock is 0.733 (from the review above, made
before the pull-extrapolation fix; normal development is unchanged by that fix). The two
corpora are different populations (scanners, labs, uploaders); neither is a target, and no
profile value was changed from them.
